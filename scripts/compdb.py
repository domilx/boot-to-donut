import json
import sys
from pathlib import Path

root = Path(__file__).resolve().parent.parent
arch = sys.argv[1]
other = "x86_64" if arch == "aarch64" else "aarch64"
kernel_flags = ["-march=armv8-a"] if arch == "aarch64" else ["-mno-red-zone"]
folders = [
    ("kernel", f"{arch}-elf-gcc", kernel_flags),
    ("common", f"{arch}-elf-gcc", kernel_flags),
    ("bootloader/stage2", "i686-elf-gcc", ["-mno-sse", "-mno-mmx"]),
]

commands = []
for folder, cc, flags in folders:
    include = root / "src" / folder
    for source in sorted(include.rglob("*.c")):
        if source.is_relative_to(root / "src" / "kernel" / "arch" / other):
            continue
        args = [
            cc, "-std=c11", "-ffreestanding", "-fno-builtin", "-fno-pie",
            "-g", "-Wall", "-Wextra", f"-I{root / 'src'}", f"-I{include}",
            *flags, "-c", str(source),
        ]
        commands.append({"directory": str(root), "file": str(source), "arguments": args})

out = root / "compile_commands.json"
contents = json.dumps(commands, indent=2) + "\n"
if not out.exists() or out.read_text() != contents:
    out.write_text(contents)
