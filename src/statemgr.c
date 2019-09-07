#include "statemgr.h"

#include <stdbool.h>
#include "sysdefs.h"
#include "device.h"

struct limits
{
    const struct system_parameters max;
    const struct system_parameters min;
};

struct priv_state
{
    bool active;
    bool output;
    uint32_t position;
    enum error error;
    enum mode mode;
    enum system_setting adjust_setting;
    struct system_parameters parameters;
};

static struct priv_state state;

static const struct limits limits = {
    .max.count = 999,
    .max.duty = 99,
    .max.frequency = 999999,
    .max.level = 999,
    .max.pulse_time = 9999999,
    .max.pause_time = 9999999,

    .min.count = 1,
    .min.duty = 1,
    .min.frequency = 1,
    .min.level = 1,
    .min.pulse_time = 1,
    .min.pause_time = 1,
};

static bool get_active(void)
{
    return state.active;
}

static bool get_output(void)
{
    return state.output;
}

static enum error get_error(void)
{
    return state.error;
}

static void set_error(enum error error)
{
    state.error = error;
}
static enum mode get_mode(void)
{
    return state.mode;
}

static uint32_t get_pulse_time(void)
{
    return state.parameters.pulse_time;
}

static uint32_t get_pause_time(void)
{
    return state.parameters.pause_time;
}

static uint32_t get_frequency(void)
{
    return state.parameters.frequency;
}

static uint32_t get_duty(void)
{
    return state.parameters.duty;
}

static uint32_t get_level(void)
{
    return state.parameters.level * 10;
}

static uint32_t get_count(void)
{
    return state.parameters.count;
}

static enum system_setting get_adjust_setting(uint32_t *position)
{
    *position = state.position;
    return state.adjust_setting;
}

static void adjust_value(struct priv_state *st, enum system_event evt)
{
    uint32_t *setting = 0, lim_max = 0, lim_min = 0;
    switch (st->adjust_setting)
    {
    case PULSE_TIME:
        setting = &st->parameters.pulse_time;
        lim_max = limits.max.pulse_time;
        lim_min = limits.min.pulse_time;
        break;
    case PAUSE_TIME:
        setting = &st->parameters.pause_time;
        lim_max = limits.max.pause_time;
        lim_min = limits.min.pause_time;
        break;
    case LEVEL:
        setting = &st->parameters.level;
        lim_max = limits.max.level;
        lim_min = limits.min.level;
        break;
    case FREQUENCY:
        setting = &st->parameters.frequency;
        lim_max = limits.max.frequency;
        lim_min = limits.min.frequency;
        break;
    case COUNT:
        setting = &st->parameters.count;
        lim_max = limits.max.count;
        lim_min = limits.min.count;
        break;
    case DUTY:
        setting = &st->parameters.duty;
        lim_max = limits.max.duty;
        lim_min = limits.min.duty;
        break;
    case NONE:
        return;
    }
    if (evt == EVT_ENC_DOWN)
    {
        *setting -= st->position;
        if (*setting < lim_min || *setting > lim_max )
        {
            *setting += st->position;
        }
    }
    else
    {
        *setting += st->position;
        if (*setting > lim_max)
        {
            *setting -= st->position;
        }
    }
    device_update(&st->parameters);
}

static void adjust_setting(struct priv_state *st, enum system_setting set)
{
    uint32_t lim_max = 0;
    switch (set)
    {
    case PULSE_TIME:
        lim_max = limits.max.pulse_time;
        break;
    case PAUSE_TIME:
        lim_max = limits.max.pause_time;
        break;
    case LEVEL:
        lim_max = limits.max.level;
        break;
    case COUNT:
        lim_max = limits.max.count;
        break;
    case FREQUENCY:
        lim_max = limits.max.frequency;
        break;
    case DUTY:
        lim_max = limits.max.duty;
        break;
    case NONE:
        lim_max = 0;
        break;
    }
    st->position *= 10;
    if (st->position > (lim_max))
    {
        st->adjust_setting = NONE;
        st->position = 0;
        return;
    }
    if (st->adjust_setting != set)
    {
        st->adjust_setting = set;
        st->position = 1;
        return;
    }
}

static void update(enum system_event evt, void *args)
{
    if (evt != EVT_ENC_PUSH && evt != EVT_ENC_DOWN && evt != EVT_ENC_UP)
    {
        state.active = false;
    }
    switch (evt)
    {
    case EVT_OUTPUT_INACTIVE:
        state.active = false;
        break;
    case EVT_KEY_MODE:
        state.mode = !state.mode;
        state.adjust_setting = NONE;
        break;
    case EVT_KEY_FREQ:
        if (state.mode == PWM)
        {
            adjust_setting(&state, FREQUENCY);
        }
        else
        {
            adjust_setting(&state, PULSE_TIME);
        }
        break;
    case EVT_KEY_DUTY:
        if (state.mode == PWM)
        {
            adjust_setting(&state, DUTY);
        }
        else
        {
            adjust_setting(&state, PAUSE_TIME);
        }
        break;
    case EVT_KEY_COUNT:
        if (state.mode == PULSE)
        {
            adjust_setting(&state, COUNT);
        }
        break;
    case EVT_KEY_LEVEL:
        adjust_setting(&state, LEVEL);
        break;
    case EVT_ENC_DOWN:
        adjust_value(&state, EVT_ENC_DOWN);
        break;
    case EVT_ENC_UP:
        adjust_value(&state, EVT_ENC_UP);
        break;
    case EVT_ENC_PUSH:
        state.adjust_setting = NONE;
        state.active = !state.active;
        break;
    default:
        break;
    }
}

static void load_state(struct priv_state *st)
{
    st->parameters.level = 340;
    st->parameters.frequency = 1000;
    st->parameters.duty = 50;
    st->parameters.pulse_time = 1000;
    st->parameters.pause_time = 1000;
    st->adjust_setting = NONE;
    st->output = false;
}

void set_param(enum system_setting param, uint32_t value)
{
    switch (param)
    {
    case PAUSE_TIME:
        if (value < limits.max.pause_time)
        {
            state.parameters.pause_time = value;
        }
        break;
    case PULSE_TIME:
        if (value < limits.max.pulse_time)
        {
            state.parameters.pulse_time = value;
        }
        break;
    case LEVEL:
        if (value < limits.max.level)
        {
            state.parameters.level = value;
        }
        break;
    case COUNT:
        if (value < limits.max.count)
        {
            state.parameters.count = value;
        }
        break;
    case FREQUENCY:
        if (value < limits.max.frequency)
        {
            state.parameters.frequency = value;
        }
        break;
    case DUTY:
        if (value < limits.max.duty)
        {
            state.parameters.duty = value;
        }
        break;
    case NONE:
        break;
    }
}

static const struct system_state _systate = {
    .get_active = get_active,
    .get_output = get_output,
    .get_error = get_error,
    .set_error = set_error,
    .get_mode = get_mode,
    .get_pulse_time = get_pulse_time,
    .get_pause_time = get_pause_time,
    .get_frequency = get_frequency,
    .get_duty = get_duty,
    .get_level = get_level,
    .get_count = get_count,
    .get_adjust_setting = get_adjust_setting,
    .update = update,
    .set_parameter = set_param,
};

const struct system_state* state_init(void)
{
    load_state(&state);
    device_init(&state.parameters);
    return &_systate;
}
