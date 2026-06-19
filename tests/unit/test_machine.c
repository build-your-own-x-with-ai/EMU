#include "emu/machine.h"
#include "emu/cpu.h"
#include "emu/memory.h"
#include "emu/interrupt.h"
#include "emu/device.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

/* Dummy CPU for testing - same as in test_cpu.c */
typedef struct {
    uint64_t pc;
    uint64_t regs[4];
    bool halted;
} dummy_cpu_data_t;

static emu_cpu_t* dummy_create(void) {
    emu_cpu_t *cpu = malloc(sizeof(emu_cpu_t));
    if (!cpu) return NULL;

    dummy_cpu_data_t *data = malloc(sizeof(dummy_cpu_data_t));
    if (!data) {
        free(cpu);
        return NULL;
    }

    data->pc = 0;
    for (int i = 0; i < 4; i++) data->regs[i] = 0;
    data->halted = false;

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
    data->halted = false;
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
    if (reg_id < 0 || reg_id >= 4) return 0;
    return data->regs[reg_id];
}

static void dummy_set_reg(emu_cpu_t *cpu, int reg_id, uint64_t value) {
    dummy_cpu_data_t *data = (dummy_cpu_data_t *)cpu->arch_data;
    if (reg_id >= 0 && reg_id < 4) {
        data->regs[reg_id] = value;
    }
}

static void dummy_deliver_interrupt(emu_cpu_t *cpu, int irq) {
    (void)cpu; (void)irq;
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

static void test_create_destroy(void) {
    printf("Test: Create and destroy machine without CPU\n");

    emu_machine_t *machine = emu_machine_create(NULL);
    assert(machine != NULL);
    assert(machine->cpu == NULL);
    assert(machine->bus != NULL);
    assert(machine->pic != NULL);
    assert(machine->devices == NULL);
    assert(machine->num_devices == 0);
    assert(machine->total_cycles == 0);
    assert(machine->running == false);

    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void test_create_with_cpu(void) {
    printf("Test: Create machine with CPU\n");

    emu_cpu_register(&dummy_ops);

    emu_machine_t *machine = emu_machine_create("dummy");
    assert(machine != NULL);
    assert(machine->cpu != NULL);
    assert(machine->cpu->bus == machine->bus);
    assert(machine->pic->cpu == machine->cpu);

    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void test_reset(void) {
    printf("Test: Reset machine\n");

    emu_cpu_register(&dummy_ops);

    emu_machine_t *machine = emu_machine_create("dummy");
    assert(machine != NULL);

    machine->cpu->ops = &dummy_ops;

    /* Set some state */
    dummy_ops.set_pc(machine->cpu, 0x1000);
    machine->total_cycles = 42;

    /* Reset */
    emu_machine_reset(machine);

    assert(dummy_ops.get_pc(machine->cpu) == 0);
    assert(machine->total_cycles == 0);
    assert(machine->running == false);

    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void test_add_device(void) {
    printf("Test: Add device to machine\n");

    emu_machine_t *machine = emu_machine_create(NULL);
    assert(machine != NULL);

    emu_device_t *dev1 = emu_device_create("uart");
    emu_device_t *dev2 = emu_device_create("timer");

    int result1 = emu_machine_add_device(machine, dev1);
    assert(result1 == 0);
    assert(machine->num_devices == 1);

    int result2 = emu_machine_add_device(machine, dev2);
    assert(result2 == 0);
    assert(machine->num_devices == 2);

    assert(machine->devices[0] == dev1);
    assert(machine->devices[1] == dev2);

    emu_device_destroy(dev1);
    emu_device_destroy(dev2);
    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void test_integration(void) {
    printf("Test: Machine integration (CPU + memory + device)\n");

    emu_cpu_register(&dummy_ops);

    emu_machine_t *machine = emu_machine_create("dummy");
    assert(machine != NULL);

    /* Add RAM */
    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));
    emu_memory_bus_add_region(machine->bus, 0x0, 1024, ram, true, NULL);

    /* Add device */
    emu_device_t *dev = emu_device_create("test-device");
    emu_machine_add_device(machine, dev);

    /* Verify connections */
    assert(machine->cpu->bus == machine->bus);
    assert(machine->pic->cpu == machine->cpu);
    assert(machine->num_devices == 1);

    /* Write/read through bus */
    emu_mem_write32(machine->bus, 0x0, 0xDEADBEEF);
    uint32_t val = emu_mem_read32(machine->bus, 0x0);
    assert(val == 0xDEADBEEF);

    emu_device_destroy(dev);
    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void test_run_cycles(void) {
    printf("Test: Run machine for N cycles\n");

    emu_cpu_register(&dummy_ops);

    emu_machine_t *machine = emu_machine_create("dummy");
    assert(machine != NULL);

    machine->cpu->ops = &dummy_ops;

    /* Run for 10 cycles */
    emu_machine_run(machine, 10);

    assert(machine->total_cycles == 10);
    assert(machine->running == false);

    /* Run for another 5 cycles */
    emu_machine_run(machine, 5);

    assert(machine->total_cycles == 15);

    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void device_tick_callback(emu_device_t *d, uint32_t cycles) {
    int *count = (int *)d->priv;
    (*count) += cycles;
}

static void test_device_tick(void) {
    printf("Test: Devices tick during execution\n");

    emu_cpu_register(&dummy_ops);

    emu_machine_t *machine = emu_machine_create("dummy");
    assert(machine != NULL);

    machine->cpu->ops = &dummy_ops;

    /* Create device with tick counter */
    emu_device_t *dev = emu_device_create("ticker");
    int tick_count = 0;
    dev->priv = &tick_count;
    dev->tick = device_tick_callback;

    emu_machine_add_device(machine, dev);

    /* Run for 5 cycles */
    emu_machine_run(machine, 5);

    assert(tick_count == 5);

    emu_device_destroy(dev);
    emu_machine_destroy(machine);

    printf("  PASS\n");
}

static void test_halt(void) {
    printf("Test: Machine halt stops execution\n");

    emu_cpu_register(&dummy_ops);

    emu_machine_t *machine = emu_machine_create("dummy");
    assert(machine != NULL);

    machine->cpu->ops = &dummy_ops;

    /* Start running */
    machine->running = true;

    /* Halt it */
    emu_machine_halt(machine);

    assert(machine->running == false);

    emu_machine_destroy(machine);

    printf("  PASS\n");
}

int main(void) {
    printf("Running machine builder tests\n\n");

    test_create_destroy();
    test_create_with_cpu();
    test_reset();
    test_add_device();
    test_integration();
    test_run_cycles();
    test_device_tick();
    test_halt();

    printf("\nAll tests passed!\n");
    return 0;
}
