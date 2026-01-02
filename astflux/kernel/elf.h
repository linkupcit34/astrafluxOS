#ifndef ELF_H
#define ELF_H

#include <stdint.h>
#include <stddef.h>
#include "fs/vfs.h"

#define ELF_MAGIC 0x464C457F // "\x7FELF"

typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} elf64_header_t;

#define PT_NULL    0
#define PT_LOAD    1
#define PT_DYNAMIC 2
#define PT_INTERP  3
#define PT_NOTE    4
#define PT_SHLIB   5
#define PT_PHDR    6

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} elf64_phdr_t;

#define PF_X 0x1
#define PF_W 0x2
#define PF_R 0x4

/**
 * @brief Loads an ELF executable from VFS and creates a process.
 * @param path Path to the ELF file.
 * @return 0 on success, -1 on failure.
 */
#include "task.h"

int elf_load(const char* path);
task_t* elf_load_task(const char* path);

/**
 * @brief Replaces the current process image with a new ELF executable.
 * @param path Path to the ELF file.
 * @param argv NULL-terminated array of arguments.
 * @return Does not return on success, -1 on failure.
 */
int elf_exec(const char* path, char* const argv[]);

#endif
