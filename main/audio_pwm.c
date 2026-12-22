// audio_pwm.c - tone output for the task's sound cues.
//
// Hardware: LEDC peripheral, low-speed mode, timer 0, channel 0 on GPIO47 and
// channel 1 on GPIO48, 13-bit duty resolution, 50% duty: a square wave at the
// requested frequency on both pins at once (both go to a 3.5mm jack and the
// speakers). The firmware has no volume control.
// Tones used by the task (main/phase1tieredreward.c): cue 500Hz/1kHz/2kHz for
// R0/R1/R2, GO 4kHz, reward 5kHz, timeout 100Hz, penalty 200Hz.
// Usage: init_ledc(f) starts a tone; ledc_stop() on both channels ends it.
// This file is #included by phase1tieredreward.c (that is how the task reaches
// the static init_ledc()) and is also listed in main/CMakeLists.txt.
#include "freertos/FreeRTOS.h"
#include "driver/ledc.h"

// Define LEDC parameters using the low-speed mode
#define LEDC_TIMER              LEDC_TIMER_0
#define LEDC_MODE               LEDC_LOW_SPEED_MODE   // Use low speed mode
#define LEDC_CHANNEL_0          LEDC_CHANNEL_0        // Channel for GPIO 47
#define LEDC_CHANNEL_1          LEDC_CHANNEL_1        // Channel for GPIO 48
#define LEDC_DUTY_RES           LEDC_TIMER_13_BIT     // 13-bit duty resolution
#define LEDC_MAX_DUTY           ((1 << LEDC_DUTY_RES) - 1)  
#define TONE_GPIO_1             47                    // PWM output on GPIO 47
#define TONE_GPIO_2             48                    // PWM output on GPIO 48

// init_ledc: start a square-wave tone of `frequency` Hz on GPIO47 and GPIO48.
// Reconfigures timer 0 at the new frequency and both channels at 50% duty;
// the output starts at once and runs until ledc_stop() is called.
// Return values of the LEDC calls are not checked.
static void init_ledc(uint32_t frequency) {
    // Configure the timer (shared by both channels)
    ledc_timer_config_t ledc_timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,  // Use low speed mode
        .timer_num       = LEDC_TIMER,
        .duty_resolution = LEDC_DUTY_RES,
        .freq_hz         = frequency,         // Tone frequency
        .clk_cfg         = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    // Configure channel 0 for GPIO 47
    ledc_channel_config_t ledc_channel_0 = {
        .speed_mode = LEDC_LOW_SPEED_MODE,       // Use low speed mode
        .channel    = LEDC_CHANNEL_0,
        .timer_sel  = LEDC_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = TONE_GPIO_1,
        .duty       = LEDC_MAX_DUTY / 2,          // 50% duty cycle for a square wave
        .hpoint     = 0
    };
    ledc_channel_config(&ledc_channel_0);

    // Configure channel 1 for GPIO 48
    ledc_channel_config_t ledc_channel_1 = {
        .speed_mode = LEDC_LOW_SPEED_MODE,       // Use low speed mode
        .channel    = LEDC_CHANNEL_1,
        .timer_sel  = LEDC_TIMER,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = TONE_GPIO_2,
        .duty       = LEDC_MAX_DUTY / 2,          // 50% duty cycle for a square wave
        .hpoint     = 0
    };
    ledc_channel_config(&ledc_channel_1);
}

// play_tone: play a tone for duration_ms, blocking the calling task, then
// stop both channels. Not used by the task (the state machine starts tones
// with init_ledc() and stops them itself so that its 2ms loop never blocks).
void play_tone(uint32_t tone_frequency, uint32_t duration_ms) {
    init_ledc(tone_frequency);
    vTaskDelay(pdMS_TO_TICKS(duration_ms));
    
    // Stop both channels
    ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
    ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
}