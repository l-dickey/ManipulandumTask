// event.h — TTL event marker interface
// ESP32-P4, ESP-IDF 5.x
//
// Every task event goes out on one digital line (GPIO4 in this firmware, set
// by app_main) as a single positive 3.3V pulse whose width identifies the
// event. The pulse starts when the state is entered (rising edge = event
// time). The recording system (Intan DIGITAL-IN-01) decodes each pulse by its
// width (within +/-0.5ms of the table below). Implemented in event.c.
// A normal trial gives INIT, CUE_k, GO, then REWARD_k or TIMEOUT, then RESET.
// A premature trial gives INIT, CUE_k, PENALTY, RESET (no GO).
#ifndef EVENT_H
#define EVENT_H

#include "driver/gpio.h"
#include "esp_err.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Event state enumeration
 *
 * Each state corresponds to a specific pulse width for TTL event marking.
 * States are indexed 0-2 for CUE and REWARD to support 3-level discrimination.
 * The _0/_1/_2 suffix is the reward level R0/R1/R2 (rewardType 0/1/2 in
 * phase1tieredreward.c). The widths are defined in event.c (EVENT_WIDTH_US).
 * GO is the state the analysis code calls "MOVING" (its old name).
 */
typedef enum {
    INIT     = 0,   // Trial initialization marker (10ms)
    CUE_0    = 1,   // Cue type 0 (30ms)
    CUE_1    = 2,   // Cue type 1 (40ms)
    CUE_2    = 3,   // Cue type 2 (50ms)
    GO       = 4,   // Go/Movement cue (16ms)
    REWARD_0 = 5,   // Reward level 0 (70ms)
    REWARD_1 = 6,   // Reward level 1 (80ms)
    REWARD_2 = 7,   // Reward level 2 (90ms)
    PENALTY  = 8,   // Early movement penalty (130ms)
    TIMEOUT  = 9,   // Trial timeout marker (160ms)
    RESET    = 10,  // Trial reset marker (12ms)
   
    EVENT_STATE_COUNT = 11  // Total number of states
} event_state_t;

// ... rest of the file remains the same ...

// event_init_rmt: configure `pin` as the event output, create the 10MHz
// GPTimer, the queue and the event task. The name is historical: it does not
// use the RMT peripheral, and the second argument is ignored.
esp_err_t event_init_rmt(gpio_num_t pin, uint32_t ignored_resolution_hz);
// event_send_state: queue a pulse for event `st` (used by sm_enter()).
esp_err_t event_send_state(event_state_t st);
// event_send_state_immediate: start a pulse at once, bypassing the queue.
// Not used by the task.
esp_err_t event_send_state_immediate(event_state_t st);
// event_get_queue_waiting: number of queued events. Not used by the task.
uint32_t event_get_queue_waiting(void);
// event_deinit: stop and free everything. Not used by the task.
esp_err_t event_deinit(void);

#ifdef __cplusplus
}
#endif

#endif // EVENT_H