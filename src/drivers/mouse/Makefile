DRIVER_NAME = mouse
OBJ_DIR = ../../../output/drivers/$(DRIVER_NAME)

CC = i386-elf-gcc
CFLAGS = -w -ffreestanding -m32 -fno-pie -nostdlib

NSM = nasm
NSMFLAGS = -f elf32

all:
	mkdir -p $(OBJ_DIR)
	$(CC) $(CFLAGS) -c mouse.c -o $(OBJ_DIR)/mouse.o
	$(NSM) $(NSMFLAGS) mouse_handler.asm -o $(OBJ_DIR)/mouse_handler.o
