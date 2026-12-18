import shutil, subprocess, sys
missing = []
for tool in ['i686-elf-gcc', 'i686-elf-objcopy', 'x86_64-elf-gcc', 'aarch64-elf-gcc', 'nasm',
             'qemu-system-x86_64', 'qemu-system-aarch64', 'mkfs.fat', 'mcopy', 'mmd']:
    path = shutil.which(tool)
    print(f'{tool}: {path or "MISSING"}')
    if not path: missing.append(tool)
if missing:
    sys.exit('Run make setup to install missing tools.')
for compiler in ('i686-elf-gcc', 'x86_64-elf-gcc', 'aarch64-elf-gcc'):
    print('Target:', subprocess.check_output([compiler, '-dumpmachine'], text=True).strip())
accels = subprocess.run(['qemu-system-aarch64', '-accel', 'help'], capture_output=True, text=True).stdout
print('Hypervisor.framework acceleration:', 'available' if 'hvf' in accels else 'MISSING (ARM64 will be emulated)')
