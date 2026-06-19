#include "emu/machine.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include "emu/interrupt.h"
#include "emu/device.h"
#include <stdlib.h>
#include <string.h>

emu_machine_t* emu_machine_create(const char *cpu_type) {
    emu_machine_t *machine = malloc(sizeof(emu_machine_t));
    if (!machine) {
        return NULL;
    }

    machine->cpu = NULL;
    machine->bus = NULL;
    machine->pic = NULL;
    machine->devices = NULL;
    machine->num_devices = 0;
    machine->device_capacity = 0;
    machine->total_cycles = 0;
    machine->running = false;

    /* Create memory bus */
    machine->bus = emu_memory_bus_create();
    if (!machine->bus) {
        free(machine);
        return NULL;
    }

    /* Create interrupt controller */
    machine->pic = emu_interrupt_controller_create();
    if (!machine->pic) {
        emu_memory_bus_destroy(machine->bus);
        free(machine);
        return NULL;
    }

    /* Create CPU if type specified */
    if (cpu_type) {
        machine->cpu = emu_cpu_create(cpu_type);
        if (machine->cpu) {
            machine->cpu->bus = machine->bus;
            machine->pic->cpu = machine->cpu;
        }
    }

    return machine;
}

void emu_machine_destroy(emu_machine_t *machine) {
    if (!machine) {
        return;
    }

    if (machine->cpu) {
        emu_cpu_destroy(machine->cpu);
    }

    if (machine->pic) {
        emu_interrupt_controller_destroy(machine->pic);
    }

    if (machine->bus) {
        emu_memory_bus_destroy(machine->bus);
    }

    free(machine->devices);
    free(machine);
}

void emu_machine_reset(emu_machine_t *machine) {
    if (!machine || !machine->cpu || !machine->cpu->ops || !machine->cpu->ops->reset) {
        return;
    }

    machine->cpu->ops->reset(machine->cpu);
    machine->total_cycles = 0;
    machine->running = false;
}

int emu_machine_add_device(emu_machine_t *machine, emu_device_t *device) {
    if (!machine || !device) {
        return -1;
    }

    if (machine->num_devices >= machine->device_capacity) {
        size_t new_capacity = machine->device_capacity == 0 ? 4 : machine->device_capacity * 2;
        emu_device_t **new_devices = realloc(machine->devices,
                                              new_capacity * sizeof(emu_device_t *));
        if (!new_devices) {
            return -1;
        }
        machine->devices = new_devices;
        machine->device_capacity = new_capacity;
    }

    machine->devices[machine->num_devices++] = device;

    return 0;
}

void emu_machine_run(emu_machine_t *machine, uint64_t cycles) {
    if (!machine || !machine->cpu || !machine->cpu->ops || !machine->cpu->ops->step) {
        return;
    }

    machine->running = true;
    uint64_t target_cycles = machine->total_cycles + cycles;

    while (machine->running && machine->total_cycles < target_cycles) {
        /* Step CPU */
        uint32_t cpu_cycles = machine->cpu->ops->step(machine->cpu);
        machine->total_cycles += cpu_cycles;

        /* Tick devices */
        for (size_t i = 0; i < machine->num_devices; i++) {
            emu_device_t *dev = machine->devices[i];
            if (dev && dev->tick) {
                dev->tick(dev, cpu_cycles);
            }
        }

        /* Check for pending interrupts */
        if (emu_interrupt_controller_has_pending(machine->pic)) {
            int irq = emu_interrupt_controller_get_highest(machine->pic);
            if (irq >= 0 && machine->cpu->ops->deliver_interrupt) {
                machine->cpu->ops->deliver_interrupt(machine->cpu, irq);
            }
        }
    }

    machine->running = false;
}

void emu_machine_run_until_halt(emu_machine_t *machine) {
    if (!machine || !machine->cpu || !machine->cpu->ops || !machine->cpu->ops->step) {
        return;
    }

    machine->running = true;

    while (machine->running) {
        /* Step CPU */
        uint32_t cpu_cycles = machine->cpu->ops->step(machine->cpu);
        machine->total_cycles += cpu_cycles;

        /* Tick devices */
        for (size_t i = 0; i < machine->num_devices; i++) {
            emu_device_t *dev = machine->devices[i];
            if (dev && dev->tick) {
                dev->tick(dev, cpu_cycles);
            }
        }

        /* Check for pending interrupts */
        if (emu_interrupt_controller_has_pending(machine->pic)) {
            int irq = emu_interrupt_controller_get_highest(machine->pic);
            if (irq >= 0 && machine->cpu->ops->deliver_interrupt) {
                machine->cpu->ops->deliver_interrupt(machine->cpu, irq);
            }
        }
    }
}

void emu_machine_halt(emu_machine_t *machine) {
    if (machine) {
        machine->running = false;
    }
}
