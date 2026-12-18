; stage 2 leaves us in 32-bit protected mode with paging off

%define PAGE_PRESENT    (1 << 0)
%define PAGE_WRITABLE   (1 << 1)
%define PAGE_HUGE       (1 << 7)
%define IDENTITY_GIB    4

%define CR0_MP          (1 << 1)
%define CR0_EM          (1 << 2)
%define CR0_PG          (1 << 31)
%define CR4_PAE         (1 << 5)
%define CR4_OSFXSR      (1 << 9)
%define CR4_OSXMMEXCPT  (1 << 10)
%define EFER_MSR        0xC0000080
%define EFER_LME        (1 << 8)

section .entry
bits 32
global kernel_entry
extern start
kernel_entry:
    cli
    cld
    mov esp, stack_top

    mov eax, 0x80000000         ; does the CPU support long mode?
    cpuid
    cmp eax, 0x80000001
    jb .no_long_mode
    mov eax, 0x80000001
    cpuid
    test edx, 1 << 29
    jz .no_long_mode

    mov eax, pdpt               ; PML4[0] -> PDPT
    or eax, PAGE_PRESENT | PAGE_WRITABLE
    mov [pml4], eax

    xor ecx, ecx                ; PDPT[i] -> page directory i
.fill_pdpt:
    mov eax, ecx
    shl eax, 12
    add eax, page_directories
    or eax, PAGE_PRESENT | PAGE_WRITABLE
    mov [pdpt + ecx * 8], eax
    inc ecx
    cmp ecx, IDENTITY_GIB
    jne .fill_pdpt

    xor ecx, ecx                ; identity map the first 4 gib with 2 mib pages
.fill_pd:
    mov eax, ecx
    shl eax, 21
    or eax, PAGE_PRESENT | PAGE_WRITABLE | PAGE_HUGE
    mov [page_directories + ecx * 8], eax
    mov eax, ecx
    shr eax, 11
    mov [page_directories + ecx * 8 + 4], eax
    inc ecx
    cmp ecx, IDENTITY_GIB * 512
    jne .fill_pd

    mov eax, pml4
    mov cr3, eax

    mov eax, cr4
    or eax, CR4_PAE | CR4_OSFXSR | CR4_OSXMMEXCPT
    mov cr4, eax

    mov ecx, EFER_MSR
    rdmsr
    or eax, EFER_LME
    wrmsr

    mov eax, cr0
    and eax, ~CR0_EM
    or eax, CR0_PG | CR0_MP
    mov cr0, eax

    lgdt [gdt64.descriptor]
    jmp gdt64.code:long_mode

.no_long_mode:
    mov dx, 0xE9
    mov ebx, no_long_mode_message
.print:
    mov al, [ebx]
    test al, al
    jz .halt32
    out dx, al
    inc ebx
    jmp .print
.halt32:
    cli
    hlt
    jmp .halt32

bits 64
long_mode:
    mov ax, gdt64.data
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax

    fninit
    xor ebp, ebp
    call start
.halt:
    cli
    hlt
    jmp .halt

section .rodata
no_long_mode_message: db "BOOT ERROR: CPU does not support 64-bit long mode", 10, 0

align 8
gdt64:
    dq 0
.code: equ $ - gdt64
    dq (1 << 43) | (1 << 44) | (1 << 47) | (1 << 53)   ; executable, code/data, present, 64-bit
.data: equ $ - gdt64
    dq (1 << 41) | (1 << 44) | (1 << 47)               ; writable, code/data, present
.descriptor:
    dw $ - gdt64 - 1
    dq gdt64

section .bss
alignb 4096
pml4:
    resb 4096
pdpt:
    resb 4096
page_directories:
    resb 4096 * IDENTITY_GIB
alignb 16
    resb 16384
stack_top:
