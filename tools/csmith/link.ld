/* Compiler-stress memory profile from README.ba2.md, not JN5169 capacity. */
ENTRY(_start)

MEMORY {
    flash (rx) : ORIGIN = 0x00080000, LENGTH = 0x00800000
    ram (rw) : ORIGIN = 0x04000000, LENGTH = 0x40000000
}

SECTIONS {
    .text : {
        KEEP(*(.vectors))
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
        *(.scommon .scommon.*)
        *(COMMON)
        . = ALIGN(4);
        end = .;
        _end = .;
    } > ram

    _stack = ORIGIN(ram) + LENGTH(ram);
    __gp = ORIGIN(ram);
    _heap_limit = ORIGIN(ram) + LENGTH(ram) / 2;

    /DISCARD/ : {
        *(.eh_frame*)
        *(.comment)
        *(.note*)
    }
}
