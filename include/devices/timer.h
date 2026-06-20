#ifndef DEVICES_TIMER_H
#define DEVICES_TIMER_H

#include "emu/device.h"
#include <stdint.h>
#include <stdbool.h>

/* Timer register offsets */
#define TIMER_REG_CONTROL   0x00  /* Control register */
#define TIMER_REG_STATUS    0x04  /* Status register */
#define TIMER_REG_COUNTER   0x08  /* Current counter value */
#define TIMER_REG_COMPARE   0x0C  /* Compare value for interrupts */
#define TIMER_REG_PRESCALER 0x10  /* Prescaler divider */

/* Control register bits */
#define TIMER_CONTROL_ENABLE    (1 << 0)  /* Enable timer */
#define TIMER_CONTROL_IRQ_EN    (1 << 1)  /* Enable interrupt on compare match */
#define TIMER_CONTROL_AUTO_RST  (1 << 2)  /* Auto-reset on compare match */
#define TIMER_CONTROL_ONE_SHOT  (1 << 3)  /* One-shot mode (stop after match) */

/* Status register bits */
#define TIMER_STATUS_RUNNING    (1 << 0)  /* Timer is running */
#define TIMER_STATUS_MATCH      (1 << 1)  /* Compare match occurred */
#define TIMER_STATUS_OVERFLOW   (1 << 2)  /* Counter overflow */

/* Timer device state */
typedef struct {
    /* Registers */
    uint32_t control;
    uint32_t counter;
    uint32_t compare;
    uint32_t prescaler;

    /* Internal state */
    uint32_t prescaler_count;
    bool irq_pending;
} timer_state_t;

/* Create a timer device */
emu_device_t* timer_create(void);

/* Check if interrupt is pending */
bool timer_has_interrupt(emu_device_t *dev);

/* Clear interrupt */
void timer_clear_interrupt(emu_device_t *dev);

#endif
