# AstraFlux Makefile

ARCH ?= x86_64
KERNEL := astflux/build/kernel.elf
ISO := astflux/build/astraflux.iso

AS := as
CC := gcc
LD := ld

ASFLAGS := --64
CFLAGS := -m64 -mabi=sysv -nostdlib -fno-builtin -fno-stack-protector -ffreestanding -mcmodel=small -Iastflux/kernel -fno-asynchronous-unwind-tables -fno-omit-frame-pointer -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -D_INC_CRTDEFS -D_AMD64_ -g
LDFLAGS := -n -T astflux/build/linker.ld --image-base 0x0

# Source files
ASM_SOURCES := astflux/kernel/arch/x86_64/boot.s \
               astflux/kernel/arch/x86_64/gdt.s \
               astflux/kernel/arch/x86_64/idt_stubs.s \
               astflux/kernel/arch/x86_64/syscall_entry.s
C_SOURCES := astflux/kernel/kernel.c \
            astflux/kernel/log.c \
            astflux/kernel/mm/pmm.c \
            astflux/kernel/mm/vmm.c \
            astflux/kernel/mm/heap.c \
            astflux/kernel/task.c \
            astflux/kernel/syscall.c \
            astflux/kernel/signal.c \
            astflux/kernel/elf.c \
             astflux/kernel/fs/vfs.c \
             astflux/kernel/fs/ramfs.c \
             astflux/kernel/fs/pipe.c \
             astflux/kernel/drivers/timer.c \
             astflux/kernel/drivers/keyboard.c \
             astflux/kernel/drivers/serial.c \
             astflux/kernel/arch/x86_64/idt.c \
             astflux/kernel/lib/string.c \
             astflux/kernel/lib/stdio.c \
             astflux/kernel/drivers/video/vga.c \
             astflux/kernel/tty.c \
             astflux/kernel/console.c \
             astflux/kernel/pty.c

# Generate object file names
ASM_OBJECTS := $(ASM_SOURCES:.s=.o)
C_OBJECTS := $(C_SOURCES:.c=.o)

.PHONY: all clean iso run run_iso

all: $(KERNEL)

$(KERNEL): $(ASM_OBJECTS) $(C_OBJECTS)
	$(LD) $(LDFLAGS) -o astflux/build/kernel.tmp $(ASM_OBJECTS) $(C_OBJECTS)
	objcopy -O elf32-i386 astflux/build/kernel.tmp $(KERNEL)

# Rule for 32-bit assembly (boot.s)
astflux/kernel/arch/x86_64/boot.o: astflux/kernel/arch/x86_64/boot.s
	$(AS) $(ASFLAGS) $< -o $@

# Rule for 64-bit assembly (entry.s, etc)
%.o: %.s
	$(AS) $(ASFLAGS) $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

iso: $(ISO)

$(ISO): $(KERNEL)
	powershell -Command "New-Item -ItemType Directory -Force -Path astflux/build/isofiles/boot/grub"
	powershell -Command "Copy-Item $(KERNEL) astflux/build/isofiles/boot/kernel.elf"
	powershell -Command "Copy-Item astflux/boot/grub/grub.cfg astflux/build/isofiles/boot/grub/grub.cfg"
	grub-mkrescue -o $(ISO) astflux/build/isofiles
	powershell -Command "Remove-Item -Recurse -Force astflux/build/isofiles"

run: $(KERNEL)
	qemu-system-x86_64 -kernel $(KERNEL) -serial stdio -vga std -m 512M -d int,cpu_reset -no-reboot

run_iso: $(ISO)
	qemu-system-x86_64 -cdrom $(ISO) -serial stdio -vga std -m 512M -d int,cpu_reset -no-reboot

clean:
	-del /f /q astflux\kernel\arch\x86_64\*.o
	-del /f /q astflux\kernel\*.o
	-del /f /q astflux\kernel\mm\*.o
	-del /f /q astflux\kernel\fs\*.o
	-del /f /q astflux\kernel\drivers\*.o
	-del /f /q astflux\kernel\drivers\video\*.o
	-del /f /q astflux\kernel\lib\*.o
	-del /f /q $(subst /,\,$(KERNEL))
	-del /f /q $(subst /,\,$(ISO))
