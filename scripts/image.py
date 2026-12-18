import argparse, os, shutil, struct, subprocess, tempfile
from pathlib import Path
SECTOR = 512

def run(*args):
    subprocess.run([str(a) for a in args], check=True, stdout=subprocess.DEVNULL)

def build(build_dir, kind):
    stage1 = (build_dir/'stage1.bin').read_bytes()
    stage2 = (build_dir/'stage2.bin').read_bytes()
    count = (len(stage2)+511)//512
    if len(stage1)!=512 or stage1[510:]!=b'\x55\xaa':
        raise ValueError('Invalid stage 1 boot sector')
    if not 0 < count <= (0x7000-0x500)//512:
        raise ValueError('Stage 2 exceeds the reserved low-memory load area')
    # finish the image in a seperate file so qemu cant open a half-built disk
    with tempfile.TemporaryDirectory(dir=build_dir) as td:
        tmp = Path(td); volume=tmp/'volume.img'; image=tmp/'os.img'
        disk = kind=='disk'
        offset = 2048 if disk else 0
        sectors = 262144-offset if disk else 2880
        with volume.open('wb') as f: f.truncate(sectors*SECTOR)
        run('mkfs.fat','-F','32' if disk else '12','-s','1','-n','DONUT',
            '-R','32' if disk else str(count+1),'-h',str(offset), volume)
        with volume.open('rb') as f: boot = bytearray(f.read(512))
        header_end=90 if disk else 62
        boot[:3]=stage1[:3]; boot[header_end:]=stage1[header_end:]
        struct.pack_into('<IIH',boot,496,1,0,count)
        with volume.open('r+b') as f:
            f.write(boot)
            if disk:
                backup=struct.unpack_from('<H',boot,50)[0]
                if backup and backup < 32:
                    f.seek(backup*512);f.write(boot)
            else:
                f.seek(512);f.write(stage2)
        run('mmd','-i',volume,'::boot')
        run('mcopy','-i',volume,build_dir/'kernel-stripped.elf','::boot/kernel.elf')
        if disk:
            mbr=bytearray((build_dir/'mbr.bin').read_bytes())
            struct.pack_into('<B3sB3sII',mbr,446,0x80,b'\xfe\xff\xff',0x0c,b'\xfe\xff\xff',offset,sectors)
            with image.open('wb') as f:
                f.truncate((offset+sectors)*512);f.seek(0);f.write(mbr)
                f.seek(512);f.write(stage2);f.seek(offset*512)
                with volume.open('rb') as src: shutil.copyfileobj(src,f)
        else:
            volume.rename(image)
        os.replace(image,build_dir/'os.img')
    print(f'Built {build_dir / "os.img"}: {"FAT32 hard disk" if disk else "FAT12 floppy"}, stage 2 {len(stage2)} bytes')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--kind',choices=['disk','floppy'],required=True)
    a=p.parse_args();build(a.build,a.kind)
