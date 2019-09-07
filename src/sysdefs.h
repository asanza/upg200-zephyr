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
        PWM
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
        EVT_ENC_DOWN,
        EVT_ENC_UP,
        EVT_ENC_PUSH,
        EVT_OUTPUT_INACTIVE,
    };

    struct system_parameters
    {
        uint32_t pulse_time;
        uint32_t pause_time;
        uint32_t frequency;
        uint32_t duty;
        uint32_t level;
        uint32_t count;
    }__attribute__((__packed__));

#ifdef __cplusplus
}
#endif

#endif /* SYSDEFS_H */
