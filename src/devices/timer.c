#include "devices/timer.h"
#include "emu/device.h"
#include <stdlib.h>
#include <string.h>

static uint32_t timer_read(emu_device_t *dev, uint64_t offset, int size) {
    timer_state_t *timer = (timer_state_t *)dev->priv;

    if (size != 4) {
        return 0;  /* Only support 32-bit reads */
    }

    switch (offset) {
        case TIMER_REG_CONTROL:
            return timer->control;

        case TIMER_REG_STATUS: {
            uint32_t status = 0;

            /* Running if enabled */
            if (timer->control & TIMER_CONTROL_ENABLE) {
                status |= TIMER_STATUS_RUNNING;
            }

            /* Match flag if interrupt is pending */
            if (timer->irq_pending) {
                status |= TIMER_STATUS_MATCH;
            }

            /* Overflow if counter wrapped */
            if (timer->counter == 0xFFFFFFFF) {
                status |= TIMER_STATUS_OVERFLOW;
            }

            return status;
        }

        case TIMER_REG_COUNTER:
            return timer->counter;

        case TIMER_REG_COMPARE:
            return timer->compare;

        case TIMER_REG_PRESCALER:
            return timer->prescaler;

        default:
            return 0;
    }
}

static void timer_write(emu_device_t *dev, uint64_t offset, uint32_t value, int size) {
    timer_state_t *timer = (timer_state_t *)dev->priv;

    if (size != 4) {
        return;  /* Only support 32-bit writes */
    }

    switch (offset) {
        case TIMER_REG_CONTROL:
            timer->control = value & 0x0F;  /* Only 4 bits used */

            /* Reset counter if disabled */
            if (!(timer->control & TIMER_CONTROL_ENABLE)) {
                timer->counter = 0;
                timer->prescaler_count = 0;
            }
            break;

        case TIMER_REG_STATUS:
            /* Writing to status clears interrupt flag */
            if (value & TIMER_STATUS_MATCH) {
                timer->irq_pending = false;
            }
            break;

        case TIMER_REG_COUNTER:
            /* Allow software to set counter value */
            timer->counter = value;
            break;

        case TIMER_REG_COMPARE:
            timer->compare = value;
            break;

        case TIMER_REG_PRESCALER:
            timer->prescaler = value;
            break;

        default:
            break;
    }
}

static void timer_tick(emu_device_t *dev, uint32_t cycles) {
    timer_state_t *timer = (timer_state_t *)dev->priv;

    /* Only tick if enabled */
    if (!(timer->control & TIMER_CONTROL_ENABLE)) {
        return;
    }

    /* Apply prescaler */
    uint32_t prescaler = (timer->prescaler == 0) ? 1 : timer->prescaler;

    for (uint32_t i = 0; i < cycles; i++) {
        timer->prescaler_count++;

        if (timer->prescaler_count >= prescaler) {
            timer->prescaler_count = 0;

            /* Increment counter */
            uint32_t old_counter = timer->counter;
            timer->counter++;

            /* Check for overflow */
            if (timer->counter < old_counter) {
                /* Counter wrapped around */
                timer->counter = 0;
            }

            /* Check for compare match */
            if (timer->counter == timer->compare) {
                /* Trigger interrupt if enabled */
                if (timer->control & TIMER_CONTROL_IRQ_EN) {
                    timer->irq_pending = true;
                }

                /* Auto-reset if enabled */
                if (timer->control & TIMER_CONTROL_AUTO_RST) {
                    timer->counter = 0;
                }

                /* One-shot mode: stop timer */
                if (timer->control & TIMER_CONTROL_ONE_SHOT) {
                    timer->control &= ~TIMER_CONTROL_ENABLE;
                }
            }
        }
    }
}

emu_device_t* timer_create(void) {
    emu_device_t *dev = malloc(sizeof(emu_device_t));
    if (!dev) {
        return NULL;
    }

    timer_state_t *timer = malloc(sizeof(timer_state_t));
    if (!timer) {
        free(dev);
        return NULL;
    }

    /* Initialize timer state */
    memset(timer, 0, sizeof(timer_state_t));
    timer->control = 0;
    timer->prescaler = 1;  /* Default prescaler */
    timer->compare = 0xFFFFFFFF;  /* Max value, no interrupt by default */

    /* Initialize device */
    dev->name = "timer";
    dev->read = timer_read;
    dev->write = timer_write;
    dev->tick = timer_tick;
    dev->priv = timer;

    return dev;
}

bool timer_has_interrupt(emu_device_t *dev) {
    if (!dev || !dev->priv) {
        return false;
    }

    timer_state_t *timer = (timer_state_t *)dev->priv;
    return timer->irq_pending;
}

void timer_clear_interrupt(emu_device_t *dev) {
    if (!dev || !dev->priv) {
        return;
    }

    timer_state_t *timer = (timer_state_t *)dev->priv;
    timer->irq_pending = false;
}
