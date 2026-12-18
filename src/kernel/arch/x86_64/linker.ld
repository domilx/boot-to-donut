ENTRY(kernel_entry)
OUTPUT_FORMAT("elf64-x86-64")
PHDRS { text PT_LOAD FLAGS(5); data PT_LOAD FLAGS(6); }
SECTIONS {
    . = 0x100000;
    .text : { KEEP(*(.entry)) *(.text*) } :text
    .rodata : { *(.rodata*) *(.eh_frame*) } :text
    . = ALIGN(4096);
    .data : { *(.data*) } :data
    .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) } :data
    __end = .;
    ASSERT(__end < 0x1000000, "Kernel exceeds the loader's 16 MiB load window")
    /DISCARD/ : { *(.comment) *(.note*) }
}
