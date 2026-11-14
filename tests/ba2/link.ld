ENTRY(_start)

MEMORY {
    flash (rx) : ORIGIN = 0x00080000, LENGTH = 0x00080000
    ram (rw) : ORIGIN = 0x04000000, LENGTH = 0x00008000
}

SECTIONS {
    .vectors : {
        KEEP(*(.vectors))
    } > flash

    .text : {
        KEEP(*(.text.start))
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > flash

    .data : {
        *(.data .data.*)
        *(.sdata .sdata.*)
    } > ram

    .bss (NOLOAD) : {
        . = ALIGN(4);
        __bss_start = .;
        *(.bss .bss.*)
        *(.sbss .sbss.*)
        *(COMMON)
        . = ALIGN(4);
        end = .;
        _end = .;
    } > ram

    _stack = ORIGIN(ram) + LENGTH(ram);
    __gp = ORIGIN(ram);
    /* Vendor newlib otherwise reserves 64 KiB below _stack. */
    _heap_limit = ORIGIN(ram) + LENGTH(ram) / 2;

    /DISCARD/ : {
        *(.eh_frame*)
        *(.comment)
        *(.note*)
    }
}
