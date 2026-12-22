// phase1tieredreward.c - the behavioral task: trial state machine, cues,
// reward delivery, screen content and startup (app_main).
//
// One trial (states in state_machine.h, timings from the #defines below):
//   INIT (250ms)
//   -> CUE: cue tone CUE_TONE_MS (500ms) + random wait 550-850ms; the lever
//      count going below EARLY_MOVEMENT_THRESHOLD (-9) -> PENALTY
//   -> GO: GO tone, motor duty falls to LOW_TORQUE; count below
//      ENCODER_THRESHOLD (-27) held REWARD_HOLD_MS (150ms) -> REWARD,
//      no completed hold within TRIAL_TIMEOUT_MS (1750ms) -> TIMEOUT
//   -> REWARD (1, 2 or 3 pump pulses, 1/2/3s), TIMEOUT (500ms) or
//      PENALTY (PENALTY_DURATION_MS, 4s, black screen)
//   -> RESET: motor duty back to HIGH_TORQUE; leaves after at least
//      RESET_DELAY_MS (1500ms) once the count is 0 or above -> next INIT.
// Every transition sends a width-coded TTL pulse on GPIO4 (event.c).
// Trials run back to back from power-up until power is removed.
//
// Pins set here: pump (reward) TTL GPIO3, event TTL GPIO4. The others are in
// their modules: encoder GPIO24/25 (encoder.c), DAC I2C GPIO32/36
// (encoder_out.c), motor PWM GPIO33, INA GPIO53, INB GPIO23 (motor_init.c),
// tones GPIO47/48 (audio_pwm.c), LCD (graphics.c).
//
// FreeRTOS tasks created in app_main: "trial" (state machine, every 2ms,
// priority 7), "enc" (encoder read and DAC write, every 5ms, priority 6),
// "ui" (lever bar, every 10ms, priority 5). The timing assumes a 1ms tick
// (CONFIG_FREERTOS_HZ=1000 in the committed sdkconfig).
//
// Serial output (console UART0, 115200 baud): one line per trial at the
// start of RESET, TRIAL,<CORRECT|TIMEOUT|EARLY>,<rt_ms>,<position>,<level>,
// read by loggerv3.py.
//
// There are no run-time settings. To change the task, edit the #defines below,
// rebuild and flash. Thresholds are absolute encoder counts (count 0 = lever
// position at power-up; negative = pulled toward the rat; 2,000 counts per
// revolution, about 0.2827mm per count at the 90mm lever tip).
// Full description: docs/GUIDE.md.
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <math.h>
#include "driver/pcnt_types_legacy.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_rom_sys.h"
#include "driver/pcnt.h"

#include "hal/gpio_types.h"
#include "lvgl.h"
#include "lv_conf.h"
#include "graphics.h"
// Two .c files are #included directly: audio_pwm.c gives this file the static
// init_ledc() tone function; peripheral_config.c only defines an unused UART2
// configuration.
#include "audio_pwm.c"
#include "peripheral_config.c"

#include "motor_init.h"
#include "motorctrl.h"
#include "encoder.h"
#include "encoder_out.h"
#include "event.h"
#include "reward.h"
#include "state_machine.h"

#include "driver/gpio.h"

// ---------------------------------------------------------------------------
// Task constants. These are the settings of the deployed version (2 Sep 2026).
// The GitHub go_cue version (9 Feb 2026) differs in CUE_DELAY_MIN/MAX_MS
// (250/450), TRIAL_TIMEOUT_MS (2500), PENALTY_DURATION_MS (2000) and
// HIGH/LOW_TORQUE (85.0/5.0). See docs/GUIDE.md section 11 for the history.
// ---------------------------------------------------------------------------
#define TAG                 "PHASE1_TASK"
#define GPIO_REWARD_SIGNAL  3     // pump TTL output: each 500ms high pulse = one dose (dose set on the pump)
#define GPIO_EVENT_PIN      4     // width-coded event TTL output (event.c)
// Thresholds, in absolute encoder counts (count 0 = lever position at
// power-up; the lever rested about +5 to +7 counts under the hold duty).
// Reward: count < -27, i.e. -28 or beyond: at least 28 counts (7.9mm) past
// zero, about 33-35 counts (9.3-9.9mm) from a rest of +5 to +7.
#define ENCODER_THRESHOLD   -27
// Premature pull (checked only in CUE): count < -9, i.e. -10 or beyond: at
// least 10 counts (2.8mm) past zero, about 15-17 counts from rest.
#define EARLY_MOVEMENT_THRESHOLD -9
#define INTERTRIAL_DELAY    500   // not used
#define CUE_TONE_MS         500   // cue tone length (ms)
#define CUE_DELAY_MIN_MS    550   // wait after the cue tone, drawn uniformly in whole ms
#define CUE_DELAY_MAX_MS    850   // from 550 to 850: cue onset to GO = 1050-1350ms
#define GO_CUE_MS           100   // GO tone length (ms)
#define GO_CUE_FREQ         4000  // GO tone frequency (Hz)
#define TRIAL_TIMEOUT_MS    1750  // response window after GO (timeout when MORE than this has passed)
#define RESET_DELAY_MS      1500  // minimum time in RESET (ms)
#define STACK_SIZE          16384 // trial task stack (bytes)
#define UI_TASK_PERIOD_MS   10    // lever bar update period (ms)
#define SCREEN_WIDTH        1024
#define SCREEN_HEIGHT       600
#define REWARD_HOLD_MS      150   // the count must stay below ENCODER_THRESHOLD this long, continuously
#define RESET_THRESHOLD     5     // not used
#define RESET_HOLD_MS       100   // not used
// Motor PWM duty (%), not torque. HIGH_TORQUE holds the lever from the start
// of RESET through INIT, CUE and the wait; LOW_TORQUE applies from GO until
// RESET. 31.7/1.9 are the values used with the replacement motor fitted in
// late June 2026 (maxon DCX 32 L). The older DCX 26 L ran at 85/5 in the
// saved older versions (80-85% hold per the author's records); with that
// motor the 24V supply's 2.765A current limit, not the duty, set the hold
// torque. Re-measure the force at the lever tip before changing these.
#define HIGH_TORQUE         31.7f
#define LOW_TORQUE          1.9f
#define PENALTY_DURATION_MS 4000  // penalty length: black screen (ms)
#define TIMEOUT_TONE_FREQ   100   // Hz for timeout
#define PENALTY_TONE_FREQ   200   // Hz penalty  
#define OUTCOME_TONE_MS     500   // Duration for timeout/penalty tones

// Grating parameters
#define GRATING_SPACING     200  // pixels between stripes
#define GRATING_WIDTH       120  // width of each stripe in pixels

// Screen orientation note: the comments in this file describe the screen as
// mounted with its 1024-pixel (x) axis running vertically, so "down" and
// "above" refer to x, and pulling the lever moves the bar to larger x.
// Starting position offset for encoder indicator (move down ~2cm)
// 2cm / 15.4cm * 1024px ≈ 133 pixels
// (The value in use is 266px, the ~4cm figure on the next line, not 133.)
// At the top with defines:
#define ENCODER_VISUAL_OFFSET  266  // Move everything down ~4cm (4cm/15.4cm * 1024px)
#define INDICATOR_HALF_HEIGHT  25   // Half of indicator height (50px / 2)

// Trial outcome, printed in the TRIAL line as CORRECT, TIMEOUT or EARLY.
typedef enum {
    TRIAL_CORRECT = 0,
    TRIAL_TIMEOUT = 1,
    TRIAL_EARLY   = 2  // Early movement penalty
} trial_outcome_t;

// globals
// current_encoder_value: latest lever count, written by encoder_read_task
// every 5ms and read by the trial and ui tasks, always under encoder_mutex.
static SemaphoreHandle_t encoder_mutex;
static volatile int32_t  current_encoder_value;

// Three separate canvas objects - one per grating
static lv_obj_t *grating_canvas[3];  // 0=90°, 1=45°, 2=135°
static lv_obj_t *lever_indicator;
static lv_obj_t *trial_info_label;

// On-screen counter "Trial: n / Correct: x/y" (counts since power-up).
// session_total is incremented at the start of each trial (INIT), so y
// includes the trial in progress.
static uint32_t trial_number;
static uint32_t session_correct;
static uint32_t session_total;
static int  g_thresh_x = -1;     // pixel column of the encoder threshold
static bool g_mask_left = true;  // true = hide left of boundary; false = hide right
                                 // (g_mask_left is set but never read.)

bool motor_locked = false;       // set in INIT and cleared at GO, but never read

// cue frequencies for rewardType 0..2 (levels R0..R2): 500Hz, 1kHz, 2kHz
static const uint32_t cue_freqs[3] = { 500, 1000, 2000 };
static const uint32_t reward_freq = 5000;   // reward tone (Hz), on during each pump pulse

// send CSV over UART / printf
// send_trial_data: print the one-line trial summary that loggerv3.py reads,
//   TRIAL,<outcome>,<rt_ms>,<position>,<level>
// outcome: CORRECT, TIMEOUT or EARLY. rt_ms: see S_RESET below. position: the
// lever count when RESET began (not the peak of the pull). level: 0-2.
// Also writes an ESP-IDF log line (I (...) PHASE1_TASK: Trial n: ...), which
// the logger ignores. Called once per trial at the start of RESET.
static void send_trial_data(trial_outcome_t outcome,
                            uint32_t reaction_time_ms,
                            int32_t encoder_position,
                            int reward_level)
{
    const char *out_str;
    switch(outcome) {
        case TRIAL_CORRECT: out_str = "CORRECT"; break;
        case TRIAL_TIMEOUT: out_str = "TIMEOUT"; break;
        case TRIAL_EARLY:   out_str = "EARLY"; break;
        default:            out_str = "UNKNOWN"; break;
    }
    
    printf("TRIAL,%s,%lu,%ld,%d\n",
           out_str,
           (unsigned long)reaction_time_ms,
           (long)encoder_position,
           reward_level);
           
    ESP_LOGI(TAG,
             "Trial %lu: %s, RT=%lums, Pos=%ld, Reward=%d",
             trial_number,
             out_str,
             (long)reaction_time_ms,
             (long)encoder_position,
             reward_level);
}

// update the on-screen stats
// update_trial_display: rewrite the "Trial: n / Correct: x/y" label (visible
// to the rat, top-left). Called at the start of RESET. Skips the update if
// the LVGL lock is not free within 10ms. (`success` is computed but unused.)
static void update_trial_display(void)
{
    if (!trial_info_label) return;
    if (!lvgl_lock(10)) return;

    float success = session_total
                  ? ((float)session_correct / session_total)*100.0f
                  : 0.0f;
    lv_label_set_text_fmt(trial_info_label,
        "Trial: %lu\nCorrect: %lu/%lu\n",
        trial_number,
        session_correct,
        session_total
        );
    lvgl_unlock();
}

// enc_to_screen_x: map a lever count to the screen x (pixel column) of the
// lever bar's center: x = 512 + 266 + (-count * 487) / 200, clamped to
// 0..1023. 0 counts -> x = 778; -27 counts -> 843; -28 (the reward position)
// -> 846. Used for both the bar and the green threshold line, so they always
// agree. The divisor 200 is in counts: rescale it with a different encoder.
static inline int enc_to_screen_x(int enc_counts) {
    const int32_t center = SCREEN_WIDTH/2;     // 512
    const int32_t span   = SCREEN_WIDTH/2 - 25; // 487
    int32_t pos = -enc_counts;
    int32_t x   = center + ENCODER_VISUAL_OFFSET + (pos * span) / 200;  // Added offset
    if (x < 0) x = 0;
    if (x > SCREEN_WIDTH-1) x = SCREEN_WIDTH-1;
    return (int)x;
}
// set_grating_threshold_from_counts: store the screen column of the reward
// threshold (g_thresh_x) for the grating renderer. hide_left_side is ignored
// and g_mask_left is not read anywhere.
static void set_grating_threshold_from_counts(int threshold_counts, bool hide_left_side) {
    g_thresh_x  = enc_to_screen_x(threshold_counts);
    g_mask_left = true;  // CHANGED: true means gratings appear PAST threshold (right side)
}

// draw_threshold_marker: draw the green reward line on a grating canvas: a
// 3-pixel-wide band at x = g_thresh_x - 25 (x = 818-820 for -27 counts)
// across all 600 rows. The lever bar (50px wide) has fully passed it at -28
// counts, the reward position.
static void draw_threshold_marker(lv_obj_t *canvas) {
    if (g_thresh_x < 0) return;
    lv_color_t green = lv_color_hex(0x00FF00);
    
    // Draw threshold line 25px ABOVE encoder position (so full indicator crosses)
    int visual_threshold = g_thresh_x - INDICATOR_HALF_HEIGHT;
    if (visual_threshold < 0) visual_threshold = 0;
    
    // Draw HORIZONTAL line across entire screen
    // (A fixed-x column across every row: horizontal as the screen is mounted.)
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = visual_threshold; x <= visual_threshold + 2 && x < SCREEN_WIDTH; x++) {
            lv_canvas_set_px(canvas, x, y, green, LV_OPA_COVER);
        }
    }
}

// Pre-render a grating at a specific angle onto a canvas (called once at startup)
// render_grating: fill the canvas black, draw green (0x00FF00) stripes 120px
// wide every 200px at angle_deg, keeping only the part from x = 0 up to the
// threshold line, then draw the green threshold line. Stripes are Bresenham
// lines thickened across their minor axis. Done once per grating at startup,
// before the trial task starts.
static void render_grating(lv_obj_t *canvas, int angle_deg)
{
    if (!canvas) return;

    // 1) Full black background
    lv_canvas_fill_bg(canvas, lv_color_hex(0x000000), LV_OPA_COVER);

    // Calculate where the threshold will be
    if (g_thresh_x < 0) {
        g_thresh_x = enc_to_screen_x(ENCODER_THRESHOLD);
    }
    
    // Visual threshold is 25px ABOVE actual threshold (so full indicator crosses)
    int visual_threshold = g_thresh_x - INDICATOR_HALF_HEIGHT;
    if (visual_threshold < 0) visual_threshold = 0;

    // 2) Draw angled grating from top (X=0) down to VISUAL threshold
    float angle_rad  = (angle_deg * M_PI) / 180.0f;
    float cos_angle  = cosf(angle_rad);
    float sin_angle  = sinf(angle_rad);
    int   max_dim    = (int)sqrtf(SCREEN_WIDTH * SCREEN_WIDTH + SCREEN_HEIGHT * SCREEN_HEIGHT);
    int   num_lines  = (max_dim / GRATING_SPACING) * 2;
    int   cx         = SCREEN_WIDTH / 2;
    int   cy         = SCREEN_HEIGHT / 2;
    lv_color_t green = lv_color_hex(0x00FF00);
    int   half_width = GRATING_WIDTH / 2;

    float line_angle = angle_rad + M_PI / 2.0f;
    float perp_cos   = cosf(line_angle);
    float perp_sin   = sinf(line_angle);

    for (int i = -num_lines/2; i <= num_lines/2; i++) {
        int offset  = i * GRATING_SPACING;
        int start_x = cx + (int)(offset * cos_angle) - (int)(max_dim * perp_cos);
        int start_y = cy + (int)(offset * sin_angle) - (int)(max_dim * perp_sin);
        int end_x   = cx + (int)(offset * cos_angle) + (int)(max_dim * perp_cos);
        int end_y   = cy + (int)(offset * sin_angle) + (int)(max_dim * perp_sin);

        int dx = abs(end_x - start_x);
        int dy = abs(end_y - start_y);
        int sx = (start_x < end_x) ? 1 : -1;
        int sy = (start_y < end_y) ? 1 : -1;
        int err = dx - dy;

        int x = start_x, y = start_y;
        while (1) {
            // thicken line
            for (int w = -half_width; w <= half_width; w++) {
                int px = (dx > dy) ? x : (x + w);
                int py = (dx > dy) ? (y + w) : y;

                // Grating extends from top (X=0) down to VISUAL threshold
                // This is 25px above actual encoder threshold so full indicator crosses
                if (px >= 0 && px <= visual_threshold &&
                    py >= 0 && py < SCREEN_HEIGHT) {
                    
                    lv_canvas_set_px(canvas, px, py, green, LV_OPA_COVER);
                }
            }

            if (x == end_x && y == end_y) break;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x += sx; }
            if (e2 <  dx) { err += dx; y += sy; }
        }
    }
    
    // Draw threshold marker at visual position (25px above actual)
    draw_threshold_marker(canvas);
}

// Show a specific pre-rendered grating (0=90°, 1=45°, 2=135°)
// show_grating: unhide grating `grating_index` (= rewardType) and hide the
// other two. Called on the first loop of CUE.
static void show_grating(int grating_index)
{
    if (grating_index < 0 || grating_index >= 3) return;
    if (!lvgl_lock(10)) return;
    
    // Hide all gratings first
    for (int i = 0; i < 3; i++) {
        lv_obj_add_flag(grating_canvas[i], LV_OBJ_FLAG_HIDDEN);
    }
    
    // Show the requested one
    lv_obj_clear_flag(grating_canvas[grating_index], LV_OBJ_FLAG_HIDDEN);
    
    lvgl_unlock();
}

// Hide all gratings
// hide_all_gratings: used in INIT, on a premature pull and at the start of RESET.
static void hide_all_gratings(void)
{
    if (!lvgl_lock(10)) return;
    for (int i = 0; i < 3; i++) {
        lv_obj_add_flag(grating_canvas[i], LV_OBJ_FLAG_HIDDEN);
    }
    lvgl_unlock();
}

// hide the lever indicator
// hide_lever_indicator: used in INIT, so the bar is hidden during the cue and wait.
static void hide_lever_indicator(void)
{
    if (!lvgl_lock(10)) return;
    lv_obj_add_flag(lever_indicator, LV_OBJ_FLAG_HIDDEN);
    lvgl_unlock();
}

// show the lever indicator
// show_lever_indicator: used on the first loop of GO (and on a premature
// pull, just before the penalty blackout hides it again).
static void show_lever_indicator(void)
{
    if (!lvgl_lock(10)) return;
    lv_obj_clear_flag(lever_indicator, LV_OBJ_FLAG_HIDDEN);
    lvgl_unlock();
}

// sample the PCNT every 5 ms and push to the DAC
// encoder_read_task ("enc", priority 6): every 5ms read the 32-bit lever
// count, store it in current_encoder_value and write it to the MCP4725 DAC
// (the analog lever output). The DAC write is done while encoder_mutex is
// held. The trial task therefore sees a count that is at most 5ms old.
void encoder_read_task(void *pv)
{
    const TickType_t period = pdMS_TO_TICKS(5);
    TickType_t next = xTaskGetTickCount();
    while (1) {
        int32_t val = read_encoder();
        if (encoder_mutex) {
            xSemaphoreTake(encoder_mutex, portMAX_DELAY);
            current_encoder_value = val;
            encoder_out_update(val);
            xSemaphoreGive(encoder_mutex);
        }
        vTaskDelayUntil(&next, period);
    }
}

// update lever graphic every UI_TASK_PERIOD_MS
// ui_update_task ("ui", priority 5): every 10ms move the lever bar to the
// current count (whether or not the bar is visible) and run
// lv_timer_handler(), all under the LVGL lock.
void ui_update_task(void *pv)
{
    const TickType_t period = pdMS_TO_TICKS(UI_TASK_PERIOD_MS);
    TickType_t next = xTaskGetTickCount();

    while (1) {
        int32_t pos = 0;
        if (encoder_mutex) {
            xSemaphoreTake(encoder_mutex, portMAX_DELAY);
            pos = current_encoder_value;  // Don't negate yet
            xSemaphoreGive(encoder_mutex);
        }

        // USE THE SAME MAPPING FUNCTION as the threshold!
        int32_t x = enc_to_screen_x(pos);

        if (lvgl_lock(10)) {
            lv_obj_set_x(lever_indicator, x - 25);  // Center the 50px wide indicator
            lv_timer_handler();
            lvgl_unlock();
        }

        vTaskDelayUntil(&next, period);
    }
}

// create_simple_ui: build the cue screen once at startup (called from
// app_main with the LVGL lock held): black background; three full-screen
// RGB565 canvases in PSRAM, pre-rendered with the gratings for R0 (90
// degrees), R1 (45) and R2 (135), all hidden; the lever bar (white 50x200px
// with a 6px black border, hidden); the trial counter label at (20, 15).
// If a PSRAM buffer cannot be allocated it logs "Failed to allocate canvas
// buffer" and returns early, leaving the rest of the screen unbuilt.
static void create_simple_ui(lv_display_t *display) {
    ESP_LOGI(TAG, "Creating UI with pre-rendered gratings...");
    
    // 1) black background
    lv_obj_t *scr = lv_disp_get_scr_act(display);
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x000000), 0);

    // 2) Set up threshold position
    set_grating_threshold_from_counts(ENCODER_THRESHOLD, /*hide_left_side=*/true);  // Parameter doesn't matter, always true now
    
    // 3) Create THREE separate canvas objects with separate buffers
    int angles[3] = {90, 45, 135};
    for (int i = 0; i < 3; i++) {
        lv_color_t *buf = heap_caps_malloc(SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(lv_color_t), 
                                           MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!buf) {
            ESP_LOGE(TAG, "Failed to allocate canvas buffer %d!", i);
            return;
        }
        
        grating_canvas[i] = lv_canvas_create(scr);
        lv_canvas_set_buffer(grating_canvas[i], buf, SCREEN_WIDTH, SCREEN_HEIGHT, LV_COLOR_FORMAT_RGB565);
        
        // Pre-render the grating NOW
        ESP_LOGI(TAG, "Rendering grating %d (%d degrees)...", i, angles[i]);
        render_grating(grating_canvas[i], angles[i]);
        
        // Hide it initially
        lv_obj_add_flag(grating_canvas[i], LV_OBJ_FLAG_HIDDEN);
    }
    ESP_LOGI(TAG, "All gratings pre-rendered - extend from top to encoder threshold position!");

    // 4) lever indicator in center (start hidden) - position will be set by ui_update_task
    lever_indicator = lv_obj_create(scr);
    lv_obj_remove_style_all(lever_indicator);
    lv_obj_set_size(lever_indicator, 50, 200);
    lv_obj_set_style_bg_color(lever_indicator, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_opa(lever_indicator, LV_OPA_COVER, 0);

    // Add black outline
    lv_obj_set_style_border_width(lever_indicator, 6, 0);
    lv_obj_set_style_border_color(lever_indicator, lv_color_hex(0x000000), 0);
    lv_obj_set_style_border_opa(lever_indicator, LV_OPA_COVER, 0);

    lv_obj_set_pos(lever_indicator,
                SCREEN_WIDTH/2 - 25,           // X: will be updated by ui_update_task
                SCREEN_HEIGHT/2 - 100);        // Y: horizontal center (unchanged)
    lv_obj_add_flag(lever_indicator, LV_OBJ_FLAG_HIDDEN);

    // 5) trial info label at top-left
    trial_info_label = lv_label_create(scr);
    lv_obj_set_pos(trial_info_label, 20, 15);
    lv_obj_set_style_text_color(trial_info_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_bg_color(trial_info_label, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(trial_info_label, LV_OPA_70, 0);
    lv_obj_set_style_pad_all(trial_info_label, 5, 0);
    lv_label_set_text(trial_info_label,
        "Trial: 0\nCorrect: 0/0");
}

// Completely black out the screen (penalty state)
// blackout_screen: hide gratings, lever bar and counter. First loop of PENALTY.
static void blackout_screen(void)
{
    if (!lvgl_lock(10)) return;
    
    // Hide all visual elements
    for (int i = 0; i < 3; i++) {
        lv_obj_add_flag(grating_canvas[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_flag(lever_indicator, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(trial_info_label, LV_OBJ_FLAG_HIDDEN);
    
    lvgl_unlock();
}

// Restore the screen after penalty (show trial info)
// restore_screen: show the counter again at the end of PENALTY. The bar stays
// hidden until the next GO.
static void restore_screen(void)
{
    if (!lvgl_lock(10)) return;
    
    // Show the trial info label back
    lv_obj_clear_flag(trial_info_label, LV_OBJ_FLAG_HIDDEN);
    
    // Gratings and indicator will be shown as needed by the state machine
    
    lvgl_unlock();
}

// simplified_trial_task ("trial", priority 7): the task state machine.
// Runs every 2ms. Each pass reads the lever count once, then handles the
// current state. Pattern used by every state: a transition calls sm_enter()
// (queues the new state's TTL pulse), sets `state`, stamps `state_ts` and sets
// `first_entry`; the new state's screen and sound changes are made on its
// first pass (first_entry), so they follow the TTL rising edge by about one
// 2ms loop. All times are FreeRTOS ticks (1ms each).
void simplified_trial_task(void *pv)
{
    // 2ms loop. pdMS_TO_TICKS(2) needs the 1000Hz tick: at a 100Hz tick it
    // would be 0 ticks and vTaskDelayUntil() would fail its assertion.
    const TickType_t loop_period = pdMS_TO_TICKS(2);  // 500 Hz
    TickType_t next = xTaskGetTickCount();

    // The machine starts in S_INIT without calling sm_enter(), so the first
    // trial after power-up has no INIT pulse. The motor is also off (duty 0)
    // until the first GO, so the lever is not held during the first cue.
    sm_state_t   state        = S_INIT;
    TickType_t   state_ts     = next;     // tick at which the current state was entered
    TickType_t   hold_ts      = 0;        // tick at which the current reward hold began (0 = no hold)
    int          rewardType   = 0;        // this trial's reward level, 0-2 (R0-R2)
    uint32_t     cue_delay_ms = 0;        // this trial's wait after the cue tone
    bool         first_entry  = true;     // true on the first pass through a state
    
    // Track trial outcome and timing
    trial_outcome_t trial_outcome = TRIAL_CORRECT;
    TickType_t go_start_time = 0;         // tick of GO entry
    TickType_t threshold_cross_time = 0;  // CORRECT: end of the 150ms hold; EARLY: loop that saw the pull
    TickType_t cue_start_time = 0;  // NEW: Track when CUE started

    while(1) {
        TickType_t now = xTaskGetTickCount();

        // Always update the reward‐TTL engine first
        // (No effect: reward.c is never started; the pump is driven in S_REWARD.)
        reward_update(now);

        // Sample encoder once per loop
        // (The value is at most 5ms old: encoder_read_task updates it every 5ms.)
        int32_t pos;
        xSemaphoreTake(encoder_mutex, portMAX_DELAY);
          pos = current_encoder_value;
        xSemaphoreGive(encoder_mutex);

        switch(state) {
        // ───────────── INIT ─────────────
        // New trial: count it, clear the screen, draw this trial's reward
        // level and wait. Lasts 250ms (fixed). The lever is not checked here.
        case S_INIT:
            if (first_entry) {
                trial_number++;  
                session_total++;
                hide_all_gratings();
                hide_lever_indicator();
                
                trial_outcome = TRIAL_CORRECT;
                go_start_time = 0;
                threshold_cross_time = 0;
                cue_start_time = 0;
                
                // Reward level 0, 1 or 2 with equal probability, independent of
                // past trials (hardware RNG; no blocks, no limit on repeats).
                // Known issue: returns 3 if esp_random() is exactly UINT32_MAX
                // (1 in 2^32 per trial), which would index past the 3-element arrays.
                rewardType = (esp_random() / (UINT32_MAX / 3));  // Division method
                // Wait after the cue tone: 550 + (0..300) ms, uniform in whole ms.
                cue_delay_ms = CUE_DELAY_MIN_MS + 
                               (esp_random() % (CUE_DELAY_MAX_MS - CUE_DELAY_MIN_MS + 1));
                
                motor_locked = true;
                first_entry  = false;
            }
            
            // INIT -> CUE after 250ms; the CUE pulse width (30/40/50ms) codes the level.
            if (now - state_ts >= pdMS_TO_TICKS(250)) {
                sm_enter(S_CUE, CUE_EVENT[rewardType]);
                state     = S_CUE;
                state_ts  = now;
                cue_start_time = now;  // NEW: Record CUE start time
                first_entry = true;
            }
            break;

        // ───────────── CUE ──────────────
        // Cue onset to GO: grating for this level plus the cue tone
        // (500Hz/1kHz/2kHz) for CUE_TONE_MS, then the silent random wait.
        // The motor holds the lever at HIGH_TORQUE (except on the first trial).
        // This is the only state in which a premature pull is checked.
        case S_CUE:
            if (first_entry) {
                show_grating(rewardType);
                init_ledc(cue_freqs[rewardType]);
                first_entry = false;
            }

            // NEW CODE - immediate penalty on any violation
            // One loop with the count below -9 ends the trial (no hold needed).
            // A pull made during INIT is caught here on the first CUE loop, while
            // the 30-50ms CUE pulse is still high; that is the case in which the
            // PENALTY pulse can be lost (event.c, docs/GUIDE.md section 9).
            if (pos < EARLY_MOVEMENT_THRESHOLD) {
                // Early movement detected - immediate penalty!
                trial_outcome = TRIAL_EARLY;
                threshold_cross_time = now;   // EARLY rt_ms = this minus cue onset
                
                // Stop audio
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
                
                hide_all_gratings();
                show_lever_indicator();
                
                sm_enter(S_PENALTY, PENALTY);
                state       = S_PENALTY;
                state_ts    = now;
                first_entry = true;
                break;
            }
            // After CUE_TONE_MS, stop audio
            // (ledc_stop is repeated on every later loop; that is harmless.)
            if (now - state_ts >= pdMS_TO_TICKS(CUE_TONE_MS)) {
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
            }

            // After tone + delay, transition to GO
            // CUE -> GO at cue onset + 500ms + 550-850ms (1050-1350ms); 16ms GO pulse.
            if (now - state_ts >= pdMS_TO_TICKS(CUE_TONE_MS + cue_delay_ms)) {
                motor_locked = false;
                
                sm_enter(S_GO, GO);
                state       = S_GO;
                state_ts    = now;
                go_start_time = now;
                first_entry = true;
            }
            break;

        // ───────────── GO ────────────
        // Response window: GO tone (4kHz, 100ms), lever bar shown, motor duty
        // released toward LOW_TORQUE. The rat must pull the count below -27 and
        // keep it there for 150ms within TRIAL_TIMEOUT_MS.
        case S_GO:
            if (first_entry) {
                init_ledc(GO_CUE_FREQ);
                show_lever_indicator();
                first_entry = false;
            }
            
            if (now - state_ts >= pdMS_TO_TICKS(GO_CUE_MS)) {
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
            }
            // Called on every 2ms loop, so each call restarts a 50ms ramp from
            // the current duty: the duty falls roughly exponentially (time
            // constant about 50ms; half done after 34ms, 90% after 113ms), not
            // in a straight 50ms line. The lever settles about 5 counts within
            // about 0.3s of GO even with no pull; do not read that as movement.
            motor_ramp_set(LOW_TORQUE, 50);
             
            // Reward hold: starts on the first loop with the count below -27 and
            // must be continuous; any loop at -27 or above restarts it.
            if (pos < ENCODER_THRESHOLD) {
                if (hold_ts == 0) hold_ts = now;
                else if (now - hold_ts >= pdMS_TO_TICKS(REWARD_HOLD_MS)) {
                    // Hold complete. The REWARD event marks the end of the hold
                    // (about 150ms after the threshold crossing), and CORRECT
                    // rt_ms (GO entry to here) includes the hold.
                    threshold_cross_time = now;
                    trial_outcome = TRIAL_CORRECT;
                    
                    sm_enter(S_REWARD, REW_EVENT[rewardType]);
                    state     = S_REWARD;
                    state_ts  = now;
                    first_entry = true;
                    hold_ts   = 0;
                }
            } else {
                hold_ts = 0;
            }
            
            // Timeout when strictly more than 1750ms have passed since GO (a hold
            // still in progress at that moment counts as a timeout). If the
            // reward fired on this same loop, state_ts was just reset, so this
            // test is false.
            // Note: hold_ts is not cleared on timeout; it is cleared on the next
            // GO loop that sees the count at -27 or above.
            if (now - state_ts > pdMS_TO_TICKS(TRIAL_TIMEOUT_MS)) {
                trial_outcome = TRIAL_TIMEOUT;
                threshold_cross_time = 0;
                
                sm_enter(S_TIMEOUT, TIMEOUT);
                state     = S_TIMEOUT;
                state_ts  = now;
                first_entry = true;
            }
            break;

        // ───────────── REWARD ────────────
        // Pump delivery: rewardType + 1 cycles (1, 2 or 3) of 500ms with the
        // pump TTL (GPIO3) high and the 5kHz tone on, then 500ms low and
        // silent. The reward period is therefore 1, 2 or 3s, set by the level.
        // Each high pulse triggers one dose on the pump (4µL in our setup; the
        // volume is set on the pump, not here). The pump TTL rises one loop
        // (about 2ms) after the REWARD event pulse.
        case S_REWARD: {
            static int        pulses_done;
            static bool       pin_high;
            static TickType_t last_toggle;

            const int        pulses_plus_one = rewardType + 1;   // number of pump pulses
            const TickType_t PHASE_MS        = pdMS_TO_TICKS(500);

            if (first_entry) {
                first_entry = false;

                // First pulse: pump TTL high, reward tone on, count the reward.
                pulses_done = 0;
                pin_high    = true;
                gpio_set_level(GPIO_REWARD_SIGNAL, 1);
                init_ledc(reward_freq);
                last_toggle = now;
                
                session_correct++;
                break;
            }

            TickType_t dt = now - last_toggle;

            // High phase over: pump TTL low, tone off. Low phase over: start the
            // next pulse, or after the last one go to RESET.
            if (pin_high && dt >= PHASE_MS) {
                gpio_set_level(GPIO_REWARD_SIGNAL, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
                pin_high   = false;
                last_toggle = now;
            } else if (!pin_high && dt >= PHASE_MS) {
                pulses_done++;
                if (pulses_done < pulses_plus_one) {
                    gpio_set_level(GPIO_REWARD_SIGNAL, 1);
                    init_ledc(reward_freq);
                    pin_high    = true;
                    last_toggle = now;
                } else {
                    first_entry = true;
                    sm_enter(S_RESET, RESET);
                    state     = S_RESET;
                    state_ts  = now;
                }
            }
            break;
        }

        
        // ───────────── PENALTY ─────────── 
        // Premature pull: screen fully black and the 200Hz tone for 500ms;
        // lasts PENALTY_DURATION_MS (4s). The motor stays at HIGH_TORQUE (the
        // duty is not changed on premature trials). The cue tone was already
        // stopped in CUE.
        case S_PENALTY:
            if (first_entry) {
                ESP_LOGI(TAG, "PENALTY: Early movement detected!");
                blackout_screen();           // Turn screen completely black
                init_ledc(PENALTY_TONE_FREQ); // Play 200Hz penalty tone
                first_entry = false;
            }
            
            // Stop tone after OUTCOME_TONE_MS
            if (now - state_ts >= pdMS_TO_TICKS(OUTCOME_TONE_MS)) {
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
            }
            
            // Remain in penalty for full PENALTY_DURATION_MS
            if (now - state_ts >= pdMS_TO_TICKS(PENALTY_DURATION_MS)) {
                restore_screen();  // Restore trial info display
                sm_enter(S_RESET, RESET);
                state     = S_RESET;
                state_ts  = now;
                first_entry = true;
            }
            break;
        // ───────────── TIMEOUT ───────────
        // No completed hold within 1750ms of GO: 100Hz tone for 500ms, then
        // RESET after 500ms (fixed). The motor stays at LOW_TORQUE until RESET.
        case S_TIMEOUT:
            if (first_entry) {
                init_ledc(TIMEOUT_TONE_FREQ);  // Play 100Hz timeout tone
                first_entry = false;
            }
            
            // Check if we should stop the tone
            if (now - state_ts >= pdMS_TO_TICKS(OUTCOME_TONE_MS)) {
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
                ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_1, 0);
            }
            
            // Original transition logic - stay for 500ms total
            if (now - state_ts >= pdMS_TO_TICKS(500)) {
                sm_enter(S_RESET, RESET);
                state     = S_RESET;
                state_ts  = now;
                first_entry = true;
            }
            break;

        // ───────────── RESET ─────────────
        // End of trial: report it, return the motor to the hold duty, and wait.
        // The lever bar stays visible after rewarded and timed-out trials and
        // hidden after a penalty, until INIT hides it.
        case S_RESET:
            if (first_entry) {
                hide_all_gratings();
                
                // rt_ms for the TRIAL line:
                //   CORRECT: GO entry to the end of the 150ms hold (includes the
                //            hold; first crossing is about rt_ms - 150).
                //   EARLY:   cue onset to the loop that saw the pull.
                //   TIMEOUT: 0.
                uint32_t reaction_time_ms = 0;
                if (trial_outcome == TRIAL_CORRECT && go_start_time > 0 && threshold_cross_time > 0) {
                    reaction_time_ms = pdTICKS_TO_MS(threshold_cross_time - go_start_time);
                } else if (trial_outcome == TRIAL_EARLY && cue_start_time > 0 && threshold_cross_time > 0) {
                    // For early trials, RT is time from cue start to early movement
                    reaction_time_ms = pdTICKS_TO_MS(threshold_cross_time - cue_start_time);
                }
                
                // position = the count now, at the start of RESET (after the
                // reward period, the 0.5s timeout or the 4s penalty), not the
                // peak of the pull.
                send_trial_data(trial_outcome, reaction_time_ms, pos, rewardType);
                update_trial_display();
                
                // Hold duty back on: one call, so a straight 200ms ramp.
                motor_ramp_set(HIGH_TORQUE, 200);
                first_entry = false;
            }
            
            // RESET -> INIT only when at least RESET_DELAY_MS (1.5s) have passed
            // AND the lever count is 0 or above. If the lever rests below the
            // power-up zero, the task stays here (no new trials).
            if (pos >= 0) {
                if (now - state_ts >= pdMS_TO_TICKS(RESET_DELAY_MS)) {
                    sm_enter(S_INIT, INIT);
                    state     = S_INIT;
                    state_ts  = now;
                    first_entry = true;
                }
            }
            break;
        }

        vTaskDelayUntil(&next, loop_period);
    }
}

// app_main: startup, in this order: event TTL output (GPIO4) and pump TTL
// output (GPIO3, idle low); encoder (count zeroed here) and DAC; motor PWM
// and the 1ms ramp task, with the motor off; display and LVGL, then the three
// gratings are pre-rendered and the backlight pin is set; finally the
// encoder, ui and trial tasks are started. Trials begin at once.
void app_main(void)
{
    esp_log_level_set(TAG, ESP_LOG_INFO);
    ESP_LOGI(TAG, "Starting behavioral task…");

    // Setup event TTL pin (GPIO4, event.c), then the reward/pump TTL pin (GPIO3)
    ESP_ERROR_CHECK(event_init_rmt(GPIO_EVENT_PIN, 1000000));

    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << GPIO_REWARD_SIGNAL,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    gpio_set_level(GPIO_REWARD_SIGNAL, 0);
    
    // Encoder + DAC
    // init_encoder() clears the count: encoder 0 = the lever position now.
    encoder_mutex = xSemaphoreCreateMutex();
    init_encoder();
    ESP_ERROR_CHECK(encoder_out_init());

    // Motor
    // 20kHz PWM set up but stopped; ramp task every 1ms with target 0, so the
    // motor stays off until the first GO.
    init_mcpwm_highres();
    motor_ramp_start(1);
    apply_control_mcpwm(0);
    
    // Graphics - This will pre-render all three gratings
    // The gratings live in PSRAM (three full-screen canvases), so PSRAM must
    // be enabled in sdkconfig.
    ESP_LOGI(TAG, "Initializing display and pre-rendering gratings...");
    lv_display_t *disp = lcd_init();
   
    if (lvgl_lock(100)) {
        create_simple_ui(disp);
        lv_timer_handler();
        lvgl_unlock();
    }
    // Writes GPIO26 high; that pin is never configured as an output (graphics.c).
     bsp_set_lcd_backlight(1);
    ESP_LOGI(TAG, "Display initialized, gratings ready!");

    // Tasks
    // name, stack bytes, priority: enc 4096/6 (5ms), ui 4096/5 (10ms),
    // trial 16384/7 (2ms). The trial task starts in INIT straight away.
    xTaskCreate(encoder_read_task,    "enc",   4096, NULL, 6, NULL);
    xTaskCreate(ui_update_task,       "ui",    4096, NULL, 5, NULL);
    xTaskCreate(simplified_trial_task,"trial", STACK_SIZE, NULL, 7, NULL);
}