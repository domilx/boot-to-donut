.DEFAULT_GOAL := all
ARCH ?= aarch64
CONFIG ?= debug
IMAGE ?= disk
PYTHON ?= python3
export PATH := /opt/homebrew/bin:/opt/homebrew/sbin:/usr/local/bin:/usr/local/sbin:$(PATH)

ifneq ($(filter $(ARCH),aarch64 x86_64),$(ARCH))
$(error ARCH must be aarch64 or x86_64)
endif
ifneq ($(filter $(CONFIG),debug release),$(CONFIG))
$(error CONFIG must be debug or release)
endif
ifneq ($(filter $(IMAGE),disk floppy),$(IMAGE))
$(error IMAGE must be disk or floppy)
endif

OPT := $(if $(filter release,$(CONFIG)),-O2,-Og)
WARNINGS := -Wall -Wextra -Werror
CFLAGS = -ffreestanding -fno-pie -fno-stack-protector -fno-builtin -fno-omit-frame-pointer -g $(WARNINGS) $(OPT) -std=c11 -MMD -MP
LDFLAGS := -nostdlib -no-pie -Wl,--build-id=none,-z,noexecstack
KERNEL_CROSS := $(ARCH)-elf-
KCC := $(KERNEL_CROSS)gcc
KERNEL_CFLAGS = $(CFLAGS) -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns $(KERNEL_ARCH_FLAGS)
CPPFLAGS_KERNEL := -Isrc -Isrc/kernel
KERNEL_DIR := src/kernel/arch/$(ARCH)
KERNEL_C := $(wildcard src/kernel/*.c src/kernel/*/*.c $(KERNEL_DIR)/*.c) src/common/memory.c

ifeq ($(ARCH),aarch64)
BUILD := build/aarch64/$(CONFIG)
TARGET := $(BUILD)/kernel.elf
KERNEL_ARCH_FLAGS := -march=armv8-a -mno-outline-atomics
KERNEL_ASM := $(patsubst src/%.S,$(BUILD)/kernel-obj/%.o,$(wildcard $(KERNEL_DIR)/*.S))
else
BUILD := build/x86_64/$(CONFIG)/$(IMAGE)
TARGET := $(BUILD)/os.img
KERNEL_ARCH_FLAGS := -mno-red-zone -mcmodel=small
KERNEL_ASM := $(patsubst src/%.asm,$(BUILD)/kernel-obj/%.o,$(wildcard $(KERNEL_DIR)/*.asm))
endif

KERNEL_OBJS := $(patsubst src/%.c,$(BUILD)/kernel-obj/%.o,$(KERNEL_C)) $(KERNEL_ASM)

# keep the donut moving even in a debug build
$(BUILD)/kernel-obj/kernel/gfx/%.o $(BUILD)/kernel-obj/kernel/demo/donut.o: OPT := -O2
$(BUILD)/kernel-obj/kernel/arch/aarch64/exceptions.o: KERNEL_ARCH_FLAGS += -mgeneral-regs-only

.PHONY: all help setup doctor run debug bochs gdb test clean rebuild compdb
all: $(TARGET) compdb

help:
	@printf '%s\n' 'make             Build the OS' \
		'make run         Open QEMU' \
		'make gdb         Start QEMU paused, GDB on localhost:1234' \
		'make test        Boot once in QEMU without a window' \
		'make clean       Clear this build' \
		'make setup       Install Mac build dependencies' \
		'make doctor      Check installed tools' \
		'ARCH=aarch64     ARM64 on Apple silicon (default)' \
		'ARCH=x86_64      x86-64 with the BIOS bootloader' \
		'CONFIG=release   Optimized build (default: debug)' \
		'make debug       x86_64 only: Bochs enhanced debugger' \
		'IMAGE=floppy     x86_64 only: FAT12 floppy (default: FAT32 hard disk)'

setup:
	@sh scripts/setup.sh
doctor:
	@$(PYTHON) scripts/doctor.py
compdb:
	@$(PYTHON) scripts/compdb.py $(ARCH)
test: $(TARGET)
	@$(PYTHON) tests/boot_test.py $(ARCH) $(TARGET) $(IMAGE)

clean:
	rm -rf $(BUILD)
rebuild:
	$(MAKE) clean
	$(MAKE) all

$(BUILD)/kernel-obj/%.o: src/%.c Makefile
	@mkdir -p $(@D)
	$(KCC) $(KERNEL_CFLAGS) $(CPPFLAGS_KERNEL) -c $< -o $@
$(BUILD)/kernel.elf: $(KERNEL_OBJS) $(KERNEL_DIR)/linker.ld
	$(KCC) $(LDFLAGS) -Wl,-z,max-page-size=0x1000,-T,$(KERNEL_DIR)/linker.ld,-Map,$(BUILD)/kernel.map -o $@ $(KERNEL_OBJS) -lgcc

ifeq ($(ARCH),aarch64)
run: $(TARGET)
	@$(PYTHON) scripts/emulator.py run-aarch64 $(TARGET)
gdb: $(TARGET) compdb
	@$(PYTHON) scripts/emulator.py gdb-aarch64 $(TARGET)
debug bochs:
	@echo 'Bochs emulates x86 only. Use make gdb, or make debug ARCH=x86_64.' >&2; exit 1
$(BUILD)/kernel-obj/%.o: src/%.S Makefile
	@mkdir -p $(@D)
	$(KCC) $(KERNEL_CFLAGS) $(CPPFLAGS_KERNEL) -c $< -o $@
else
LOADER_CROSS := i686-elf-
LOADER_CC := $(LOADER_CROSS)gcc
LOADER_CFLAGS = $(CFLAGS) -mno-sse -mno-mmx -mpreferred-stack-boundary=2
CPPFLAGS_LOADER := -Isrc -Isrc/bootloader/stage2
STAGE2_DIR := src/bootloader/stage2
STAGE2_C := $(wildcard $(STAGE2_DIR)/*.c $(STAGE2_DIR)/*/*.c) src/common/memory.c
STAGE2_ASM := $(wildcard $(STAGE2_DIR)/*.asm)
STAGE2_OBJS := $(patsubst src/%.c,$(BUILD)/loader-obj/%.o,$(STAGE2_C)) $(patsubst src/%.asm,$(BUILD)/loader-obj/%.o,$(STAGE2_ASM))

run: $(TARGET)
	@$(PYTHON) scripts/emulator.py run $(TARGET) $(IMAGE)
debug bochs: $(TARGET)
	@$(PYTHON) scripts/emulator.py bochs $(TARGET) $(IMAGE)
gdb: $(TARGET) compdb
	@$(PYTHON) scripts/emulator.py gdb $(TARGET) $(IMAGE)

$(BUILD)/loader-obj/%.o: src/%.c Makefile
	@mkdir -p $(@D)
	$(LOADER_CC) $(LOADER_CFLAGS) $(CPPFLAGS_LOADER) -c $< -o $@
$(BUILD)/loader-obj/%.o: src/%.asm Makefile
	@mkdir -p $(@D)
	nasm -f elf32 -g -F dwarf $< -o $@
$(BUILD)/kernel-obj/%.o: src/%.asm Makefile
	@mkdir -p $(@D)
	nasm -f elf64 -g -F dwarf $< -o $@
$(BUILD)/stage1.bin: src/bootloader/stage1/boot.asm Makefile
	@mkdir -p $(@D)
	nasm -f bin -DFS_FAT32=$(if $(filter disk,$(IMAGE)),1,0) $< -o $@
$(BUILD)/mbr.bin: src/bootloader/stage1/mbr.asm Makefile
	@mkdir -p $(@D)
	nasm -f bin $< -o $@
$(BUILD)/stage2.elf: $(STAGE2_OBJS) $(STAGE2_DIR)/linker.ld
	$(LOADER_CC) $(LDFLAGS) -Wl,-T,$(STAGE2_DIR)/linker.ld,-Map,$(BUILD)/stage2.map -o $@ $(STAGE2_OBJS) -lgcc
$(BUILD)/stage2.bin: $(BUILD)/stage2.elf
	$(LOADER_CROSS)objcopy -O binary $< $@
$(BUILD)/kernel-stripped.elf: $(BUILD)/kernel.elf
	$(KERNEL_CROSS)strip -o $@ $<
$(TARGET): $(BUILD)/stage1.bin $(BUILD)/stage2.bin $(BUILD)/kernel-stripped.elf $(if $(filter disk,$(IMAGE)),$(BUILD)/mbr.bin) scripts/image.py
	$(PYTHON) scripts/image.py --build $(BUILD) --kind $(IMAGE)

-include $(STAGE2_OBJS:.o=.d)
endif
-include $(KERNEL_OBJS:.o=.d)
