#include "emu/interrupt.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

static void test_create_destroy(void) {
    printf("Test: Create and destroy interrupt controller\n");

    emu_interrupt_controller_t *pic = emu_interrupt_controller_create();
    assert(pic != NULL);
    assert(pic->pending == 0);
    assert(pic->enabled == 0);
    assert(pic->cpu == NULL);

    emu_interrupt_controller_destroy(pic);

    printf("  PASS\n");
}

static void test_assert_clear_irq(void) {
    printf("Test: Assert and clear IRQ\n");

    emu_interrupt_controller_t *pic = emu_interrupt_controller_create();
    assert(pic != NULL);

    /* Assert IRQ 5 */
    emu_interrupt_controller_assert(pic, 5);
    assert(emu_interrupt_controller_is_pending(pic, 5) == true);
    assert(pic->pending == (1U << 5));

    /* Clear IRQ 5 */
    emu_interrupt_controller_clear(pic, 5);
    assert(emu_interrupt_controller_is_pending(pic, 5) == false);
    assert(pic->pending == 0);

    emu_interrupt_controller_destroy(pic);

    printf("  PASS\n");
}

static void test_multiple_irqs(void) {
    printf("Test: Multiple IRQs\n");

    emu_interrupt_controller_t *pic = emu_interrupt_controller_create();
    assert(pic != NULL);

    emu_interrupt_controller_assert(pic, 0);
    emu_interrupt_controller_assert(pic, 7);
    emu_interrupt_controller_assert(pic, 15);

    assert(emu_interrupt_controller_is_pending(pic, 0) == true);
    assert(emu_interrupt_controller_is_pending(pic, 7) == true);
    assert(emu_interrupt_controller_is_pending(pic, 15) == true);
    assert(emu_interrupt_controller_is_pending(pic, 3) == false);

    assert(pic->pending == ((1U << 0) | (1U << 7) | (1U << 15)));

    emu_interrupt_controller_destroy(pic);

    printf("  PASS\n");
}

static void test_enable_disable(void) {
    printf("Test: Enable and disable IRQs\n");

    emu_interrupt_controller_t *pic = emu_interrupt_controller_create();
    assert(pic != NULL);

    /* Enable IRQ 3 */
    emu_interrupt_controller_enable(pic, 3);
    assert(pic->enabled == (1U << 3));

    /* Disable IRQ 3 */
    emu_interrupt_controller_disable(pic, 3);
    assert(pic->enabled == 0);

    emu_interrupt_controller_destroy(pic);

    printf("  PASS\n");
}

static void test_has_pending(void) {
    printf("Test: Check if any enabled IRQ is pending\n");

    emu_interrupt_controller_t *pic = emu_interrupt_controller_create();
    assert(pic != NULL);

    /* Assert IRQ 5 but don't enable it */
    emu_interrupt_controller_assert(pic, 5);
    assert(emu_interrupt_controller_has_pending(pic) == false);

    /* Enable IRQ 5 */
    emu_interrupt_controller_enable(pic, 5);
    assert(emu_interrupt_controller_has_pending(pic) == true);

    /* Clear IRQ 5 */
    emu_interrupt_controller_clear(pic, 5);
    assert(emu_interrupt_controller_has_pending(pic) == false);

    emu_interrupt_controller_destroy(pic);

    printf("  PASS\n");
}

static void test_get_highest_priority(void) {
    printf("Test: Get highest priority IRQ\n");

    emu_interrupt_controller_t *pic = emu_interrupt_controller_create();
    assert(pic != NULL);

    /* No pending IRQs */
    int irq = emu_interrupt_controller_get_highest(pic);
    assert(irq == -1);

    /* Assert multiple IRQs and enable them */
    emu_interrupt_controller_assert(pic, 5);
    emu_interrupt_controller_assert(pic, 2);
    emu_interrupt_controller_assert(pic, 10);

    emu_interrupt_controller_enable(pic, 5);
    emu_interrupt_controller_enable(pic, 2);
    emu_interrupt_controller_enable(pic, 10);

    /* Lowest number = highest priority, should return 2 */
    irq = emu_interrupt_controller_get_highest(pic);
    assert(irq == 2);

    /* Clear IRQ 2, should return 5 */
    emu_interrupt_controller_clear(pic, 2);
    irq = emu_interrupt_controller_get_highest(pic);
    assert(irq == 5);

    emu_interrupt_controller_destroy(pic);

    printf("  PASS\n");
}

int main(void) {
    printf("Running interrupt controller tests\n\n");

    test_create_destroy();
    test_assert_clear_irq();
    test_multiple_irqs();
    test_enable_disable();
    test_has_pending();
    test_get_highest_priority();

    printf("\nAll tests passed!\n");
    return 0;
}
