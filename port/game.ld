ENTRY(game_start)
SECTIONS {
    . = 0x90000000;
    .text : {
        LONG(game_start)
        LONG(host_callback)
        LONG(game_end)
        LONG(0x4e534d42)
        *(.text .text.*)
    }
    . = ALIGN(0x10000);
    .data : {
        host_callback = .;
        QUAD(0)
        *(.rodata .rodata.*)
        *(.data .data.* .sdata .sdata.*)
        . = ALIGN(8);
        ctors_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        ctors_end = .;
    }
    .bss (NOLOAD) : { *(.bss .bss.* .sbss .sbss.* COMMON) }
    game_end = ALIGN(0x1000);
    SDK_IRQ_STACKSIZE = 0x1000;
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
ASSERT(game_end < 0x93800000, "ILP32 game image overlaps the stack")
