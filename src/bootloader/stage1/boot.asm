; image.py keeps the bpb and fills in the stage 2 sector count
; ask me what anything does bro
bits 16
org 0x7c00
    jmp   short start
    nop
; leave room for the bpb from mkfs.fat
    times (62 + 28 * FS_FAT32)-($-$$) db 0
start:
    cli
    cld
    ; save the partition entry befor stage 2 overwrites low memory
    mov   ax, 0x2000
    mov   es, ax
    xor   di, di
    mov   cx, 16
    rep   movsb
    xor   ax, ax
    mov   ds, ax
    mov   es, ax
    mov   ss, ax
    mov   sp, 0x7c00
    sti
    jmp   0:.canonical
.canonical:
    mov   [drive], dl
    cmp   dl, 0x80
    jb    .load
    mov   ah, 0x41
    mov   bx, 0x55aa
    int   0x13
    jc    fail
    cmp   bx, 0xaa55
    jne   fail
    test  cx, 1
    jz    fail
.load:
    mov   word [dap.segment], 0x50
.next:
    mov   byte [retries], 3
.retry:
    mov   dl, [drive]
    cmp   dl, 0x80
    jb    .chs
    mov   si, dap
    mov   ah, 0x42
    jmp   .read
.chs:
    ; one sector per read to stay inside a track and a dma window
    mov   ax, [stage2_lba]
    xor   dx, dx
    div   word [0x7c00 + 24] ; bpb sectors per track
    inc   dx
    mov   cl, dl
    xor   dx, dx
    div   word [0x7c00 + 26] ; bpb heads
    mov   dh, dl
    mov   ch, al
    shl   ah, 6
    or    cl, ah
    mov   dl, [drive]
    mov   es, [dap.segment]
    xor   bx, bx
    mov   ax, 0x0201
.read:
    stc
    int   0x13
    jnc   .success
    xor   ah, ah
    mov   dl, [drive]
    int   0x13
    dec   byte [retries]
    jnz   .retry
    jmp   fail
.success:
    add   word [dap.segment], 32
    inc   dword [stage2_lba]
    dec   word [stage2_sectors]
    jnz   .next
    xor   ax, ax
    mov   ds, ax
    mov   es, ax
    mov   dl, [drive]
    xor   si, si
    mov   di, 0x2000
    jmp   0:0x500
fail:
    mov   si, message
.print:
    lodsb
    test  al, al
    jz    .halt
    out   0xe9, al
    mov   ah, 0x0e
    xor   bx, bx
    int   0x10
    jmp   .print
.halt:
    cli
    hlt
    jmp   .halt
message:
    db    'Boot disk read failed', 0
drive:
    db    0
retries:
    db    0
    times 488-($-$$) db 0
dap:
    db    16, 0
    dw    1
    dw    0
.segment:
    dw    0
; image.py patches these bytes by offset
stage2_lba:
    dd    1
    dd    0 ; upper 32 bits of DAP LBA
stage2_sectors:
    dw    0
    times 510-($-$$) db 0
    dw    0xaa55
