import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from emulator import qemu_args, qemu_args_aarch64


def boot(arch, image, kind):
    with tempfile.TemporaryDirectory() as tmp:
        log = Path(tmp) / "boot.log"
        if arch == "aarch64":
            args = qemu_args_aarch64(image, ["-serial", f"file:{log}"])
        else:
            args = qemu_args(image, kind)
            args[args.index("-debugcon") + 1] = f"file:{log}"
            args += ["-serial", "none", "-snapshot"]
        args[args.index("-display") + 1] = "none"
        args += ["-monitor", "none"]

        with subprocess.Popen(args, stdout=subprocess.DEVNULL) as qemu:
            try:
                deadline = time.monotonic() + 15
                output = ""
                while time.monotonic() < deadline:
                    if log.exists():
                        output = log.read_text(errors="replace")
                    if "PANIC" in output:
                        break
                    if "fps:" in output:
                        print(f"{arch}: booted and rendering")
                        return
                    if qemu.poll() is not None:
                        break
                    time.sleep(0.1)
                raise SystemExit(f"{arch}: didn't reach the donut\n{output}")
            finally:
                if qemu.poll() is None:
                    qemu.terminate()
                    try:
                        qemu.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        qemu.kill()


if __name__ == "__main__":
    boot(sys.argv[1], Path(sys.argv[2]).resolve(), sys.argv[3])
