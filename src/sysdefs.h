#ifndef SYSDEFS_H
#define SYSDEFS_H
#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>
#include <stdbool.h>

    enum mode
    {
        PULSE,
        PWM,
        SEQ,
        MODE_COUNT
    };

    enum error
    {
        ERROR_NONE,
        ERROR_UNSUPORTED_MODE
    };

    enum system_setting
    {
        PULSE_TIME,
        PAUSE_TIME,
        LEVEL,
        COUNT,
        FREQUENCY,
        DUTY,
        SEQUENCE,
        REPEAT,
        NONE
    };

    enum system_event
    {
        EVT_NONE,
        EVT_KEY_MODE,
        EVT_KEY_FREQ,
        EVT_KEY_DUTY,
        EVT_KEY_LEVEL,
        EVT_KEY_COUNT,
        EVT_KEY_ARM,
        EVT_KEY_INVERT,
        EVT_ENC_DOWN,
        EVT_ENC_UP,
        EVT_ENC_PUSH,
        EVT_OUTPUT_ACTIVE,
        EVT_OUTPUT_INACTIVE,
        EVT_SEQ_CHANGED,
    };

    /* Settings that can be set remotely (dev set). */
    enum remote_key
    {
        REMOTE_MODE,   /* enum mode */
        REMOTE_ARM,    /* 0/1 */
        REMOTE_INVERT, /* 0/1 */
        REMOTE_ON,     /* 10 us units */
        REMOTE_OFF,    /* 10 us units */
        REMOTE_COUNT,  /* pulses per start, 0 = continuous */
        REMOTE_FREQ,   /* Hz */
        REMOTE_DUTY,   /* percent */
        REMOTE_LEVEL,  /* mV, multiple of 10 */
        REMOTE_SEQ,    /* catalog index */
        REMOTE_REPEAT, /* sequence passes per start, 0 = loop */
    };

    /* What the caller has to do with the output after an event. */
    enum state_action
    {
        ACTION_NONE,
        ACTION_STOP,
        ACTION_START_STOP,
    };

    struct system_parameters
    {
        uint32_t pulse_time; /* 10 us units */
        uint32_t pause_time; /* 10 us units */
        uint32_t frequency;  /* Hz */
        uint32_t duty;       /* percent */
        uint32_t level;      /* 10 mV units */
        uint32_t count;      /* 0 = continuous */
        uint32_t sequence;   /* index in the sequence catalog */
        uint32_t repeat;     /* sequence passes per start, 0 = loop */
    };

#ifdef __cplusplus
}
#endif

#endif /* SYSDEFS_H */
