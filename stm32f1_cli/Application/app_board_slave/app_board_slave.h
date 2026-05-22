#ifndef APP_BOARD_SLAVE_H
#define APP_BOARD_SLAVE_H

#include <stdint.h>

#include "FreeRTOS.h"

#include "message.h"

void app_board_slave_init(void);
void app_board_slave_rx_byte(uint8_t byte);
void app_board_slave_rx_byte_from_isr(uint8_t byte);
BaseType_t app_board_slave_send_led_control_request(
    const app_led_control_msg_t *control,
    TickType_t timeout_ticks);
BaseType_t app_board_slave_send_led_status_request(TickType_t timeout_ticks);
void app_board_slave_task_entry(void *argument);

#endif /* APP_BOARD_SLAVE_H */
