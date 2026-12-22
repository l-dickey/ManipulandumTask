| Supported target | ESP32-P4 |
|---|---|

# Manipulandum task firmware

This repository holds the firmware for a rat behavioral task built around a motorized one-degree-of-freedom lever (the manipulandum). It also holds the PC program that logs trial results over USB, a bill of materials, and the information needed to build, wire and run the device. It contains no data analysis code.

On each trial the device shows one of three cues (a tone and a grating on its screen) that announce the reward size. A motor holds the lever in place through the cue and a random wait. At a GO tone the motor drops to a low torque, and the rat has 1.75s to pull the lever past a set position and hold it there for 150ms. A completed pull earns 1, 2 or 3 drops of water from a syringe pump. A pull before GO ends the trial with a penalty. Every state change is marked by a width-coded TTL pulse, and the lever position is sent out as an analog voltage, so a recording system (an Intan RHS in our lab) can log task events and lever position on its own clock.

## Overview

```
                    +---------------------------------------------+
  24V bench supply ->  Pololu VNH5019 driver  ->  maxon DCX 26 L    |
                    |   ^ PWM GPIO33, INA GPIO53, INB GPIO23        |
                    |   |                          | HEDL 5540      |
                    |   |                          v encoder A/B    |
                    |  ESP32-P4-Function-EV-Board  <- GPIO24, GPIO25 |
                    |   |  7in 1024x600 MIPI DSI LCD (cue screen)   |
                    |   |-- GPIO47/48 tone PWM --> 3.5mm jack --> speakers
                    |   |-- GPIO3 reward TTL ----> syringe pump (NE-4000)
                    |   |-- GPIO4 event TTL -----> Intan DIGITAL-IN-01
                    |   |-- I2C GPIO32/36 -> MCP4725 DAC -> Intan ANALOG-IN-1
                    |   '-- USB (UART0, 115200 baud) -> PC running loggerv3.py
                    +---------------------------------------------+
  Separate: ESP32-S3 capacitive lick sensor on the metal spout -> Intan DIGITAL-IN-02
  Optional: VNH5019 current-sense output -> Intan ANALOG-IN-2
```

The task runs entirely on the ESP32-P4. The PC only receives one line of results per trial; it cannot start, stop or change the task.

## What is in the repository

| Path | What it is |
|---|---|
| `CMakeLists.txt` | ESP-IDF project file. |
| `main/CMakeLists.txt` | Lists the source files that are built. |
| `main/phase1tieredreward.c` | The task: state machine, display, cues, reward, startup (`app_main`). |
| `main/encoder.c`, `encoder.h` | Quadrature encoder reading with the PCNT peripheral. |
| `main/encoder_out.c`, `encoder_out.h` | Lever position to the MCP4725 DAC over I2C. |
| `main/motor_init.c`, `motor_init.h` | MCPWM output and direction pins for the VNH5019 driver. |
| `main/motorctrl.c`, `motorctrl.h` | Motor duty ramp task (used); PID and viscous controllers (compiled, not used by the task). |
| `main/event.c`, `event.h`, `state_machine.h` | Width-coded TTL event pulses and the state list. |
| `main/graphics.c`, `graphics.h` | MIPI DSI display and LVGL setup (based on an Espressif example). |
| `main/audio_pwm.c` | Tone output with the LEDC peripheral. It is listed in `main/CMakeLists.txt` and also `#include`d by `phase1tieredreward.c`. |
| `main/peripheral_config.c` | A UART2 configuration structure, `#include`d by `phase1tieredreward.c` but never used. |
| `main/reward.c`, `reward.h` | A pulse helper that is compiled but not used; the pump is driven directly in `phase1tieredreward.c`. |
| `main/lv_conf.h` | LVGL configuration header (see the build notes in [docs/GUIDE.md](docs/GUIDE.md#3-building-and-flashing)). |
| `main/idf_component.yml`, `dependencies.lock` | Component manager manifest and the locked component versions (LVGL 9.2.2, EK79007 panel driver 0.1.0, esp_codec_dev 1.3.4). |
| `main/Kconfig.projbuild` | Two options carried over from the Espressif display example; the task code does not use them. |
| `sdkconfig`, `sdkconfig.defaults`, `sdkconfig.defaults.esp32p4` | The full configuration used for the deployed build, and the defaults files. |
| `sdkconfig.old` | An older configuration backup (ESP-IDF 5.4.0, 100Hz FreeRTOS tick). Do not use it. |
| `loggerv3.py` | **The PC logger to use with this firmware.** Reads the `TRIAL,...` lines and saves a CSV per session. |
| `loggerv2.py`, `p1_logger.py` | Earlier versions of the logger. Both read `TRIAL` lines, but `loggerv2.py` does not count premature (`EARLY`) trials separately and `p1_logger.py` ignores the reward level. |
| `config_gui.py`, `comport.py`, `logo1.ico` | Loggers for an older firmware that printed `EVENT,...` lines. They do not work with this firmware. |
| `p1note.py` | A stand-alone lab notes program; it does not talk to the device. |
| `pid_tuner.html` | A browser (Web Serial) PID tuner for `archive/PIDtunerOnly.c`. |
| `archive/` | Old test programs, each with its own `app_main` (PID tuning, encoder-to-DAC test, early task versions). Not built. |
| `main/test.c`, `main/mcpcommands.c`, `main/mcp4725tst.c`, `main/ui.c`, `main/ui.h` | Older test code left in `main/`. Not listed in `main/CMakeLists.txt`, so not built. |
| `phase1tieredreward.c` (repository root) | An older copy of the task without the premature-pull penalty. Not built. |
| `main/build/` | CMake configure leftovers from one machine. Not needed. |

Folders that the build or the lab created locally and that are not in the repository: `build/` (build output), `managed_components/` (components downloaded by the ESP-IDF component manager), `.cache/` (editor cache) and `behavioral_data/` (session logs written by `loggerv3.py`).

## Quick start

1. Install ESP-IDF **v5.4.1** (the deployed build used 5.4.1: `sdkconfig` line 3, `dependencies.lock` line 41). Open an ESP-IDF terminal.
2. Clone this repository and check out this branch (`git checkout deployed-2026-09-02`).
3. The committed `sdkconfig` is already set for the ESP32-P4. **Do not run `idf.py set-target esp32p4` on it unless you mean to start a fresh configuration.** `set-target` rebuilds `sdkconfig` from the defaults files, and the defaults files do not contain the 1000Hz FreeRTOS tick the task needs (`CONFIG_FREERTOS_HZ=1000`, `sdkconfig` line 1487). If you do run it, set *Component config → FreeRTOS → Kernel → configTICK_RATE_HZ* back to 1000 in `idf.py menuconfig` before building.
4. Build, flash and watch the console (replace `COM7` with your port; on the lab PC the board's USB-UART port appeared as COM7):
   ```
   idf.py build
   idf.py -p COM7 flash monitor
   ```
   The first build downloads the components into `managed_components/`. If LVGL fails to find `lv_conf.h`, copy `main/lv_conf.h` to `managed_components/lv_conf.h`; that is where the deployed build had it.
5. After the boot messages, the device starts trials on its own. Each finished trial prints a line such as `TRIAL,CORRECT,412,-31,2`.
6. Close the monitor (`Ctrl+]`), then on the PC run `python loggerv3.py` (needs Python 3 with Tkinter, plus `pip install pyserial matplotlib numpy`). Choose the port, **Connect**, choose or add a subject, **Start**. At the end, **Stop** and **Save**.

Before running animals, go through the checks in [docs/GUIDE.md, section 13](docs/GUIDE.md#13-calibration-and-checks-before-running-animals).

## TTL event codes

All events go out on one digital line, **GPIO 4**, active high. The pulse width identifies the state (`event.c` lines 29-41). Each pulse starts when the state is entered.

| Event | Enum value | Width (ms) | Emitted when |
|---|---|---|---|
| `INIT` | 0 | 10 | A new trial starts (after RESET). Not sent for the first trial after power-up. |
| `CUE_0` / `CUE_1` / `CUE_2` | 1 / 2 / 3 | 30 / 40 / 50 | Cue onset for reward level R0 / R1 / R2. |
| `GO` | 4 | 16 | GO tone onset; the motor torque starts to drop. |
| `REWARD_0` / `REWARD_1` / `REWARD_2` | 5 / 6 / 7 | 70 / 80 / 90 | The 150ms hold was completed; pump delivery starts. |
| `PENALTY` | 8 | 130 | Premature pull: the lever passed -9 counts between cue onset and GO. |
| `TIMEOUT` | 9 | 160 | No completed pull within 1.75s of GO. |
| `RESET` | 10 | 12 | End of the outcome period; the lever is returned to rest. |

Across 169,998 recorded pulses, 99.988% were within 0.5ms of their nominal width. Known issue: a premature pull detected while the 30-50ms CUE pulse is still high loses its PENALTY pulse (6.5% of premature trials in our data). See [docs/GUIDE.md, section 9](docs/GUIDE.md#9-event-ttl-output).

## Versions

This branch (`deployed-2026-09-02`) holds the firmware as deployed, last edited on 2 Sep 2026. Its timing constants match every run from 20 Mar 2026 on. Its motor duty values (31.7/1.9%) are the ones used with the newer motor from late June 2026. From 20 Mar to late June the same timing ran with the older motor at a higher duty (80-85% hold according to the author's records, and 5% after GO as in both saved older versions); that exact source version was not saved. The GitHub `go_cue` branch (last commit `ace3834`, 9 Feb 2026) is older and matches the runs of 9 Feb to 9 Mar 2026. The constants that differ, all in `main/phase1tieredreward.c`:

| Constant | `go_cue` (9 Feb 2026) | This branch (2 Sep 2026) |
|---|---|---|
| `CUE_DELAY_MIN_MS` / `CUE_DELAY_MAX_MS` | 250 / 450 (cue onset to GO 0.75-0.95s) | 550 / 850 (cue onset to GO 1.05-1.35s) |
| `TRIAL_TIMEOUT_MS` | 2500 | 1750 |
| `PENALTY_DURATION_MS` | 2000 | 4000 |
| `HIGH_TORQUE` / `LOW_TORQUE` (PWM duty, %) | 85.0 / 5.0 | 31.7 / 1.9 |

Everything else in the task logic is the same in both, including the reward rule (`ENCODER_THRESHOLD` -27, held `REWARD_HOLD_MS` 150), the premature rule (`EARLY_MOVEMENT_THRESHOLD` -9, immediate) and the TTL codes. The duty values are tied to the motor: 85/5% was used with the older maxon DCX 26 L, and 31.7/1.9% with the motor fitted in late June 2026 after the original broke (a maxon DCX 32 L with an ENX 10 EASY 512IMP encoder, 2,048 counts per revolution, according to our records; see [docs/GUIDE.md, section 5](docs/GUIDE.md#5-motor-control-and-torque)). Settings changed several times during the study; the full history is in [docs/GUIDE.md, section 11](docs/GUIDE.md#11-settings-history-and-setting-the-constants-for-a-new-study).

## Documentation

- [CONTEXT.md](CONTEXT.md): the whole repository on one page; read it first.
- [docs/GUIDE.md](docs/GUIDE.md): hardware, pin map, build, state machine, motor, encoder and analog output, reward, cues, TTL events, serial output and PC tools, settings history, recording with Intan, calibration, troubleshooting.
- [docs/BOM.md](docs/BOM.md): bill of materials with prices (November 2026) and substitutes for discontinued parts.

## License

The repository has no license file. `main/graphics.c` carries Espressif's CC0-1.0 notice from the example it was based on.
