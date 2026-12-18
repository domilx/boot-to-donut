#pragma once
#include <stdint.h>

typedef struct {
    // in the reverse order they are pushed:
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t interrupt, error;               // pushed by our stub (error may be pushed by the CPU)
    uint64_t rip, cs, rflags, rsp, ss;       // pushed automatically by CPU
} __attribute__((packed)) Registers;

typedef void (*ISRHandler)(Registers *regs);

void x86_64_ISR_Initialize();
void x86_64_ISR_RegisterHandler(int interrupt, ISRHandler handler);
