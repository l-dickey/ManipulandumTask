// encoder_out.h - analog copy of the lever position (implemented in encoder_out.c).
//
// Writes the encoder count to an MCP4725 12-bit I2C DAC (address 0x62, I2C
// port 0, SDA GPIO32, SCL GPIO36, 100kHz). The DAC output goes to the recording
// system (Intan ANALOG-IN-1): -200..+200 counts map to 0..VDD of the DAC, so
// with a 3.3V supply 0 counts is about 1.65V and one count about 8.25mV.
#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Call once at startup
// (Called from app_main. Sets up I2C port 0 as master.)
esp_err_t encoder_out_init(void);

// Call whenever you have an updated encoder count
// (encoder_read_task in phase1tieredreward.c calls it every 5ms.)
esp_err_t encoder_out_update(int32_t encoder_val);

#ifdef __cplusplus
}
#endif
