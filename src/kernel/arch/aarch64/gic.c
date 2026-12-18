#include "gic.h"
#include "mmio.h"

#define GICD_BASE 0x08000000UL
#define GICR_BASE 0x080A0000UL
#define GICR_STRIDE 0x20000UL
#define GICR_SGI_OFFSET 0x10000UL

#define GICD_CTLR 0x0000
#define GICD_CTLR_ENABLE_GRP1 (1 << 1)
#define GICD_CTLR_ARE (1 << 4)
#define GICD_CTLR_RWP (1u << 31)

#define GICR_TYPER 0x0008
#define GICR_TYPER_LAST (1 << 4)
#define GICR_WAKER 0x0014
#define GICR_WAKER_PROCESSOR_SLEEP (1 << 1)
#define GICR_WAKER_CHILDREN_ASLEEP (1 << 2)
#define GICR_IGROUPR0 0x0080
#define GICR_ISENABLER0 0x0100

#define WAKE_SGI 0
#define VIRTUAL_TIMER_PPI 27
#define SPURIOUS_INTERRUPT 1020
#define ICC_SGI1R_ALL_OTHERS (1UL << 40)
#define LOWEST_PRIORITY_MASK 0xFF

static uintptr_t FindRedistributor() {
    uint64_t mpidr;
    __asm__ volatile("mrs %0, mpidr_el1" : "=r"(mpidr));
    uint32_t affinity = (uint32_t)((mpidr & 0xFFFFFF) | ((mpidr >> 32) & 0xFF) << 24);

    for (uintptr_t rd = GICR_BASE;; rd += GICR_STRIDE) {
        uint64_t typer = *(volatile uint64_t *)(rd + GICR_TYPER);
        if ((uint32_t)(typer >> 32) == affinity)
            return rd;
        if (typer & GICR_TYPER_LAST)
            return 0;
    }
}

void Gic_InitializeDistributor() {
    mmio_write32(GICD_BASE + GICD_CTLR, GICD_CTLR_ARE);
    while (mmio_read32(GICD_BASE + GICD_CTLR) & GICD_CTLR_RWP)
        ;
    mmio_write32(GICD_BASE + GICD_CTLR, GICD_CTLR_ARE | GICD_CTLR_ENABLE_GRP1);
}

void Gic_InitializeCpu() {
    uintptr_t rd = FindRedistributor();
    if (rd) {
        uint32_t waker = mmio_read32(rd + GICR_WAKER) & ~GICR_WAKER_PROCESSOR_SLEEP;
        mmio_write32(rd + GICR_WAKER, waker);
        while (mmio_read32(rd + GICR_WAKER) & GICR_WAKER_CHILDREN_ASLEEP)
            ;
        uint32_t interrupts = 1u << WAKE_SGI | 1u << VIRTUAL_TIMER_PPI;
        mmio_write32(rd + GICR_SGI_OFFSET + GICR_IGROUPR0, interrupts);
        mmio_write32(rd + GICR_SGI_OFFSET + GICR_ISENABLER0, interrupts);
    }

    uint64_t sre;
    __asm__ volatile("mrs %0, icc_sre_el1" : "=r"(sre));
    __asm__ volatile("msr icc_sre_el1, %0\n\tisb" ::"r"(sre | 1));
    __asm__ volatile("msr icc_pmr_el1, %0" ::"r"((uint64_t)LOWEST_PRIORITY_MASK));
    __asm__ volatile("msr icc_igrpen1_el1, %0\n\tisb" ::"r"(1UL));
}

void Gic_SendWakeToOthers() {
    uint64_t value = ICC_SGI1R_ALL_OTHERS | (uint64_t)WAKE_SGI << 24;
    __asm__ volatile("dsb ish\n\tmsr icc_sgi1r_el1, %0\n\tisb" ::"r"(value) : "memory");
}

void Gic_AcknowledgeAll() {
    for (;;) {
        uint64_t id;
        __asm__ volatile("mrs %0, icc_iar1_el1" : "=r"(id));
        if ((id & 0xFFFFFF) >= SPURIOUS_INTERRUPT)
            return;
        __asm__ volatile("msr icc_eoir1_el1, %0\n\tisb" ::"r"(id));
    }
}
