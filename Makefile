# AstraFlux Makefile

ARCH ?= x86_64
KERNEL := astflux/build/kernel.elf
ISO := astflux/build/astraflux.iso

AS := as
CC := gcc
LD := ld

ASFLAGS := --64
CFLAGS := -m64 -mabi=sysv -nostdlib -fno-builtin -fno-stack-protector -ffreestanding -mcmodel=small -Iastflux/kernel -fno-asynchronous-unwind-tables -fno-omit-frame-pointer -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -D_INC_CRTDEFS -D_AMD64_ -g
LDFLAGS := -T astflux/build/linker.ld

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
            astflux/kernel/mm/shm.c \
            astflux/kernel/task.c \
            astflux/kernel/syscall.c \
            astflux/kernel/sys/brk.c \
            astflux/kernel/signal.c \
            astflux/kernel/elf.c \
             astflux/kernel/fs/vfs.c \
             astflux/kernel/fs/ramfs.c \
             astflux/kernel/fs/pipe.c \
             astflux/kernel/drivers/timer.c \
             astflux/kernel/drivers/keyboard.c \
             astflux/kernel/drivers/mouse.c \
             astflux/kernel/drivers/serial.c \
             astflux/kernel/arch/x86_64/idt.c \
             astflux/kernel/lib/string.c \
             astflux/kernel/lib/stdio.c \
             astflux/kernel/drivers/video/vga.c \
             astflux/kernel/drivers/video/fb.c \
             astflux/kernel/tty.c \
             astflux/kernel/console.c \
             astflux/kernel/pty.c

USER_PROGRAMS := astflux/build/flex.elf \
                 astflux/build/composer.elf \
                 astflux/build/explorer.elf \
                 astflux/build/ps.elf \
                 astflux/build/mem.elf \
                 astflux/build/kill.elf \
                 astflux/build/cat.elf

USER_CFLAGS := -m64 -mabi=sysv -nostdlib -fno-бuiltin -fno-stack-protector -ffreestanding -mcmodel=small -Iastflux/user/include -Iastflux/kernel -g
USER_LDFLAGS := -T astflux/user/user.ld

LIBUSER_SOURCES := astflux/user/lib/astflux.c
LIBUSER_OBJECTS := $(LIBUSER_SOURCES:.c=.o)

# Generate object file names
ASM_OBJECTS := $(ASM_SOURCES:.s=.o)
C_OBJECTS := $(C_SOURCES:.c=.o)

.PHONY: all clean iso run run_iso user

all: $(KERNEL) user

user: $(LIBUSER_OBJECTS) $(USER_PROGRAMS)

astflux/user/lib/astflux.o: astflux/user/lib/astflux.c
	$(CC) $(USER_CFLAGS) -c $< -o $@

astflux/build/flex.elf: astflux/user/flex.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/flex.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/flex.o $(LIBUSER_OBJECTS)

astflux/build/composer.elf: astflux/user/composer.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/composer.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/composer.o $(LIBUSER_OBJECTS)

astflux/build/explorer.elf: astflux/user/explorer.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/explorer.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/explorer.o $(LIBUSER_OBJECTS)

astflux/build/ps.elf: astflux/user/ps.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/ps.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/ps.o $(LIBUSER_OBJECTS)

astflux/build/mem.elf: astflux/user/mem.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/mem.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/mem.o $(LIBUSER_OBJECTS)

astflux/build/kill.elf: astflux/user/kill.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/kill.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/kill.o $(LIBUSER_OBJECTS)

astflux/build/cat.elf: astflux/user/cat.c $(LIBUSER_OBJECTS)
	$(CC) $(USER_CFLAGS) -c $< -o astflux/user/cat.o
	$(LD) $(USER_LDFLAGS) -o $@ astflux/user/cat.o $(LIBUSER_OBJECTS)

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

$(ISO): $(KERNEL) $(USER_PROGRAMS)
	powershell -Command "New-Item -ItemType Directory -Force -Path astflux/build/isofiles/boot/grub"
	powershell -Command "Copy-Item $(KERNEL) astflux/build/isofiles/boot/kernel.elf"
	powershell -Command "Copy-Item astflux/build/flex.elf astflux/build/isofiles/boot/flex.elf"
	powershell -Command "Copy-Item astflux/build/composer.elf astflux/build/isofiles/boot/composer.elf"
	powershell -Command "Copy-Item astflux/build/explorer.elf astflux/build/isofiles/boot/explorer.elf"
	powershell -Command "Copy-Item astflux/boot/grub/grub.cfg astflux/build/isofiles/boot/grub/grub.cfg"
	grub-mkrescue -o $(ISO) astflux/build/isofiles
	powershell -Command "Remove-Item -Recurse -Force astflux/build/isofiles"

run: $(KERNEL) user
	qemu-system-x86_64 -kernel $(KERNEL) -initrd "astflux/build/flex.elf,astflux/build/composer.elf,astflux/build/explorer.elf,astflux/build/ps.elf,astflux/build/mem.elf" -serial stdio -vga std -m 512M -no-reboot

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
