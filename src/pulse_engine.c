/*
 * Pulse output engine.
 *
 * The output is a timer channel in PWM mode 1 with preloaded ARR/CCR: each
 * timer period is CCR ticks high followed by ARR + 1 - CCR ticks low. All
 * edges are produced by the timer, so they don't jitter.
 *
 * Timing programs (pulse, PWM, pulse lists): waveforms that don't fit a
 * single 16 bit period (times above 655 ms), that have a cycle count or
 * that are a list of pulses are streamed: at every update event (start of
 * a period) the ISR writes the period after it into the preload
 * registers. The ISR only has to finish before the current period ends,
 * its latency does not move any edge. A continuous waveform that fits one
 * period (PWM, short pulse/pause) needs no interrupts at all.
 *
 * Table programs (modulation tables): the output timer runs a fixed
 * carrier of 2^bits clocks. A second timer ticks at the sample rate and
 * each of its update events makes DMA copy the next sample into the
 * output's preloaded CCR, so the duty changes at the next carrier period
 * boundary. The CPU only counts passes (DMA transfer complete).
 *
 * Both end the same way: the last period runs in one-pulse mode, which
 * stops the counter at its end with CCR preloaded to 0 (output low), and
 * the update interrupt then idles the output.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulse_engine.h"

#include <errno.h>
#include <string.h>
#include <soc.h>
#include <stm32_ll_dma.h>
#include <stm32_ll_tim.h>
#include <zephyr/device.h>
#include <zephyr/drivers/clock_control.h>
#include <zephyr/drivers/clock_control/stm32_clock_control.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(pulse_engine, LOG_LEVEL_INF);

#define OUTPUT_NODE       DT_NODELABEL(pulse_output)
#define TIMER_NODE        DT_PHANDLE(OUTPUT_NODE, timer)
#define SAMPLE_TIMER_NODE DT_PHANDLE(OUTPUT_NODE, sample_timer)
#define DMA_NODE          DT_PHANDLE(OUTPUT_NODE, sample_dma)
#define DMA_CH            DT_PROP(OUTPUT_NODE, sample_dma_channel)

BUILD_ASSERT(DT_NODE_HAS_COMPAT(TIMER_NODE, st_stm32_timers), "STM32 timer expected");
BUILD_ASSERT(DT_NODE_HAS_COMPAT(SAMPLE_TIMER_NODE, st_stm32_timers), "STM32 timer expected");
BUILD_ASSERT(!DT_NODE_HAS_STATUS_OKAY(TIMER_NODE) && !DT_NODE_HAS_STATUS_OKAY(SAMPLE_TIMER_NODE) &&
		     !DT_NODE_HAS_STATUS_OKAY(DMA_NODE),
	     "the output timers and the sample DMA must stay disabled, the engine owns them");
BUILD_ASSERT(DMA_CH >= 1 && DMA_CH <= DT_NUM_IRQS(DMA_NODE), "no such DMA channel");

#define TIM        ((TIM_TypeDef *)DT_REG_ADDR(TIMER_NODE))
#define TIM_IRQN   DT_IRQN(TIMER_NODE)
#define TIM_CH     LL_TIM_CHANNEL_CH3
#define STIM       ((TIM_TypeDef *)DT_REG_ADDR(SAMPLE_TIMER_NODE))
#define STIM_IRQN  DT_IRQN(SAMPLE_TIMER_NODE)
#define DMA        ((DMA_TypeDef *)DT_REG_ADDR(DMA_NODE))
#define DMA_IRQN   DT_IRQ_BY_IDX(DMA_NODE, UTIL_DEC(DMA_CH), irq)
#define IRQ_PRIO   0

/* per channel flags: GIF, TCIF, HTIF, TEIF in 4 bit groups */
#define DMA_FLAG_SHIFT (4U * (DMA_CH - 1U))
#define DMA_GIF        (DMA_IFCR_CGIF1 << DMA_FLAG_SHIFT)
#define DMA_TCIF       (DMA_ISR_TCIF1 << DMA_FLAG_SHIFT)

PINCTRL_DT_DEFINE(OUTPUT_NODE);

static const struct stm32_pclken tim_clk[] = STM32_DT_CLOCKS(TIMER_NODE);
static const struct stm32_pclken stim_clk[] = STM32_DT_CLOCKS(SAMPLE_TIMER_NODE);
static const struct stm32_pclken dma_clk[] = STM32_DT_CLOCKS(DMA_NODE);
static const struct gpio_dt_spec trigger = GPIO_DT_SPEC_GET(OUTPUT_NODE, trigger_gpios);
static struct gpio_callback trigger_cb;

enum program {
	PROG_TIMING,
	PROG_TABLE,
};

static struct {
	uint32_t timer_hz;
	uint32_t sample_timer_hz;
	pulse_engine_state_cb_t cb;

	/* used by the next start */
	enum program next_prog;
	struct pulse_timing next;
	struct pulse_table next_table;

	/* running */
	enum program prog;
	struct pulse_timing cur;
	struct pulse_table table;
	struct pulse_seg_gen gen;
	uint32_t passes; /* table passes completed */

	volatile bool running;
	volatile bool armed;
	bool last_queued; /* the period last written to preload is the final one */
	bool stopping;    /* final period running, counter stops at its end */
} eng;

static bool live_update_possible(const struct pulse_timing *t)
{
	return t->count == 0 && pulse_single_period(t);
}

static void notify(bool running)
{
	if (eng.cb != NULL) {
		eng.cb(running);
	}
}

/* Write the next period to the preload registers. */
static void queue_period(void)
{
	uint32_t period, ccr;
	bool cycle_end = pulse_seg_next(&eng.gen, &period, &ccr);

	LL_TIM_SetAutoReload(TIM, period - 1);
	LL_TIM_OC_SetCompareCH3(TIM, ccr);

	eng.last_queued = cycle_end && eng.cur.count != 0 && eng.gen.cycles >= eng.cur.count;
}

/* Called when the preload registers have just been transferred. */
static void load_next(void)
{
	if (eng.last_queued) {
		/* stop at the end of the running period, output low after it */
		LL_TIM_SetOnePulseMode(TIM, LL_TIM_ONEPULSEMODE_SINGLE);
		LL_TIM_OC_SetCompareCH3(TIM, 0);
		eng.stopping = true;
	} else {
		queue_period();
	}
}

static void sample_clock_stop(void)
{
	LL_TIM_DisableCounter(STIM);
	LL_TIM_DisableDMAReq_UPDATE(STIM);
	LL_TIM_DisableIT_UPDATE(STIM);
	LL_TIM_ClearFlag_UPDATE(STIM);
	LL_DMA_DisableChannel(DMA, DMA_CH);
	LL_DMA_DisableIT_TC(DMA, DMA_CH);
	DMA->IFCR = DMA_GIF;
}

static void halt(void)
{
	LL_TIM_OC_SetMode(TIM, TIM_CH, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_DisableCounter(TIM);
	LL_TIM_DisableIT_UPDATE(TIM);
	LL_TIM_SetOnePulseMode(TIM, LL_TIM_ONEPULSEMODE_REPETITIVE);
	LL_TIM_ClearFlag_UPDATE(TIM);
	sample_clock_stop();
	eng.running = false;
	eng.stopping = false;
}

static void tim_isr(const void *arg)
{
	ARG_UNUSED(arg);

	if (!LL_TIM_IsActiveFlag_UPDATE(TIM)) {
		return;
	}
	LL_TIM_ClearFlag_UPDATE(TIM);

	if (!eng.running) {
		return;
	}

	if (eng.stopping) {
		/*
		 * One-pulse mode clears CEN at the update that ends the final
		 * period. An update that came in just before one-pulse mode
		 * was set is not the end yet.
		 */
		if (LL_TIM_IsEnabledCounter(TIM)) {
			return;
		}
		halt();
		notify(false);
		return;
	}

	if (eng.prog == PROG_TIMING) {
		load_next();
	}
}

/* DMA transfer complete: the last sample of a pass has just been loaded. */
static void dma_isr(const void *arg)
{
	ARG_UNUSED(arg);

	if ((DMA->ISR & DMA_TCIF) == 0) {
		return;
	}
	DMA->IFCR = DMA_GIF;

	if (!eng.running || eng.prog != PROG_TABLE || eng.table.count == 0) {
		return;
	}

	if (++eng.passes >= eng.table.count) {
		/* let the last sample play for one sample period, then end */
		LL_DMA_DisableChannel(DMA, DMA_CH);
		LL_TIM_DisableDMAReq_UPDATE(STIM);
		LL_TIM_ClearFlag_UPDATE(STIM);
		LL_TIM_EnableIT_UPDATE(STIM);
	}
}

/* Sample timer update after the final pass: end at the carrier boundary. */
static void stim_isr(const void *arg)
{
	ARG_UNUSED(arg);

	if (!LL_TIM_IsActiveFlag_UPDATE(STIM)) {
		return;
	}
	LL_TIM_DisableCounter(STIM);
	LL_TIM_DisableIT_UPDATE(STIM);
	LL_TIM_ClearFlag_UPDATE(STIM);

	if (!eng.running || eng.stopping) {
		return;
	}

	/* clear first: see the CEN check in tim_isr */
	LL_TIM_ClearFlag_UPDATE(TIM);
	LL_TIM_OC_SetCompareCH3(TIM, 0);
	LL_TIM_SetOnePulseMode(TIM, LL_TIM_ONEPULSEMODE_SINGLE);
	eng.stopping = true;
	LL_TIM_EnableIT_UPDATE(TIM);
}

/* Must be called with interrupts locked. */
static int start_timing_locked(void)
{
	if (eng.next.prescaler == 0 ||
	    (eng.next.list == NULL && eng.next.high + eng.next.low == 0) ||
	    (eng.next.list != NULL && eng.next.n == 0)) {
		return -EINVAL;
	}

	eng.prog = PROG_TIMING;
	eng.cur = eng.next;
	pulse_seg_init(&eng.gen, &eng.cur);
	eng.last_queued = false;

	LL_TIM_SetPrescaler(TIM, eng.cur.prescaler - 1);

	/* first period straight into the shadow registers */
	queue_period();
	LL_TIM_GenerateEvent_UPDATE(TIM);
	/* and the one after it into preload */
	load_next();
	LL_TIM_ClearFlag_UPDATE(TIM);

	if (!live_update_possible(&eng.cur)) {
		LL_TIM_EnableIT_UPDATE(TIM);
	}

	/* CNT = 0 < CCR: the output goes high right here */
	LL_TIM_OC_SetMode(TIM, TIM_CH, LL_TIM_OCMODE_PWM1);
	LL_TIM_EnableCounter(TIM);

	return 0;
}

/* Must be called with interrupts locked. */
static int start_table_locked(void)
{
	const struct pulse_table *tab = &eng.next_table;
	uint32_t mem_size = tab->sample_size == 1 ? LL_DMA_MDATAALIGN_BYTE
						  : LL_DMA_MDATAALIGN_HALFWORD;

	if (tab->samples == NULL || tab->n == 0 || tab->n > PULSE_TABLE_MAX_SAMPLES ||
	    tab->bits < PULSE_TABLE_MIN_BITS || tab->bits > PULSE_TABLE_MAX_BITS ||
	    tab->sample_prescaler == 0 || tab->sample_period == 0) {
		return -EINVAL;
	}

	eng.prog = PROG_TABLE;
	eng.table = *tab;
	eng.passes = 0;

	/* carrier: 2^bits timer clocks */
	LL_TIM_SetPrescaler(TIM, 0);
	LL_TIM_SetAutoReload(TIM, (1U << tab->bits) - 1);

	/* DMA: next sample into the carrier's preloaded CCR */
	LL_DMA_ConfigTransfer(DMA, DMA_CH,
			      LL_DMA_DIRECTION_MEMORY_TO_PERIPH | LL_DMA_MODE_CIRCULAR |
				      LL_DMA_PERIPH_NOINCREMENT | LL_DMA_MEMORY_INCREMENT |
				      LL_DMA_PDATAALIGN_HALFWORD | mem_size |
				      LL_DMA_PRIORITY_VERYHIGH);
	LL_DMA_ConfigAddresses(DMA, DMA_CH, (uint32_t)tab->samples, (uint32_t)&TIM->CCR3,
			       LL_DMA_DIRECTION_MEMORY_TO_PERIPH);
	LL_DMA_SetDataLength(DMA, DMA_CH, tab->n);
	DMA->IFCR = DMA_GIF;
	if (tab->count != 0) {
		LL_DMA_EnableIT_TC(DMA, DMA_CH);
	}
	LL_DMA_EnableChannel(DMA, DMA_CH);

	/* sample clock; its UG event already moves sample 0 */
	LL_TIM_SetCounter(STIM, 0);
	LL_TIM_SetPrescaler(STIM, tab->sample_prescaler - 1);
	LL_TIM_SetAutoReload(STIM, tab->sample_period - 1);
	LL_TIM_EnableDMAReq_UPDATE(STIM);
	LL_TIM_GenerateEvent_UPDATE(STIM);

	/* wait for that first transfer (a few bus cycles) */
	for (int i = 0; i < 1000; i++) {
		if (LL_DMA_GetDataLength(DMA, DMA_CH) != tab->n || (DMA->ISR & DMA_TCIF) != 0) {
			break;
		}
	}
	LL_TIM_ClearFlag_UPDATE(STIM);

	/* carrier: load PSC, ARR and sample 0 into the shadow registers */
	LL_TIM_GenerateEvent_UPDATE(TIM);
	LL_TIM_ClearFlag_UPDATE(TIM);

	LL_TIM_OC_SetMode(TIM, TIM_CH, LL_TIM_OCMODE_PWM1);
	LL_TIM_EnableCounter(TIM);
	LL_TIM_EnableCounter(STIM);

	return 0;
}

/* Must be called with interrupts locked. */
static int start_locked(void)
{
	int ret;

	if (eng.running) {
		return -EALREADY;
	}

	eng.stopping = false;

	LL_TIM_DisableCounter(TIM);
	LL_TIM_DisableIT_UPDATE(TIM);
	LL_TIM_SetOnePulseMode(TIM, LL_TIM_ONEPULSEMODE_REPETITIVE);
	LL_TIM_SetCounter(TIM, 0);
	sample_clock_stop();

	ret = eng.next_prog == PROG_TABLE ? start_table_locked() : start_timing_locked();
	if (ret == 0) {
		eng.running = true;
	}
	return ret;
}

int pulse_engine_start(void)
{
	unsigned int key = irq_lock();
	int ret = start_locked();

	irq_unlock(key);

	if (ret == 0) {
		notify(true);
	}
	return ret;
}

void pulse_engine_stop(void)
{
	unsigned int key = irq_lock();
	bool was_running = eng.running;

	halt();
	irq_unlock(key);

	if (was_running) {
		notify(false);
	}
}

bool pulse_engine_running(void)
{
	return eng.running;
}

void pulse_engine_set_timing(const struct pulse_timing *t)
{
	unsigned int key = irq_lock();

	eng.next_prog = PROG_TIMING;
	eng.next = *t;

	if (eng.running && eng.prog == PROG_TIMING && live_update_possible(&eng.cur) &&
	    live_update_possible(t) && memcmp(&eng.cur, t, sizeof(*t)) != 0) {
		/*
		 * Glitch free switch: with UDIS set the preload registers are
		 * not transferred, so all three change at the same boundary.
		 */
		eng.cur = *t;
		LL_TIM_DisableUpdateEvent(TIM);
		LL_TIM_SetPrescaler(TIM, t->prescaler - 1);
		LL_TIM_SetAutoReload(TIM, t->high + t->low - 1);
		LL_TIM_OC_SetCompareCH3(TIM, t->high);
		LL_TIM_EnableUpdateEvent(TIM);
	}

	irq_unlock(key);
}

void pulse_engine_set_table(const struct pulse_table *tab)
{
	unsigned int key = irq_lock();

	eng.next_prog = PROG_TABLE;
	eng.next_table = *tab;

	irq_unlock(key);
}

void pulse_engine_set_inverted(bool inverted)
{
	LL_TIM_OC_SetPolarity(TIM, TIM_CH,
			      inverted ? LL_TIM_OCPOLARITY_LOW : LL_TIM_OCPOLARITY_HIGH);
}

void pulse_engine_set_armed(bool armed)
{
	eng.armed = armed;
}

uint32_t pulse_engine_timer_hz(void)
{
	return eng.timer_hz;
}

uint32_t pulse_engine_sample_timer_hz(void)
{
	return eng.sample_timer_hz;
}

/* GPIO (EXTI) interrupt context */
static void trigger_handler(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);

	/* edges while running are ignored */
	if (eng.armed && !eng.running) {
		pulse_engine_start();
	}
}

static int clocks_init(void)
{
	const struct device *clk = DEVICE_DT_GET(STM32_CLOCK_CONTROL_NODE);
	int ret;

	if (!device_is_ready(clk)) {
		return -ENODEV;
	}

	ret = clock_control_on(clk, (clock_control_subsys_t)&tim_clk[0]);
	if (ret == 0) {
		ret = clock_control_on(clk, (clock_control_subsys_t)&stim_clk[0]);
	}
	if (ret == 0) {
		ret = clock_control_on(clk, (clock_control_subsys_t)&dma_clk[0]);
	}
	if (ret == 0) {
		ret = clock_control_get_rate(clk, (clock_control_subsys_t)&tim_clk[1],
					     &eng.timer_hz);
	}
	if (ret == 0) {
		ret = clock_control_get_rate(clk, (clock_control_subsys_t)&stim_clk[1],
					     &eng.sample_timer_hz);
	}
	return ret;
}

int pulse_engine_init(pulse_engine_state_cb_t cb)
{
	int ret;

	eng.cb = cb;

	if (!gpio_is_ready_dt(&trigger)) {
		return -ENODEV;
	}

	ret = clocks_init();
	if (ret < 0) {
		return ret;
	}

	/* idle: output forced low before the pin is switched to the timer */
	LL_TIM_DisableCounter(TIM);
	LL_TIM_SetCounterMode(TIM, LL_TIM_COUNTERMODE_UP);
	LL_TIM_SetUpdateSource(TIM, LL_TIM_UPDATESOURCE_COUNTER);
	LL_TIM_EnableARRPreload(TIM);
	LL_TIM_OC_EnablePreload(TIM, TIM_CH);
	LL_TIM_OC_SetMode(TIM, TIM_CH, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_OC_SetPolarity(TIM, TIM_CH, LL_TIM_OCPOLARITY_HIGH);
	LL_TIM_CC_EnableChannel(TIM, TIM_CH);

	/* sample clock: UG must request DMA too, so any update source */
	LL_TIM_DisableCounter(STIM);
	LL_TIM_SetUpdateSource(STIM, LL_TIM_UPDATESOURCE_REGULAR);
	LL_TIM_EnableARRPreload(STIM);
	sample_clock_stop();

	ret = pinctrl_apply_state(PINCTRL_DT_DEV_CONFIG_GET(OUTPUT_NODE), PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		return ret;
	}

	IRQ_CONNECT(TIM_IRQN, IRQ_PRIO, tim_isr, NULL, 0);
	irq_enable(TIM_IRQN);
	IRQ_CONNECT(STIM_IRQN, IRQ_PRIO, stim_isr, NULL, 0);
	irq_enable(STIM_IRQN);
	IRQ_CONNECT(DMA_IRQN, IRQ_PRIO, dma_isr, NULL, 0);
	irq_enable(DMA_IRQN);

	ret = gpio_pin_configure_dt(&trigger, GPIO_INPUT);
	if (ret < 0) {
		return ret;
	}
	gpio_init_callback(&trigger_cb, trigger_handler, BIT(trigger.pin));
	ret = gpio_add_callback_dt(&trigger, &trigger_cb);
	if (ret < 0) {
		return ret;
	}
	ret = gpio_pin_interrupt_configure_dt(&trigger, GPIO_INT_EDGE_TO_ACTIVE);
	if (ret < 0) {
		return ret;
	}

	LOG_INF("timer clock %u Hz, sample clock %u Hz", eng.timer_hz, eng.sample_timer_hz);
	return 0;
}
