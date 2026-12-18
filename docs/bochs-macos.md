# bochs on my mac

I use `make debug ARCH=x86_64` for the enhanced debugger. Add
`IMAGE=floppy` to debug the floppy. The command box is at the bottom of
the debugger window. Set a breakpoint with `lb 0x7c00`, then `c` to run.
`s` steps and `q` quits. I use `lb 0x500` for stage 2 and `lb 0x100000`
for the kernel entry.

The launcher looks in `~/.local/opt/bochs-gui/3.1` and writes `bochs.cfg`
beside the image. My Bochs build uses GTK3 with the macOS main-thread
patch and depends on Homebrew GTK3 and SDL2. The patches and rebuild
notes are in that installation's `build-support` directory.
