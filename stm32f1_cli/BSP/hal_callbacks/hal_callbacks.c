#include "hal_callbacks.h"

#include "main.h"

#include "app_can_debug.h"
#include "app_debug.h"
#include "app_gps.h"
#include "board_devices.h"
#include "board_service.h"
#include "can_port.h"
#include "i2c_port.h"
#include "slave_link_port.h"
#include "spi_port.h"
#include "uart_port.h"

static uint8_t s_uart_rx_byte[BOARD_UART_INSTANCE_MAX + 1U];

static uint8_t *hal_callbacks_uart_rx_byte_buffer(uint8_t instance);
#if BOARD_HAS_ANY_CAN
static uint8_t hal_callbacks_can_debug_instance(CAN_HandleTypeDef *hcan);
#endif

void hal_callbacks_init(void)
{
    uint8_t instance;

    for (instance = 1U; instance <= BOARD_UART_INSTANCE_MAX; instance++)
    {
        if (board_devices_get_uart(instance) != 0)
        {
            (void)uart_port_start_receive_it(instance,
                                             &s_uart_rx_byte[instance],
                                             1U);
        }
    }

    (void)board_service_slave_link_start_rx();
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    uint8_t instance;
    uint8_t *rx_byte;

    if (huart == NULL)
    {
        return;
    }

    instance = uart_port_instance_from_handle(huart);
    rx_byte = hal_callbacks_uart_rx_byte_buffer(instance);

    if (rx_byte == NULL)
    {
        return;
    }

    if (board_service_console_uses_uart(instance) != 0U)
    {
        app_debug_rx_byte_from_isr(*rx_byte);
    }

    if (board_service_slave_link_uses_uart(instance) != 0U)
    {
        slave_link_port_uart_rx_byte_from_isr(*rx_byte);
    }

    if (board_service_gps_uses_uart(instance) != 0U)
    {
        app_gps_rx_byte_from_isr(*rx_byte);
    }

    (void)uart_port_start_receive_it(instance, rx_byte, 1U);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    uint8_t instance;
    uint8_t *rx_byte;

    if (huart == NULL)
    {
        return;
    }

    instance = uart_port_instance_from_handle(huart);
    rx_byte = hal_callbacks_uart_rx_byte_buffer(instance);

    if (rx_byte != NULL)
    {
        (void)uart_port_start_receive_it(instance, rx_byte, 1U);
    }
}

static uint8_t *hal_callbacks_uart_rx_byte_buffer(uint8_t instance)
{
    if ((instance == 0U) ||
        (instance > BOARD_UART_INSTANCE_MAX) ||
        (board_devices_get_uart(instance) == 0))
    {
        return NULL;
    }

    return &s_uart_rx_byte[instance];
}

#if BOARD_HAS_ANY_CAN
void HAL_CAN_TxMailbox0CompleteCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_tx_complete_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_TxMailbox1CompleteCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_tx_complete_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_TxMailbox2CompleteCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_tx_complete_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_TxMailbox0AbortCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_tx_abort_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_TxMailbox1AbortCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_tx_abort_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_TxMailbox2AbortCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_tx_abort_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
    uint8_t instance = hal_callbacks_can_debug_instance(hcan);
    uint32_t ext_id;
    uint8_t data[8];
    uint8_t len;

    if (instance == 0U)
    {
        return;
    }

    if (can_port_read_rx_fifo0(hcan, &ext_id, data, &len) != 0U)
    {
        app_can_debug_rx_byte_from_isr(instance, ext_id, data, len);
    }
}

void HAL_CAN_RxFifo0FullCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_error_from_isr(hal_callbacks_can_debug_instance(hcan));
}

void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *hcan)
{
    app_can_debug_error_from_isr(hal_callbacks_can_debug_instance(hcan));
}

static uint8_t hal_callbacks_can_debug_instance(CAN_HandleTypeDef *hcan)
{
    uint8_t instance;

    if (hcan == NULL)
    {
        return 0U;
    }

    instance = can_port_instance_from_handle(hcan);

    if (board_service_can_uses_debug(instance) == 0U)
    {
        return 0U;
    }

    return instance;
}
#endif

#if BOARD_HAS_ANY_SPI
void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi)
{
    uint8_t instance;

    if (hspi == NULL)
    {
        return;
    }

    instance = spi_port_instance_from_handle(hspi);

    if (board_service_slave_link_uses_spi(instance) != 0U)
    {
        slave_link_port_spi_slave_transfer_complete_from_isr(instance);
    }
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi)
{
    uint8_t instance;

    if (hspi == NULL)
    {
        return;
    }

    instance = spi_port_instance_from_handle(hspi);

    if (board_service_slave_link_uses_spi(instance) != 0U)
    {
        slave_link_port_spi_slave_error_from_isr(instance);
    }
}
#endif

#if BOARD_HAS_ANY_I2C
void HAL_I2C_AddrCallback(I2C_HandleTypeDef *hi2c,
                          uint8_t transfer_direction,
                          uint16_t addr_match_code)
{
    uint8_t instance;

    (void)addr_match_code;

    if (hi2c == NULL)
    {
        return;
    }

    instance = i2c_port_instance_from_handle(hi2c);

    if (board_service_slave_link_uses_i2c(instance) != 0U)
    {
        slave_link_port_i2c_slave_addr_from_isr(instance, transfer_direction);
    }
}

void HAL_I2C_SlaveRxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    uint8_t instance;

    if (hi2c == NULL)
    {
        return;
    }

    instance = i2c_port_instance_from_handle(hi2c);

    if (board_service_slave_link_uses_i2c(instance) != 0U)
    {
        slave_link_port_i2c_slave_rx_complete_from_isr(instance);
    }
}

void HAL_I2C_SlaveTxCpltCallback(I2C_HandleTypeDef *hi2c)
{
    uint8_t instance;

    if (hi2c == NULL)
    {
        return;
    }

    instance = i2c_port_instance_from_handle(hi2c);

    if (board_service_slave_link_uses_i2c(instance) != 0U)
    {
        slave_link_port_i2c_slave_tx_complete_from_isr(instance);
    }
}

void HAL_I2C_ErrorCallback(I2C_HandleTypeDef *hi2c)
{
    uint8_t instance;

    if (hi2c == NULL)
    {
        return;
    }

    instance = i2c_port_instance_from_handle(hi2c);

    if (board_service_slave_link_uses_i2c(instance) != 0U)
    {
        slave_link_port_i2c_slave_error_from_isr(instance);
    }
}
#endif
