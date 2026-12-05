#include "statemgr.h"

#include <errno.h>
#include <stdbool.h>
#include "seq_catalog.h"
#include "sysdefs.h"

struct limits
{
    const struct system_parameters max;
    const struct system_parameters min;
};

struct priv_state
{
    bool active;
    bool armed;
    bool inverted;
    uint32_t position;
    enum error error;
    enum mode mode;
    enum system_setting adjust_setting;
    struct system_parameters parameters;
};

static struct priv_state state;

static const struct limits limits = {
    .max.count = 9999,
    .max.repeat = 9999,
    .max.duty = 100,
    .max.frequency = 500000,
    .max.level = 600,
    .max.pulse_time = 9999999,
    .max.pause_time = 9999999,

    .min.count = 0,
    .min.repeat = 0,
    .min.duty = 0,
    .min.frequency = 1,
    .min.level = 200,
    .min.pulse_time = 1,
    .min.pause_time = 1,
};

static bool get_active(void)
{
    return state.active;
}

static bool get_armed(void)
{
    return state.armed;
}

static bool get_inverted(void)
{
    return state.inverted;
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

static uint32_t get_sequence(void)
{
    return state.parameters.sequence;
}

static uint32_t get_repeat(void)
{
    return state.parameters.repeat;
}

static enum system_setting get_adjust_setting(uint32_t *position)
{
    *position = state.position;
    return state.adjust_setting;
}

static void adjust_value(struct priv_state *st, enum system_event evt)
{
    uint32_t *setting = 0, lim_max = 0, lim_min = 0;

    if (st->adjust_setting == SEQUENCE)
    {
        /* step through the catalog, wrapping around */
        uint32_t n = seq_catalog_count();

        if (n > 0)
        {
            st->parameters.sequence = evt == EVT_ENC_UP
                ? (st->parameters.sequence + 1) % n
                : (st->parameters.sequence + n - 1) % n;
        }
        return;
    }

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
    case REPEAT:
        setting = &st->parameters.repeat;
        lim_max = limits.max.repeat;
        lim_min = limits.min.repeat;
        break;
    case SEQUENCE:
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
    case REPEAT:
        lim_max = limits.max.repeat;
        break;
    case SEQUENCE:
        /* no digits: a second press deselects */
        lim_max = 1;
        break;
    case NONE:
        lim_max = 0;
        break;
    }
    if (st->adjust_setting != set)
    {
        st->adjust_setting = set;
        st->position = 1;
        return;
    }
    /* next digit, deselect after the most significant one */
    st->position *= 10;
    if (st->position > lim_max)
    {
        st->adjust_setting = NONE;
        st->position = 0;
    }
}

static enum state_action update(enum system_event evt, void *args)
{
    switch (evt)
    {
    case EVT_OUTPUT_ACTIVE:
        state.active = true;
        break;
    case EVT_OUTPUT_INACTIVE:
        state.active = false;
        break;
    case EVT_SEQ_CHANGED:
        /* select the stored sequence (entry 0), or the first built-in */
        state.parameters.sequence = 0;
        return ACTION_STOP;
    case EVT_KEY_MODE:
        state.mode = (state.mode + 1) % MODE_COUNT;
        state.adjust_setting = NONE;
        return ACTION_STOP;
    case EVT_KEY_FREQ:
        if (state.mode == SEQ)
        {
            adjust_setting(&state, SEQUENCE);
            return ACTION_STOP;
        }
        if (state.mode == PWM)
        {
            /* PWM follows changes live */
            adjust_setting(&state, FREQUENCY);
            break;
        }
        adjust_setting(&state, PULSE_TIME);
        return ACTION_STOP;
    case EVT_KEY_DUTY:
        if (state.mode == SEQ)
        {
            break;
        }
        if (state.mode == PWM)
        {
            adjust_setting(&state, DUTY);
            break;
        }
        adjust_setting(&state, PAUSE_TIME);
        return ACTION_STOP;
    case EVT_KEY_COUNT:
        if (state.mode == PULSE)
        {
            adjust_setting(&state, COUNT);
            return ACTION_STOP;
        }
        if (state.mode == SEQ)
        {
            adjust_setting(&state, REPEAT);
            return ACTION_STOP;
        }
        break;
    case EVT_KEY_LEVEL:
        /* the level follows changes live */
        adjust_setting(&state, LEVEL);
        break;
    case EVT_KEY_ARM:
        state.armed = !state.armed;
        break;
    case EVT_KEY_INVERT:
        state.inverted = !state.inverted;
        break;
    case EVT_ENC_DOWN:
    case EVT_ENC_UP:
        adjust_value(&state, evt);
        if (state.adjust_setting == SEQUENCE)
        {
            /* a different sequence never continues the running one */
            return ACTION_STOP;
        }
        break;
    case EVT_ENC_PUSH:
        state.adjust_setting = NONE;
        return ACTION_START_STOP;
    default:
        break;
    }
    return ACTION_NONE;
}

static void load_state(struct priv_state *st)
{
    st->parameters.level = 340;
    st->parameters.frequency = 1000;
    st->parameters.duty = 50;
    st->parameters.pulse_time = 1000;
    st->parameters.pause_time = 1000;
    st->parameters.count = 0;
    st->parameters.sequence = 0;
    st->parameters.repeat = 0;
    st->adjust_setting = NONE;
}

static void set_param(enum system_setting param, uint32_t value)
{
    switch (param)
    {
    case PAUSE_TIME:
        if (value <= limits.max.pause_time)
        {
            state.parameters.pause_time = value;
        }
        break;
    case PULSE_TIME:
        if (value <= limits.max.pulse_time)
        {
            state.parameters.pulse_time = value;
        }
        break;
    case LEVEL:
        if (value <= limits.max.level)
        {
            state.parameters.level = value;
        }
        break;
    case COUNT:
        if (value <= limits.max.count)
        {
            state.parameters.count = value;
        }
        break;
    case FREQUENCY:
        if (value <= limits.max.frequency)
        {
            state.parameters.frequency = value;
        }
        break;
    case DUTY:
        if (value <= limits.max.duty)
        {
            state.parameters.duty = value;
        }
        break;
    case SEQUENCE:
        if (value < seq_catalog_count())
        {
            state.parameters.sequence = value;
        }
        break;
    case REPEAT:
        if (value <= limits.max.repeat)
        {
            state.parameters.repeat = value;
        }
        break;
    case NONE:
        break;
    }
}

static bool in_range(uint32_t value, uint32_t min, uint32_t max)
{
    return value >= min && value <= max;
}

static int remote_set(enum remote_key key, uint32_t value, enum state_action *action)
{
    struct system_parameters *p = &state.parameters;
    /* what each mode plays: changing it while it runs stops the output */
    bool stops = false;

    switch (key)
    {
    case REMOTE_MODE:
        if (value >= MODE_COUNT)
        {
            return -EINVAL;
        }
        stops = state.mode != value;
        state.mode = value;
        state.adjust_setting = NONE;
        break;
    case REMOTE_ARM:
    case REMOTE_INVERT:
        if (value > 1)
        {
            return -EINVAL;
        }
        if (key == REMOTE_ARM)
        {
            state.armed = value;
        }
        else
        {
            state.inverted = value;
        }
        break;
    case REMOTE_ON:
    case REMOTE_OFF:
        if (!in_range(value, limits.min.pulse_time, limits.max.pulse_time))
        {
            return -EINVAL;
        }
        *(key == REMOTE_ON ? &p->pulse_time : &p->pause_time) = value;
        stops = state.mode == PULSE;
        break;
    case REMOTE_COUNT:
        if (!in_range(value, limits.min.count, limits.max.count))
        {
            return -EINVAL;
        }
        p->count = value;
        stops = state.mode == PULSE;
        break;
    case REMOTE_FREQ:
        if (!in_range(value, limits.min.frequency, limits.max.frequency))
        {
            return -EINVAL;
        }
        p->frequency = value;
        break;
    case REMOTE_DUTY:
        if (!in_range(value, limits.min.duty, limits.max.duty))
        {
            return -EINVAL;
        }
        p->duty = value;
        break;
    case REMOTE_LEVEL:
        if (value % 10 != 0 || !in_range(value / 10, limits.min.level, limits.max.level))
        {
            return -EINVAL;
        }
        p->level = value / 10;
        break;
    case REMOTE_SEQ:
        if (value >= seq_catalog_count())
        {
            return -EINVAL;
        }
        p->sequence = value;
        stops = state.mode == SEQ;
        break;
    case REMOTE_REPEAT:
        if (!in_range(value, limits.min.repeat, limits.max.repeat))
        {
            return -EINVAL;
        }
        p->repeat = value;
        stops = state.mode == SEQ;
        break;
    default:
        return -EINVAL;
    }

    *action = stops ? ACTION_STOP : ACTION_NONE;
    return 0;
}

static const struct system_state _systate = {
    .get_active = get_active,
    .get_armed = get_armed,
    .get_inverted = get_inverted,
    .get_error = get_error,
    .set_error = set_error,
    .get_mode = get_mode,
    .get_pulse_time = get_pulse_time,
    .get_pause_time = get_pause_time,
    .get_frequency = get_frequency,
    .get_duty = get_duty,
    .get_level = get_level,
    .get_count = get_count,
    .get_sequence = get_sequence,
    .get_repeat = get_repeat,
    .get_adjust_setting = get_adjust_setting,
    .update = update,
    .set_parameter = set_param,
    .remote_set = remote_set,
};

const struct system_state* state_init(void)
{
    load_state(&state);
    return &_systate;
}
