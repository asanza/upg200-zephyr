/*
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 */


#include <hal/hal_bsp.h>
#include <assert.h>
#include "os/mynewt.h"
#include <mcu/cmsis_nvic.h>
#include "stm32f1xx_hal_dma.h"
#include "stm32f1xx_hal_dac.h"
#include "stm32f1xx_hal_rcc.h"
#include "stm32f1xx_hal_cortex.h"
#include "stm32f1xx_hal.h"
#include "dac_stm32f1/dac_stm32f1.h"
#include "stm32f1xx_hal_dma.h"
#include "mcu/stm32f1xx_mynewt_hal.h"

#if MYNEWT_VAL(DAC_1)||MYNEWT_VAL(DAC_2)
#include <dac/dac.h>
#endif

#define STM32F1_IS_DMA_DAC_CHANNEL(CHANNEL) ((CHANNEL) <= DMA_CHANNEL_2)

// static DMA_HandleTypeDef *dma_handle[5];
// static struct dac_dev *dac_dma[5];

struct stm32f1_dac_stats {
    uint16_t dac_events;
    uint16_t dac_error;
    uint16_t dac_dma_xfer_failed;
    uint16_t dac_dma_xfer_aborted;
    uint16_t dac_dma_xfer_complete;
    uint16_t dac_dma_start_error;
    uint16_t dac_dma_overrun;
    uint16_t dac_internal_error;
};

// static struct stm32f1_dac_stats stm32f1_dac_stats;

// static void
// stm32f1_dac_clk_enable(DAC_HandleTypeDef *hdac)
// {
//     uintptr_t dac_addr = (uintptr_t)hdac->Instance;

//     switch (dac_addr) {
//         case (uintptr_t)DAC1:
//             __HAL_RCC_DAC_CLK_ENABLE();
//             break;
// #ifdef DAC2
//         case (uintptr_t)DAC2:
//             __HAL_RCC_DAC_CLK_ENABLE();
//             break;
// #endif
//         default:
//             assert(0);
//     }
// }

// static void
// stm32f1_dac_clk_disable(DAC_HandleTypeDef *hdac)
// {
//     uintptr_t dac_addr = (uintptr_t)hdac->Instance;

//     switch (dac_addr) {
//         case (uintptr_t)DAC1:
//             __HAL_RCC_DAC_CLK_DISABLE();
//             break;
// #ifdef DAC_2
//         case (uintptr_t)DAC2:
//             __HAL_RCC_DAC2_CLK_DISABLE();
//             break;
// #endif
//         default:
//             assert(0);
//     }
// }

// static int
// stm32f4_resolve_dac_gpio(DAC_HandleTypeDef *dac, uint8_t cnum,
//         GPIO_InitTypeDef *gpio)
// {
//     uintptr_t dac_addr = (uintptr_t)dac->Instance;
//     uint32_t pin = 0;
//     int rc;

//     rc = OS_OK;
//     switch (dac_addr) {
//         case (uintptr_t)DAC1:
// #ifdef DAC_2
//         case (uintptr_t)ADC2:
// #endif
//             switch(cnum) {
//                 case DAC_CHANNEL_1:
//                     pin = DAC_CH1_PIN;
//                     goto done;
//                 case DAC_CHANNEL_2:
//                     pin = DAC_CH2_PIN;
//                     goto done;
//                 default:
//                     rc = OS_EINVAL;
//                     return rc;
//             }
//     }
// done:
//     *gpio = (GPIO_InitTypeDef) {
//         .Pin = pin,
//         .Mode = GPIO_MODE_ANALOG,
//         .Pull = GPIO_NOPULL,
//     };
//     return rc;
// }

// static IRQn_Type
// stm32f4_resolve_dac_dma_irq(DMA_HandleTypeDef *hdma)
// {
//     // uintptr_t stream_addr = (uintptr_t)hdma->Instance;
//     //
//     // // assert(STM32F4_IS_DMA_DAC_CHANNEL(hdma->Init.Channel));
//     //
//     // switch(stream_addr) {
//     //     /* DMA2 */
//     //     case (uintptr_t)DMA2_Stream0:
//     //         return DMA2_Stream0_IRQn;
//     //     case (uintptr_t)DMA2_Stream1:
//     //         return DMA2_Stream1_IRQn;
//     //     case (uintptr_t)DMA2_Stream2:
//     //         return DMA2_Stream2_IRQn;
//     //     case (uintptr_t)DMA2_Stream3:
//     //         return DMA2_Stream3_IRQn;
//     //     case (uintptr_t)DMA2_Stream4:
//     //         return DMA2_Stream4_IRQn;
//     //     default:
//     //         assert(0);
//     // }
//     return 0;
// }

// static void
// dma2_stream0_irq_handler(void)
// {
//     // HAL_DMA_IRQHandler(dma_handle[0]);
// }
//
// static void
// dma2_stream1_irq_handler(void)
// {
//     // HAL_DMA_IRQHandler(dma_handle[1]);
// }
//
// static void
// dma2_stream2_irq_handler(void)
// {
//     // HAL_DMA_IRQHandler(dma_handle[2]);
// }
//
// static void
// dma2_stream3_irq_handler(void)
// {
//     // HAL_DMA_IRQHandler(dma_handle[3]);
// }
//
// static void
// dma2_stream4_irq_handler(void)
// {
//     // HAL_DMA_IRQHandler(dma_handle[4]);
// }

// uint32_t
// stm32f4_resolve_dac_dma_irq_handler(DMA_HandleTypeDef *hdma)
// {
//     // switch((uintptr_t)hdma->Instance) {
//     //     /* DMA2 */
//     //     case (uintptr_t)DMA2_Stream0:
//     //         return (uint32_t)&dma2_stream0_irq_handler;
//     //     case (uintptr_t)DMA2_Stream1:
//     //         return (uint32_t)&dma2_stream1_irq_handler;
//     //     case (uintptr_t)DMA2_Stream2:
//     //         return (uint32_t)&dma2_stream2_irq_handler;
//     //     case (uintptr_t)DMA2_Stream3:
//     //         return (uint32_t)&dma2_stream3_irq_handler;
//     //     case (uintptr_t)DMA2_Stream4:
//     //         return (uint32_t)&dma2_stream4_irq_handler;
//     //     default:
//     //         assert(0);
//     // }
//     return 0;
// }

// static int
// stm32f4_resolve_dma_handle_idx(DMA_HandleTypeDef *hdma)
// {
//     // uintptr_t stream_addr = (uintptr_t)hdma->Instance;
//     // return ((stream_addr & 0xFF) - ((uintptr_t)DMA2_Stream0_BASE & 0xFF))/0x18;
//     return 0;
// }

// void
// HAL_DAC_ErrorCallback(DAC_HandleTypeDef *hdac)
// {
//     ++stm32f1_dac_stats.dac_error;

//     if (hdac->ErrorCode & HAL_DAC_ERROR_DMA) {
//         /* DMA transfer error */
//         ++stm32f1_dac_stats.dac_dma_xfer_failed;
//     } else if (hdac->ErrorCode & HAL_DAC_ERROR_DMAUNDERRUNCH1) {
//         /* DMA transfer overrun */
//         ++stm32f1_dac_stats.dac_dma_overrun;
//     } else if (hdac->ErrorCode & HAL_DAC_ERROR_DMAUNDERRUNCH2) {
//        /* ADC IP Internal Error */
//         ++stm32f1_dac_stats.dac_internal_error;
//     }
// }

// static void
// stm32f1_dac_dma_init(DAC_HandleTypeDef* hdac)
// {

    // DMA_HandleTypeDef *hdma;
    //
    // assert(hdac);
    // hdma = hdac->DMA_Handle;
    //
    // stm32f1_dac_clk_enable(hdac);
    // __HAL_RCC_DMA2_CLK_ENABLE();
    //
    // HAL_DMA_Init(hdma);
    // dma_handle[stm32f4_resolve_dma_handle_idx(hdma)] = hdma;
    //
    // NVIC_SetPriority(stm32f1_resolve_dac_dma_irq(hdma),
    //                  NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 0, 0));
    // NVIC_SetVector(stm32f1_resolve_dac_dma_irq(hdma),
    //                stm32f1_resolve_dac_dma_irq_handler(hdma));
    // NVIC_EnableIRQ(stm32f1_resolve_dac_dma_irq(hdma));

// }

// static void
// stm32f1_dac_init(struct dac_dev *dev)
// {
//     struct stm32f1_dac_dev_cfg *dac_config;
//     DAC_HandleTypeDef *hdac;

//     assert(dev);

//     dac_config = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
//     hdac = dac_config->sac_dac_handle;

//     stm32f1_dac_dma_init(hdac);

//     stm32f1_dac_clk_enable(hdac);

//     if (HAL_DAC_Init(hdac) != HAL_OK) {
//         assert(0);
//     }
// }

// static void
// stm32f1_dac_uninit(struct dac_dev *dev)
// {
//     GPIO_InitTypeDef gpio_td;
//     DMA_HandleTypeDef *hdma = NULL;
//     DAC_HandleTypeDef *hdac;
//     struct stm32f1_dac_dev_cfg *cfg;
//     uint8_t cnum;

//     assert(dev);
//     cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
//     hdac = cfg->sac_dac_handle;
//     // hdma = hdac->DMA_Handle;
//     cnum = dev->chans->c_cnum;

//     __HAL_RCC_DMA2_CLK_DISABLE();
//     if (HAL_DMA_DeInit(hdma) != HAL_OK) {
//         assert(0);
//     }
//     stm32f1_dac_clk_disable(hdac);

//     NVIC_DisableIRQ(stm32f4_resolve_dac_dma_irq(hdma));

//     if (stm32f4_resolve_dac_gpio(hdac, cnum, &gpio_td)) {
//         goto err;
//     }

//     if (hal_gpio_deinit_stm(gpio_td.Pin, &gpio_td)) {
//         goto err;
//     }

// err:
//     return;
// }

/**
 * Open the STM32F4 ADC device
 *
 * This function locks the device for access from other tasks.
 *
 * @param odev The OS device to open
 * @param wait The time in MS to wait.  If 0 specified, returns immediately
 *             if resource unavailable.  If OS_WAIT_FOREVER specified, blocks
 *             until resource is available.
 * @param arg  Argument provided by higher layer to open.
 *
 * @return 0 on success, non-zero on failure.
 */
static int
stm32f1_dac_open(struct os_dev *odev, uint32_t wait, void *arg)
{
    // DMA_HandleTypeDef *hdma;
    // DAC_HandleTypeDef *hdac;
    // struct stm32f1_dac_dev_cfg *cfg;
    // struct dac_dev *dev;
    // int rc;

    // assert(odev);
    // rc = OS_OK;
    // dev = (struct dac_dev *) odev;

    // if (os_started()) {
    //     rc = os_mutex_pend(&dev->lock, wait);
    //     if (rc != OS_OK) {
    //         goto err;
    //     }
    // }

    // if (odev->od_flags & OS_DEV_F_STATUS_OPEN) {
    //     os_mutex_release(&dev->lock);
    //     rc = OS_EBUSY;
    //     goto err;
    // }

    // stm32f1_dac_init(dev);

    // cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
    // hdac = cfg->sac_dac_handle;
    // (void) hdac;
    // // hdma = hdac->DMA_Handle;

    // dac_dma[stm32f4_resolve_dma_handle_idx(hdma)] = dev;

    return (OS_OK);
// err:
//     return (rc);
}


/**
 * Close the STM32F4 ADC device.
 *
 * This function unlocks the device.
 *
 * @param odev The device to close.
 */
static int
stm32f1_dac_close(struct os_dev *odev)
{
    // struct dac_dev *dev;

    // dev = (struct dac_dev *) odev;

    // stm32f1_dac_uninit(dev);

    // if (os_started()) {
    //     os_mutex_release(&dev->lock);
    // }

    return (OS_OK);
}

/**
 * Configure an ADC channel on the STM32F4 ADC.
 *
 * @param dev The ADC device to configure
 * @param cnum The channel on the ADC device to configure
 * @param cfgdata An opaque pointer to channel config, expected to be
 *                a ADC_ChannelConfTypeDef
 *
 * @return 0 on success, non-zero on failure.
 */
static int
stm32f1_dac_configure_channel(struct dac_dev *dev, uint8_t cnum,
        void *cfgdata)
{
    // int rc;
    // DAC_HandleTypeDef *hdac;
    // struct stm32f1_dac_dev_cfg *cfg;
    // struct dac_chan_config *chan_cfg;
    // GPIO_InitTypeDef gpio_td;

    // rc = OS_EINVAL;

    // if (dev == NULL && !IS_ADC_CHANNEL(cnum)) {
    //     goto err;
    // }

    // cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
    // hdac = cfg->sac_dac_handle;
    // chan_cfg = &((struct dac_chan_config *)cfg->sac_chans)[cnum];

    // cfgdata = (ADC_ChannelConfTypeDef *)cfgdata;

    // if ((HAL_DAC_ConfigChannel(hdac, cfgdata, cnum)) != HAL_OK) {
    //     goto err;
    // }

    // dev->chans[cnum].c_res = chan_cfg->c_res;
    // dev->chans[cnum].c_refmv = chan_cfg->c_refmv;
    // dev->chans[cnum].c_configured = 1;
    // dev->chans[cnum].c_cnum = cnum;

    // if (stm32f4_resolve_dac_gpio(hdac, cnum, &gpio_td)) {
    //     goto err;
    // }

    // hal_gpio_init_stm(gpio_td.Pin, &gpio_td);

    return (OS_OK);
// err:
//     return (rc);
}

/**
 * Set buffer to read data into.  Implementation of setbuffer handler.
 * Sets both the primary and secondary buffers for DMA.
 *
 * For our current implementation we are using DMA in circular mode
 *
 */
static int
stm32f1_dac_set_buffer(struct dac_dev *dev, void *buf1, void *buf2,
        int buflen)
{
    // struct stm32f1_dac_dev_cfg *cfg;
    int rc;


    // assert(dev != NULL && buf1 != NULL);
    rc = OS_OK;
    // buflen /= sizeof(uint32_t);

    // cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;

    // cfg->primarybuf = buf1;
    // cfg->secondarybuf = buf2;
    // cfg->buflen = buflen;

    return rc;
}

static int
stm32f1_dac_release_buffer(struct dac_dev *dev, void *buf, int buf_len)
{
    // DAC_HandleTypeDef *hdac;
    // struct stm32f1_dac_dev_cfg *cfg;

    // assert(dev);
    // cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
    // hdac = cfg->sac_dac_handle;
    // (void) hdac;
    // HAL_DAC_Stop_DMA(hdac);

    return (0);
}

/**
 * Trigger an ADC sample.
 *
 * @param ADC device structure
 * @return OS_OK on success, non OS_OK on failure
 */
// static int
// stm32f1_dac_sample(struct dac_dev *dev)
// {
//     int rc;
//     DAC_HandleTypeDef *hdac;
//     struct stm32f1_dac_dev_cfg *cfg;
//
//     assert(dev);
//     cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
//     hdac = cfg->sac_dac_handle;
//
//     rc = OS_EINVAL;
//     (void) hdac;
//     // if (HAL_DAC_Start_DMA(hdac, cfg->primarybuf, cfg->buflen) != HAL_OK) {
//     //     ++stm32f1_dac_stats.dac_dma_start_error;
//     //     goto err;
//     // }
//
//     rc = OS_OK;
//
// // err:
//     return rc;
// }

/**
 * Blocking read of an ADC channel, returns result as an integer.
 *
 * @param1 ADC device structure
 * @param2 channel number
 * @param3 ADC result ptr
 */
static int
stm32f1_dac_write_channel(struct dac_dev *dev, uint8_t cnum, int val)
{
    // DAC_HandleTypeDef *hdac;
    // struct stm32f1_dac_dev_cfg *cfg;

    // assert( dev != NULL );
    // cfg  = (struct stm32f1_dac_dev_cfg *)dev->dev.od_init_arg;
    // hdac = cfg->sac_dac_handle;

    // HAL_DAC_SetValue(hdac, cnum, DAC_ALIGN_12B_R, val);

    return (OS_OK);
}

// static int
// stm32f1_dac_read_buffer(struct dac_dev *dev, void *buf, int buf_len, int off,
//                         int *result)
// {
//
//     assert(off < buf_len);
//
//     /*
//      * If secondary buffer exists the primary buf is going to be cached
//      * in the secondary buffer if the primary buffer is full and we
//      * would be reading that instead since the buffer is specified by
//      * the application
//      */
//     *result = *((uint32_t *)buf + off);
//
//     return (OS_OK);
// }

/**
 * Callback to return size of buffer
 *
 * @param1 ADC device ptr
 * @param2 Total number of channels
 * @param3 Total number of samples
 * @return Length of buffer in bytes
 */
static int
stm32f1_dac_size_buffer(struct dac_dev *dev, int chans, int samples)
{
    return (sizeof(uint32_t) * chans * samples);
}

/**
 * Callback to initialize an dac_dev structure from the os device
 * initialization callback.  This sets up a stm32f1_dac_device(), so
 * that subsequent lookups to this device allow us to manipulate it.
 *
 * @param1 os device ptr
 * @param2 stm32f4 ADC device cfg ptr
 * @return OS_OK on success
 */
int
stm32f1_dac_dev_init(struct os_dev *odev, void *arg)
{
    struct stm32f1_dac_dev_cfg *sac;
    struct dac_dev *dev;
    struct dac_driver_funcs *af;

    sac = (struct stm32f1_dac_dev_cfg *) arg;

    assert(sac != NULL);

    dev = (struct dac_dev *)odev;

    // os_mutex_init(&dev->lock);

    dev->chans = (void *) sac->sac_chans;
    dev->chan_count = sac->sac_chan_count;

    OS_DEV_SETHANDLERS(odev, stm32f1_dac_open, stm32f1_dac_close);

    af = &dev->funcs;

    af->af_configure_channel = stm32f1_dac_configure_channel;
    af->af_write_channel = stm32f1_dac_write_channel;
    af->af_set_buffer = stm32f1_dac_set_buffer;
    af->af_release_buffer = stm32f1_dac_release_buffer;
    // af->af_write_buffer = stm32f1_dac_write_buffer;
    af->af_size_buffer = stm32f1_dac_size_buffer;

    return (OS_OK);
}
