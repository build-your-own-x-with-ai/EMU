#ifndef EMU_CPU_H
#define EMU_CPU_H

#include <stdint.h>
#include <stdbool.h>

typedef struct emu_cpu emu_cpu_t;
typedef struct emu_memory_bus emu_memory_bus_t;

typedef struct {
    const char *name;

    /* Lifecycle */
    emu_cpu_t* (*create)(void);
    void (*destroy)(emu_cpu_t *cpu);
    void (*reset)(emu_cpu_t *cpu);

    /* Execution */
    uint32_t (*step)(emu_cpu_t *cpu);

    /* State access */
    uint64_t (*get_pc)(emu_cpu_t *cpu);
    void (*set_pc)(emu_cpu_t *cpu, uint64_t pc);
    uint64_t (*get_reg)(emu_cpu_t *cpu, int reg_id);
    void (*set_reg)(emu_cpu_t *cpu, int reg_id, uint64_t value);

    /* Interrupt handling */
    void (*deliver_interrupt)(emu_cpu_t *cpu, int irq);

    /* Debugging */
    void (*dump_state)(emu_cpu_t *cpu);
} emu_cpu_ops_t;

struct emu_cpu {
    const emu_cpu_ops_t *ops;
    emu_memory_bus_t *bus;
    void *arch_data;
};

void emu_cpu_register(const emu_cpu_ops_t *ops);
const emu_cpu_ops_t* emu_cpu_find(const char *name);
emu_cpu_t* emu_cpu_create(const char *name);
void emu_cpu_destroy(emu_cpu_t *cpu);

#endif
