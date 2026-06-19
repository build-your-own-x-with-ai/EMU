#include "emu/memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

static void test_create_destroy(void) {
    printf("Test: Create and destroy memory bus\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);
    assert(bus->regions == NULL);
    assert(bus->num_regions == 0);
    assert(bus->capacity == 0);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_add_region(void) {
    printf("Test: Add memory region\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[1024];
    memset(ram, 0, sizeof(ram));

    int result = emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    assert(result == 0);
    assert(bus->num_regions == 1);
    assert(bus->regions != NULL);
    assert(bus->regions[0].base == 0x0);
    assert(bus->regions[0].size == 1024);
    assert(bus->regions[0].data == ram);
    assert(bus->regions[0].writable == true);
    assert(bus->regions[0].device == NULL);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_add_multiple_regions(void) {
    printf("Test: Add multiple memory regions\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[1024];
    uint8_t rom[2048];
    memset(ram, 0, sizeof(ram));
    memset(rom, 0xFF, sizeof(rom));

    int result1 = emu_memory_bus_add_region(bus, 0x0, 1024, ram, true, NULL);
    assert(result1 == 0);

    int result2 = emu_memory_bus_add_region(bus, 0x10000, 2048, rom, false, NULL);
    assert(result2 == 0);

    assert(bus->num_regions == 2);
    assert(bus->regions[0].base == 0x0);
    assert(bus->regions[0].size == 1024);
    assert(bus->regions[0].writable == true);

    assert(bus->regions[1].base == 0x10000);
    assert(bus->regions[1].size == 2048);
    assert(bus->regions[1].writable == false);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

int main(void) {
    printf("Running memory bus structure tests\n\n");

    test_create_destroy();
    test_add_region();
    test_add_multiple_regions();

    printf("\nAll tests passed!\n");
    return 0;
}
