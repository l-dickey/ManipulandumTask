// motor_init.h - low-level motor output (implemented in motor_init.c).
//
// Drives the Pololu VNH5019 H-bridge: PWM on GPIO33 (MCPWM unit 0, timer 0,
// operator A, 20kHz), direction inputs INA on GPIO53 and INB on GPIO23.
// The task does not call apply_control_mcpwm() directly while running; the
// motor_ramp task in motorctrl.c is the one that writes the duty every 1ms.
// (Each @brief block below follows the declaration it describes.)
#pragma once
#include <stdint.h>

void init_mcpwm_highres(void);
/**
    @brief initialize the MCPWM peripheral for motor driving via the VNH 5019A-E board
 */

void apply_control_mcpwm(float u);
 /**
    @brief drive the motor via the VNH 5019A-E board with direction and PWM
    @param u signed value of the duty cycle 0.00-100.0% 
  */