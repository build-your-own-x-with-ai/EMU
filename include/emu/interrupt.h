#ifndef EMU_INTERRUPT_H
#define EMU_INTERRUPT_H

#include <stdint.h>
#include <stdbool.h>

typedef struct emu_cpu emu_cpu_t;

typedef struct emu_interrupt_controller {
    uint32_t pending;
    uint32_t enabled;
    emu_cpu_t *cpu;
} emu_interrupt_controller_t;

emu_interrupt_controller_t* emu_interrupt_controller_create(void);
void emu_interrupt_controller_destroy(emu_interrupt_controller_t *pic);

void emu_interrupt_controller_assert(emu_interrupt_controller_t *pic, int irq);
void emu_interrupt_controller_clear(emu_interrupt_controller_t *pic, int irq);
bool emu_interrupt_controller_is_pending(emu_interrupt_controller_t *pic, int irq);

void emu_interrupt_controller_enable(emu_interrupt_controller_t *pic, int irq);
void emu_interrupt_controller_disable(emu_interrupt_controller_t *pic, int irq);

bool emu_interrupt_controller_has_pending(emu_interrupt_controller_t *pic);
int emu_interrupt_controller_get_highest(emu_interrupt_controller_t *pic);

#endif
