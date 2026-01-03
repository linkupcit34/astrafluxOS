ENTRY(_start)

SECTIONS
{
    . = 1M;
    kernel_start = .;

    .mboot : {
        KEEP(*(.mboot))
    }

    .text : {
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
    }

    .data : {
        *(.data*)
    }

    .bss : {
        bss_start = .;
        *(COMMON)
        *(.bss*)
        bss_end = .;
    }

    kernel_end = .;

    /DISCARD/ : {
        *(.comment)
        *(.reloc)
        *(.debug*)
    }
}
