#ifndef DEVICES_UART_H
#define DEVICES_UART_H

#include "emu/device.h"
#include <stdint.h>
#include <stdbool.h>

/* UART register offsets */
#define UART_REG_DATA       0x00  /* Data register (RX/TX) */
#define UART_REG_STATUS     0x04  /* Status register */
#define UART_REG_CONTROL    0x08  /* Control register */
#define UART_REG_DIVISOR    0x0C  /* Baud rate divisor */

/* Status register bits */
#define UART_STATUS_TX_READY   (1 << 0)  /* Transmit buffer empty */
#define UART_STATUS_RX_READY   (1 << 1)  /* Receive data available */
#define UART_STATUS_TX_EMPTY   (1 << 2)  /* Transmit shift register empty */
#define UART_STATUS_RX_FULL    (1 << 3)  /* Receive buffer full */

/* Control register bits */
#define UART_CONTROL_TX_ENABLE (1 << 0)  /* Enable transmitter */
#define UART_CONTROL_RX_ENABLE (1 << 1)  /* Enable receiver */
#define UART_CONTROL_TX_IRQ_EN (1 << 2)  /* Enable TX interrupt */
#define UART_CONTROL_RX_IRQ_EN (1 << 3)  /* Enable RX interrupt */

/* UART configuration */
#define UART_FIFO_SIZE 16

/* UART device state */
typedef struct {
    /* Registers */
    uint32_t control;
    uint32_t divisor;

    /* FIFOs */
    uint8_t tx_fifo[UART_FIFO_SIZE];
    uint8_t rx_fifo[UART_FIFO_SIZE];
    int tx_head, tx_tail;
    int rx_head, rx_tail;

    /* Interrupt state */
    bool tx_irq_pending;
    bool rx_irq_pending;

    /* Callback for TX data (output to host) */
    void (*output_fn)(void *ctx, uint8_t data);
    void *output_ctx;
} uart_state_t;

/* Create a UART device */
emu_device_t* uart_create(void);

/* Set output callback for transmitted data */
void uart_set_output_callback(emu_device_t *dev, void (*fn)(void *, uint8_t), void *ctx);

/* Inject received data (input from host) */
void uart_receive_data(emu_device_t *dev, uint8_t data);

/* Check if interrupts are pending */
bool uart_has_interrupt(emu_device_t *dev);

#endif
