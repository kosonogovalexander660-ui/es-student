#include "memory.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "hardware/gpio.h"
#include "hardware/regs/addressmap.h"
#include "hardware/regs/sio.h"
#include "pico/stdlib.h"
#include "command.h"
#include "device.h"
#include "led.h"

#define VECTOR_TABLE 0x10000100u

extern int main(void);
extern char __flash_binary_start;
extern char __flash_binary_end;
extern char __boot2_start__;
extern char __boot2_end__;
extern char __etext;
extern char __data_start__;
extern char __data_end__;
extern char __bss_start__;
extern char __bss_end__;
extern char __HeapLimit;
extern char __StackBottom;
extern char __StackTop;

static uint32_t data_variable = 100;
static uint32_t bss_variable;

static void print_region(const char *name, uintptr_t start, uintptr_t end)
{
    printf("%-10s 0x%08x 0x%08x %8u\n",
           name, (unsigned)start, (unsigned)end, (unsigned)(end - start));
}

void mem_info(void)
{
    uintptr_t image_begin = (uintptr_t)&__flash_binary_start;
    uintptr_t image_end = (uintptr_t)&__flash_binary_end;
    uintptr_t boot_begin = (uintptr_t)&__boot2_start__;
    uintptr_t boot_end = (uintptr_t)&__boot2_end__;
    uintptr_t text_end = (uintptr_t)&__etext;
    uintptr_t data_begin = (uintptr_t)&__data_start__;
    uintptr_t data_end = (uintptr_t)&__data_end__;
    uintptr_t bss_begin = (uintptr_t)&__bss_start__;
    uintptr_t bss_end = (uintptr_t)&__bss_end__;
    uintptr_t heap_end = (uintptr_t)&__HeapLimit;
    uintptr_t stack_begin = (uintptr_t)&__StackBottom;
    uintptr_t stack_end = (uintptr_t)&__StackTop;
    uintptr_t flash_end = XIP_BASE + PICO_FLASH_SIZE_BYTES;
    unsigned boot_size = (unsigned)(boot_end - boot_begin);
    unsigned text_size = (unsigned)(text_end - boot_end);
    unsigned data_size = (unsigned)(data_end - data_begin);
    unsigned bss_size = (unsigned)(bss_end - bss_begin);

    puts("area       start      end        size");
    print_region("flash", XIP_BASE, flash_end);
    print_region("sram", SRAM_BASE, SRAM_END);
    print_region("rom", ROM_BASE, ROM_BASE + 0x4000u);
    print_region("image", image_begin, image_end);
    print_region("free", image_end, flash_end);
    print_region("boot2", boot_begin, boot_end);
    print_region("text", boot_end, text_end);
    print_region("data flash", text_end, text_end + data_size);
    print_region("data ram", data_begin, data_end);
    print_region("bss", bss_begin, bss_end);
    print_region("heap", bss_end, heap_end);
    print_region("stack", stack_begin, stack_end);
    puts("\ntotal");
    printf("  flash image %8u = boot2 %u + text %u + data %u\n",
           (unsigned)(image_end - image_begin), boot_size, text_size, data_size);
    printf("  flash free  %8u of %u\n", (unsigned)(flash_end - image_end), (unsigned)PICO_FLASH_SIZE_BYTES);
    printf("  ram used    %8u = data %u + bss %u\n", data_size + bss_size, data_size, bss_size);
    printf("  ram free    %8u for heap and %u for stack\n",
           (unsigned)(heap_end - bss_end), (unsigned)(stack_end - stack_begin));
}

static void print_function(const char *name, uintptr_t address)
{
    const volatile uint16_t *instruction = (const volatile uint16_t *)(address & ~1u);
    printf("%-15s 0x%08x  0x%04x\n", name, (unsigned)address, (unsigned)*instruction);
}

void fw_info(void)
{
    uint32_t stack_variable = 1946;
    uint32_t *heap_variable = malloc(sizeof(*heap_variable));
    ++data_variable;
    ++bss_variable;

    puts("object          address     value");
    print_function("main", (uintptr_t)main);
    print_function("fw_info", (uintptr_t)fw_info);
    printf("%-15s 0x%08x\n", "commands", (unsigned)(uintptr_t)commands);
    for (uint i = 0; i < command_count; ++i)
    {
        printf("- %-13s 0x%08x\n", commands[i].name, (unsigned)(uintptr_t)commands[i].handler);
    }
    printf("%-15s 0x%08x  %s\n", "DEVICE_PROJECT", (unsigned)(uintptr_t)DEVICE_PROJECT, DEVICE_PROJECT);
    printf("%-15s 0x%08x  %s\n", "DEVICE_BOARD", (unsigned)(uintptr_t)DEVICE_BOARD, DEVICE_BOARD);
    printf("%-15s 0x%08x  %u\n", "data_variable", (unsigned)(uintptr_t)&data_variable, (unsigned)data_variable);
    printf("%-15s 0x%08x  %u\n", "bss_variable", (unsigned)(uintptr_t)&bss_variable, (unsigned)bss_variable);
    printf("%-15s 0x%08x  %u\n", "stack_variable", (unsigned)(uintptr_t)&stack_variable, (unsigned)stack_variable);
    if (heap_variable != NULL)
    {
        *heap_variable = 1951;
        printf("%-15s 0x%08x  %u\n", "heap_variable", (unsigned)(uintptr_t)heap_variable, (unsigned)*heap_variable);
        free(heap_variable);
    }
    else
    {
        puts("heap_variable   allocation failed");
    }
}

void boot_info(void)
{
    const volatile uint32_t *vectors = (const volatile uint32_t *)VECTOR_TABLE;
    const volatile uint32_t *gpio_in = (const volatile uint32_t *)(SIO_BASE + SIO_GPIO_IN_OFFSET);
    uint pin = led_pin();
    uint32_t reset = vectors[1];
    unsigned bit = (*gpio_in >> pin) & 1u;

    printf("vector table   0x%08x\n", (unsigned)VECTOR_TABLE);
    printf("  stack top    0x%08x\n", (unsigned)vectors[0]);
    printf("  reset        0x%08x\n", (unsigned)reset);
    printf("  reset (even) 0x%08x\n", (unsigned)(reset & ~1u));
    printf("gpio in        0x%08x\n", (unsigned)(uintptr_t)gpio_in);
    printf("  led bit      %u\n", bit);
    printf("  gpio_get     %u\n", (unsigned)gpio_get(pin));
}
