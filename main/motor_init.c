// main/motor_init.c
//
// Low-level output to the motor driver (Pololu VNH5019 carrier).
// Hardware: PWM on GPIO33 through MCPWM unit 0, timer 0, operator A (legacy
// MCPWM driver), 20kHz, active-high duty (MCPWM_DUTY_MODE_0), up-counter.
// Direction: INA on GPIO53, INB on GPIO23 (plain GPIO outputs).
// u > 0: INA=1, INB=0 (the direction that pushes the lever back toward rest
// in our builds; swap the motor leads if the hold pulls toward the rat).
// u < 0: INA=0, INB=1. u == 0: INA=INB=0 and the PWM timer stopped.
// The duty is a percentage (0-100), not a torque: the torque it gives depends
// on the motor, the supply voltage and the supply's current limit (see
// docs/GUIDE.md section 5).

#include "motor_init.h"
#include "driver/gpio.h"
#include "driver/mcpwm.h"
#include "esp_err.h"
#include <math.h>

// motor driver board pins
#define PWM_GPIO    33   // PWM → MCPWM0A
#define INA_GPIO    53   // direction A
#define INB_GPIO    23  // direction B

#define MCPWM_UNIT   MCPWM_UNIT_0
#define MCPWM_TIMER  MCPWM_TIMER_0
#define MCPWM_OP     MCPWM_OPR_A

// init_mcpwm_highres: set up the direction pins and the 20kHz PWM, then stop
// the PWM timer so nothing is driven until apply_control_mcpwm() is called
// with a nonzero value. Called once from app_main.
void init_mcpwm_highres(void) {
    // 1) Direction pins
    gpio_set_direction(INA_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_direction(INB_GPIO, GPIO_MODE_OUTPUT);

    // 2) Route PWM pin into MCPWM0A
    mcpwm_gpio_init(MCPWM_UNIT, MCPWM_OP, PWM_GPIO);

    // 3) Configure MCPWM timer for 20kHz; the timer is stopped in step 4
    mcpwm_config_t cfg = {
        .frequency    = 20000,        // 20kHz
        .cmpr_a       = 50,            // 50% duty here, but no PWM is output: the timer is stopped in step 4
        .cmpr_b       = 50,
        .duty_mode    = MCPWM_DUTY_MODE_0,
        .counter_mode = MCPWM_UP_COUNTER
    };
    ESP_ERROR_CHECK(mcpwm_init(MCPWM_UNIT, MCPWM_TIMER, &cfg));

    // 4) Stop the timer entirely so no PWM until you call apply_control_mcpwm
    ESP_ERROR_CHECK(mcpwm_stop(MCPWM_UNIT, MCPWM_TIMER));
}

// apply_control_mcpwm: drive the motor with signed duty u (percent).
// Sets INA/INB from the sign of u, then either stops the PWM (u == 0) or
// starts it and sets the duty to |u|, clamped to 100%. In the task only the
// motor_ramp task (motorctrl.c) calls this, with u from 0 to 100, plus one
// call with 0 in app_main at startup.
void apply_control_mcpwm(float u) {
    // 1) Set direction pins
    if      (u > 0) { gpio_set_level(INA_GPIO, 1); gpio_set_level(INB_GPIO, 0); }
    else if (u < 0) { gpio_set_level(INA_GPIO, 0); gpio_set_level(INB_GPIO, 1); }
    else            { gpio_set_level(INA_GPIO, 0); gpio_set_level(INB_GPIO, 0); }

    // 2) If u==0, brake (stop PWM) and return immediately
    if (u == 0.0f) {
        ESP_ERROR_CHECK(mcpwm_stop(MCPWM_UNIT, MCPWM_TIMER));
        return;
    }

    // 3) Nonzero drive: ensure PWM timer is running
    ESP_ERROR_CHECK(mcpwm_start(MCPWM_UNIT, MCPWM_TIMER));

    // 4) Compute magnitude 0–100%
    float mag = fabsf(u);
    if (mag > 100.0f) mag = 100.0f;

    // 5) Update duty cycle
    ESP_ERROR_CHECK(
        mcpwm_set_duty(
            MCPWM_UNIT,
            MCPWM_TIMER,
            MCPWM_OP,
            mag      // 0.0–100.0%
        )
    );
}
