#include "app_can_debug.h"

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "app_debug.h"
#include "board_devices.h"
#include "board_service.h"

#define APP_CAN_DEBUG_REPORTABLE_ERROR_MASK                    \
    (BOARD_SERVICE_CAN_ERROR_BUS_OFF |                         \
     BOARD_SERVICE_CAN_ERROR_RX_OVERRUN0 |                     \
     BOARD_SERVICE_CAN_ERROR_RX_OVERRUN1 |                     \
     BOARD_SERVICE_CAN_ERROR_TX_ARBITRATION_LOST0 |            \
     BOARD_SERVICE_CAN_ERROR_TX0 |                             \
     BOARD_SERVICE_CAN_ERROR_TX_ARBITRATION_LOST1 |            \
     BOARD_SERVICE_CAN_ERROR_TX1 |                             \
     BOARD_SERVICE_CAN_ERROR_TX_ARBITRATION_LOST2 |            \
     BOARD_SERVICE_CAN_ERROR_TX2 |                             \
     BOARD_SERVICE_CAN_ERROR_TIMEOUT |                         \
     BOARD_SERVICE_CAN_ERROR_NOT_INITIALIZED |                 \
     BOARD_SERVICE_CAN_ERROR_NOT_READY |                       \
     BOARD_SERVICE_CAN_ERROR_NOT_STARTED |                     \
     BOARD_SERVICE_CAN_ERROR_PARAM |                           \
     BOARD_SERVICE_CAN_ERROR_INTERNAL)

#define APP_CAN_DEBUG_EVENT_QUEUE_LENGTH    16U

typedef enum
{
    APP_CAN_DEBUG_EVENT_RX = 0,
    APP_CAN_DEBUG_EVENT_TX,
    APP_CAN_DEBUG_EVENT_TX_COMPLETE,
    APP_CAN_DEBUG_EVENT_TX_ABORT,
    APP_CAN_DEBUG_EVENT_ERROR
} app_can_debug_event_id_t;

typedef struct
{
    app_can_debug_event_id_t id;
    uint8_t instance;
    uint8_t len;
    uint32_t ext_id;
    uint32_t error_code;
    uint8_t data[8];
} app_can_debug_event_t;

static QueueHandle_t s_event_queue;
static uint32_t s_last_error[BOARD_CAN_INSTANCE_MAX + 1U];

static void app_can_debug_post_status(uint8_t instance,
                                      app_can_status_event_t event,
                                      uint32_t error_code);
static void app_can_debug_handle_tx_frame(const app_can_debug_event_t *event);
static void app_can_debug_handle_event(const app_can_debug_event_t *event);
static void app_can_debug_post_rx_frame(const app_can_debug_event_t *event);
static uint8_t app_can_debug_error_is_reportable(uint32_t error_code);
static void app_can_debug_send_event_from_isr(const app_can_debug_event_t *event);

void app_can_debug_init(void)
{
    uint8_t instance = board_service_can_debug_instance();

    configASSERT(s_event_queue == NULL);
    s_event_queue = xQueueCreate(APP_CAN_DEBUG_EVENT_QUEUE_LENGTH,
                                 sizeof(app_can_debug_event_t));
    configASSERT(s_event_queue != NULL);

    if (instance == 0U)
    {
        return;
    }

    if (board_service_can_debug_init() != 0U)
    {
        app_can_debug_post_status(instance, CAN_STATUS_STARTED, 0U);
    }
    else
    {
        if (board_service_can_tx_mailboxes_are_full(instance) != 0U)
        {
            app_can_debug_post_status(instance,
                                      CAN_STATUS_TX_MAILBOX_FULL,
                                      0U);
        }
        else
        {
            app_can_debug_post_status(instance,
                                      CAN_STATUS_ERROR,
                                      board_service_can_take_error(instance));
        }
    }
}

void app_can_debug_task_entry(void *argument)
{
    app_can_debug_event_t event;

    (void)argument;

    for (;;)
    {
        if (xQueueReceive(s_event_queue, &event, portMAX_DELAY) == pdPASS)
        {
            app_can_debug_handle_event(&event);
        }
    }
}

BaseType_t app_can_debug_send_tx(const app_can_frame_msg_t *frame,
                                 TickType_t timeout_ticks)
{
    app_can_debug_event_t event = {0};

    configASSERT(frame != NULL);
    configASSERT(s_event_queue != NULL);

    if (frame->len > 8U)
    {
        return pdFAIL;
    }

    event.id = APP_CAN_DEBUG_EVENT_TX;
    event.ext_id = frame->ext_id;
    event.len = frame->len;

    for (uint8_t index = 0U; index < frame->len; index++)
    {
        event.data[index] = frame->data[index];
    }

    return xQueueSend(s_event_queue, &event, timeout_ticks);
}

static void app_can_debug_handle_tx_frame(const app_can_debug_event_t *event)
{
    uint8_t instance;

    if ((event == NULL) || (event->len > 8U))
    {
        return;
    }

    instance = board_service_can_debug_instance();

    if (board_service_can_tx_mailboxes_are_full(instance) != 0U)
    {
        app_can_debug_post_status(instance,
                                  CAN_STATUS_TX_MAILBOX_FULL,
                                  0U);
        return;
    }

    s_last_error[instance] = BOARD_SERVICE_CAN_ERROR_NONE;

    if (board_service_can_debug_write(event->ext_id,
                                      event->data,
                                      event->len) != 0U)
    {
        app_can_debug_post_status(instance, CAN_STATUS_TX_QUEUED, 0U);
    }
    else
    {
        if (board_service_can_tx_mailboxes_are_full(instance) != 0U)
        {
            app_can_debug_post_status(instance,
                                      CAN_STATUS_TX_MAILBOX_FULL,
                                      0U);
        }
        else
        {
            app_can_debug_post_status(instance,
                                      CAN_STATUS_ERROR,
                                      board_service_can_take_error(instance));
        }
    }
}

void app_can_debug_rx_byte_from_isr(uint8_t instance,
                                    uint32_t ext_id,
                                    const uint8_t *data,
                                    uint8_t len)
{
    app_can_debug_event_t event = {0};

    if ((board_service_can_uses_debug(instance) == 0U) ||
        (data == 0) ||
        (len > 8U))
    {
        return;
    }

    event.id = APP_CAN_DEBUG_EVENT_RX;
    event.instance = instance;
    event.ext_id = ext_id;
    event.len = len;

    for (uint8_t index = 0U; index < len; index++)
    {
        event.data[index] = data[index];
    }

    app_can_debug_send_event_from_isr(&event);
}

void app_can_debug_tx_complete_from_isr(uint8_t instance)
{
    app_can_debug_event_t event = {0};

    if (board_service_can_uses_debug(instance) == 0U)
    {
        return;
    }

    event.id = APP_CAN_DEBUG_EVENT_TX_COMPLETE;
    event.instance = instance;
    app_can_debug_send_event_from_isr(&event);
}

void app_can_debug_tx_abort_from_isr(uint8_t instance)
{
    app_can_debug_event_t event = {0};
    uint32_t error_code;

    if (board_service_can_uses_debug(instance) == 0U)
    {
        return;
    }

    error_code = board_service_can_take_error(instance);
    event.id = APP_CAN_DEBUG_EVENT_TX_ABORT;
    event.instance = instance;
    event.error_code = error_code;
    app_can_debug_send_event_from_isr(&event);
}

void app_can_debug_error_from_isr(uint8_t instance)
{
    app_can_debug_event_t event = {0};
    uint32_t error_code;

    if (board_service_can_uses_debug(instance) == 0U)
    {
        return;
    }

    error_code = board_service_can_take_error(instance);
    event.id = APP_CAN_DEBUG_EVENT_ERROR;
    event.instance = instance;
    event.error_code = error_code;
    app_can_debug_send_event_from_isr(&event);
}

static void app_can_debug_handle_event(const app_can_debug_event_t *event)
{
    if (event == NULL)
    {
        return;
    }

    if (event->id == APP_CAN_DEBUG_EVENT_TX)
    {
        app_can_debug_handle_tx_frame(event);
        return;
    }

    if (board_service_can_uses_debug(event->instance) == 0U)
    {
        return;
    }

    switch (event->id)
    {
        case APP_CAN_DEBUG_EVENT_RX:
            app_can_debug_post_rx_frame(event);
            break;

        case APP_CAN_DEBUG_EVENT_TX_COMPLETE:
            s_last_error[event->instance] = BOARD_SERVICE_CAN_ERROR_NONE;
            app_can_debug_post_status(event->instance, CAN_STATUS_TX_COMPLETE, 0U);
            break;

        case APP_CAN_DEBUG_EVENT_TX_ABORT:
            s_last_error[event->instance] = event->error_code;
            app_can_debug_post_status(event->instance,
                                      CAN_STATUS_TX_ABORTED,
                                      event->error_code);
            break;

        case APP_CAN_DEBUG_EVENT_ERROR:
            if ((app_can_debug_error_is_reportable(event->error_code) != 0U) &&
                (event->error_code != s_last_error[event->instance]))
            {
                s_last_error[event->instance] = event->error_code;
                app_can_debug_post_status(event->instance,
                                          CAN_STATUS_ERROR,
                                          event->error_code);
            }
            break;

        default:
            break;
    }
}

static void app_can_debug_post_status(uint8_t instance,
                                      app_can_status_event_t event,
                                      uint32_t error_code)
{
    app_msg_t msg = {0};

    msg.id = APP_MSG_CAN_STATUS;
    msg.payload.can_status.instance = instance;
    msg.payload.can_status.event = (uint8_t)event;
    msg.payload.can_status.error_code = error_code;
    (void)app_debug_send_message(&msg, 0U);
}

static void app_can_debug_post_rx_frame(const app_can_debug_event_t *event)
{
    app_msg_t msg = {0};

    msg.id = APP_MSG_CAN_DEBUG_RX;
    msg.payload.can_frame.ext_id = event->ext_id;
    msg.payload.can_frame.len = event->len;

    for (uint8_t index = 0U; index < event->len; index++)
    {
        msg.payload.can_frame.data[index] = event->data[index];
    }

    (void)app_debug_send_message(&msg, 0U);
}

static uint8_t app_can_debug_error_is_reportable(uint32_t error_code)
{
    return (uint8_t)((error_code & APP_CAN_DEBUG_REPORTABLE_ERROR_MASK) != 0U);
}

static void app_can_debug_send_event_from_isr(const app_can_debug_event_t *event)
{
    BaseType_t higher_priority_task_woken = pdFALSE;

    if ((event == NULL) || (s_event_queue == NULL))
    {
        return;
    }

    (void)xQueueSendFromISR(s_event_queue, event, &higher_priority_task_woken);
    portYIELD_FROM_ISR(higher_priority_task_woken);
}
