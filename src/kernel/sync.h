#pragma once
#include "platform.h"

typedef struct {
    int total;
    int waiting;
    int generation;
} Barrier;

static inline void Barrier_Wait(Barrier *b) {
    int generation = __atomic_load_n(&b->generation, __ATOMIC_ACQUIRE);
    if (__atomic_add_fetch(&b->waiting, 1, __ATOMIC_ACQ_REL) == b->total) {
        __atomic_store_n(&b->waiting, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&b->generation, generation + 1, __ATOMIC_RELEASE);
        Platform_SignalEvent();
        return;
    }
    while (__atomic_load_n(&b->generation, __ATOMIC_ACQUIRE) == generation)
        Platform_WaitForEvent();
}
