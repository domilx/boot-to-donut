# boot to donut

i wanted to see if i could get a little kernel to boot and put something on
screen. i picked a spinning donut. getting to the part where it spins took a
while.

![the donut running in QEMU](docs/donut.png)

## run it

i run this on an apple silicon mac. with homebrew installed:

```sh
make setup
make run
```

the donut is in the QEMU window. i leave the frame rate in the terminal so i
can see when i've made it worse.

i also got the same donut running on x86-64 with a BIOS bootloader. that's
`make run ARCH=x86_64`, or add `IMAGE=floppy` if you want the floppy version.
`make test` just checks that it boots and starts drawing.

## where i change things

- the shape, lighting, and spin are in [donut.c](src/kernel/demo/donut.c).
- i kept the triangle drawing in [gfx/](src/kernel/gfx/).
- the x86 bootloader reads the kernel off disk with [fat.c](src/bootloader/stage2/fat/fat.c).
