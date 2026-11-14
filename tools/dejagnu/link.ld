/* Compiler-test profile. This is not the JN5169 physical memory map. */
ENTRY(_start)

MEMORY {
    flash (rx) : ORIGIN = 0x00080000, LENGTH = 0x00800000
    ram (rw) : ORIGIN = 0x04000000, LENGTH = 0x40000000
}

SECTIONS {
    .text : {
        *(.text .text.* .gnu.linkonce.t.*)
    } > flash

    .init : {
        KEEP(*(.init))
    } > flash

    .fini : {
        KEEP(*(.fini))
    } > flash

    .rodata : {
        *(.rodata .rodata.* .gnu.linkonce.r.*)
    } > flash

    .preinit_array : {
        . = ALIGN(4);
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } > flash

    .init_array : {
        . = ALIGN(4);
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        PROVIDE_HIDDEN(__init_array_end = .);
    } > flash

    .fini_array : {
        . = ALIGN(4);
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*)))
        KEEP(*(.fini_array))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } > flash

    /* Match the crtbegin/crtend ordering in GNU ld's ELF default script.
       Source: binutils-2.22, ld/scripttempl/elf.sc, pinned by sources.ba2.json.
       https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/binutils-2.22-ba-r33675.tar.xz */
    .ctors : {
        . = ALIGN(4);
        KEEP(*crtbegin*.o(.ctors))
        KEEP(*(EXCLUDE_FILE(*crtend*.o) .ctors))
        KEEP(*(SORT(.ctors.*)))
        KEEP(*(.ctors))
    } > flash

    .dtors : {
        . = ALIGN(4);
        KEEP(*crtbegin*.o(.dtors))
        KEEP(*(EXCLUDE_FILE(*crtend*.o) .dtors))
        KEEP(*(SORT(.dtors.*)))
        KEEP(*(.dtors))
    } > flash

    .eh_frame : {
        KEEP(*(.eh_frame))
    } > flash

    .gcc_except_table : {
        *(.gcc_except_table .gcc_except_table.*)
    } > flash

    .data : {
        *(.data .data.* .gnu.linkonce.d.*)
        *(.sdata .sdata.* .gnu.linkonce.s.*)
        KEEP(*(.jcr))
    } > ram

    .bss (NOLOAD) : {
        . = ALIGN(8);
        __bss_start = .;
        *(.bss .bss.* .gnu.linkonce.b.*)
        *(.sbss .sbss.* .gnu.linkonce.sb.*)
        *(.scommon)
        *(COMMON)
        . = ALIGN(8);
        end = .;
        _end = .;
    } > ram

    __gp = ORIGIN(ram);
    _stack = ORIGIN(ram) + LENGTH(ram);
    _heap_limit = ORIGIN(ram) + LENGTH(ram) / 2;

    /DISCARD/ : {
        *(.comment)
        *(.note.GNU-stack)
    }
}
