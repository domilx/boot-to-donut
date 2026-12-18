import os, subprocess, sys
from pathlib import Path

def qemu_args(image,kind):
    return ['qemu-system-x86_64','-m','128M','-drive',
            f'file={image},format=raw,if={"ide" if kind=="disk" else "floppy"}',
            '-boot','c' if kind=='disk' else 'a','-no-reboot',
            '-display','cocoa,zoom-to-fit=on',
            '-debugcon',f'file:{image.parent / "debug.log"}','-global','isa-debugcon.iobase=0xe9']

def host_cpus():
    if sys.platform=='darwin':
        try: return int(subprocess.check_output(['sysctl','-n','hw.perflevel0.physicalcpu'],text=True))
        except (OSError,ValueError,subprocess.CalledProcessError): pass
    return os.cpu_count() or 1

def aarch64_accel():
    native=sys.platform=='darwin' and os.uname().machine=='arm64'
    accel=os.environ.get('OSDEV_ACCEL','hvf' if native else 'tcg')
    return ['-accel',accel,'-cpu','host' if accel=='hvf' else 'max']

def qemu_args_aarch64(kernel,serial):
    cpus=min(8,host_cpus())
    return ['qemu-system-aarch64','-M','virt,gic-version=3',*aarch64_accel(),'-smp',str(cpus),'-m','512M',
            '-kernel',str(kernel),'-device','ramfb','-no-reboot',
            '-display','cocoa,zoom-to-fit=on',*serial]

def launch_aarch64(mode,kernel):
    kernel=kernel.resolve()
    log=kernel.parent/'debug.log'
    args=qemu_args_aarch64(kernel,['-chardev',f'stdio,id=console,signal=off,logfile={log}','-serial','chardev:console'])
    if mode=='gdb-aarch64':
        args+=['-S','-gdb','tcp:127.0.0.1:1234']
        print(f'QEMU paused. Connect GDB to localhost:1234; symbols: {kernel}',flush=True)
    os.execvp(args[0],args)

def launch(mode,image,kind):
    if mode in ('run-aarch64','gdb-aarch64'):
        return launch_aarch64(mode,image)
    image=image.resolve()
    if mode=='bochs':
        binary=Path.home()/'.local/opt/bochs-gui/3.1/Bochs Enhanced Debugger.app/Contents/MacOS/bochs'
        if not binary.is_file(): sys.exit('Enhanced Bochs is missing. See docs/bochs-macos.md.')
        config=image.parent/'bochs.cfg'
        storage=(f'ata0-master: type=disk, path="{image}", mode=flat\nboot: disk' if kind=='disk'
                 else f'floppya: 1_44="{image}", status=inserted\nboot: floppy')
        config.write_text('megs: 128\nromimage: file="$BXSHARE/BIOS-bochs-legacy", address=0xffff0000\n'
            'vgaromimage: file="$BXSHARE/VGABIOS-lgpl-latest.bin"\n'+storage+
            '\nmouse: enabled=0\ndisplay_library: sdl2, options="no_gui_console"\n'
            f'log: {image.parent / "bochs.log"}\nport_e9_hack: enabled=1\n')
        args=[str(binary),'-q','-f',str(config),'-dbg_gui']
        if os.environ.get('OSDEV_BOCHS_RC'):
            args+=['-rc',os.environ['OSDEV_BOCHS_RC']]
        os.execv(str(binary),args)
    args=qemu_args(image,kind)
    if mode=='gdb':
        args+=['-S','-gdb','tcp:127.0.0.1:1234']
        print(f'QEMU paused. Connect GDB to localhost:1234; symbols: {image.parent / "kernel.elf"}',flush=True)
    os.execvp(args[0],args)
if __name__=='__main__': launch(sys.argv[1],Path(sys.argv[2]),sys.argv[3] if len(sys.argv)>3 else None)
