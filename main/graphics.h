// graphics.h - display settings and the LVGL interface (implemented in graphics.c).
//
// The cue screen is the board's 7in 1024x600 MIPI DSI LCD (EK79007
// controller), driven through LVGL 9. Pins: backlight GPIO26, LCD reset
// GPIO27 (graphics.c uses the literal 27). The DSI PHY is powered from on-chip
// LDO channel 3 at 2500mV.
// Every LVGL call from a task must be made between lvgl_lock() and
// lvgl_unlock() (a recursive mutex).
// Note: this header has no include guard; it is included once per file.
#include "freertos/semphr.h"
#include "lvgl.h"

// Display values carried over from the Espressif example. Of the MIPI_DSI_*
// values, only MIPI_DSI_LCD_H_RES and MIPI_DSI_LCD_V_RES are used by the
// running code (the two LDO values are used only by the uncalled
// bsp_enable_dsi_phy_power()). The panel timing and lane setup come from the
// EK79007 driver's macros in graphics.c.
// The resolution names are swapped relative to the landscape display: H_RES
// is 600 and V_RES is 1024, and lcd_init() creates the LVGL display as
// lv_display_create(V_RES, H_RES), that is 1024 wide by 600 high.
#define MIPI_DSI_DPI_CLK_MHZ  80
#define MIPI_DSI_LCD_H_RES    600
#define MIPI_DSI_LCD_V_RES    1024
#define MIPI_DSI_LCD_HSYNC    50
#define MIPI_DSI_LCD_HBP      140
#define MIPI_DSI_LCD_HFP      40
#define MIPI_DSI_LCD_VSYNC    6
#define MIPI_DSI_LCD_VBP      16
#define MIPI_DSI_LCD_VFP      16

#define MIPI_DSI_LANE_NUM          2    // 2 data lanes
#define MIPI_DSI_LANE_BITRATE_MBPS 1000 // 1Gbps
#define MIPI_DSI_PHY_PWR_LDO_CHAN       3  // LDO_VO3 is connected to VDD_MIPI_DPHY
#define MIPI_DSI_PHY_PWR_LDO_VOLTAGE_MV 2500
#define PIN_NUM_BK_LIGHT                26
#define PIN_NUM_LCD_RST                 27
#define LVGL_DRAW_BUF_LINES    800 // number of display lines in each draw buffer
                                   // (each buffer is MIPI_DSI_LCD_H_RES x 800 pixels, in PSRAM)
#define LVGL_TICK_PERIOD_MS    2   // esp_timer period that advances the LVGL clock
#define LVGL_TASK_MAX_DELAY_MS 20  // LVGL task sleeps 1-20ms between lv_timer_handler() calls
#define LVGL_TASK_MIN_DELAY_MS 1
#define LVGL_TASK_STACK_SIZE   (8 * 1024)
#define LVGL_TASK_PRIORITY     7

// lvgl_api_mux: recursive mutex that guards all LVGL calls.
extern SemaphoreHandle_t lvgl_api_mux;
// lvgl_lock: take the LVGL mutex, waiting up to timeout_ms (-1 = forever).
// Returns false on timeout; callers then skip their LVGL update.
bool lvgl_lock(int timeout_ms);
// lvgl_unlock: release the LVGL mutex.
void lvgl_unlock(void);
// bsp_set_lcd_backlight: write `level` to GPIO26. Called once with 1 at
// startup. GPIO26 is never configured as an output (bsp_init_lcd_backlight()
// in graphics.c is not called).
void bsp_set_lcd_backlight(uint32_t level);
// lcd_init: power the DSI PHY, start the panel, initialize LVGL, create the
// 1024x600 display and start the LVGL task. Returns the LVGL display.
lv_display_t* lcd_init();