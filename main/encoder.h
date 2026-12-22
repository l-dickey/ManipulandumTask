// encoder.h - interface to the lever's quadrature encoder (implemented in encoder.c).
//
// Hardware: encoder channel A on GPIO24, channel B on GPIO25, counted by the
// PCNT peripheral (unit 0). Both edges of both channels are counted (4x
// decoding), so a 500-count-per-turn encoder gives 2,000 counts per revolution
// (0.18 degrees, about 0.2827mm at the tip of the 90mm lever; 0.2761mm with the
// 2,048-count encoder fitted in late June 2026). Pulling the lever toward the
// rat makes the count more negative. The count is cleared at power-up, so 0 is
// wherever the lever was when the board started, not its resting position.
// The task thresholds in main/phase1tieredreward.c are absolute counts.
#ifndef ENCODER_H
#define ENCODER_H

#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Call once at startup to wire up PCNT for your A/B pins.
// (Called from app_main. It also clears the counter, which sets the zero.)
void init_encoder(void);

// Returns the 32-bit accumulated count (can be +/–).
// The task calls it every 5ms from encoder_read_task (main/phase1tieredreward.c).
int32_t read_encoder(void);

// Optional: a FreeRTOS task that samples and (optionally) prints.
// If you want the sampling & printing inside the module, expose this.
// Note: declared only. The definition in encoder.c is commented out and
// nothing calls it, so it is never linked.
void encoder_task(void *arg);

#endif // ENCODER_H
