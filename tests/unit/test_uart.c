#include "devices/uart.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>

static uint8_t output_buffer[256];
static int output_count = 0;

static void uart_output_callback(void *ctx, uint8_t data) {
    (void)ctx;
    if (output_count < 256) {
        output_buffer[output_count++] = data;
    }
}

static void test_uart_create(void) {
    printf("Test: Create and destroy UART\n");

    emu_device_t *uart = uart_create();
    assert(uart != NULL);
    assert(uart->priv != NULL);

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_status(void) {
    printf("Test: UART status register\n");

    emu_device_t *uart = uart_create();
    assert(uart != NULL);

    /* Initial status: TX ready and empty, RX not ready */
    uint32_t status = uart->read(uart, UART_REG_STATUS, 4);
    assert(status & UART_STATUS_TX_READY);
    assert(status & UART_STATUS_TX_EMPTY);
    assert(!(status & UART_STATUS_RX_READY));

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_transmit(void) {
    printf("Test: UART transmit\n");

    emu_device_t *uart = uart_create();
    output_count = 0;
    memset(output_buffer, 0, sizeof(output_buffer));

    uart_set_output_callback(uart, uart_output_callback, NULL);

    /* Write data to TX register */
    uart->write(uart, UART_REG_DATA, 'H', 4);
    uart->write(uart, UART_REG_DATA, 'i', 4);

    /* Data should be immediately output */
    assert(output_count == 2);
    assert(output_buffer[0] == 'H');
    assert(output_buffer[1] == 'i');

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_receive(void) {
    printf("Test: UART receive\n");

    emu_device_t *uart = uart_create();

    /* Inject received data */
    uart_receive_data(uart, 'A');
    uart_receive_data(uart, 'B');

    /* RX should be ready */
    uint32_t status = uart->read(uart, UART_REG_STATUS, 4);
    assert(status & UART_STATUS_RX_READY);

    /* Read received data */
    uint32_t data1 = uart->read(uart, UART_REG_DATA, 4);
    assert(data1 == 'A');

    uint32_t data2 = uart->read(uart, UART_REG_DATA, 4);
    assert(data2 == 'B');

    /* RX should no longer be ready */
    status = uart->read(uart, UART_REG_STATUS, 4);
    assert(!(status & UART_STATUS_RX_READY));

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_fifo_full(void) {
    printf("Test: UART FIFO full condition\n");

    emu_device_t *uart = uart_create();

    /* Fill RX FIFO - ring buffer can hold FIFO_SIZE-1 items */
    for (int i = 0; i < UART_FIFO_SIZE - 2; i++) {
        uart_receive_data(uart, 'X');
    }

    /* Should not be full yet */
    uint32_t status = uart->read(uart, UART_REG_STATUS, 4);
    assert(!(status & UART_STATUS_RX_FULL));

    /* One more should make it full */
    uart_receive_data(uart, 'Y');
    status = uart->read(uart, UART_REG_STATUS, 4);
    assert(status & UART_STATUS_RX_FULL);

    /* Try to add one more - should be dropped */
    uart_receive_data(uart, 'Z');

    /* Read all data */
    int count = 0;
    while (status & UART_STATUS_RX_READY) {
        uart->read(uart, UART_REG_DATA, 4);
        status = uart->read(uart, UART_REG_STATUS, 4);
        count++;
    }

    /* Should have read exactly FIFO_SIZE-1 items */
    assert(count == UART_FIFO_SIZE - 1);

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_control(void) {
    printf("Test: UART control register\n");

    emu_device_t *uart = uart_create();

    /* Read initial control value */
    uint32_t control = uart->read(uart, UART_REG_CONTROL, 4);
    assert(control & UART_CONTROL_TX_ENABLE);
    assert(control & UART_CONTROL_RX_ENABLE);

    /* Disable TX and enable interrupts */
    uart->write(uart, UART_REG_CONTROL,
                UART_CONTROL_RX_ENABLE | UART_CONTROL_RX_IRQ_EN, 4);

    control = uart->read(uart, UART_REG_CONTROL, 4);
    assert(!(control & UART_CONTROL_TX_ENABLE));
    assert(control & UART_CONTROL_RX_ENABLE);
    assert(control & UART_CONTROL_RX_IRQ_EN);

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_interrupt(void) {
    printf("Test: UART interrupt generation\n");

    emu_device_t *uart = uart_create();

    /* Enable RX interrupt */
    uart->write(uart, UART_REG_CONTROL,
                UART_CONTROL_TX_ENABLE | UART_CONTROL_RX_ENABLE | UART_CONTROL_RX_IRQ_EN, 4);

    /* No interrupt initially */
    assert(!uart_has_interrupt(uart));

    /* Receive data should trigger interrupt */
    uart_receive_data(uart, 'Z');
    assert(uart_has_interrupt(uart));

    /* Reading data should clear interrupt */
    uart->read(uart, UART_REG_DATA, 4);
    assert(!uart_has_interrupt(uart));

    emu_device_destroy(uart);

    printf("  PASS\n");
}

static void test_uart_divisor(void) {
    printf("Test: UART baud rate divisor\n");

    emu_device_t *uart = uart_create();

    /* Default divisor */
    uint32_t divisor = uart->read(uart, UART_REG_DIVISOR, 4);
    assert(divisor == 115200);

    /* Set new divisor */
    uart->write(uart, UART_REG_DIVISOR, 9600, 4);
    divisor = uart->read(uart, UART_REG_DIVISOR, 4);
    assert(divisor == 9600);

    emu_device_destroy(uart);

    printf("  PASS\n");
}

int main(void) {
    printf("Running UART device tests\n\n");

    test_uart_create();
    test_uart_status();
    test_uart_transmit();
    test_uart_receive();
    test_uart_fifo_full();
    test_uart_control();
    test_uart_interrupt();
    test_uart_divisor();

    printf("\nAll tests passed!\n");
    return 0;
}
