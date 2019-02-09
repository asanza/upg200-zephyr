#include <dac/dac.h>
#include <errno.h>
#include <assert.h>

/**
 * Configure a channel on the DAC device.
 *
 * @param dev The device to configure
 * @param cnum The channel number to configure
 * @param data Driver specific configuration data for this channel.
 *
 * @return 0 on success, non-zero error code on failure.
 */
int
dac_chan_config(struct dac_dev *dev, uint8_t cnum, void *data)
{
    assert(dev->funcs.af_configure_channel != NULL);

    if (cnum >= dev->chan_count) {
        return (EINVAL);
    }

    return (dev->funcs.af_configure_channel(dev, cnum, data));
}

/**
 * Blocking write of an DAC channel.
 *
 * @param DAC The ADC device to read
 * @param cnum The channel number to write into that device
 * @param value to write to channel
 *
 * @return 0 on success, non-zero on error
 */
int
dac_chan_write(struct dac_dev *dev, uint8_t cnum, int value)
{
    assert(dev->funcs.af_write_channel != NULL);

    if (cnum >= dev->chan_count) {
        return (EINVAL);
    }

    if (!dev->chans[cnum].c_configured) {
        return (EINVAL);
    }

    return (dev->funcs.af_write_channel(dev, cnum, value));
}
