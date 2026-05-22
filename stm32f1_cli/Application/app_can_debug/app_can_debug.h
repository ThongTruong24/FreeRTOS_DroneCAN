#ifndef APP_CAN_DEBUG_H
#define APP_CAN_DEBUG_H

#include <stdint.h>

#include "FreeRTOS.h"

#include "message.h"

void app_can_debug_init(void);
BaseType_t app_can_debug_send_tx(const app_can_frame_msg_t *frame,
                                 TickType_t timeout_ticks);
void app_can_debug_task_entry(void *argument);
void app_can_debug_rx_byte_from_isr(uint8_t instance,
                                    uint32_t ext_id,
                                    const uint8_t *data,
                                    uint8_t len);
void app_can_debug_tx_complete_from_isr(uint8_t instance);
void app_can_debug_tx_abort_from_isr(uint8_t instance);
void app_can_debug_error_from_isr(uint8_t instance);

#endif /* APP_CAN_DEBUG_H */
