PROGRAM_NAME = text_editor
OBJ_DIR = ../../output/programs/$(PROGRAM_NAME)

CC = i386-elf-gcc
CFLAGS = -w -ffreestanding -m32 -fno-pie -nostdlib -fno-builtin

NSM = nasm
NSMFLAGS = -f elf32

all:
	mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) -c text_editor.c -o $(OBJ_DIR)/text_editor.o
	i386-elf-ld -m elf_i386 -T ../../../programs/program_linker.ld --oformat elf32-i386 -o $(OBJ_DIR)/text_editor.elf $(OBJ_DIR)/text_editor.o
