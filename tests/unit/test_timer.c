#include "devices/timer.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>

static void test_timer_create(void) {
    printf("Test: Create and destroy timer\n");

    emu_device_t *timer = timer_create();
    assert(timer != NULL);
    assert(timer->priv != NULL);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_initial_state(void) {
    printf("Test: Timer initial state\n");

    emu_device_t *timer = timer_create();

    /* Initial control: disabled */
    uint32_t control = timer->read(timer, TIMER_REG_CONTROL, 4);
    assert(control == 0);

    /* Initial counter: 0 */
    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 0);

    /* Initial status: not running */
    uint32_t status = timer->read(timer, TIMER_REG_STATUS, 4);
    assert(!(status & TIMER_STATUS_RUNNING));

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_enable(void) {
    printf("Test: Timer enable/disable\n");

    emu_device_t *timer = timer_create();

    /* Enable timer */
    timer->write(timer, TIMER_REG_CONTROL, TIMER_CONTROL_ENABLE, 4);

    uint32_t status = timer->read(timer, TIMER_REG_STATUS, 4);
    assert(status & TIMER_STATUS_RUNNING);

    /* Disable timer */
    timer->write(timer, TIMER_REG_CONTROL, 0, 4);

    status = timer->read(timer, TIMER_REG_STATUS, 4);
    assert(!(status & TIMER_STATUS_RUNNING));

    /* Counter should reset when disabled */
    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 0);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_counting(void) {
    printf("Test: Timer counting\n");

    emu_device_t *timer = timer_create();

    /* Set prescaler to 1 (count every cycle) */
    timer->write(timer, TIMER_REG_PRESCALER, 1, 4);

    /* Enable timer */
    timer->write(timer, TIMER_REG_CONTROL, TIMER_CONTROL_ENABLE, 4);

    /* Tick 10 cycles */
    timer->tick(timer, 10);

    /* Counter should be 10 */
    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 10);

    /* Tick 5 more cycles */
    timer->tick(timer, 5);

    counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 15);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_prescaler(void) {
    printf("Test: Timer prescaler\n");

    emu_device_t *timer = timer_create();

    /* Set prescaler to 4 (count every 4 cycles) */
    timer->write(timer, TIMER_REG_PRESCALER, 4, 4);

    /* Enable timer */
    timer->write(timer, TIMER_REG_CONTROL, TIMER_CONTROL_ENABLE, 4);

    /* Tick 10 cycles */
    timer->tick(timer, 10);

    /* Counter should be 2 (10 / 4 = 2, with 2 remainder) */
    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 2);

    /* Tick 6 more cycles (total 16) */
    timer->tick(timer, 6);

    /* Counter should be 4 (16 / 4 = 4) */
    counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 4);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_compare_match(void) {
    printf("Test: Timer compare match\n");

    emu_device_t *timer = timer_create();

    /* Set compare value to 5 */
    timer->write(timer, TIMER_REG_COMPARE, 5, 4);

    /* Enable timer with interrupt */
    timer->write(timer, TIMER_REG_CONTROL,
                 TIMER_CONTROL_ENABLE | TIMER_CONTROL_IRQ_EN, 4);

    /* No interrupt initially */
    assert(!timer_has_interrupt(timer));

    /* Tick to reach compare value */
    timer->tick(timer, 5);

    /* Interrupt should be pending */
    assert(timer_has_interrupt(timer));

    /* Status should show match */
    uint32_t status = timer->read(timer, TIMER_REG_STATUS, 4);
    assert(status & TIMER_STATUS_MATCH);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_auto_reset(void) {
    printf("Test: Timer auto-reset on compare match\n");

    emu_device_t *timer = timer_create();

    /* Set compare value to 10 */
    timer->write(timer, TIMER_REG_COMPARE, 10, 4);

    /* Enable timer with auto-reset */
    timer->write(timer, TIMER_REG_CONTROL,
                 TIMER_CONTROL_ENABLE | TIMER_CONTROL_AUTO_RST, 4);

    /* Tick to reach compare value */
    timer->tick(timer, 10);

    /* Counter should reset to 0 */
    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 0);

    /* Tick again */
    timer->tick(timer, 5);

    /* Counter should be 5 */
    counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 5);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_one_shot(void) {
    printf("Test: Timer one-shot mode\n");

    emu_device_t *timer = timer_create();

    /* Set compare value to 5 */
    timer->write(timer, TIMER_REG_COMPARE, 5, 4);

    /* Enable timer in one-shot mode */
    timer->write(timer, TIMER_REG_CONTROL,
                 TIMER_CONTROL_ENABLE | TIMER_CONTROL_ONE_SHOT, 4);

    /* Tick to reach compare value */
    timer->tick(timer, 5);

    /* Timer should stop (disabled) */
    uint32_t control = timer->read(timer, TIMER_REG_CONTROL, 4);
    assert(!(control & TIMER_CONTROL_ENABLE));

    /* Status should show not running */
    uint32_t status = timer->read(timer, TIMER_REG_STATUS, 4);
    assert(!(status & TIMER_STATUS_RUNNING));

    /* Counter should be at compare value */
    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 5);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_clear_interrupt(void) {
    printf("Test: Timer interrupt clearing\n");

    emu_device_t *timer = timer_create();

    /* Set compare value to 5 */
    timer->write(timer, TIMER_REG_COMPARE, 5, 4);

    /* Enable timer with interrupt */
    timer->write(timer, TIMER_REG_CONTROL,
                 TIMER_CONTROL_ENABLE | TIMER_CONTROL_IRQ_EN, 4);

    /* Tick to generate interrupt */
    timer->tick(timer, 5);

    assert(timer_has_interrupt(timer));

    /* Clear interrupt by writing to status */
    timer->write(timer, TIMER_REG_STATUS, TIMER_STATUS_MATCH, 4);

    assert(!timer_has_interrupt(timer));

    emu_device_destroy(timer);

    printf("  PASS\n");
}

static void test_timer_manual_counter(void) {
    printf("Test: Timer manual counter set\n");

    emu_device_t *timer = timer_create();

    /* Set counter manually */
    timer->write(timer, TIMER_REG_COUNTER, 100, 4);

    uint32_t counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 100);

    /* Enable and tick */
    timer->write(timer, TIMER_REG_CONTROL, TIMER_CONTROL_ENABLE, 4);
    timer->tick(timer, 5);

    /* Counter should be 105 */
    counter = timer->read(timer, TIMER_REG_COUNTER, 4);
    assert(counter == 105);

    emu_device_destroy(timer);

    printf("  PASS\n");
}

int main(void) {
    printf("Running timer device tests\n\n");

    test_timer_create();
    test_timer_initial_state();
    test_timer_enable();
    test_timer_counting();
    test_timer_prescaler();
    test_timer_compare_match();
    test_timer_auto_reset();
    test_timer_one_shot();
    test_timer_clear_interrupt();
    test_timer_manual_counter();

    printf("\nAll tests passed!\n");
    return 0;
}
