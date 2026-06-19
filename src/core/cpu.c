#include "emu/cpu.h"
#include <stdlib.h>
#include <string.h>

#define MAX_CPU_TYPES 16

static const emu_cpu_ops_t *cpu_registry[MAX_CPU_TYPES];
static int num_cpu_types = 0;

void emu_cpu_register(const emu_cpu_ops_t *ops) {
    if (!ops || !ops->name) {
        return;
    }

    if (num_cpu_types >= MAX_CPU_TYPES) {
        return;
    }

    cpu_registry[num_cpu_types++] = ops;
}

const emu_cpu_ops_t* emu_cpu_find(const char *name) {
    if (!name) {
        return NULL;
    }

    for (int i = 0; i < num_cpu_types; i++) {
        if (strcmp(cpu_registry[i]->name, name) == 0) {
            return cpu_registry[i];
        }
    }

    return NULL;
}

emu_cpu_t* emu_cpu_create(const char *name) {
    const emu_cpu_ops_t *ops = emu_cpu_find(name);
    if (!ops || !ops->create) {
        return NULL;
    }

    return ops->create();
}

void emu_cpu_destroy(emu_cpu_t *cpu) {
    if (!cpu || !cpu->ops || !cpu->ops->destroy) {
        return;
    }

    cpu->ops->destroy(cpu);
}
