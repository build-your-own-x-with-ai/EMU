#include "emu/memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <time.h>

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

static void test_read8_write8(void) {
    printf("Test: Read and write 8-bit values\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[256];
    memset(ram, 0, sizeof(ram));

    int result = emu_memory_bus_add_region(bus, 0x1000, 256, ram, true, NULL);
    assert(result == 0);

    emu_mem_write8(bus, 0x1000, 0x42);
    assert(ram[0] == 0x42);

    emu_mem_write8(bus, 0x10FF, 0xAB);
    assert(ram[255] == 0xAB);

    uint8_t val1 = emu_mem_read8(bus, 0x1000);
    assert(val1 == 0x42);

    uint8_t val2 = emu_mem_read8(bus, 0x10FF);
    assert(val2 == 0xAB);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_read8_unmapped(void) {
    printf("Test: Read from unmapped address returns 0xFF\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t val = emu_mem_read8(bus, 0x9999);
    assert(val == 0xFF);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_write8_readonly(void) {
    printf("Test: Write to read-only region ignored\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t rom[256];
    memset(rom, 0xFF, sizeof(rom));

    int result = emu_memory_bus_add_region(bus, 0x2000, 256, rom, false, NULL);
    assert(result == 0);

    emu_mem_write8(bus, 0x2000, 0x00);
    assert(rom[0] == 0xFF);

    uint8_t val = emu_mem_read8(bus, 0x2000);
    assert(val == 0xFF);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_read16_write16(void) {
    printf("Test: Read and write 16-bit values (little-endian)\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[256];
    memset(ram, 0, sizeof(ram));

    int result = emu_memory_bus_add_region(bus, 0x1000, 256, ram, true, NULL);
    assert(result == 0);

    emu_mem_write16(bus, 0x1000, 0x1234);
    assert(ram[0] == 0x34);
    assert(ram[1] == 0x12);

    uint16_t val = emu_mem_read16(bus, 0x1000);
    assert(val == 0x1234);

    emu_mem_write16(bus, 0x1010, 0xABCD);
    uint16_t val2 = emu_mem_read16(bus, 0x1010);
    assert(val2 == 0xABCD);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_read32_write32(void) {
    printf("Test: Read and write 32-bit values (little-endian)\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[256];
    memset(ram, 0, sizeof(ram));

    int result = emu_memory_bus_add_region(bus, 0x2000, 256, ram, true, NULL);
    assert(result == 0);

    emu_mem_write32(bus, 0x2000, 0x12345678);
    assert(ram[0] == 0x78);
    assert(ram[1] == 0x56);
    assert(ram[2] == 0x34);
    assert(ram[3] == 0x12);

    uint32_t val = emu_mem_read32(bus, 0x2000);
    assert(val == 0x12345678);

    emu_mem_write32(bus, 0x2020, 0xDEADBEEF);
    uint32_t val2 = emu_mem_read32(bus, 0x2020);
    assert(val2 == 0xDEADBEEF);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_region_lookup_cache(void) {
    printf("Test: Region lookup fast-path cache\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram1[1024];
    uint8_t ram2[1024];
    memset(ram1, 0xAA, sizeof(ram1));
    memset(ram2, 0xBB, sizeof(ram2));

    emu_memory_bus_add_region(bus, 0x1000, 1024, ram1, true, NULL);
    emu_memory_bus_add_region(bus, 0x2000, 1024, ram2, true, NULL);

    /* Access first region - should cache it */
    uint8_t val1 = emu_mem_read8(bus, 0x1000);
    assert(val1 == 0xAA);
    assert(bus->last_region != NULL);
    assert(bus->last_region->base == 0x1000);

    /* Repeated access to same region - uses fast path */
    uint8_t val2 = emu_mem_read8(bus, 0x1100);
    assert(val2 == 0xAA);
    assert(bus->last_region->base == 0x1000);

    /* Access second region - should update cache */
    uint8_t val3 = emu_mem_read8(bus, 0x2000);
    assert(val3 == 0xBB);
    assert(bus->last_region->base == 0x2000);

    emu_memory_bus_destroy(bus);
    printf("  PASS\n");
}

static void test_performance_benchmark(void) {
    printf("Test: Performance benchmark (sequential access)\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    uint8_t ram[65536];
    memset(ram, 0, sizeof(ram));

    emu_memory_bus_add_region(bus, 0x0, 65536, ram, true, NULL);

    clock_t start = clock();

    /* Sequential access pattern - should hit fast path */
    for (int i = 0; i < 100000; i++) {
        emu_mem_write8(bus, i % 65536, (uint8_t)i);
    }

    for (int i = 0; i < 100000; i++) {
        uint8_t val = emu_mem_read8(bus, i % 65536);
        (void)val;
    }

    clock_t end = clock();
    double cpu_time = ((double)(end - start)) / CLOCKS_PER_SEC;

    printf("  200,000 operations in %.4f seconds\n", cpu_time);
    printf("  PASS\n");

    emu_memory_bus_destroy(bus);
}

int main(void) {
    printf("Running memory bus structure tests\n\n");

    test_create_destroy();
    test_add_region();
    test_add_multiple_regions();
    test_read8_write8();
    test_read8_unmapped();
    test_write8_readonly();
    test_read16_write16();
    test_read32_write32();
    test_region_lookup_cache();
    test_performance_benchmark();

    printf("\nAll tests passed!\n");
    return 0;
}
