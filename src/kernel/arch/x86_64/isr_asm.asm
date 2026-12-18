[bits 64]

extern x86_64_ISR_Handler

; long mode pushes ss, rsp, rflags, cs, rip on an aligned stack

%macro ISR_STUB 1
x86_64_ISR%1:
    ; these exceptions already push an error code
    %if %1 != 8 && %1 != 10 && %1 != 11 && %1 != 12 && %1 != 13 && %1 != 14 && %1 != 17 && %1 != 21 && %1 != 29 && %1 != 30
        push 0
    %endif
    push %1
    jmp isr_common
%endmacro

%assign vector 0
%rep 256
    ISR_STUB vector
    %assign vector vector + 1
%endrep

isr_common:
    cld                 ; c expects the direction flag clear
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15

    mov rbx, rsp        ; keep the original stack pointer in rbx
    sub rsp, 512        ; save x87/sse in case the handler uses it
    and rsp, ~15
    fxsave [rsp]

    mov rdi, rbx
    call x86_64_ISR_Handler

    fxrstor [rsp]
    mov rsp, rbx

    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    add rsp, 16         ; remove interrupt number and error code
    iretq

section .rodata
align 8
global x86_64_ISRStubs
x86_64_ISRStubs:
    %assign vector 0
    %rep 256
        dq x86_64_ISR %+ vector
        %assign vector vector + 1
    %endrep
