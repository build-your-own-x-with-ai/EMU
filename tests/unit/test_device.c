#include "emu/device.h"
#include "emu/memory.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

/* Dummy device for testing MMIO */
typedef struct {
    uint32_t reg0;
    uint32_t reg1;
    int read_count;
    int write_count;
} dummy_device_data_t;

static uint32_t dummy_device_read(emu_device_t *dev, uint64_t offset, int size) {
    dummy_device_data_t *data = (dummy_device_data_t *)dev->priv;
    data->read_count++;

    (void)size;

    if (offset == 0) {
        return data->reg0;
    } else if (offset == 4) {
        return data->reg1;
    }

    return 0xFFFFFFFF;
}

static void dummy_device_write(emu_device_t *dev, uint64_t offset, uint32_t value, int size) {
    dummy_device_data_t *data = (dummy_device_data_t *)dev->priv;
    data->write_count++;

    (void)size;

    if (offset == 0) {
        data->reg0 = value;
    } else if (offset == 4) {
        data->reg1 = value;
    }
}

static void dummy_device_tick(emu_device_t *dev, uint32_t cycles) {
    (void)dev;
    (void)cycles;
}

static void test_device_create_destroy(void) {
    printf("Test: Create and destroy device\n");

    emu_device_t *dev = emu_device_create("test-device");
    assert(dev != NULL);
    assert(strcmp(dev->name, "test-device") == 0);
    assert(dev->read == NULL);
    assert(dev->write == NULL);
    assert(dev->tick == NULL);
    assert(dev->priv == NULL);

    emu_device_destroy(dev);

    printf("  PASS\n");
}

static void test_device_mmio_callbacks(void) {
    printf("Test: Device MMIO callbacks\n");

    emu_device_t *dev = emu_device_create("dummy");
    assert(dev != NULL);

    dummy_device_data_t *data = malloc(sizeof(dummy_device_data_t));
    data->reg0 = 0;
    data->reg1 = 0;
    data->read_count = 0;
    data->write_count = 0;

    dev->priv = data;
    dev->read = dummy_device_read;
    dev->write = dummy_device_write;
    dev->tick = dummy_device_tick;

    /* Test write callback */
    dev->write(dev, 0, 0x12345678, 4);
    assert(data->reg0 == 0x12345678);
    assert(data->write_count == 1);

    /* Test read callback */
    uint32_t val = dev->read(dev, 0, 4);
    assert(val == 0x12345678);
    assert(data->read_count == 1);

    free(data);
    emu_device_destroy(dev);

    printf("  PASS\n");
}

static void test_device_mmio_integration(void) {
    printf("Test: Device MMIO integration with memory bus\n");

    emu_memory_bus_t *bus = emu_memory_bus_create();
    assert(bus != NULL);

    emu_device_t *dev = emu_device_create("mmio-test");
    assert(dev != NULL);

    dummy_device_data_t *data = malloc(sizeof(dummy_device_data_t));
    data->reg0 = 0;
    data->reg1 = 0;
    data->read_count = 0;
    data->write_count = 0;

    dev->priv = data;
    dev->read = dummy_device_read;
    dev->write = dummy_device_write;

    /* Map device to memory */
    int result = emu_memory_bus_add_region(bus, 0x10000, 8, NULL, false, dev);
    assert(result == 0);

    /* Write through memory bus */
    emu_mem_write8(bus, 0x10000, 0xAB);
    assert(data->write_count == 1);
    assert((data->reg0 & 0xFF) == 0xAB);

    /* Read through memory bus */
    data->reg0 = 0x42;
    uint8_t val = emu_mem_read8(bus, 0x10000);
    assert(val == 0x42);
    assert(data->read_count == 1);

    free(data);
    emu_device_destroy(dev);
    emu_memory_bus_destroy(bus);

    printf("  PASS\n");
}

int main(void) {
    printf("Running device interface tests\n\n");

    test_device_create_destroy();
    test_device_mmio_callbacks();
    test_device_mmio_integration();

    printf("\nAll tests passed!\n");
    return 0;
}
