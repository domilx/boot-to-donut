; move out of 0x7c00 so the partition boot sector can go there
bits 16
org 0x600
    cli
    cld
    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7c00
    mov si, 0x7c00
    mov di, 0x600
    mov cx, 256
    rep movsw
    jmp 0:relocated
relocated:
    sti
    mov [drive], dl
    mov si, partition
    mov cx, 4
.find:
    test byte [si], 0x80
    jnz .load
    add si, 16
    loop .find
    jmp fail
.load:
    mov [entry_ptr], si
    mov eax, [si + 8]
    mov [dap.lba], eax
    mov si, dap
    mov ah, 0x42
    int 0x13
    jc fail
    cmp word [0x7dfe], 0xaa55
    jne fail
    mov dl, [drive]
    mov si, [entry_ptr]
    jmp 0:0x7c00
fail:
    mov al, '!'
    out 0xe9, al
.halt:
    cli
    hlt
    jmp .halt
drive: db 0
entry_ptr: dw 0
align 4
dap:
    db 16, 0
    dw 1
    dw 0x7c00, 0
.lba: dq 0
times 446-($-$$) db 0
partition: times 64 db 0
dw 0xaa55
