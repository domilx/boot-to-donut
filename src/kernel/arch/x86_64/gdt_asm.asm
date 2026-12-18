[bits 64]

; void x86_64_GDT_Load(const GDTDescriptor* descriptor, uint16_t codeSegment, uint16_t dataSegment);
global x86_64_GDT_Load
x86_64_GDT_Load:
    lgdt [rdi]

    ; reload code segment with a far return
    push rsi
    lea rax, [rel .reload_cs]
    push rax
    retfq

.reload_cs:
    ; reload data segments
    mov ds, dx
    mov es, dx
    mov fs, dx
    mov gs, dx
    mov ss, dx
    ret
