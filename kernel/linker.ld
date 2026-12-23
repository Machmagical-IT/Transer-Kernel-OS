ENTRY(_start)

SECTIONS
{
    /* tbtx64.s 将内核加载到 0x100000 并跳转至此 */
    . = 0x100000;

    .text : {
        *(.text.start)
        *(.text .text.*)
    }

    .rodata : ALIGN(4096) {
        *(.rodata .rodata.*)
    }

    .data : ALIGN(4096) {
        *(.data .data.*)
    }

    .bss : ALIGN(4096) {
        *(COMMON)
        *(.bss .bss.*)
    }

    /DISCARD/ : {
        *(.comment)
        *(.eh_frame*)
        *(.note*)
    }
}
