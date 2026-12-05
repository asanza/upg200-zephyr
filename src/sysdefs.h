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
