#ifndef STATEMGR_H
#define STATEMGR_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>
#include "sysdefs.h"

    struct system_state
    {
        /* output is running */
        bool (*get_active)(void);
        /* trigger input enabled */
        bool (*get_armed)(void);
        bool (*get_inverted)(void);
        enum error (*get_error)(void);
        void (*set_error)(enum error error);
        enum mode (*get_mode)(void);
        /* pulse */
        uint32_t (*get_pulse_time)(void);
        uint32_t (*get_pause_time)(void);
        uint32_t (*get_frequency)(void);
        uint32_t (*get_duty)(void);
        uint32_t (*get_level)(void);
        uint32_t (*get_count)(void);
        /* sequence */
        uint32_t (*get_sequence)(void);
        uint32_t (*get_repeat)(void);
        /**
         * @brief Return which setting is being adjusted. 
         * The position return value is which position in the 
         * setting is being adjusted. 1 = first digit, 10 = second
         * digit, 100 = third digit, etc.
         */
        enum system_setting (*get_adjust_setting)(uint32_t *position);
        enum state_action (*update)(enum system_event evt, void *args);
        void (*set_parameter)(enum system_setting param, uint32_t value);
        /**
         * Set a value as from the front panel, but directly (remote
         * control). Same limits, and the same output rule: changing what
         * the running mode plays stops the output, the rest is live.
         * @return 0, or -EINVAL for an unknown key or out of range value.
         */
        int (*remote_set)(enum remote_key key, uint32_t value, enum state_action *action);
    };

    const struct system_state* state_init( void );

#ifdef __cplusplus
}
#endif

#endif /* STATEMGR_H */
