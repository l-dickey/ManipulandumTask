/*
 * SPDX-FileCopyrightText: 2023-2024 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

// graphics.c - MIPI DSI display and LVGL setup for the cue screen.
//
// Based on Espressif's MIPI DSI + LVGL example (CC0 notice above).
// Hardware: the ESP32-P4-Function-EV-Board's 7in 1024x600 LCD with an EK79007
// controller, 2 DSI data lanes, 60Hz, RGB888. DSI PHY powered from on-chip
// LDO channel 3 at 2500mV. LCD reset on GPIO27. Backlight pin GPIO26 (see
// bsp_init_lcd_backlight below).
// What it starts: lcd_init() creates the LVGL display, two partial-render
// draw buffers in PSRAM, an esp_timer that advances the LVGL clock every 2ms,
// the recursive mutex lvgl_api_mux, and the "LVGL" task (priority 7) that
// calls lv_timer_handler() every 1-20ms. The task-specific screen content
// (gratings, lever bar, trial counter) is built in phase1tieredreward.c.

#include <stdio.h>
#include "esp_heap_caps.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_ek79007.h"
#include "esp_ldo_regulator.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lvgl.h"
#include "graphics.h"

static const char* TAG = "GRPH";
// Recursive mutex guarding every LVGL call (created at the end of lcd_init()).
SemaphoreHandle_t lvgl_api_mux = NULL;

// lvgl_flush_cb: LVGL flush callback. Hands the rendered area to the panel
// driver; the area's end coordinates are inclusive in LVGL and exclusive in
// esp_lcd, hence the +1. LVGL is told the flush is done in
// notify_lvgl_flush_ready().
void lvgl_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    esp_lcd_panel_handle_t panel_handle = lv_display_get_user_data(disp);
    int offsetx1 = area->x1;
    int offsetx2 = area->x2;
    int offsety1 = area->y1;
    int offsety2 = area->y2;
    // pass the draw buffer to the driver
    esp_lcd_panel_draw_bitmap(panel_handle, offsetx1, offsety1, offsetx2 + 1, offsety2 + 1, px_map);
}

// increase_lvgl_tick: esp_timer callback, every LVGL_TICK_PERIOD_MS (2ms).
void increase_lvgl_tick(void *arg)
{
    /* Tell LVGL how many milliseconds has elapsed */
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

// lvgl_lock: take the recursive LVGL mutex; timeout_ms = -1 waits forever.
// Returns true if taken. The task's display helpers use a 10ms timeout and
// skip the update if the lock is not free in time.
bool lvgl_lock(int timeout_ms)
{
    // Convert timeout in milliseconds to FreeRTOS ticks
    // If `timeout_ms` is set to -1, the program will block until the condition is met
    const TickType_t timeout_ticks = (timeout_ms == -1) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTakeRecursive(lvgl_api_mux, timeout_ticks) == pdTRUE;
}

// lvgl_unlock: release the recursive LVGL mutex.
void lvgl_unlock(void)
{
    xSemaphoreGiveRecursive(lvgl_api_mux);
}

// lvgl_port_task ("LVGL", priority 7): run lv_timer_handler() under the
// mutex, then sleep for the delay it asks for, kept within 1-20ms.
// (ui_update_task in phase1tieredreward.c also calls lv_timer_handler()
// every 10ms, under the same mutex.)
void lvgl_port_task(void *arg)
{
    ESP_LOGI(TAG, "Starting LVGL task");
    uint32_t task_delay_ms = LVGL_TASK_MAX_DELAY_MS;
    while (1) {
        // Lock the mutex due to the LVGL APIs are not thread-safe
        if (lvgl_lock(-1)) {
            task_delay_ms = lv_timer_handler();
            // Release the mutex
            lvgl_unlock();
        }
        if (task_delay_ms > LVGL_TASK_MAX_DELAY_MS) {
            task_delay_ms = LVGL_TASK_MAX_DELAY_MS;
        } else if (task_delay_ms < LVGL_TASK_MIN_DELAY_MS) {
            task_delay_ms = LVGL_TASK_MIN_DELAY_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(task_delay_ms));
    }
}

// notify_lvgl_flush_ready: DPI panel "color transfer done" callback; tells
// LVGL the draw buffer can be reused.
bool notify_lvgl_flush_ready(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t *edata, void *user_ctx)
{
    lv_display_t *disp = (lv_display_t *)user_ctx;
    lv_display_flush_ready(disp);
    return false;
}

// bsp_enable_dsi_phy_power: power the DSI PHY from LDO channel 3 at 2500mV.
// Not called: lcd_init() does the same with literal values.
void bsp_enable_dsi_phy_power(void)
{
    // Turn on the power for MIPI DSI PHY, so it can go from "No Power" state to "Shutdown" state
    esp_ldo_channel_handle_t ldo_mipi_phy = NULL;

    esp_ldo_channel_config_t ldo_mipi_phy_config = {
        .chan_id = MIPI_DSI_PHY_PWR_LDO_CHAN,
        .voltage_mv = MIPI_DSI_PHY_PWR_LDO_VOLTAGE_MV,
    };
    ESP_ERROR_CHECK(esp_ldo_acquire_channel(&ldo_mipi_phy_config, &ldo_mipi_phy));
    ESP_LOGI(TAG, "MIPI DSI PHY Powered on");
}

// bsp_init_lcd_backlight: configure GPIO26 (backlight) as an output.
// Not called anywhere, so GPIO26 is never configured as an output.
void bsp_init_lcd_backlight(void)
{
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << PIN_NUM_BK_LIGHT
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));
}

// bsp_set_lcd_backlight: write `level` to GPIO26. app_main calls it once
// with 1 after the screen is built.
void bsp_set_lcd_backlight(uint32_t level)
{
    gpio_set_level(PIN_NUM_BK_LIGHT, level);
}

// lcd_init: bring up the panel and LVGL; called once from app_main before the
// task's screen is built. Steps: DSI PHY power (LDO channel 3, 2500mV), DSI
// bus (2 lanes), DBI command interface, EK79007 panel at 1024x600 60Hz RGB888
// with reset on GPIO27, LVGL display 1024x600 with two partial draw buffers
// in PSRAM, flush callbacks, the 2ms LVGL tick timer, the LVGL mutex, and the
// LVGL task. Asserts (and so resets the board) if the PSRAM buffers cannot be
// allocated. Returns the LVGL display.
lv_display_t* lcd_init()
{
    // (This log line is printed before the LDO is acquired just below.)
    ESP_LOGI(TAG, "MIPI DSI PHY Powered on");
    esp_ldo_channel_handle_t ldo_mipi_phy = NULL;
    esp_ldo_channel_config_t ldo_mipi_phy_config = {
        .chan_id = 3,
        .voltage_mv = 2500,
    };
    ESP_ERROR_CHECK(esp_ldo_acquire_channel(&ldo_mipi_phy_config, &ldo_mipi_phy));

    ESP_LOGI(TAG, "Initialize MIPI DSI bus");
    esp_lcd_dsi_bus_handle_t mipi_dsi_bus = NULL;
    esp_lcd_dsi_bus_config_t bus_config = EK79007_PANEL_BUS_DSI_2CH_CONFIG();
    ESP_ERROR_CHECK(esp_lcd_new_dsi_bus(&bus_config, &mipi_dsi_bus));

    ESP_LOGI(TAG, "Install panel IO");
    esp_lcd_panel_io_handle_t mipi_dbi_io = NULL;
    esp_lcd_dbi_io_config_t dbi_config = EK79007_PANEL_IO_DBI_CONFIG();
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_dbi(mipi_dsi_bus, &dbi_config, &mipi_dbi_io));

    ESP_LOGI(TAG, "Install EK79007S panel driver");
    esp_lcd_panel_handle_t panel_handle = NULL;
    const esp_lcd_dpi_panel_config_t dpi_config = EK79007_1024_600_PANEL_60HZ_CONFIG(LCD_COLOR_PIXEL_FORMAT_RGB888);
    ek79007_vendor_config_t vendor_config = {
        .flags = {
            .use_mipi_interface = 1,
        },
        .mipi_config = {
            .dsi_bus = mipi_dsi_bus,
            .dpi_config = &dpi_config,
        },
    };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = 27,           // Set to -1 if not use (GPIO27 = PIN_NUM_LCD_RST in graphics.h)
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,     // Implemented by LCD command `36h`
        .bits_per_pixel = 24,    // Implemented by LCD command `3Ah` (16/18/24)
        .vendor_config = &vendor_config,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_ek79007(mipi_dbi_io, &panel_config, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));

    //ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

    ESP_LOGI(TAG, "Initialize LVGL library");
    lv_init();
    // create a lvgl display
    // lv_display_create(width, height): V_RES (1024) wide by H_RES (600) high.
    lv_display_t *display = lv_display_create(MIPI_DSI_LCD_V_RES, MIPI_DSI_LCD_H_RES);

    lv_obj_t *scr = lv_disp_get_scr_act(display);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);

    // associate the mipi panel handle to the display
    lv_display_set_user_data(display, panel_handle);
    // create draw buffer
    void *buf1 = NULL;
    void *buf2 = NULL;
    ESP_LOGI(TAG, "Allocate separate LVGL draw buffers");

    // Note:
    // Keep the display buffer in **internal** RAM can speed up the UI because LVGL uses it a lot and it should have a fast access time
    // This example allocate the buffer from PSRAM mainly because we want to save the internal RAM
    size_t draw_buffer_sz = MIPI_DSI_LCD_H_RES * LVGL_DRAW_BUF_LINES * sizeof(lv_color_t);
    buf1 = heap_caps_malloc(draw_buffer_sz, MALLOC_CAP_SPIRAM);
    assert(buf1);
    buf2 = heap_caps_malloc(draw_buffer_sz, MALLOC_CAP_SPIRAM);
    assert(buf2);
    // initialize LVGL draw buffers
    lv_display_set_buffers(display, buf1, buf2, draw_buffer_sz, LV_DISPLAY_RENDER_MODE_PARTIAL);
    // set color depth
    // (Set explicitly to RGB888, whatever LV_COLOR_DEPTH lv_conf.h selects.)
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB888);
    // set the callback which can copy the rendered image to an area of the display
    lv_display_set_flush_cb(display, lvgl_flush_cb);

    ESP_LOGI(TAG, "Register DPI panel event callback for LVGL flush ready notification");
    esp_lcd_dpi_panel_event_callbacks_t cbs = {
        .on_color_trans_done = notify_lvgl_flush_ready,
   };
    ESP_ERROR_CHECK(esp_lcd_dpi_panel_register_event_callbacks(panel_handle, &cbs, display));

    ESP_LOGI(TAG, "Use esp_timer as LVGL tick timer");
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &increase_lvgl_tick,
        .name = "lvgl_tick"
    };
    esp_timer_handle_t lvgl_tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(lvgl_tick_timer, LVGL_TICK_PERIOD_MS * 1000));

    // LVGL APIs are meant to be called across the threads without protection, so we use a mutex here
    // (In this firmware every LVGL call from the LVGL, ui and trial tasks is
    // made with this recursive mutex held, through lvgl_lock()/lvgl_unlock().)
    lvgl_api_mux = xSemaphoreCreateRecursiveMutex();
    assert(lvgl_api_mux);

    ESP_LOGI(TAG, "Create LVGL task");
    xTaskCreate(lvgl_port_task, "LVGL", LVGL_TASK_STACK_SIZE, NULL, LVGL_TASK_PRIORITY, NULL);

    return display;
}