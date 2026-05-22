#include "app_task.h"

#include "FreeRTOS.h"
#include "task.h"

#include "app_board_slave.h"
#include "app_can_debug.h"
#include "app_debug.h"
#include "app_gps.h"
#include "app_led.h"

#define APP_LED_TASK_STACK_DEPTH           configMINIMAL_STACK_SIZE
#define APP_DEBUG_TASK_STACK_DEPTH         (configMINIMAL_STACK_SIZE * 2U)
#define APP_GPS_TASK_STACK_DEPTH           configMINIMAL_STACK_SIZE
#define APP_BOARD_SLAVE_TASK_STACK_DEPTH   (configMINIMAL_STACK_SIZE * 3U)
#define APP_CAN_DEBUG_TASK_STACK_DEPTH     configMINIMAL_STACK_SIZE

#define APP_BOARD_SLAVE_TASK_PRIORITY      2U
#define APP_GPS_TASK_PRIORITY              2U
#define APP_CAN_DEBUG_TASK_PRIORITY        2U
#define APP_LED_TASK_PRIORITY              1U
#define APP_DEBUG_TASK_PRIORITY            1U

void app_task_start(void)
{
    BaseType_t status;

    status = xTaskCreate(app_led_task_entry,
                         "app_led",
                         APP_LED_TASK_STACK_DEPTH,
                         NULL,
                         APP_LED_TASK_PRIORITY,
                         NULL);
    configASSERT(status == pdPASS);

    status = xTaskCreate(app_debug_task_entry,
                         "app_debug",
                         APP_DEBUG_TASK_STACK_DEPTH,
                         NULL,
                         APP_DEBUG_TASK_PRIORITY,
                         NULL);
    configASSERT(status == pdPASS);

    status = xTaskCreate(app_gps_task_entry,
                         "app_gps",
                         APP_GPS_TASK_STACK_DEPTH,
                         NULL,
                         APP_GPS_TASK_PRIORITY,
                         NULL);
    configASSERT(status == pdPASS);

    status = xTaskCreate(app_board_slave_task_entry,
                         "board_slave",
                         APP_BOARD_SLAVE_TASK_STACK_DEPTH,
                         NULL,
                         APP_BOARD_SLAVE_TASK_PRIORITY,
                         NULL);
    configASSERT(status == pdPASS);

    status = xTaskCreate(app_can_debug_task_entry,
                         "can_debug",
                         APP_CAN_DEBUG_TASK_STACK_DEPTH,
                         NULL,
                         APP_CAN_DEBUG_TASK_PRIORITY,
                         NULL);
    configASSERT(status == pdPASS);
}
