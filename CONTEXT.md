# Manipulandum task repository: context in one read

This file explains the whole repository to someone new to it. It is drawn from the source code and from [README.md](README.md), [docs/GUIDE.md](docs/GUIDE.md) and [docs/BOM.md](docs/BOM.md). For step-by-step procedures (wiring, calibration, troubleshooting) go to GUIDE.md; this file tells you what exists, how it fits together and where each fact lives.

**Line numbers.** `file:line` references in this file point to the sources as they are in this working tree, which carry explanatory comments. GUIDE.md and README.md cite line numbers in the same sources without those comments (the staged deployed version), so their numbers for `main/*.c`, `main/*.h` and `loggerv3.py` are lower. When numbers disagree, search for the symbol named next to them.

**Units.** Encoder positions are in counts. Negative counts mean the lever is pulled toward the rat. 1 count is 0.2827mm at the lever tip with the original encoder (section 7).

---

## 1. What this repository is

Firmware and PC software for a rat behavioral task built around a motorized one-degree-of-freedom lever (the manipulandum).

- On each trial the device shows one of three cues (a tone and a grating on its screen) that announce the reward size (R0, R1, R2).
- A motor holds the lever through the cue and a random wait.
- At a GO tone the motor drops to a low torque. The rat has 1.75s to pull the lever past a set position and hold it there for 150ms.
- A completed pull earns 1, 2 or 3 drops of water from a syringe pump. A pull before GO ends the trial with a penalty.
- Every state change is marked by a width-coded TTL pulse, and the lever position goes out as an analog voltage, so a recording system (an Intan RHS in the lab) logs task events and lever position on its own clock.
- The task runs entirely on an ESP32-P4. The PC only receives one line of results per trial; it cannot start, stop or change the task. There are no run-time settings: to change the task, edit constants, rebuild and flash.

The repository contains no data analysis code.

Branch: `deployed-2026-09-02` holds the firmware as deployed, last edited 2 Sep 2026 (README.md "Versions").

## 2. Repository map

| Path | What it is |
|---|---|
| `CMakeLists.txt` | ESP-IDF project file (project name `mipi_dsi_panel`, `CMakeLists.txt:5`). |
| `main/CMakeLists.txt` | The nine source files that are built. |
| `main/phase1tieredreward.c` | **The task**: constants, state machine, screen content, cues, reward, startup (`app_main`). |
| `main/state_machine.h` | State list (`sm_state_t`), cue/reward event tables, `sm_enter()`. |
| `main/event.c`, `main/event.h` | Width-coded TTL event pulses on GPIO4. |
| `main/encoder.c`, `main/encoder.h` | Quadrature encoder reading (PCNT). |
| `main/encoder_out.c`, `main/encoder_out.h` | Lever count to the MCP4725 DAC over I2C (analog lever output). |
| `main/motor_init.c`, `main/motor_init.h` | MCPWM output and direction pins for the VNH5019 driver. |
| `main/motorctrl.c`, `main/motorctrl.h` | Motor duty ramp task (used); PID and viscous controllers (compiled, not used). |
| `main/audio_pwm.c` | Tones with the LEDC peripheral. Built and also `#include`d by the task file. |
| `main/graphics.c`, `main/graphics.h` | MIPI DSI display and LVGL setup (based on an Espressif example, CC0). |
| `main/reward.c`, `main/reward.h` | A pulse helper that is compiled but never started; the pump is driven directly in the task file. |
| `main/peripheral_config.c` | An unused UART2 configuration, `#include`d by the task file. |
| `main/lv_conf.h` | LVGL configuration header (see section 5). |
| `main/idf_component.yml`, `dependencies.lock` | Component manifest and locked versions. |
| `main/Kconfig.projbuild` | Two options from the Espressif display example; unused by the task. |
| `sdkconfig` | The full configuration of the deployed build. **Keep it.** |
| `sdkconfig.defaults`, `sdkconfig.defaults.esp32p4` | Defaults files (LVGL options; PSRAM). |
| `sdkconfig.old` | Older backup (ESP-IDF 5.4.0, 100Hz FreeRTOS tick, `sdkconfig.old:1466`). Do not use. |
| `loggerv3.py` | **The PC logger to use.** Reads `TRIAL,...` lines, saves one CSV per session. |
| `loggerv2.py`, `p1_logger.py` | Earlier loggers. `loggerv2.py` has no separate count for `EARLY`; `p1_logger.py` ignores the reward level. |
| `config_gui.py`, `comport.py`, `logo1.ico` | Loggers for an older firmware that printed `EVENT,...` lines. They do not work with this firmware. |
| `p1note.py` | Stand-alone lab notes program; does not use the serial port. |
| `pid_tuner.html` | Web Serial PID tuner for `archive/PIDtunerOnly.c`. Not used by the task. |
| `archive/` | Old test programs, each with its own `app_main`. Not built. |
| `main/test.c`, `main/mcpcommands.c`, `main/mcp4725tst.c`, `main/ui.c`, `main/ui.h` | Older test code in `main/`. Not built. |
| `phase1tieredreward.c` (repository root) | Older copy of the task without the premature-pull penalty. Not built. |
| `main/build/` | CMake configure leftovers from one machine. Not needed. |
| `docs/GUIDE.md` | Build, wiring and operation guide (14 sections). |
| `docs/BOM.md` | Bill of materials, prices (9 Nov 2026), substitutes for discontinued parts. |

Created locally, not in the repository: `build/`, `managed_components/` (downloaded components), `.cache/`, `behavioral_data/` (logger output).

The repository has no license file; `main/graphics.c` carries Espressif's CC0-1.0 notice.

## 3. Hardware

| Part | Role |
|---|---|
| Espressif ESP32-P4-Function-EV-Board with its 7in 1024×600 MIPI DSI LCD | Runs the whole task. The LCD, in the chamber, is the cue screen. The board is discontinued (current: ESP32-P4X-Function-EV-Board, not tested). |
| maxon DCX 26 L 24V brushed DC motor (0.74Ω, 21.4mNm/A) with HEDL 5540 encoder (500 counts per turn per channel) | Drives the lever directly; the encoder gives the lever angle. Replaced in late June 2026 by a maxon DCX 32 L with an ENX 10 EASY 512IMP encoder (2,048 counts per revolution), according to the lab's records. |
| Pololu VNH5019 motor driver carrier | H-bridge between the 24V supply and the motor (PWM plus INA/INB). Its current-sense output can be recorded. |
| 30V 10A bench supply set to 24V with a 2.765A current limit | Motor power. |
| Adafruit MCP4725 12-bit I2C DAC | Encoder count to a 0-3.3V lever-position voltage. |
| New Era NE-4000 syringe pump, 60mL syringe | One dose per TTL trigger (4µL, set on the pump). |
| ESP32-S3 development board | Separate capacitive lick sensor; TTL high while the tongue touches the spout. **Its firmware is not in this repository.** |
| 14GA all-metal blunt needle | Water spout and lick electrode. |
| Logitech Z150 speakers, 3.5mm TRRS breakout | Play the tones. |
| Aluminum lever, about 90mm | Fixed to the motor shaft. |
| 2020 extrusion frame, 1/4in clear acrylic box (32 × 32 × 10cm) | The chamber; 30mm reaching slot in the front panel. |
| Intan RHS controller (not part of the device) | Records event TTL, lick TTL, lever voltage and motor current with the neural data on one clock. |

Cost (BOM.md): $771.86 without the syringe pump, $1,856.86 with the NE-4000.

Not recorded anywhere (GUIDE.md section 1, "What is not documented"): how the logic supplies and grounds were joined, whether the encoder outputs were level-shifted to 3.3V, the speaker wiring, the lever attachment and motor mount design, and the pump's program and TTL input mode.

## 4. Pin map and peripherals

| Function | GPIO | Peripheral and settings | Source |
|---|---|---|---|
| Encoder A | 24 | PCNT unit 0, both edges of A and B (4×), internal pull-up, glitch filter value 100 | `main/encoder.c:17`, `:34`, `:69` |
| Encoder B | 25 | as above | `main/encoder.c:18` |
| Motor PWM | 33 | MCPWM unit 0, timer 0, operator A, 20kHz, active-high duty | `main/motor_init.c:21`, `:42` |
| Motor INA | 53 | GPIO output | `main/motor_init.c:22` |
| Motor INB | 23 | GPIO output | `main/motor_init.c:23` |
| DAC SDA | 32 | I2C port 0, master, 100kHz, internal pull-ups | `main/encoder_out.c:20`, `:22` |
| DAC SCL | 36 | as above | `main/encoder_out.c:21` |
| (DAC address) | | MCP4725 at 0x62, command 0x40 (write DAC register) | `main/encoder_out.c:26-27` |
| Pump (reward) TTL | 3 | GPIO output, idle low | `main/phase1tieredreward.c:80`, `:918` |
| Event TTL | 4 | GPIO output, idle low, `GPIO_DRIVE_CAP_3`, widths timed by a 10MHz GPTimer | `main/phase1tieredreward.c:81`, `main/event.c:30`, `:207` |
| Tone 1 / Tone 2 | 47 / 48 | LEDC low-speed timer 0, channels 0/1, 13-bit, 50% duty square wave, same tone on both | `main/audio_pwm.c:22-23`, `:29` |
| LCD backlight | 26 | Written high once at startup but never configured as an output | `main/graphics.h:35`, `main/graphics.c:130`, `main/phase1tieredreward.c:946` |
| LCD reset | 27 | Passed to the EK79007 panel driver | `main/graphics.c:187` |
| MIPI DSI | dedicated lanes | EK79007, 2 data lanes, 1024×600 at 60Hz, RGB888; DSI PHY from LDO channel 3 at 2500mV | `main/graphics.c:159`, `:176` |
| Console | USB-UART port | UART0, 115200 baud | `sdkconfig:1365` |
| Lick input | none | Not read by the firmware; the lick board goes straight to the recorder | |
| Motor current sense | none | Not read by the firmware; can go straight to the recorder | |

Wiring summary (GUIDE.md section 1): GPIO4 to Intan DIGITAL-IN-01; lick board to DIGITAL-IN-02; DAC VOUT to ANALOG-IN-1; VNH5019 CS (optional) to ANALOG-IN-2; GPIO3 to the pump TTL input through a DB9 breakout; GPIO47/48 to the 3.5mm jack.

## 5. Build and flash

**Toolchain.** ESP-IDF **v5.4.1** (`sdkconfig:3`, `dependencies.lock:41`). Target `esp32p4` (`sdkconfig:522`), chip revisions v0.1 to v1.99. The EK79007 panel driver needs ESP-IDF 5.3 or later.

**Components** (`main/idf_component.yml`, locked in `dependencies.lock`, downloaded into `managed_components/` on the first build): `lvgl/lvgl` 9.2.2, `espressif/esp_lcd_ek79007` 0.1.0, `espressif/esp_codec_dev` 1.3.4 (declared, not used), `espressif/cmake_utilities` 0.5.3.

**What is compiled.** The nine files in `main/CMakeLists.txt` (`encoder_out.c`, `encoder.c`, `audio_pwm.c`, `event.c`, `graphics.c`, `motor_init.c`, `motorctrl.c`, `phase1tieredreward.c`, `reward.c`), plus `peripheral_config.c`, which the task file `#include`s (`main/phase1tieredreward.c:61`). `audio_pwm.c` is also `#include`d there (`:60`).

**Settings in the committed `sdkconfig` that the task depends on** (not in the defaults files):

| Setting | Value | Line | Why |
|---|---|---|---|
| `CONFIG_FREERTOS_HZ` | 1000 | `sdkconfig:1487` | All task timing is in 1ms ticks. |
| `CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ` | 360 | `sdkconfig:1316` | CPU clock. |
| `CONFIG_ESPTOOLPY_FLASHSIZE` | 2MB | `sdkconfig:670` | Flash size (single-app partition table). |
| `CONFIG_ESP_CONSOLE_UART_BAUDRATE` | 115200 | `sdkconfig:1365` | Serial speed the logger expects. |
| `CONFIG_SPIRAM` | y | `sdkconfig:1276` | PSRAM holds three full-screen grating images. `sdkconfig.defaults.esp32p4` also turns it on (hex mode, 200MHz). |

**The 1000Hz tick.** The trial loop runs every `pdMS_TO_TICKS(2)` (`main/phase1tieredreward.c:552`) and the encoder task every `pdMS_TO_TICKS(5)` (`:399`). At the ESP-IDF default of 100Hz both are 0 ticks, which fails FreeRTOS's `xTimeIncrement > 0` assertion in `vTaskDelayUntil()` (assertions are enabled, `sdkconfig:709`), so the board should reset at start; other intervals would be rounded down to multiples of 10ms. (From the FreeRTOS source; not tried on the device.)

**`set-target` pitfall.** The committed `sdkconfig` is already set for the ESP32-P4. Do not run `idf.py set-target esp32p4` on it unless you mean to start a fresh configuration: it rebuilds `sdkconfig` from the defaults files, which do not contain the 1000Hz tick, so the settings above fall back to ESP-IDF defaults. If you do run it, open `idf.py menuconfig`, set *Component config → FreeRTOS → Kernel → configTICK_RATE_HZ* to 1000, and check that the CPU frequency is 360MHz.

**`lv_conf.h`.** The task file includes `lv_conf.h` (`main/phase1tieredreward.c:55`) and `CONFIG_LV_CONF_SKIP` is not set (`sdkconfig:2250`). In the deployed build the file sat at `managed_components/lv_conf.h`; `main/lv_conf.h` has the same content. If a fresh build cannot find it, build once so `managed_components/` exists, copy `main/lv_conf.h` there and build again. `lv_conf.h` sets `LV_COLOR_DEPTH 16` (`main/lv_conf.h:30`) while `sdkconfig` sets 24 (`sdkconfig:2261`); LVGL uses 16. This matters little: the display is set to RGB888 (`main/graphics.c:226`) and the grating canvases to RGB565 (`main/phase1tieredreward.c:471`) explicitly. `lv_conf.h` also turns the system and performance monitors off, so no overlay appears on the cue screen.

**Steps.**

1. Install ESP-IDF v5.4.1 and open an ESP-IDF terminal.
2. Check out this branch: `git checkout deployed-2026-09-02`.
3. Connect the board's USB-UART port and find its serial port (on the lab PC it was COM7).
4. Build and flash:
   ```
   idf.py build
   idf.py -p <PORT> flash monitor
   ```
   The monitor runs at 115200 baud; leave it with `Ctrl+]`.
5. A good start prints `Starting behavioral task…`, `Rendering grating 0 (90 degrees)...` through grating 2, `All gratings pre-rendered...` and `Display initialized, gratings ready!`. Trials start immediately.

Only one program can hold the serial port: close the monitor before starting the logger.

## 6. Firmware structure

**Startup** (`app_main`, `main/phase1tieredreward.c:903`): event TTL output (`:909`), pump TTL output (`:918`), encoder with its count cleared (`:924`), DAC, motor PWM and the ramp task with the motor off (`:931-932`), display and LVGL (`:938`), pre-rendering of the three gratings, backlight pin (`:946`), then the three task-level FreeRTOS tasks (`:952-954`).

**FreeRTOS tasks**

| Task | Function | Period | Priority | What it does | Source |
|---|---|---|---|---|---|
| `trial` | `simplified_trial_task` | 2ms (500Hz) | 7 | The state machine (section 7). Stack 16384 bytes. | `main/phase1tieredreward.c:548`, created `:954` |
| `enc` | `encoder_read_task` | 5ms | 6 | Reads the encoder, stores the count, writes the DAC. | `main/phase1tieredreward.c:397`, created `:952` |
| `ui` | `ui_update_task` | 10ms | 5 | Moves the lever bar on screen; runs `lv_timer_handler()`. | `main/phase1tieredreward.c:417`, created `:953` |
| `motor_ramp` | `motor_ramp_task` | 1ms | 6 | Steps the motor duty toward its target and writes it. | `main/motorctrl.c:226`, created `:266` |
| `event_marker` | `event_task` | on demand | 10, core 1 | Generates the TTL event pulses. | `main/event.c:137`, created `:238` |
| `LVGL` | `lvgl_port_task` | 1-20ms | 7 | LVGL rendering. | `main/graphics.c:84`, created `:252` |

The trial loop reads the encoder count once per 2ms pass (`main/phase1tieredreward.c:581-583`); that count is at most 5ms old. The count is shared under `encoder_mutex`. All LVGL calls are made under a recursive mutex (`lvgl_lock()`/`lvgl_unlock()`, `main/graphics.c:66`).

## 7. The trial, in order

State names are from `main/state_machine.h:22-28`. Every transition calls `sm_enter()` (`main/state_machine.h:58`), which queues the TTL pulse for the new state. The screen and sound changes for a state are made on the first loop pass inside it, so they follow the TTL rising edge by about one 2ms loop.

| # | State | TTL on entry (enum value, width) | On entry | Leaves when | Next | Source |
|---|---|---|---|---|---|---|
| 1 | `S_INIT` | `INIT` (0, 10ms) | Trial counter +1; gratings and lever bar hidden; reward level and wait drawn at random | 250ms have passed (fixed) | `S_CUE` | `main/phase1tieredreward.c:589`, `:615` |
| 2 | `S_CUE` | `CUE_0`/`CUE_1`/`CUE_2` (1/2/3; 30/40/50ms) | Grating for the level shown; cue tone (500Hz/1kHz/2kHz) on, off after 500ms | (a) count below -9: one loop is enough; (b) 500ms + the 550-850ms wait have passed | (a) `S_PENALTY`; (b) `S_GO` | `:629`, `:641`, `:668` |
| 3 | `S_GO` | `GO` (4, 16ms) | GO tone 4kHz for 100ms; lever bar shown; motor duty falls toward `LOW_TORQUE` | (a) count below -27 continuously for 150ms; (b) more than 1750ms have passed | (a) `S_REWARD`; (b) `S_TIMEOUT` | `:683`, `:703`, `:728` |
| 4a | `S_REWARD` | `REWARD_0`/`_1`/`_2` (5/6/7; 70/80/90ms) | Pump TTL high and 5kHz tone; 1, 2 or 3 cycles of 500ms high / 500ms low | The last 500ms low phase ends | `S_RESET` | `:746`, `:751-752` |
| 4b | `S_TIMEOUT` | `TIMEOUT` (9, 160ms) | 100Hz tone for 500ms | 500ms have passed (fixed) | `S_RESET` | `:827`, `:840` |
| 4c | `S_PENALTY` | `PENALTY` (8, 130ms) | Cue tone stopped; screen fully black; 200Hz tone for 500ms | 4000ms have passed; the counter text returns | `S_RESET` | `:801`, `:816` |
| 5 | `S_RESET` | `RESET` (10, 12ms) | Gratings hidden; `TRIAL,...` line sent; counter updated; motor duty ramps to `HIGH_TORQUE` over 200ms | At least 1500ms have passed **and** the count is 0 or above | `S_INIT` | `:852`, `:872`, `:876`, `:883` |

```
 power-up -> INIT --250ms--> CUE --(count < -9)-------------------------> PENALTY --4s--> RESET
                              |                                                           ^
                              '--500ms tone + 550-850ms wait--> GO --(held < -27 for 150ms)--> REWARD --1/2/3s--> RESET
                                                                 '--(>1.75s)--> TIMEOUT --0.5s--> RESET
 RESET --(>=1.5s and count >= 0)--> INIT (next trial)
```

Rules that follow from the code (GUIDE.md section 4):

- **The premature check runs only in `S_CUE`**, from cue onset to GO. A pull during the 250ms INIT is caught on the first loop of CUE. Nothing is checked during RESET.
- **The penalty is immediate.** One loop with the count below -9 ends the trial.
- **The reward hold must be continuous.** If the count returns to -27 or above before 150ms, the hold restarts. A hold still in progress when the window ends is a timeout.
- **The response window is strict**: timeout when more than 1750ms have passed. In recordings GO to TIMEOUT measured 1751.0-1753.1ms.
- **RESET waits for the lever**: no new trial until the count is 0 or above.
- **The task never stops.** Trials run back to back from power-up until power is removed. Sessions are defined by when the logger and the recording are started and stopped.
- **The first trial after power-up is different.** The machine starts in `S_INIT` without `sm_enter()` (`main/phase1tieredreward.c:558`), so there is no INIT pulse, and the motor stays off until the first GO. Discard that trial, or start the recording after the first RESET.

**Randomization.** The reward level is `esp_random() / (UINT32_MAX / 3)` (`:605`): 0, 1 or 2 with equal probability, independent of past trials, no blocks, no limit on repeats (hardware random number generator). The wait is 550ms + `esp_random() % 301` (`:607-608`).

**Trial length.**

- Rewarded: 250ms + 1.05-1.35s (cue and wait) + response time + 1, 2 or 3s reward + at least 1.5s RESET.
- Timed out: 250ms + 1.05-1.35s + 1.75s + 0.5s + at least 1.5s.
- Premature: 250ms + time to the pull + 4s + at least 1.5s.

The reward period lasts 1, 2 or 3s by reward size, so the size of the previous reward is tied to the time since it.

**Timing constants** (all in `main/phase1tieredreward.c`)

| Name | Value | Meaning | Line |
|---|---|---|---|
| `CUE_TONE_MS` | 500 | Cue tone length | 91 |
| `CUE_DELAY_MIN_MS`, `CUE_DELAY_MAX_MS` | 550, 850 | Wait after the cue tone; cue onset to GO = 1050-1350ms | 92-93 |
| `GO_CUE_MS`, `GO_CUE_FREQ` | 100, 4000 | GO tone length (ms) and frequency (Hz) | 94-95 |
| `TRIAL_TIMEOUT_MS` | 1750 | Response window after GO | 96 |
| `RESET_DELAY_MS` | 1500 | Minimum time in RESET | 97 |
| `REWARD_HOLD_MS` | 150 | Continuous hold past the reward position | 102 |
| `HIGH_TORQUE`, `LOW_TORQUE` | 31.7, 1.9 | Motor PWM duty (%), hold and after GO (section 9) | 112-113 |
| `PENALTY_DURATION_MS` | 4000 | Penalty (black screen) length | 114 |
| `TIMEOUT_TONE_FREQ`, `PENALTY_TONE_FREQ` | 100, 200 | Outcome tone frequencies (Hz) | 115-116 |
| `OUTCOME_TONE_MS` | 500 | Timeout and penalty tone length | 117 |
| `ENCODER_THRESHOLD` | -27 | Reward position (counts) | 86 |
| `EARLY_MOVEMENT_THRESHOLD` | -9 | Premature-pull position (counts) | 89 |
| (literal) | 250ms | INIT length | 615 |
| (literal) | 500ms | TIMEOUT state length | 840 |
| (literal) | 500ms | Pump high and low phase (`PHASE_MS`) | 752 |
| (literal) | 2ms, 5ms | Trial loop and encoder/DAC periods | 552, 399 |
| (literal) | 50ms, 200ms | Ramp arguments at GO and in RESET | 699, 876 |

Unused: `INTERTRIAL_DELAY` (`:90`), `RESET_THRESHOLD` (`:103`), `RESET_HOLD_MS` (`:104`); `motor_locked` (`:161`) is set but never read.

## 8. Event TTL codes

All events go out on GPIO4 as single positive 3.3V pulses. The pulse starts when the state is entered (rising edge = event time) and its width identifies the state. Widths are in `EVENT_WIDTH_US` (`main/event.c:50-62`); the enum is in `main/event.h:31-45`.

| Event | Value | Width | Emitted when |
|---|---|---|---|
| `INIT` | 0 | 10ms | A new trial starts (after RESET). Not sent for the first trial after power-up. |
| `CUE_0` / `CUE_1` / `CUE_2` | 1 / 2 / 3 | 30 / 40 / 50ms | Cue onset for R0 / R1 / R2. |
| `GO` | 4 | 16ms | GO tone onset; the motor torque starts to drop. |
| `REWARD_0` / `REWARD_1` / `REWARD_2` | 5 / 6 / 7 | 70 / 80 / 90ms | The 150ms hold was completed; pump delivery starts. |
| `PENALTY` | 8 | 130ms | Premature pull between cue onset and GO. |
| `TIMEOUT` | 9 | 160ms | No completed pull within 1.75s of GO. |
| `RESET` | 10 | 12ms | End of the outcome period; lever returned to the hold. |

A normal trial gives INIT, CUE_k, GO, then REWARD_k or TIMEOUT, then RESET. A premature trial gives INIT, CUE_k, PENALTY, RESET, with no GO. The analysis code calls GO "MOVING", the state's old name (`main/state_machine.h:24`).

**How pulses are made.** `sm_enter()` queues the event; the `event_marker` task (priority 10, core 1) raises the pin and starts a 10MHz GPTimer whose alarm interrupt drops it (`main/event.c:70`, `:94`). At least 50µs is left between pulses (`main/event.c:32`).

**Measured accuracy** (GUIDE.md section 9): of 169,998 pulses in 414 recorded runs (60.6h, 30kHz), 99.988% were within 0.5ms of a nominal width; widths ran 0.03-0.1ms long. INIT to CUE measured 249.93-250.00ms (1st-99th percentile) against 250ms. **Decoding:** find each rising edge and the next falling edge, assign the state whose nominal width is within ±0.5ms; the event time is the rising edge.

## 9. Encoder, thresholds and the analog lever output

**Counting.** PCNT counts both edges of both channels (`main/encoder.c:32-80`): with the HEDL 5540 that is **2,000 counts per revolution**, 0.18° per count, 90mm × sin(0.18°) = **0.2827mm per count** at the lever tip. The motor drives the lever directly. With the 512-line encoder fitted in late June 2026: 2,048 counts per revolution, 0.1758° and **0.2761mm per count**; the thresholds were not changed, so in mm the reward position was about 2.3% nearer. The 16-bit hardware count is extended to 32 bits in software every 5ms (`read_encoder()`, `main/encoder.c:89`).

**Sign and zero.** Pulling toward the rat makes the count more negative. The counter is cleared at power-up (`main/encoder.c:77`), so 0 is wherever the lever was when the board started, with the motor off; it is not the resting position. Under the hold duty the lever rested a median of 5-7 counts on the positive side of zero (3-28 counts per run).

**Thresholds** (absolute counts)

| Rule | Code | Means | From a rest of +5 to +7 counts |
|---|---|---|---|
| Reward | count < `ENCODER_THRESHOLD` (-27), held 150ms (`main/phase1tieredreward.c:703`) | count -28 or beyond: at least 28 counts, 7.9mm, past zero | about 33-35 counts, 9.3-9.9mm |
| Premature | count < `EARLY_MOVEMENT_THRESHOLD` (-9), during CUE only (`:641`) | count -10 or beyond: at least 10 counts, 2.8mm, past zero | about 15-17 counts, 4.2-4.8mm |
| End of RESET | count >= 0 (`:883`) | lever back at or past zero | |

The lever could travel about 98 counts (18°, 28mm at the tip) from rest to a mechanical stop, most likely the end of the 30mm slot; the deepest counts were about -88 to -93. The reward position is about a third of that range.

**Analog output** (`main/encoder_out.c:73`, `:86`; called every 5ms from `main/phase1tieredreward.c:406`):

```
code = (clamp(count, -200, +200) + 200) * 4095 / 400      (integer arithmetic)
V    = VDD_DAC * code / 4096
```

With a 3.3V DAC supply: 0 counts = 1.65V, -200 = 0V, +200 = 3.3V, about **8.25mV per count**. To recover counts: `counts = round((V - 1.65) / 0.00825)`, then `mm = counts * 0.2827`. The output is a staircase updated every 5ms; in recordings 92% of updates were within 1ms of 5ms apart and the analog copy lagged the firmware's count by about 3ms (up to one 5ms update). A failed I2C write prints `I2C error: <code>` (`main/encoder_out.c:107`).

**On-screen lever bar** uses the same count: `x = 778 + (-count × 487) / 200`, clamped to the screen (`enc_to_screen_x`, `main/phase1tieredreward.c:228`). The green reward line is drawn at x = 818-820; at -28 counts the whole 50-pixel bar has passed it.

## 10. Motor and torque

The motor runs **open loop at a constant PWM duty**; there is no position or force control in the task (GUIDE.md section 5).

- `apply_control_mcpwm(u)` (`main/motor_init.c:59`): u > 0 sets INA=1, INB=0; u < 0 sets INA=0, INB=1; u == 0 sets both low and stops the PWM. The positive direction drives the lever back toward rest. If the hold pushes the lever toward the rat, swap the motor leads.
- `motor_ramp_set(pct, ramp_ms)` (`main/motorctrl.c:201`) clamps the target to 0-100%, so the task only drives one direction. The `motor_ramp` task moves the applied duty toward the target in equal steps every 1ms.
- `HIGH_TORQUE` (hold) is set at the start of RESET and stays on through RESET, INIT, cue and wait; on premature trials it never changes. `LOW_TORQUE` is set in GO and stays on through the reward or timeout period. At power-up the motor is off until the first GO.
- **RESET:** `motor_ramp_set(HIGH_TORQUE, 200)` is called once, a straight 200ms ramp.
- **GO:** `motor_ramp_set(LOW_TORQUE, 50)` is called on **every** 2ms loop (`main/phase1tieredreward.c:699`), so the duty falls roughly exponentially with a time constant of about 50ms: half the drop after 34ms, 90% after 113ms, 95% after 147ms, 99% after 226ms. In recordings the lever settles about 5 counts within roughly 0.3s of GO even when the rat does nothing; do not read that as a movement.

**Duty values belong to a motor.** They are duties, not torques.

| Motor | Used | Hold / after GO duty | Source |
|---|---|---|---|
| maxon DCX 26 L 24V with HEDL 5540 | All runs until late June 2026 | 85% / 5% in the saved Dec 2025 and Feb 2026 versions; 80-85% hold per the author's records | `go_cue` commits `e153725` (22 Dec 2025) and `ace3834` (9 Feb 2026); no source saved for Mar-Jun 2026 |
| maxon DCX 32 L with ENX 10 EASY 512IMP (2,048 counts/rev), voltage not recorded | Two rats, from about 29 Jun 2026 | 31.7% / 1.9% | This branch, `main/phase1tieredreward.c:112-113` |

With the older motor the supply's 2.765A current limit, not the duty, set the hold torque (a stall at 85% would draw 27.6A). Calculated, not measured: hold 70-74mNm (0.77-0.82N, about 80gf, at the 90mm tip); after GO at 5%, about 35mNm (0.39N, about 40gf). The VNH5019 current-sense reading during holds was 0.455-0.462V in every month from Nov 2025 to Jun 2026, consistent with a supply-limited current. There are no torque figures for the newer motor.

## 11. Reward, cues and screen

**Reward** (`S_REWARD`, `main/phase1tieredreward.c:746-794`): GPIO3 high for 500ms with the 5kHz tone, then low for 500ms, repeated `rewardType + 1` times.

| Level | CUE / REWARD pulse | Pump triggers | Reward period | Volume (4µL per trigger) |
|---|---|---|---|---|
| R0 (`rewardType` 0) | 30ms / 70ms | 1 | 1s | 4µL |
| R1 (1) | 40ms / 80ms | 2 | 2s | 8µL |
| R2 (2) | 50ms / 90ms | 3 | 3s | 12µL |

The volume is set on the pump (NE-4000 at 4µL per delivery, 60mL syringe), not in the firmware. The REWARD event marks the start of delivery, about 150ms after the lever crossed the threshold (the hold); the pump TTL rises about 2ms after the REWARD pulse. `reward.c` is never started, so its `reward_update()` call each loop (`:576`) does nothing.

**Tones** (square waves, 50% duty, on GPIO47 and GPIO48; no volume control in firmware)

| Sound | Frequency | Length | Source |
|---|---|---|---|
| Cue R0 / R1 / R2 | 500Hz / 1kHz / 2kHz | 500ms | `cue_freqs`, `main/phase1tieredreward.c:164`; `:632` |
| GO | 4kHz | 100ms | `:685`, `:690` |
| Reward | 5kHz | during each 500ms pump pulse | `:165`, `:761`, `:782` |
| Timeout | 100Hz | 500ms | `:829` |
| Penalty | 200Hz | 500ms (black screen lasts 4s) | `:805` |

A premature pull cuts the cue tone short.

**Screen** (1024 × 600, black background; built once by `create_simple_ui`, `main/phase1tieredreward.c:450`):

- Three pre-rendered gratings of green (0x00FF00) stripes, 120 pixels wide and 200 pixels apart, at 90° for R0, 45° for R1 and 135° for R2 (`:461`), each filling the screen from x = 0 up to a green 3-pixel line at the reward threshold. One grating at a time.
- A lever bar, a white 50 × 200-pixel rectangle with a 6-pixel black border (`:485`), tracking the lever.
- A trial counter ("Trial: n / Correct: x/y") at the top-left (20, 15) (`:501`), visible to the rat.

The source comments describe the screen as mounted with its 1024-pixel axis vertical, pulling moving the bar down; the physical mounting is not otherwise recorded.

| State | Grating | Lever bar | Counter |
|---|---|---|---|
| INIT | hidden | hidden | shown |
| CUE (tone and wait) | this trial's grating | hidden | shown |
| GO | grating | shown, tracking the lever | shown |
| REWARD, TIMEOUT | grating | shown | shown |
| PENALTY | black screen for 4s | hidden | hidden |
| RESET | hidden | shown after reward and timeout; hidden after a penalty | shown |

## 12. Serial output and the PC logger

The serial link is **one way, device to PC**: console UART0, 115200 baud, 8N1, through the board's USB-UART port. The firmware never reads the serial port, so no task parameter can be changed from the PC.

At the start of each RESET the firmware prints (`main/phase1tieredreward.c:187`):

```
TRIAL,<outcome>,<rt_ms>,<position>,<level>
```

| Field | Values | Meaning |
|---|---|---|
| `outcome` | `CORRECT`, `TIMEOUT`, `EARLY` | Rewarded, timed out, premature. |
| `rt_ms` | integer | `CORRECT`: GO entry to the end of the 150ms hold, so it **includes the hold** (first crossing ≈ `rt_ms - 150`). `EARLY`: cue onset to the loop that saw the pull. `TIMEOUT`: 0. Resolution 1-2ms, device clock. (`:863`, `:866`) |
| `position` | counts | The count when RESET began (after the reward period, the 0.5s timeout or the 4s penalty). **Not** the peak of the pull. |
| `level` | 0, 1, 2 | Reward level of the trial's cue (also on timeouts and premature trials). |

Example: `TRIAL,CORRECT,412,-31,2`. The console also carries ESP-IDF log lines (for example `I (12345) PHASE1_TASK: Trial 12: CORRECT, RT=412ms, Pos=-31, Reward=2` and `PENALTY: Early movement detected!`), which the loggers ignore. Use the PC log for monitoring and bookkeeping; use the TTL events and the lever voltage for timing.

**`loggerv3.py`** (Tkinter; needs Python 3 with Tkinter plus `pip install pyserial matplotlib numpy`):

1. Run `python loggerv3.py` from the folder where the data should go; it creates `behavioral_data/` there (`loggerv3.py:141`).
2. Choose the port, **Connect** (opens it at 115200 baud, `loggerv3.py:1341`). A reader thread keeps only lines starting with `TRIAL,` (`:1376`); the window takes them from a queue every 100ms (`:1388`, `:1398`).
3. Choose or add a subject, optionally the weight, **Start**. Only lines received while recording are kept.
4. Notes box text is saved at the end of the file; short notes sent with **LOG** are saved with the clock time and trial count.
5. **Stop**, then **Save**. Save before moving to the next subject (Clear → Save). Auto-save every 10-100 trials can be turned on in the settings tab.

Output: `behavioral_data/<subject>/<subject>_<YYYY-MM-DD_HH-MM-SS>.csv` (`loggerv3.py:2053`). Columns (`:2060`): `Trial` (count of lines since Start, not the firmware's trial number), `Timestamp` (PC time when the line was processed; not synchronized with the device or the recording), `RewardLevel`, `Outcome`, `ReactionTime_ms`, `EncoderPosition`. Then `#` comment rows: subject, weight, date, counts by outcome, success rate, water consumed (from the 4/8/12µL table, `loggerv3.py:117`), performance by level, notes, event log. The settings tab changes only the logger's display and saving.

## 13. Recording with an Intan system

All channels at 30kHz on one clock (GUIDE.md section 12).

| Device output | Intan input | Signal | How to read it |
|---|---|---|---|
| ESP32-P4 GPIO4 | DIGITAL-IN-01 | Width-coded task events | Rising edge = event time; width within ±0.5ms identifies the state. |
| ESP32-S3 lick board | DIGITAL-IN-02 | High while the tongue touches the spout | Rising edge = lick onset; drop onsets within 30ms of the last accepted one (contact bounce). Rats also lick the dry spout a great deal outside the reward period. |
| MCP4725 VOUT | ANALOG-IN-1 | Lever count, 0-3.3V, 1.65V at 0 counts | `counts = round((V - 1.65) / 0.00825)`. RHS ADC scaling: V = 312.5µV × (raw - 32768). |
| VNH5019 CS (optional) | ANALOG-IN-2 | Motor current sense, about 0.14V/A plus an offset of about 0.065V | Reflects commanded torque and back-EMF, not paw force. Read 0V in runs with the newer motor. |
| GPIO3 (pump) | not recorded | Pump trigger | The REWARD event marks the start of delivery. |

Start the recording after the first RESET following power-up. If an Intan data file in the middle of a run is unreadable, stop at it rather than skipping it; skipping shifts every later event in time.

## 14. Versions and settings history

**This branch vs the GitHub `go_cue` branch.** `go_cue` (last commit `ace3834`, 9 Feb 2026) matches the runs of 9 Feb to 9 Mar 2026. This branch (2 Sep 2026) matches every run from 20 Mar 2026 on for timing. Constants that differ, all in `main/phase1tieredreward.c` (README.md "Versions"):

| Constant | `go_cue` (9 Feb 2026) | This branch (2 Sep 2026) |
|---|---|---|
| `CUE_DELAY_MIN_MS` / `CUE_DELAY_MAX_MS` | 250 / 450 (cue onset to GO 0.75-0.95s) | 550 / 850 (1.05-1.35s) |
| `TRIAL_TIMEOUT_MS` | 2500 | 1750 |
| `PENALTY_DURATION_MS` | 2000 | 4000 |
| `HIGH_TORQUE` / `LOW_TORQUE` (%) | 85.0 / 5.0 | 31.7 / 1.9 |

Everything else in the task logic is the same in both, including the reward rule (-27, 150ms), the premature rule (-9, immediate), the tones, the gratings and the TTL codes.

**Settings by date** (GUIDE.md section 11; rows without saved source were read back from event intervals in recordings)

| Period | Cue onset to GO | Response window | Premature rule | Penalty | Hold / after-GO duty |
|---|---|---|---|---|---|
| 19 Nov 2025 - 5 Feb 2026 | 0.75-0.95s | 2.5s | past -9, held 150ms | 2s | 85% / 5% (commit `e153725`) |
| 9 Feb - 9 Mar 2026 | 0.75-0.95s | 2.5s | past -9, immediate | 2s | 85% / 5% (`ace3834`) |
| 10 Mar 2026 | 1.05-1.25s | 2.5s | immediate | 3s | not saved |
| 12-16 Mar 2026 | 1.25-1.65s | 1.75s (1.0s in three runs of one rat on 12 Mar) | immediate | 6s | not saved |
| 17 Mar 2026 | 1.25-1.65s | 1.75s | immediate | 4s | not saved |
| 20 Mar 2026 on | 1.05-1.35s | 1.75s | immediate | 4s | older motor 80-85% / 5% (source not saved); newer motor from about 29 Jun 2026 31.7% / 1.9% (this branch) |

The exact source for 20 Mar to late June 2026 (older motor) was not saved. The `e153725` version draws the level with `rand() % 3` and never calls `srand()`, so its sequence restarted at every power-up. The recordings confirm it: 95 runs recorded before the 9 Feb version begin with the cue levels that `rand()` gives from its first value, so the rats trained then received the same cue order in every run. The 9 Feb version switched to `esp_random()`.

## 15. Known issues

From GUIDE.md section 14 unless noted.

1. **Lost PENALTY pulses.** When an event is requested while another pulse is high, the event task waits at most 10ms (`main/event.c:155`); if the pulse is still high, `start_pulse_us()` refuses (`main/event.c:97`) and the new pulse is dropped (`main/event.c:164`). This happens when a premature pull is caught while the 30-50ms CUE pulse is high (typically a pull made during INIT). In the data 424 of 6,551 premature trials (6.5%) have no PENALTY pulse. Recognize them as CUE followed directly by RESET about `PENALTY_DURATION_MS` later with no outcome pulse, and recover them as penalties, or the next trial's "previous outcome" is wrong.
2. **The first trial after power-up** has no INIT pulse and no hold torque.
3. **The torque drop at GO** is re-armed every 2ms, so it is roughly exponential (time constant about 50ms), not a 50ms linear ramp.
4. **The encoder zero depends on the lever position at power-up.** The pull distance changes with it, and a lever resting below zero stops the task in RESET.
5. **`rt_ms` for rewarded trials includes the 150ms hold**, and `position` is the count at the start of RESET, not the pull amplitude.
6. **Reward level out of range, very rarely**: `esp_random() / (UINT32_MAX / 3)` returns 3 when the random value is exactly `UINT32_MAX` (1 in 2^32 per trial), indexing past the 3-element arrays.
7. **Unused code and settings**: `INTERTRIAL_DELAY`, `RESET_THRESHOLD`, `RESET_HOLD_MS`, `motor_locked`, `reward.c`, the UART2 configuration in `peripheral_config.c`, the PID and viscous controllers in `motorctrl.c`, `sm_enter_no_emit()`, `event_send_state_immediate()`, the `esp_codec_dev` component and the two `Kconfig.projbuild` options.
8. **Comments that did not match the code**: `motor_init.c` said 18kHz and "0% duty" (the code sets 20kHz, starts at 50% duty and stops the timer); `event.c` said 100ms for PENALTY (the value is 130ms). Both comments are corrected in this working tree (`main/motor_init.c:40-43`, `main/event.c:59`).
9. **`lv_conf.h` and `sdkconfig` disagree on color depth** (16 against 24; LVGL uses 16).
10. **The PC tools carry stale text.** `loggerv3.py`'s information text states a 2000ms penalty (`loggerv3.py:606`); the firmware's is 4000ms. `config_gui.py` and `comport.py` expect an older protocol.
11. **The backlight pin (GPIO26) is never configured as an output** (`bsp_init_lcd_backlight()` is not called, `main/graphics.c:130`); it is only written high once.

## 16. Where each fact lives

| Fact | Location |
|---|---|
| Task constants (timing, thresholds, duties, tones) | `main/phase1tieredreward.c:80-130` |
| Cue and reward tone frequencies | `main/phase1tieredreward.c:164-165` |
| State machine | `simplified_trial_task`, `main/phase1tieredreward.c:548` |
| Reward level and wait draws | `main/phase1tieredreward.c:605-608` |
| Premature check | `main/phase1tieredreward.c:641` |
| GO torque drop | `main/phase1tieredreward.c:699` |
| Reward hold and timeout | `main/phase1tieredreward.c:703`, `:728` |
| Pump pulses | `main/phase1tieredreward.c:746-794` |
| `TRIAL` line format | `send_trial_data`, `main/phase1tieredreward.c:174`, `:187` |
| `rt_ms` calculation | `main/phase1tieredreward.c:863`, `:866` |
| RESET exit rule | `main/phase1tieredreward.c:883` |
| Startup order and task creation | `app_main`, `main/phase1tieredreward.c:903`, `:952-954` |
| Screen layout, gratings, lever-bar mapping | `main/phase1tieredreward.c:228`, `:249`, `:272`, `:450` |
| State list, `sm_enter()`, CUE/REW event tables | `main/state_machine.h:22-28`, `:34`, `:43`, `:58` |
| TTL widths | `EVENT_WIDTH_US`, `main/event.c:50-62` |
| TTL enum values | `main/event.h:31-45` |
| TTL pulse engine and overlap handling | `main/event.c:94`, `:137`, `:155`, `:164` |
| Encoder pins, decoding, zero | `main/encoder.c:17-18`, `:32-80`, `:89` |
| DAC pins, address, scaling | `main/encoder_out.c:20-31`, `:73`, `:86` |
| Motor pins, PWM frequency, direction logic | `main/motor_init.c:21-23`, `:42`, `:59` |
| Duty ramp | `main/motorctrl.c:201`, `:226`, `:258` |
| Tone generator | `main/audio_pwm.c:22-23`, `:29` |
| Display, LVGL, backlight | `main/graphics.c:153`, `main/graphics.h:35-36` |
| Tick rate, CPU, flash, console baud, PSRAM | `sdkconfig:1487`, `:1316`, `:670`, `:1365`, `:1276` |
| ESP-IDF version | `sdkconfig:3`, `dependencies.lock:41` |
| Logger: serial port, filter, CSV path and columns, water table | `loggerv3.py:1341`, `:1376`, `:2053`, `:2060`, `:117` |
| Wiring, calibration, troubleshooting | `docs/GUIDE.md` sections 1, 13, 14 |
| Settings history | `docs/GUIDE.md` section 11; `README.md` "Versions" |
| Parts, prices, substitutes | `docs/BOM.md` |

## 17. What not to change without re-validating

Each item below changes the task, the data format or the hardware behavior. After any change, rebuild, flash, run the checks in GUIDE.md section 13 (direction, zero and rest, travel, torque, lever voltage, event pulses, pump, sound, screen, licks, logger), commit and tag the version, and record the motor, supply voltage and current limit, pump dose and speaker volume with it.

- **TTL widths** (`EVENT_WIDTH_US`, `main/event.c:50-62`). The analysis decodes events by width. Keep every width a few ms away from every other and update the decoder's table.
- **Thresholds and hold** (`ENCODER_THRESHOLD`, `EARLY_MOVEMENT_THRESHOLD`, `REWARD_HOLD_MS`). They define the task and are in raw counts. With a different encoder resolution or lever length, also rescale the DAC range `ENCODER_MAX_RANGE` (`main/encoder_out.c:31`) and the display divisor 200 (`main/phase1tieredreward.c:232`). There is no counts-per-revolution constant.
- **Timing constants** (cue, wait, window, penalty, RESET). Record any change as a settings change; the data's history (section 14) depends on knowing them.
- **`HIGH_TORQUE` / `LOW_TORQUE`.** Motor-specific duties. Measure the force at the lever tip during the hold and after GO, check that the rat can move the lever easily after GO and not during the hold, and watch the motor temperature (the hold stays on between trials and sessions).
- **Motor direction and encoder sign.** The firmware assumes positive duty pushes the lever toward rest and pulling makes counts negative.
- **The RESET rule `count >= 0`**, which assumes the lever rests at or above the power-up zero.
- **The committed `sdkconfig`**, especially the 1000Hz tick, PSRAM, CPU frequency and console baud rate.
- **The `TRIAL` line format**, which `loggerv3.py` parses.
- **The number of reward levels**, fixed at three by `cue_freqs`, `CUE_EVENT`, `REW_EVENT`, `grating_canvas` and the random draw. A new level needs new TTL codes in `event.h`/`event.c` and decoder changes.
- **Pump triggers per level** (`rewardType + 1`) and the pump's dose; update the logger's water table (`loggerv3.py:117`) if volumes change.
- **The GO ramp call pattern** (`main/phase1tieredreward.c:699`). Changing it changes how fast the lever is released.
- **The event task's priority and core** (`main/event.c:238`), which the measured TTL accuracy relies on.

Things that follow automatically: the green line on the screen moves with `ENCODER_THRESHOLD`, and each state's TTL code stays the same.

## 18. Further reading

- [README.md](README.md): overview, repository table, quick start, TTL table, versions.
- [docs/GUIDE.md](docs/GUIDE.md): the full guide (hardware, pin map, build, state machine, motor, encoder, reward, cues, TTL, serial and PC tools, settings history, Intan recording, calibration, troubleshooting).
- [docs/BOM.md](docs/BOM.md): parts, prices, and what a substitute for each discontinued part needs.
