// qemu starts cpu 0 at _start with the mmu off. psci starts the rest
// at secondary_entry with their cpu index in x0

#define STACK_SIZE          0x10000
#define MAX_CPUS            8

#define CPACR_FPEN_ALL      (3 << 20)

#define MAIR_DEVICE_nGnRnE  0x00
#define MAIR_NORMAL_WB      0xFF
#define MAIR_VALUE          (MAIR_DEVICE_nGnRnE | (MAIR_NORMAL_WB << 8))
#define ATTR_DEVICE         (0 << 2)
#define ATTR_NORMAL         (1 << 2)

#define TCR_T0SZ_4GIB       32
#define TCR_IRGN0_WBWA      (1 << 8)
#define TCR_ORGN0_WBWA      (1 << 10)
#define TCR_SH0_INNER       (3 << 12)
#define TCR_EPD1            (1 << 23)
#define TCR_VALUE           (TCR_T0SZ_4GIB | TCR_IRGN0_WBWA | TCR_ORGN0_WBWA | TCR_SH0_INNER | TCR_EPD1)

#define SCTLR_M             (1 << 0)
#define SCTLR_A             (1 << 1)
#define SCTLR_C             (1 << 2)
#define SCTLR_I             (1 << 12)

#define BLOCK_VALID         0x1
#define BLOCK_INNER_SHARED  (3 << 8)
#define BLOCK_ACCESSED      (1 << 10)
#define BLOCK_NO_EXECUTE    (3 << 53)
#define DEVICE_BLOCK(addr)  ((addr) | BLOCK_VALID | ATTR_DEVICE | BLOCK_ACCESSED | BLOCK_NO_EXECUTE)
#define NORMAL_BLOCK(addr)  ((addr) | BLOCK_VALID | ATTR_NORMAL | BLOCK_INNER_SHARED | BLOCK_ACCESSED)

.section .text.boot, "ax"
.global _start
_start:
    mrs x0, mpidr_el1
    and x0, x0, #0xff
    cbnz x0, park

    bl cpu_setup

    ldr x0, =__bss_start
    ldr x1, =__bss_end
1:  cmp x0, x1
    b.hs 2f
    stp xzr, xzr, [x0], #16
    b 1b

2:  mov x0, #0
    bl stack_for_cpu
    mov sp, x0
    bl Kernel_Main
    b park

.global secondary_entry
secondary_entry:
    mov x19, x0
    bl cpu_setup
    mov x0, x19
    bl stack_for_cpu
    mov sp, x0
    mov x0, x19
    bl Platform_SecondaryMain
    b park

// turn the cpu index in x0 into a stack pointer without touching ram
stack_for_cpu:
    ldr x1, =cpu_stacks
    add x0, x0, #1
    mov x2, #STACK_SIZE
    madd x0, x0, x2, x1
    ret

// dont touch any shared data except the page table untill caches are on
cpu_setup:
    mov x0, #CPACR_FPEN_ALL
    msr cpacr_el1, x0

    ldr x0, =exception_vectors
    msr vbar_el1, x0

    ldr x0, =MAIR_VALUE
    msr mair_el1, x0
    ldr x0, =TCR_VALUE
    msr tcr_el1, x0
    ldr x0, =page_table
    msr ttbr0_el1, x0
    isb
    tlbi vmalle1
    dsb nsh
    isb

    mrs x0, sctlr_el1
    ldr x1, =(SCTLR_M | SCTLR_C | SCTLR_I)
    orr x0, x0, x1
    bic x0, x0, #SCTLR_A
    msr sctlr_el1, x0
    isb
    ret

.global park
park:
    msr daifset, #0xf
3:  wfe
    b 3b

.section .data.page_table, "aw"
.balign 4096
page_table:
    .quad DEVICE_BLOCK(0x00000000)
    .quad NORMAL_BLOCK(0x40000000)
    .quad NORMAL_BLOCK(0x80000000)
    .quad NORMAL_BLOCK(0xC0000000)

.section .bss.stacks, "aw", %nobits
.balign 16
cpu_stacks:
    .space STACK_SIZE * MAX_CPUS
