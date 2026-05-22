#ifndef APP_LED_H
#define APP_LED_H

#include <stdint.h>

#include "FreeRTOS.h"

#include "message.h"

void app_led_init(void);
void app_led_on(uint8_t led_id);
void app_led_off(uint8_t led_id);
void app_led_toggle(uint8_t led_id);
void app_led_get_status(app_led_status_msg_t *status);
BaseType_t app_led_send_control(const app_led_control_msg_t *control,
                                TickType_t timeout_ticks);
void app_led_task_entry(void *argument);

#endif /* APP_LED_H */
