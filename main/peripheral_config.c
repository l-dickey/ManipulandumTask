// peripheral_config.c - a UART2 configuration structure that is never used.
//
// Not listed in main/CMakeLists.txt, but #included by phase1tieredreward.c, so
// it is compiled as part of that file. Nothing calls uart_param_config() or
// uart_driver_install() with it, so UART2 is never set up. The task's serial
// output (the TRIAL,... lines) goes out on the console UART (UART0, 115200
// baud) through printf, not through this structure.
#include "esp_err.h"
#include "driver/uart.h"

//******************* UART INIT *******************//


const uart_port_t uart_num = UART_NUM_2;
uart_config_t uart_config = {
    .baud_rate = 115200,
    .data_bits = UART_DATA_8_BITS,
    .parity = UART_PARITY_DISABLE,
    .stop_bits = UART_STOP_BITS_1,
    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
};

//********************UART INIT ********************//
