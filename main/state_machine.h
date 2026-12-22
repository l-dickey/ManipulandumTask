// main/state_machine.h
//
// State list of the task and the helper that emits a state's TTL event.
// The state machine itself is simplified_trial_task() in
// phase1tieredreward.c. Order of a trial:
//   S_INIT -> S_CUE -> S_GO -> S_REWARD or S_TIMEOUT -> S_RESET -> S_INIT
//   S_INIT -> S_CUE -> S_PENALTY (premature pull) -> S_RESET -> S_INIT
// Every transition calls sm_enter(), which only queues the TTL pulse for the
// new state (event.c); the caller updates its own state variable.
#ifndef STATE_MACHINE_H
#define STATE_MACHINE_H
#include "event.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief State machine states for behavioral task
 */
typedef enum {
    S_INIT = 0,
    S_CUE,
    S_GO,          // Renamed from S_MOVING
    S_REWARD,
    S_PENALTY,     // NEW: Penalty for early movement
    S_TIMEOUT,
    S_RESET
} sm_state_t;

/**
 * @brief Event mappings for cue states (rewardType 0-2, levels R0-R2)
 */
static const event_state_t CUE_EVENT[3] = {
    CUE_0,   // rewardType 0 (R0): 30ms pulse
    CUE_1,   // rewardType 1 (R1): 40ms pulse
    CUE_2    // rewardType 2 (R2): 50ms pulse
};

/**
 * @brief Event mappings for reward states (rewardType 0-2, levels R0-R2)
 */
static const event_state_t REW_EVENT[3] = {
    REWARD_0,   // rewardType 0 (R0): 70ms pulse, 1 pump trigger
    REWARD_1,   // rewardType 1 (R1): 80ms pulse, 2 pump triggers
    REWARD_2    // rewardType 2 (R2): 90ms pulse, 3 pump triggers
};

/**
 * @brief Enter a new state and emit the corresponding event marker
 *
 * @param new_state The state being entered
 * @param event The event marker to emit
 *
 * Only `event` is used: it is queued for the event task (event_send_state).
 * new_state is ignored.
 */
static inline void sm_enter(sm_state_t new_state, event_state_t event)
{
    event_send_state(event);
}

/**
 * @brief Enter a new state WITHOUT emitting an event marker
 * Use when the event has already been emitted (e.g., early responses)
 *
 * @param new_state The state being entered
 *
 * Not used by the task; it does nothing.
 */
static inline void sm_enter_no_emit(sm_state_t new_state)
{
    // Just transition without emitting event
    // The actual state variable is updated in the calling code
}

#ifdef __cplusplus
}
#endif

#endif // STATE_MACHINE_H