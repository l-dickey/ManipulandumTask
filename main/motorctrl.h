// motorctrl.h - motor duty ramp (used) and two controllers (not used).
//
// The task runs the motor open loop at a constant PWM duty. It uses only the
// ramp functions at the bottom: motor_ramp_start(1) once at boot, then
// motor_ramp_set(HIGH_TORQUE, 200) at the start of RESET (hold) and
// motor_ramp_set(LOW_TORQUE, 50) on every 2ms loop in GO (release).
// The viscous and PID controllers are compiled but never called by the task.
#ifndef MOTORCTRL_H
#define MOTORCTRL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// ================================================================
//  Viscous Control
// ================================================================
// Not used by the task. Output u = -B * (low-pass filtered velocity).
void motorctrl_init_viscous(float dt_call,
                            float tau_vel_call,
                            float B_call);

void motorctrl_set_viscous_B(float B_coeff);
float motorctrl_get_viscous_B(void);
float motorctrl_viscous(int32_t encoder_count);

// ================================================================
//  PID Control
// ================================================================
// Not used by the task. pid_step() writes the motor directly.
void pid_init(float kp_call,
              float ki_call,
              float kd_call,
              float integral0,
              float deriv0,
              float dt_call,
              int   deadzone_call);

void pid_step(int32_t encoder_count, int32_t target_count);
void pid_set_gains(float new_kp, float new_ki, float new_kd);
void pid_set_deadzone(int new_deadzone);
void pid_clear_state(void);

// ================================================================
//  Motor Ramp Control
// ================================================================
// Used by the task. motor_ramp_start() creates the "motor_ramp" FreeRTOS task
// (priority 6) that moves the applied duty toward the target in equal steps
// every tick_ms and writes it with apply_control_mcpwm(). motor_ramp_set()
// sets a new target (clamped to 0-100%, so one direction only) and the step
// size needed to reach it in about ramp_ms.

void motor_ramp_start(uint32_t tick_ms);            // call once at boot (e.g., 1 or 2 ms)
void motor_ramp_set(float pct, uint32_t ramp_ms);   // smooth to pct over ~ramp_ms


#ifdef __cplusplus
}
#endif

#endif // MOTORCTRL_H
