// encoder_out.c - sends the lever position to the recording system as a voltage.
//
// Hardware: Adafruit MCP4725 12-bit DAC at I2C address 0x62 on I2C port 0
// (legacy driver), SDA GPIO32, SCL GPIO36, 100kHz, internal pull-ups enabled.
// The DAC output (VOUT) goes to Intan ANALOG-IN-1.
// Mapping: code = (clamp(count, -200, +200) + 200) * 4095 / 400 (integer
// arithmetic), V = VDD_DAC * code / 4096. With a 3.3V DAC supply, 0 counts is
// about 1.65V, -200 counts 0V, +200 counts 3.3V, about 8.25mV per count.
// To recover counts from a recording: counts = round((V - 1.65) / 0.00825).
// The output is a staircase that changes every 5ms (encoder_read_task in
// phase1tieredreward.c calls encoder_out_update() at that rate).
#include "encoder_out.h"
#include "driver/i2c.h"
#include "esp_log.h"
#include <math.h>
#include <stdint.h>
#include "encoder.h"

#define I2C_MASTER_NUM              I2C_NUM_0
#define I2C_MASTER_SDA_IO           32
#define I2C_MASTER_SCL_IO           36
#define I2C_MASTER_FREQ_HZ          100000
#define I2C_MASTER_TX_BUF_DISABLE   0
#define I2C_MASTER_RX_BUF_DISABLE   0

#define MCP4725_ADDR                0x62
#define MCP4725_CMD_WRITEDAC        0x40   // "write DAC register" command

// Counts that map to the ends of the DAC range (+/-200 counts -> 0..4095).
// Rescale it with a different encoder resolution or lever length.
#define ENCODER_MAX_RANGE           200

static const char *TAG = "ENCODER_OUT";

// encoder_out_init: configure and install I2C port 0 as master for the DAC.
// Returns the error if the configuration fails. The result of
// i2c_driver_install() is not checked (the check below is commented out),
// so the function returns ESP_OK in that case.
esp_err_t encoder_out_init(void) {
    i2c_config_t conf = {
        .mode             = I2C_MODE_MASTER,
        .sda_io_num       = I2C_MASTER_SDA_IO,
        .scl_io_num       = I2C_MASTER_SCL_IO,
        .sda_pullup_en    = GPIO_PULLUP_ENABLE,
        .scl_pullup_en    = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ
    };
    esp_err_t ret;

    ret = i2c_param_config(I2C_MASTER_NUM, &conf);
    if (ret != ESP_OK) {
        printf("I2C param config error: %d\n", ret);
        return ret;
    }

    ret = i2c_driver_install(I2C_MASTER_NUM, conf.mode,
                             I2C_MASTER_RX_BUF_DISABLE,
                             I2C_MASTER_TX_BUF_DISABLE, 0);
    // if (ret != ESP_OK) {
    //     printf("I2C driver install error: %d\n", ret);
    //     return ret;
    // }
    // printf("SDA: %d, SCL: %d, FREQ: %d\n", I2C_MASTER_SDA_IO, I2C_MASTER_SCL_IO, I2C_MASTER_FREQ_HZ);

    // printf("I2C initialized for MCP4725\n");
    return ESP_OK;
}


// scale_encoder_to_dac: convert a count to a 12-bit DAC code.
// Clamp to +/-ENCODER_MAX_RANGE, shift to 0..400, scale to 0..4095.
// Example: 0 counts -> 200 * 4095 / 400 = 2047 (about 1.65V at 3.3V).
static uint16_t scale_encoder_to_dac(int32_t encoder_val) { //  scale the voltage so we can read it on an analog in port on intan
    encoder_val = fminf(fmaxf(encoder_val, -ENCODER_MAX_RANGE),
                       +ENCODER_MAX_RANGE);
    uint32_t shifted = (uint32_t)(encoder_val + ENCODER_MAX_RANGE);
    return (uint16_t)((shifted * 4095) / (2 * ENCODER_MAX_RANGE));
}

// rename to take *no* argument, and read from the encoder module directly
// (Not done: the caller passes the count.)
// encoder_out_update: write one count to the DAC. Sends a 3-byte "write DAC
// register" packet with a 10ms I2C timeout. On failure prints
// "I2C error: <code>" to the console and returns the error; the task ignores
// the return value.
esp_err_t encoder_out_update(int32_t encoder_val) {
    
    uint16_t dac = scale_encoder_to_dac(encoder_val);

    // Byte 0: command 0x40. Byte 1: the top 8 bits of the 12-bit code.
    // Byte 2: the low 4 bits, left-aligned.
    uint8_t packet[3] = {
        MCP4725_CMD_WRITEDAC,
        (uint8_t)(dac >> 4),                     // D11–D4
        (uint8_t)((dac & 0x0F) << 4)             // D3–D0
    };
    // printf("i2c_master_write_to_device: port=%d, addr=0x%02X, buf_size=%d\n",
    //    I2C_MASTER_NUM, MCP4725_ADDR, sizeof(packet));

    esp_err_t ret = i2c_master_write_to_device(
        I2C_MASTER_NUM,
        MCP4725_ADDR,
        packet, sizeof(packet),
        pdMS_TO_TICKS(10) // time out after 10ms
    );
    if (ret != ESP_OK) {
        printf("I2C error: %d\n", ret);
    }
    return ret;
}