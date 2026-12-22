// reward.c - pulse helper for a reward (pump) TTL output.
//
// NOT USED BY THE TASK: reward_init() and reward_start() are never called, so
// s_total stays 0 and the reward_update() call in the task loop
// (main/phase1tieredreward.c) returns without doing anything. The pump TTL
// (GPIO3) is driven directly in the S_REWARD state instead.
// Note on the include below: the FreeRTOS header is named "FreeRTOS.h"; the
// lowercase spelling here works on a case-insensitive file system such as
// Windows.
#include "reward.h"
#include "driver/gpio.h"
#include "freertos/freertos.h"

// s_gpio: output pin. s_phase: phases completed. s_total: phases to run
// (2 per pulse). s_last: tick of the last phase change. S_DUR: 500ms phase.
static int        s_gpio;
static int        s_phase, s_total;
static TickType_t s_last;
static const TickType_t S_DUR = pdMS_TO_TICKS(500);

// reward_init: make gpio_num an output and drive it low.
void reward_init(int gpio_num) {
    s_gpio = gpio_num;
    gpio_set_direction(s_gpio, GPIO_MODE_OUTPUT);
    gpio_set_level    (s_gpio, 0);
}

// reward_start: drive the pin high and schedule `pulses` on/off cycles.
void reward_start(int pulses) {
    s_total = pulses * 2;      // on/off counts
    s_phase = 0;               // start in “on” phase
    s_last  = xTaskGetTickCount();
    gpio_set_level(s_gpio, 1);
}

// reward_update: advance one phase every S_DUR (500ms) and write the level.
// Note: the level written is (s_phase & 1), which is high after the first
// phase change as well, so as written the first pulse would last 1000ms, not
// 500ms. This does not affect the task, which never starts a pulse here.
void reward_update(TickType_t now) {
    if (s_phase < s_total && now - s_last >= S_DUR) {
        s_last = now;
        s_phase++;
        gpio_set_level(s_gpio, s_phase & 1);
    }
}

// reward_active: true while phases remain.
bool reward_active(void) {
    return (s_phase < s_total);
}
