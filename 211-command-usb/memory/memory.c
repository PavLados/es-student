#include "memory.h"

#include <stdio.h>
#include <stdint.h>
#include "hardware/regs/addressmap.h"
#include "pico/stdlib.h"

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

static void row(const char *name, uintptr_t start, uintptr_t end)
{
    printf("%-10s 0x%08x 0x%08x %8u\n",
           name, (unsigned)start, (unsigned)end, (unsigned)(end - start));
}

void mem_info(void)
{
    const uintptr_t flash_end = XIP_BASE + PICO_FLASH_SIZE_BYTES;
    const unsigned image = (uintptr_t)&__flash_binary_end - (uintptr_t)&__flash_binary_start;
    const unsigned boot2 = (uintptr_t)&__boot2_end__ - (uintptr_t)&__boot2_start__;
    const unsigned text = (uintptr_t)&__etext - (uintptr_t)&__boot2_end__;
    const unsigned data = (uintptr_t)&__data_end__ - (uintptr_t)&__data_start__;
    const unsigned bss = (uintptr_t)&__bss_end__ - (uintptr_t)&__bss_start__;
    const unsigned heap = (uintptr_t)&__HeapLimit - (uintptr_t)&__bss_end__;
    const unsigned stack = (uintptr_t)&__StackTop - (uintptr_t)&__StackBottom;

    printf("area       start      end        size\n");
    row("flash", XIP_BASE, flash_end);
    row("sram", SRAM_BASE, SRAM_BASE + 264 * 1024);
    row("rom", ROM_BASE, ROM_BASE + 16 * 1024);
    row("image", (uintptr_t)&__flash_binary_start, (uintptr_t)&__flash_binary_end);
    row("free", (uintptr_t)&__flash_binary_end, flash_end);
    row("boot2", (uintptr_t)&__boot2_start__, (uintptr_t)&__boot2_end__);
    row("text", (uintptr_t)&__boot2_end__, (uintptr_t)&__etext);
    row("data flash", (uintptr_t)&__etext, (uintptr_t)&__etext + data);
    row("data ram", (uintptr_t)&__data_start__, (uintptr_t)&__data_end__);
    row("bss", (uintptr_t)&__bss_start__, (uintptr_t)&__bss_end__);
    row("heap", (uintptr_t)&__bss_end__, (uintptr_t)&__HeapLimit);
    row("stack", (uintptr_t)&__StackBottom, (uintptr_t)&__StackTop);

    printf("\ntotal\n");
    printf("  flash image %8u = boot2 %u + text %u + data %u\n", image, boot2, text, data);
    printf("  flash free  %8u of %u\n", (unsigned)(flash_end - (uintptr_t)&__flash_binary_end),
           (unsigned)PICO_FLASH_SIZE_BYTES);
    printf("  ram used    %8u = data %u + bss %u\n", data + bss, data, bss);
    printf("  ram free    %8u for heap and %u for stack\n", heap, stack);
}
