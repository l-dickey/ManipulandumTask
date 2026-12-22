# Bill of materials

Prices as of **9 Nov 2026**, confirmed by the author on that date.

- **Price basis:** US list prices found online in November 2026, single units, excluding tax and shipping. Rows marked "author" are prices the author paid.
- **maxon prices** were converted at an assumed 1 EUR = 1.10 USD; the UK needle listing at 1 GBP = 1.30 USD.
- **Discontinued parts** are priced by their current equivalent.
- **Estimates** are marked *est.* Two rows are estimates and together come to $24.31: the motor mount and the needle pack.
- Prices change; check current listings before ordering.

## Parts

| # | Subsystem | Part | Model | Qty | Unit (USD) | Line (USD) | Price source | Notes |
|---|---|---|---|---|---|---|---|---|
| 1 | Control | Microcontroller board with 7in 1024×600 LCD | Espressif ESP32-P4-Function-EV-Board (discontinued; current: ESP32-P4X-Function-EV-Board) | 1 | 88.10 | 88.10 | DigiKey listing (digikey.ch, ESP32-P4-FUNCTION-EV-BOARD) | Runs the task. The kit includes the 7in LCD, a 2MP camera and cables. Current listings run from €82.77 before VAT to $124.99. |
| 2 | Control | Lick-sensing microcontroller | ESP32-S3 development board | 1 | 10.00 | 10.00 | author (under $10) | Capacitive touch on the spout → lick TTL to the recording system. Its firmware is not in this repository. |
| 3 | Control | 12-bit I2C DAC | Adafruit MCP4725 breakout (product 935) | 1 | 4.95 | 4.95 | adafruit.com/products/935 | Lever position → 0-3.3V. |
| 4 | Motor | Brushed DC motor, 24V, with encoder | maxon DCX 26 L 24V (0.74Ω, 21.4mNm/A) with HEDL 5540 encoder, 500 counts per turn; supplied together | 1 | 294.79 | 294.79 | maxon shop, €267.99 × 1.10, motor list price (maxongroup.com, DCX26L01GBKL529) | The encoder came with the motor; the combination may list somewhat higher. Encoder discontinued (current: ENX 16 EASY). The firmware decodes 2,000 counts per revolution (0.18° per count). |
| 5 | Motor | H-bridge driver with current sense | Pololu VNH5019 motor driver carrier (1451) | 1 | 34.95 | 34.95 | pololu.com/product/1451 | PWM at 20kHz plus INA/INB from the ESP32-P4. Current-sense output can go to the recording system. |
| 6 | Motor | Lever arm, 90mm | 6061 aluminum bar, 1/8 × 1/2 × 12in (ours was lab scrap) | 1 | 3.69 | 3.69 | Zoro G101840519, stock only | Travel from rest to the stop about 28mm at the tip. Could also be 3D printed. |
| 7 | Motor | Motor mount | custom 3D-printed harness, about 30g PLA | 1 | 1.00 *est.* | 1.00 | estimate at about $15/kg | The design file is not in this repository. |
| 8 | Power | Motor supply | 30V 10A bench supply, set to 24V with a 2.765A current limit | 1 | 39.99 | 39.99 | author | Any 24V supply that can deliver about 3A. See the current-limit note below. |
| 9 | Power | Supply-to-driver cable | 5.5 × 2.1mm DC barrel plug pigtail, 18AWG | 1 | 5.99 | 5.99 | eBay listing 396759338267 | Supply barrel jack → VNH5019 power terminals. 22AWG versions are too thin for about 2.8A. |
| 10 | Audio | Speakers | Logitech Z150 | 1 | 29.99 | 29.99 | Walmart, via a price tracker (aislegopher.com) | Any powered speakers with a 3.5mm input. |
| 11 | Audio | Audio jack breakout | TRRS 3.5mm breakout, 10-pack | 1 | 7.69 | 7.69 | author | Tone GPIOs → speaker cable. |
| 12 | Chamber | 2020 aluminum extrusion | POWERTEC 74001, 4-pack of 24in bars; cut to 8 × 32cm + 4 × 10cm | 2 | 37.99 | 75.98 | zoro.com / powertecproducts.com | Sellers vary. |
| 13 | Chamber | 3-way corner connectors | 2020 corner connector, 8-pack (BLCCLOY) | 1 | 12.88 | 12.88 | Amazon listing (desertcart mirror) | |
| 14 | Chamber | L-brackets | 2020 corner brackets, 12-pack (3 used), M2.5 screws | 1 | 9.95 | 9.95 | Zyltech 12-pack (type unconfirmed) | Small generic packs are also about $10. |
| 15 | Chamber | Acrylic sheet | 1/4in clear acrylic, 24 × 24in | 1 | 50.85 | 50.85 | Zoro G2423339 | Box 32 × 32 × 10cm with a 30mm reaching slot. Size and place the slot to suit your lever. |
| 16 | Chamber | Screws | Fgruh M2-M5 socket screw assortment | 1 | 21.99 | 21.99 | amazon.com/dp/B0FGX9JGC5 (author) | |
| 17 | Wiring | Jumper wires | DuPont jumpers, 120-piece kit (Edgelec) | 1 | 6.98 | 6.98 | hackster.io/products/buy/65143 | |
| 18 | Wiring | BNC cables | 3ft RG58, male to male | 4 | 6.39 | 25.56 | Solarbotics list price | Event TTL, lick TTL, lever DAC, motor current. |
| 19 | Wiring | BNC breakouts | BNC female to screw terminal (Adafruit 2889) | 4 | 0.95 | 3.80 | adafruit.com/product/2889 | |
| 20 | Wiring | DB9 breakout | DB9 to screw terminal | 1 | 4.96 | 4.96 | Keszoox listing (range $4.96-12.44) | Reward TTL (GPIO3) → pump. |
| 21 | Reward/lick | Spout | 14GA blunt-tip needles, all metal, luer lock, 10-pack | 1 | 23.31 *est.* | 23.31 | Desertcart UK, £17.93 × 1.30 | The lick sensor's wire attaches to the needle. |
| 22 | Reward/lick | Syringe | 60mL luer-lock syringe, 5-pack (FifthPulse) | 1 | 10.15 | 10.15 | Zoro G611916513 | |
| 23 | Reward/lick | Tubing | clear vinyl, 1/4in ID × 3/8in OD, 10ft | 1 | 4.31 | 4.31 | Home Depot, UDP T10006005 (304185147) | |
| | | | **Device total, without the syringe pump** | | | **771.86** | | |
| 24 | Reward | Syringe pump, TTL triggered | New Era NE-4000 | 1 | 1,085.00 | 1,085.00 | SIS list price (Spectra Services sale $1,030.75) | Used because it was on hand. Set to 4µL per trigger. |
| | | | **Total with the NE-4000** | | | **1,856.86** | | |
| — | Not counted | Recording system and logging PC | Intan RHS stimulation/recording controller; any PC with Python 3 | | | | | Any system with two digital and two analog inputs on one clock will do. |

## Subtotals (device without the pump)

| Subsystem | USD | Share |
|---|---|---|
| Control (controller board with LCD, lick board, DAC) | 103.05 | 13% |
| Motor (motor with encoder, driver, lever, mount) | 334.43 | 43% |
| Power (supply, cable) | 45.98 | 6% |
| Audio | 37.68 | 5% |
| Chamber | 171.65 | 22% |
| Wiring | 41.30 | 5% |
| Reward/lick consumables | 37.77 | 5% |
| **Total** | **771.86** | |

The motor with its encoder is 38% of the device cost. The syringe pump costs more than everything else combined.

## Discontinued and hard-to-find parts: what a substitute needs

**Controller board (row 1).** The ESP32-P4-Function-EV-Board is discontinued. A substitute needs:
- an ESP32-P4 with PSRAM enabled (the firmware keeps three full-screen 1024×600 images in PSRAM);
- a 1024×600 MIPI DSI panel with an EK79007 controller, as the firmware uses the `esp_lcd_ek79007` driver and that panel's timing (`main/graphics.c`). A different panel needs a different driver and timing;
- the GPIOs in the pin map ([GUIDE.md, section 2](GUIDE.md#2-pin-map)) free and brought out, or the pin numbers changed in the source;
- a USB-UART console port.

The committed configuration accepts ESP32-P4 chip revisions v0.1 to v1.99 and was built with ESP-IDF 5.4.1. If the current ESP32-P4X board carries a chip revision outside that range, it will need a newer ESP-IDF and a regenerated configuration. We have not tested the firmware on the newer board.

**Encoder (row 4).** The HEDL 5540 is discontinued. A substitute needs:
- incremental quadrature outputs A and B that the 3.3V GPIO inputs can read (level-shift if the encoder runs at 5V or has differential line-driver outputs; check its datasheet);
- 500 counts per turn per channel to keep our resolution (2,000 counts per revolution after 4× decoding, 0.18° per count, 0.2827mm at a 90mm lever tip) and our thresholds unchanged.

With any other resolution or lever length, rescale `ENCODER_THRESHOLD`, `EARLY_MOVEMENT_THRESHOLD`, `ENCODER_MAX_RANGE` and the display divisor ([GUIDE.md, section 11](GUIDE.md#11-settings-history-and-setting-the-constants-for-a-new-study)). The firmware has no counts-per-revolution constant to change instead.

**Motor (row 4).** The DCX 26 L 24V is still listed. In late June 2026 our motor broke and was replaced by a maxon DCX 32 L with an ENX 10 EASY 512IMP encoder (2,048 counts per revolution), according to our records; the duty values on this branch (31.7/1.9%) are for that motor. It is not priced here. A substitute needs:
- 24V brushed DC, driven directly or through a low-backlash gearbox, back-drivable by a rat at the after-GO torque;
- enough torque to hold the lever against a pull: about 70-74mNm (0.77-0.82N at the 90mm tip) was our estimated hold with the old motor;
- a low setting after GO: about 35mNm (0.39N at the tip) was our estimate at 5% duty;
- a stall current at the hold duty within the VNH5019's and the supply's ratings.

These torques are calculations from the supply's current limit and the motor constants, not measurements. With the old motor the supply's 2.765A current limit, not the duty, set the hold torque. Measure the force at the lever tip on your build and set `HIGH_TORQUE` and `LOW_TORQUE` for your motor ([GUIDE.md, section 5](GUIDE.md#5-motor-control-and-torque)).

**A lower-cost motor and encoder (not bench-tested).** The author's notes price a cheaper option:
- a Pololu 24V 37D metal gearmotor, 6.3:1, with a 64 CPR encoder ($71.95, RobotShop regular price; $53.96 on sale);
- an AS5047P magnetic encoder on the lever shaft, set to 4,000 counts per revolution of quadrature (ABI) output ($18.27 for the DigiKey adapter board, plus a diametric magnet at about $3.00 *est.*).

Together they cost $93.22 against $294.79, and the device would come to about $570. The AS5047P reads the lever itself, so gearbox backlash does not enter the position. At 4,000 counts per revolution every count-based constant above must be doubled. Before relying on it, check the gearbox's static friction and backlash, which add to the after-GO torque the rat must overcome, and the current limit and supply setting for the new winding.

**Syringe pump (row 24).** The NE-4000 is expensive. Any pump, solenoid valve or pellet dispenser that delivers one fixed dose per 3.3V TTL pulse can substitute. The firmware gives 1, 2 or 3 pulses, each 500ms high and 500ms low, so the dose must finish within that time. A solenoid valve needs a driver stage between GPIO3 and the valve.

**Spout (row 21).** Any blunt-tip needle that is metal all the way to the hub works, so the capacitive lick sensor can sense through it. The needle pack price is an estimate from a UK listing.

**Lick sensor (row 2).** Any ESP32-S3 board with capacitive-touch inputs. Its firmware is not part of this repository, so you need to write or obtain a program that drives a GPIO high while the touch input is above threshold.

**Chamber parts (rows 12-16).** Commodity items; sellers and bracket types vary.
