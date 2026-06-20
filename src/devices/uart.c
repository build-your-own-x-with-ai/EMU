#include "devices/uart.h"
#include "emu/device.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static uint32_t uart_read(emu_device_t *dev, uint64_t offset, int size) {
    uart_state_t *uart = (uart_state_t *)dev->priv;

    if (size != 4) {
        return 0;  /* Only support 32-bit reads */
    }

    switch (offset) {
        case UART_REG_DATA: {
            /* Read from RX FIFO */
            if (uart->rx_head != uart->rx_tail) {
                uint8_t data = uart->rx_fifo[uart->rx_tail];
                uart->rx_tail = (uart->rx_tail + 1) % UART_FIFO_SIZE;

                /* Clear RX ready interrupt if FIFO empty */
                if (uart->rx_head == uart->rx_tail) {
                    uart->rx_irq_pending = false;
                }

                return data;
            }
            return 0;
        }

        case UART_REG_STATUS: {
            uint32_t status = 0;

            /* TX ready if FIFO not full */
            int tx_next = (uart->tx_head + 1) % UART_FIFO_SIZE;
            if (tx_next != uart->tx_tail) {
                status |= UART_STATUS_TX_READY;
            }

            /* TX empty if FIFO empty */
            if (uart->tx_head == uart->tx_tail) {
                status |= UART_STATUS_TX_EMPTY;
            }

            /* RX ready if FIFO not empty */
            if (uart->rx_head != uart->rx_tail) {
                status |= UART_STATUS_RX_READY;
            }

            /* RX full if FIFO full */
            int rx_next = (uart->rx_head + 1) % UART_FIFO_SIZE;
            if (rx_next == uart->rx_tail) {
                status |= UART_STATUS_RX_FULL;
            }

            return status;
        }

        case UART_REG_CONTROL:
            return uart->control;

        case UART_REG_DIVISOR:
            return uart->divisor;

        default:
            return 0;
    }
}

static void uart_write(emu_device_t *dev, uint64_t offset, uint32_t value, int size) {
    uart_state_t *uart = (uart_state_t *)dev->priv;

    if (size != 4) {
        return;  /* Only support 32-bit writes */
    }

    switch (offset) {
        case UART_REG_DATA: {
            /* Write to TX FIFO */
            if (uart->control & UART_CONTROL_TX_ENABLE) {
                int tx_next = (uart->tx_head + 1) % UART_FIFO_SIZE;
                if (tx_next != uart->tx_tail) {
                    uart->tx_fifo[uart->tx_head] = value & 0xFF;
                    uart->tx_head = tx_next;

                    /* Trigger TX interrupt if enabled */
                    if (uart->control & UART_CONTROL_TX_IRQ_EN) {
                        uart->tx_irq_pending = true;
                    }

                    /* Immediately output if callback is set */
                    if (uart->output_fn) {
                        uart->output_fn(uart->output_ctx, value & 0xFF);
                    }
                }
            }
            break;
        }

        case UART_REG_STATUS:
            /* Status register is read-only */
            break;

        case UART_REG_CONTROL:
            uart->control = value & 0x0F;  /* Only 4 bits used */
            break;

        case UART_REG_DIVISOR:
            uart->divisor = value;
            break;

        default:
            break;
    }
}

static void uart_tick(emu_device_t *dev, uint32_t cycles) {
    uart_state_t *uart = (uart_state_t *)dev->priv;

    /* Process TX FIFO - transmit one byte per tick if enabled */
    if ((uart->control & UART_CONTROL_TX_ENABLE) &&
        (uart->tx_head != uart->tx_tail)) {

        uint8_t data = uart->tx_fifo[uart->tx_tail];
        uart->tx_tail = (uart->tx_tail + 1) % UART_FIFO_SIZE;

        /* Output data if callback is set */
        if (uart->output_fn) {
            uart->output_fn(uart->output_ctx, data);
        }

        /* Trigger TX ready interrupt if enabled and FIFO has space */
        if (uart->control & UART_CONTROL_TX_IRQ_EN) {
            int tx_next = (uart->tx_head + 1) % UART_FIFO_SIZE;
            if (tx_next != uart->tx_tail) {
                uart->tx_irq_pending = true;
            }
        }
    }

    (void)cycles;  /* Currently not using cycle-accurate timing */
}

emu_device_t* uart_create(void) {
    emu_device_t *dev = malloc(sizeof(emu_device_t));
    if (!dev) {
        return NULL;
    }

    uart_state_t *uart = malloc(sizeof(uart_state_t));
    if (!uart) {
        free(dev);
        return NULL;
    }

    /* Initialize UART state */
    memset(uart, 0, sizeof(uart_state_t));
    uart->control = UART_CONTROL_TX_ENABLE | UART_CONTROL_RX_ENABLE;
    uart->divisor = 115200;  /* Default baud rate divisor */

    /* Initialize device */
    dev->name = "uart";
    dev->read = uart_read;
    dev->write = uart_write;
    dev->tick = uart_tick;
    dev->priv = uart;

    return dev;
}

void uart_set_output_callback(emu_device_t *dev, void (*fn)(void *, uint8_t), void *ctx) {
    if (!dev || !dev->priv) {
        return;
    }

    uart_state_t *uart = (uart_state_t *)dev->priv;
    uart->output_fn = fn;
    uart->output_ctx = ctx;
}

void uart_receive_data(emu_device_t *dev, uint8_t data) {
    if (!dev || !dev->priv) {
        return;
    }

    uart_state_t *uart = (uart_state_t *)dev->priv;

    /* Only receive if RX is enabled */
    if (!(uart->control & UART_CONTROL_RX_ENABLE)) {
        return;
    }

    /* Add to RX FIFO if not full */
    int rx_next = (uart->rx_head + 1) % UART_FIFO_SIZE;
    if (rx_next != uart->rx_tail) {
        uart->rx_fifo[uart->rx_head] = data;
        uart->rx_head = rx_next;

        /* Trigger RX interrupt if enabled */
        if (uart->control & UART_CONTROL_RX_IRQ_EN) {
            uart->rx_irq_pending = true;
        }
    }
}

bool uart_has_interrupt(emu_device_t *dev) {
    if (!dev || !dev->priv) {
        return false;
    }

    uart_state_t *uart = (uart_state_t *)dev->priv;
    return uart->tx_irq_pending || uart->rx_irq_pending;
}
