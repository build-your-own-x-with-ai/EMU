#ifndef EMU_MACHINE_H
#define EMU_MACHINE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct emu_cpu emu_cpu_t;
typedef struct emu_memory_bus emu_memory_bus_t;
typedef struct emu_interrupt_controller emu_interrupt_controller_t;
typedef struct emu_device emu_device_t;

typedef struct {
    emu_cpu_t *cpu;
    emu_memory_bus_t *bus;
    emu_interrupt_controller_t *pic;

    /* Device registry */
    emu_device_t **devices;
    size_t num_devices;
    size_t device_capacity;

    /* Execution state */
    uint64_t total_cycles;
    bool running;
} emu_machine_t;

/* Machine lifecycle */
emu_machine_t* emu_machine_create(const char *cpu_type);
void emu_machine_destroy(emu_machine_t *machine);
void emu_machine_reset(emu_machine_t *machine);

/* Device management */
int emu_machine_add_device(emu_machine_t *machine, emu_device_t *device);

/* Execution */
void emu_machine_run(emu_machine_t *machine, uint64_t cycles);
void emu_machine_run_until_halt(emu_machine_t *machine);
void emu_machine_halt(emu_machine_t *machine);

#endif
