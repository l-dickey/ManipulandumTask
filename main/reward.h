// reward.h - pulse helper for a reward (pump) TTL output (reward.c).
//
// NOT USED BY THE TASK. The task never calls reward_init() or reward_start();
// it drives the pump TTL (GPIO3) directly in the S_REWARD state of
// main/phase1tieredreward.c. The task does call reward_update() every loop,
// but with no pulses started that call does nothing.
#pragma once
#include "freertos/FreeRTOS.h"
#include <stdbool.h>

/**
 * @brief  Configure the reward‐output pin.
 */
void reward_init(int gpio_num);

/**
 * @brief  Start N TTL pulses, each 500 ms on / 500 ms off.
 */
void reward_start(int pulses);

/**
 * @brief  Must be called every tick of your main loop (pass xTaskGetTickCount()).
 *         Drives the pin automatically.
 */
void reward_update(TickType_t now);

/**
 * @brief  Returns true while pulses are still in progress.
 */
bool reward_active(void);

