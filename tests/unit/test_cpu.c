#include "emu/cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

/* Dummy CPU implementation for testing */
typedef struct {
    uint64_t pc;
    uint64_t regs[4];
} dummy_cpu_data_t;

static emu_cpu_t* dummy_create(void) {
    emu_cpu_t *cpu = malloc(sizeof(emu_cpu_t));
    if (!cpu) {
        return NULL;
    }

    dummy_cpu_data_t *data = malloc(sizeof(dummy_cpu_data_t));
    if (!data) {
        free(cpu);
        return NULL;
    }

    data->pc = 0;
    for (int i = 0; i < 4; i++) {
        data->regs[i] = 0;
    }

    cpu->arch_data = data;
    cpu->bus = NULL;
    cpu->ops = NULL;

    return cpu;
}

static void dummy_destroy(emu_cpu_t *cpu) {
    if (cpu) {
        free(cpu->arch_data);
        free(cpu);
    }
}

static void dummy_reset(emu_cpu_t *cpu) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    data->pc = 0;
}

static uint32_t dummy_step(emu_cpu_t *cpu) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    data->pc += 4;
    return 1;
}

static uint64_t dummy_get_pc(emu_cpu_t *cpu) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    return data->pc;
}

static void dummy_set_pc(emu_cpu_t *cpu, uint64_t pc) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    data->pc = pc;
}

static uint64_t dummy_get_reg(emu_cpu_t *cpu, int reg_id) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    if (reg_id < 0 || reg_id >= 4) {
        return 0;
    }
    return data->regs[reg_id];
}

static void dummy_set_reg(emu_cpu_t *cpu, int reg_id, uint64_t value) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    if (reg_id >= 0 && reg_id < 4) {
        data->regs[reg_id] = value;
    }
}

static void dummy_deliver_interrupt(emu_cpu_t *cpu, int irq) {
    (void)cpu;
    (void)irq;
}

static void dummy_dump_state(emu_cpu_t *cpu) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    printf("Dummy CPU: PC=0x%llx\n", (unsigned long long)data->pc);
}

static const emu_cpu_ops_t dummy_ops = {
    .name = "dummy",
    .create = dummy_create,
    .destroy = dummy_destroy,
    .reset = dummy_reset,
    .step = dummy_step,
    .get_pc = dummy_get_pc,
    .set_pc = dummy_set_pc,
    .get_reg = dummy_get_reg,
    .set_reg = dummy_set_reg,
    .deliver_interrupt = dummy_deliver_interrupt,
    .dump_state = dummy_dump_state,
};

static void test_register_cpu(void) {
    printf("Test: Register CPU type\n");

    emu_cpu_register(&dummy_ops);

    const emu_cpu_ops_t *ops = emu_cpu_find("dummy");
    assert(ops != NULL);
    assert(strcmp(ops->name, "dummy") == 0);

    printf("  PASS\n");
}

static void test_find_nonexistent_cpu(void) {
    printf("Test: Find non-existent CPU returns NULL\n");

    const emu_cpu_ops_t *ops = emu_cpu_find("nonexistent");
    assert(ops == NULL);

    printf("  PASS\n");
}

static void test_create_destroy_cpu(void) {
    printf("Test: Create and destroy CPU\n");

    emu_cpu_register(&dummy_ops);

    emu_cpu_t *cpu = emu_cpu_create("dummy");
    assert(cpu != NULL);
    assert(cpu->arch_data != NULL);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_cpu_state_access(void) {
    printf("Test: CPU state access (PC and registers)\n");

    emu_cpu_register(&dummy_ops);

    emu_cpu_t *cpu = emu_cpu_create("dummy");
    assert(cpu != NULL);

    cpu->ops = &dummy_ops;

    /* Test PC */
    dummy_ops.set_pc(cpu, 0x1000);
    uint64_t pc = dummy_ops.get_pc(cpu);
    assert(pc == 0x1000);

    /* Test registers */
    dummy_ops.set_reg(cpu, 0, 0x42);
    uint64_t reg0 = dummy_ops.get_reg(cpu, 0);
    assert(reg0 == 0x42);

    dummy_ops.set_reg(cpu, 3, 0xDEADBEEF);
    uint64_t reg3 = dummy_ops.get_reg(cpu, 3);
    assert(reg3 == 0xDEADBEEF);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

static void test_cpu_step(void) {
    printf("Test: CPU step execution\n");

    emu_cpu_register(&dummy_ops);

    emu_cpu_t *cpu = emu_cpu_create("dummy");
    assert(cpu != NULL);

    cpu->ops = &dummy_ops;

    uint64_t pc_before = dummy_ops.get_pc(cpu);
    uint32_t cycles = dummy_ops.step(cpu);
    uint64_t pc_after = dummy_ops.get_pc(cpu);

    assert(cycles == 1);
    assert(pc_after == pc_before + 4);

    emu_cpu_destroy(cpu);

    printf("  PASS\n");
}

int main(void) {
    printf("Running CPU interface tests\n\n");

    test_register_cpu();
    test_find_nonexistent_cpu();
    test_create_destroy_cpu();
    test_cpu_state_access();
    test_cpu_step();

    printf("\nAll tests passed!\n");
    return 0;
}
