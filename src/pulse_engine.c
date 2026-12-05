/*
 * Pulse output engine.
 *
 * The output is a timer channel in PWM mode 1 with preloaded ARR/CCR: each
 * timer period is CCR ticks high followed by ARR + 1 - CCR ticks low. All
 * edges are produced by the timer, so they don't jitter.
 *
 * Waveforms that don't fit a single 16 bit period (times above 655 ms) or
 * that have a cycle count are streamed: at every update event (start of a
 * period) the ISR writes the period after it into the preload registers.
 * The ISR only has to finish before the current period ends, its latency
 * does not move any edge. The last period is ended with one-pulse mode,
 * which stops the counter at its end with CCR preloaded to 0 (output low).
 *
 * A continuous waveform that fits one period (PWM, short pulse/pause)
 * needs no interrupts at all.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulse_engine.h"

#include <errno.h>
#include <string.h>
#include <soc.h>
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

#define OUTPUT_NODE DT_NODELABEL(pulse_output)
#define TIMER_NODE  DT_PHANDLE(OUTPUT_NODE, timer)

BUILD_ASSERT(DT_NODE_HAS_COMPAT(TIMER_NODE, st_stm32_timers), "STM32 timer expected");
BUILD_ASSERT(!DT_NODE_HAS_STATUS_OKAY(TIMER_NODE),
	     "the pulse output timer must stay disabled, the engine owns it");

#define TIM        ((TIM_TypeDef *)DT_REG_ADDR(TIMER_NODE))
#define TIM_IRQN   DT_IRQN(TIMER_NODE)
#define TIM_CH     LL_TIM_CHANNEL_CH3
#define TIM_IRQ_PRIO 0

PINCTRL_DT_DEFINE(OUTPUT_NODE);

static const struct stm32_pclken pclken[] = STM32_DT_CLOCKS(TIMER_NODE);
static const struct gpio_dt_spec trigger = GPIO_DT_SPEC_GET(OUTPUT_NODE, trigger_gpios);
static struct gpio_callback trigger_cb;

static struct {
	uint32_t timer_hz;
	pulse_engine_state_cb_t cb;

	struct pulse_timing next; /* used by the next start */
	struct pulse_timing cur;  /* running */
	struct pulse_seg_gen gen;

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

static void halt(void)
{
	LL_TIM_OC_SetMode(TIM, TIM_CH, LL_TIM_OCMODE_FORCED_INACTIVE);
	LL_TIM_DisableCounter(TIM);
	LL_TIM_DisableIT_UPDATE(TIM);
	LL_TIM_SetOnePulseMode(TIM, LL_TIM_ONEPULSEMODE_REPETITIVE);
	LL_TIM_ClearFlag_UPDATE(TIM);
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
		/* final period done, the counter has stopped by itself */
		halt();
		notify(false);
		return;
	}

	load_next();
}

/* Must be called with interrupts locked. */
static int start_locked(void)
{
	if (eng.running) {
		return -EALREADY;
	}
	if (eng.next.prescaler == 0 || eng.next.high + eng.next.low == 0) {
		return -EINVAL;
	}

	eng.cur = eng.next;
	pulse_seg_init(&eng.gen, &eng.cur);
	eng.last_queued = false;
	eng.stopping = false;

	LL_TIM_DisableCounter(TIM);
	LL_TIM_DisableIT_UPDATE(TIM);
	LL_TIM_SetOnePulseMode(TIM, LL_TIM_ONEPULSEMODE_REPETITIVE);
	LL_TIM_SetCounter(TIM, 0);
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

	eng.running = true;
	return 0;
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

	eng.next = *t;

	if (eng.running && live_update_possible(&eng.cur) && live_update_possible(t) &&
	    memcmp(&eng.cur, t, sizeof(*t)) != 0) {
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

int pulse_engine_init(pulse_engine_state_cb_t cb)
{
	const struct device *clk = DEVICE_DT_GET(STM32_CLOCK_CONTROL_NODE);
	int ret;

	eng.cb = cb;

	if (!device_is_ready(clk) || !gpio_is_ready_dt(&trigger)) {
		return -ENODEV;
	}

	ret = clock_control_on(clk, (clock_control_subsys_t)&pclken[0]);
	if (ret < 0) {
		return ret;
	}

	ret = clock_control_get_rate(clk, (clock_control_subsys_t)&pclken[1], &eng.timer_hz);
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

	ret = pinctrl_apply_state(PINCTRL_DT_DEV_CONFIG_GET(OUTPUT_NODE), PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		return ret;
	}

	IRQ_CONNECT(TIM_IRQN, TIM_IRQ_PRIO, tim_isr, NULL, 0);
	irq_enable(TIM_IRQN);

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

	LOG_INF("timer clock %u Hz", eng.timer_hz);
	return 0;
}
