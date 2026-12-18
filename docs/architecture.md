# boot notes

`src/kernel/demo/donut.c` has the torus, lighting and frame loop. The
renderer is in `src/kernel/gfx/`. Each core draws its own eight-row bands
of the screen. Set `FRAME_RATE_LIMIT` to `0` to see how fast it can draw
with the frame pacing off.

## arm64

QEMU loads the ELF at `0x40100000` and starts CPU 0 in `boot.S`. The
other cores come up through PSCI and get their own stacks. `cpu_setup`
can run before caches are on because it only uses the static page table.
The first GiB of the identity map is device memory. The next three are
cacheable RAM.

`platform.c` sets up the timer and wakes the other cores for each frame.
The timer and GIC wake a core from `wfi` while interrupts are masked.
`ramfb.c` hands the framebuffer to QEMU through `fw_cfg`.

## x86-64

On the hard disk the BIOS starts the MBR, which loads stage 1 from the
partition. The floppy starts at stage 1. Stage 1 reads stage 2 into
`0x500`. Stage 2 switches to protected mode, finds `/boot/kernel.elf`
with the FAT driver, and loads it at `0x100000`. The kernel entry sets up
the identity map and switches to long mode before calling C.

The loading window is 1–16 MiB. Stage 2 uses the BIOS memory map to
check that each segment lands in usable RAM.

## debugging

`make gdb` starts QEMU paused on port 1234. Use the `kernel.elf` beside
the build's `debug.log` for symbols. On x86-64 there's also a
`stage2.elf` for the loader. [Bochs notes](bochs-macos.md)
