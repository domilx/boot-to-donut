ENTRY(entry)
OUTPUT_FORMAT("elf32-i386")
PHDRS { text PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS {
    . = 0x500;
    .entry : { KEEP(*(.entry)) } :text
    .text : { *(.text*) } :text
    .rodata : { *(.rodata*) *(.eh_frame*) } :text
    .data : { *(.data*) } :data
    . = ALIGN(16);
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) } :data
    __end = .;
    ASSERT(__end < 0x7000, "Stage 2 overlaps its real-mode stack")
    /DISCARD/ : { *(.comment) *(.note*) }
}
