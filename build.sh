#!/bin/bash
set -e

mkdir -p build iso/boot
rm -f build/*.o

gcc -m32 -x assembler-with-cpp -Os -march=i486 -fomit-frame-pointer -c kernel/base/asm/doom.s -o build/doom_asm.o
nasm -f elf32 kernel/base/assembly/boot.s -o build/boot.o
nasm -f elf32 kernel/base/C/mouse_hw.s -o build/mouse_hw.o
nasm -f elf32 kernel/base/C/hyperc_hw.s -o build/hyperc_hw.o
nasm -f elf32 kernel/base/assembly/disk_io.s -o build/disk_io.o
nasm -f elf32 kernel/base/HXFS/hxfs_sig.s -o build/hxfs_sig.o
nasm -f elf32 kernel/base/assembly/hyperc_ring0.s -o build/hyperc_ring0.o
nasm -f elf32 kernel/base/assembly/hyperc_loader.s -o build/hyperc_loader.o

rustc --target i686-unknown-linux-gnu --crate-type staticlib \
      -C panic=abort -C relocation-model=static \
      -O kernel/base/rust/lib.rs -o build/librust_memfs.a

for f in kernel idt mouse keyboard ata installer doom_game net_e1000; do
    gcc -m32 -ffreestanding -fno-stack-protector -mno-sse -Os -march=i486 -mtune=generic -fomit-frame-pointer -Os -march=i486 -fomit-frame-pointer -c kernel/base/C/$f.c -o build/$f.o
done

for src in kernel/base/gui/*.cpp kernel/base/filemaker/file.cpp kernel/base/software/*.cpp; do
    base=$(basename "$src" .cpp)
    g++ -m32 -ffreestanding -fno-stack-protector -mno-sse -Os -march=i486 -mtune=generic -fomit-frame-pointer -Ibrowser -fno-exceptions -fno-rtti -fno-threadsafe-statics -c "$src" -o "build/$base.o"
done

OBJS=$(ls build/*.o | grep -v "build/boot.o")
ld -m elf_i386 -T linker.ld -o iso/boot/hxos2.bin build/boot.o $OBJS build/librust_memfs.a

gcc -m32 -x assembler-with-cpp -DREAL_GRUB_IMG -Os -march=i486 -fomit-frame-pointer -c kernel/base/asm/doom.s -o build/doom_asm.o
ld -m elf_i386 -T linker.ld -o iso/boot/hxos2.bin build/boot.o $OBJS build/librust_memfs.a
grub-mkrescue --locales="" --themes="" --fonts="" -o hxos2.iso iso
[ -f hxos2_disk.img ] || dd if=/dev/zero of=hxos2_disk.img bs=1M count=64

qemu-system-i386 -m 512M -drive file=hxos2_disk.img,format=raw -cdrom hxos2.iso -boot order=d -vga std -display gtk,zoom-to-fit=off -audiodev pa,id=snd0 -machine pcspk-audiodev=snd0 -nic user,model=e1000
