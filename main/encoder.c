// encoder.c - reads the lever angle from the motor's quadrature encoder.
//
// Hardware: encoder channel A on GPIO24 and channel B on GPIO25, both with the
// internal pull-up enabled, counted by the PCNT peripheral (legacy driver,
// unit 0, two channels). Every edge of A and B is counted (4x decoding), so a
// 500-count-per-turn encoder gives 2,000 counts per revolution.
// Sign: pulling the lever toward the rat makes the count more negative.
// Zero: the counter is cleared in init_encoder() at power-up.
// The hardware counter is 16-bit; read_encoder() extends it to a 32-bit total.
// Used by: encoder_read_task in main/phase1tieredreward.c, every 5ms.
#include "encoder.h"
#include <stdio.h>
#include "driver/pcnt.h"
#include "driver/gpio.h"
#include "esp_err.h"

#define ENC_A_GPIO   24
#define ENC_B_GPIO   25 
#define PCNT_UNIT    PCNT_UNIT_0

//–– module-local state ––  
// totalCount: 32-bit running count returned to the task.
// lastCnt:    16-bit hardware count at the previous read_encoder() call.
// rawCnt:     16-bit hardware count at the current call.
static int32_t totalCount = 0;
static int16_t lastCnt    = 0;
static int16_t rawCnt     = 0;

// init_encoder: configure PCNT unit 0 for 4x quadrature decoding of A/B,
// enable the glitch filter, clear the counter (this sets count 0 at the
// current lever position) and start counting. Called once from app_main.
void init_encoder(void) {
    // pull-ups so A/B never float  
    gpio_set_pull_mode(ENC_A_GPIO, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(ENC_B_GPIO, GPIO_PULLUP_ONLY);

    // channel 0: A pulses, B selects +/–  
    // Rising edge of A: +1, falling edge: -1; when B is high the direction is
    // reversed (hctrl REVERSE), when B is low it is kept (lctrl KEEP).
    // The count limits are the full 16-bit range.
    pcnt_config_t cfg = {
        .pulse_gpio_num = ENC_A_GPIO,
        .ctrl_gpio_num  = ENC_B_GPIO,
        .channel        = PCNT_CHANNEL_0,
        .unit           = PCNT_UNIT,
        .pos_mode       = PCNT_COUNT_INC,
        .neg_mode       = PCNT_COUNT_DEC,
        .lctrl_mode     = PCNT_MODE_KEEP,
        .hctrl_mode     = PCNT_MODE_REVERSE,
        .counter_h_lim  = INT16_MAX,
        .counter_l_lim  = INT16_MIN,
    };
    ESP_ERROR_CHECK( pcnt_unit_config(&cfg) );

    // channel 1: swap A/B for full quadrature  
    // B is now the pulse input and A the control input, with the control
    // polarity flipped, so the edges of B count in the same direction as the
    // edges of A. Together the two channels count all four edges per cycle.
    cfg.channel        = PCNT_CHANNEL_1;
    cfg.pulse_gpio_num = ENC_B_GPIO;
    cfg.ctrl_gpio_num  = ENC_A_GPIO;
    cfg.lctrl_mode     = PCNT_MODE_REVERSE;
    cfg.hctrl_mode     = PCNT_MODE_KEEP;
    ESP_ERROR_CHECK( pcnt_unit_config(&cfg) );

    // optional glitch filter  
    // Filter value 100: input pulses shorter than 100 clock cycles of the
    // PCNT peripheral clock are ignored.
    pcnt_set_filter_value(PCNT_UNIT, 100);
    pcnt_filter_enable(PCNT_UNIT);

    // clear & start  
    // Clearing here is what defines encoder count 0: the lever position at
    // power-up, with the motor off. The thresholds are absolute counts, so
    // power up with the lever in the same place every time.
    pcnt_counter_pause (PCNT_UNIT);
    pcnt_counter_clear (PCNT_UNIT);
    pcnt_counter_resume(PCNT_UNIT);

    // software init  
    lastCnt    = 0;
    totalCount = 0;
}

// read_encoder: return the 32-bit lever count. The 16-bit hardware count is
// read and the change since the last call (computed in 16-bit arithmetic) is
// added to the 32-bit total. This assumes the count moves by less than 32,767
// between calls; it is called every 5ms and the lever travels about 100 counts.
int32_t read_encoder(void) {
    pcnt_get_counter_value(PCNT_UNIT, &rawCnt);
    int16_t delta   = rawCnt - lastCnt;
    totalCount     += delta;
    lastCnt         = rawCnt;
    return totalCount;
}

// debugging task to read the encoder counts. Not necessary if you have the readout of the encoder counts
// (Commented out, so encoder_task(), declared in encoder.h, has no definition.
// The task does not use it: encoder_read_task in phase1tieredreward.c reads
// the encoder instead.)
// void encoder_task(void *arg) {
//     const TickType_t sample_period = pdMS_TO_TICKS(2);
//     const TickType_t print_period  = pdMS_TO_TICKS(100);
//     TickType_t next_sample = xTaskGetTickCount();
//     TickType_t next_print  = next_sample;

//     while (1) {
//         int32_t pos = read_encoder();
//         TickType_t now = xTaskGetTickCount();

//         if (now >= next_print) {
//             printf("Encoder: %ld\n", pos);
//             next_print += print_period;
//         }
//         vTaskDelayUntil(&next_sample, sample_period);
//     }
// }
