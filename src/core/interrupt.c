#include "emu/interrupt.h"
#include <stdlib.h>
#include <string.h>

emu_interrupt_controller_t* emu_interrupt_controller_create(void) {
    emu_interrupt_controller_t *pic = malloc(sizeof(emu_interrupt_controller_t));
    if (!pic) {
        return NULL;
    }

    pic->pending = 0;
    pic->enabled = 0;
    pic->cpu = NULL;

    return pic;
}

void emu_interrupt_controller_destroy(emu_interrupt_controller_t *pic) {
    free(pic);
}

void emu_interrupt_controller_assert(emu_interrupt_controller_t *pic, int irq) {
    if (!pic || irq < 0 || irq >= 32) {
        return;
    }

    pic->pending |= (1U << irq);
}

void emu_interrupt_controller_clear(emu_interrupt_controller_t *pic, int irq) {
    if (!pic || irq < 0 || irq >= 32) {
        return;
    }

    pic->pending &= ~(1U << irq);
}

bool emu_interrupt_controller_is_pending(emu_interrupt_controller_t *pic, int irq) {
    if (!pic || irq < 0 || irq >= 32) {
        return false;
    }

    return (pic->pending & (1U << irq)) != 0;
}

void emu_interrupt_controller_enable(emu_interrupt_controller_t *pic, int irq) {
    if (!pic || irq < 0 || irq >= 32) {
        return;
    }

    pic->enabled |= (1U << irq);
}

void emu_interrupt_controller_disable(emu_interrupt_controller_t *pic, int irq) {
    if (!pic || irq < 0 || irq >= 32) {
        return;
    }

    pic->enabled &= ~(1U << irq);
}

bool emu_interrupt_controller_has_pending(emu_interrupt_controller_t *pic) {
    if (!pic) {
        return false;
    }

    return (pic->pending & pic->enabled) != 0;
}

int emu_interrupt_controller_get_highest(emu_interrupt_controller_t *pic) {
    if (!pic) {
        return -1;
    }

    uint32_t active = pic->pending & pic->enabled;
    if (active == 0) {
        return -1;
    }

    /* Find lowest set bit (highest priority) */
    for (int i = 0; i < 32; i++) {
        if (active & (1U << i)) {
            return i;
        }
    }

    return -1;
}
