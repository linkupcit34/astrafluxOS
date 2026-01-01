#include "ramfs.h"
#include "mm/heap.h"
#include "lib/string.h"
#include "elf.h"
#include "log.h"

typedef struct ramfs_node {
    char name[128];
    vfs_node_type_t type;
    uint8_t* data;
    size_t size;
    struct ramfs_node* next;    // Next in directory
    struct ramfs_node* children; // If directory
} ramfs_node_t;

static vfs_ops_t ramfs_ops;

static vfs_node_t* ramfs_to_vfs(ramfs_node_t* rnode) {
    if (!rnode) return NULL;
    vfs_node_t* vnode = kmalloc(sizeof(vfs_node_t));
    memset(vnode, 0, sizeof(vfs_node_t));
    strncpy(vnode->name, rnode->name, VFS_MAX_PATH);
    vnode->type = rnode->type;
    vnode->size = rnode->size;
    vnode->ops = &ramfs_ops;
    vnode->private_data = rnode;
    return vnode;
}

static vfs_node_t* ramfs_finddir(vfs_node_t* node, const char* name) {
    ramfs_node_t* rnode = (ramfs_node_t*)node->private_data;
    if (rnode->type != VFS_DIRECTORY) return NULL;

    ramfs_node_t* child = rnode->children;
    while (child) {
        if (strcmp(child->name, name) == 0) {
            return ramfs_to_vfs(child);
        }
        child = child->next;
    }
    return NULL;
}

static size_t ramfs_read(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    ramfs_node_t* rnode = (ramfs_node_t*)node->private_data;
    if (rnode->type != VFS_FILE) return 0;

    if (offset >= rnode->size) return 0;
    if (offset + size > rnode->size) size = rnode->size - offset;

    memcpy(buffer, rnode->data + offset, size);
    return size;
}

static size_t ramfs_write(vfs_node_t* node, size_t offset, size_t size, uint8_t* buffer) {
    ramfs_node_t* rnode = (ramfs_node_t*)node->private_data;
    if (rnode->type != VFS_FILE) return 0;

    // For now, simple fixed-size write or expand if needed
    if (offset + size > rnode->size) {
        // Simple reallocation logic could go here
        uint8_t* new_data = kmalloc(offset + size);
        if (rnode->data) {
            memcpy(new_data, rnode->data, rnode->size);
            kfree(rnode->data);
        }
        rnode->data = new_data;
        rnode->size = offset + size;
    }

    memcpy(rnode->data + offset, buffer, size);
    return size;
}

// Helper to create a file in RAMFS
void ramfs_add_file(ramfs_node_t* root, const char* name, const char* content) {
    ramfs_node_t* new_file = kmalloc(sizeof(ramfs_node_t));
    memset(new_file, 0, sizeof(ramfs_node_t));
    strncpy(new_file->name, name, 128);
    new_file->type = VFS_FILE;
    new_file->size = strlen(content);
    new_file->data = kmalloc(new_file->size + 1);
    memcpy(new_file->data, content, new_file->size + 1);

    new_file->next = root->children;
    root->children = new_file;
}

// Helper to create a dummy ELF file
void ramfs_add_dummy_elf(ramfs_node_t* root, const char* name) {
    size_t elf_size = sizeof(elf64_header_t) + sizeof(elf64_phdr_t) + 64; // header + phdr + some code
    uint8_t* elf_data = kmalloc(elf_size);
    memset(elf_data, 0, elf_size);

    elf64_header_t* header = (elf64_header_t*)elf_data;
    header->e_ident[0] = 0x7F;
    header->e_ident[1] = 'E';
    header->e_ident[2] = 'L';
    header->e_ident[3] = 'F';
    header->e_ident[4] = 2; // 64-bit
    header->e_ident[5] = 1; // Little endian
    header->e_ident[6] = 1; // Version
    header->e_type = 2;     // Executable
    header->e_machine = 0x3E; // x86-64
    header->e_version = 1;
    header->e_entry = 0x400000 + sizeof(elf64_header_t) + sizeof(elf64_phdr_t);
    header->e_phoff = sizeof(elf64_header_t);
    header->e_ehsize = sizeof(elf64_header_t);
    header->e_phentsize = sizeof(elf64_phdr_t);
    header->e_phnum = 1;

    elf64_phdr_t* phdr = (elf64_phdr_t*)(elf_data + header->e_phoff);
    phdr->p_type = PT_LOAD;
    phdr->p_offset = 0;
    phdr->p_vaddr = 0x400000;
    phdr->p_filesz = elf_size;
    phdr->p_memsz = elf_size;
    phdr->p_flags = PF_R | PF_X | PF_W;
    phdr->p_align = 0x1000;

    // Small code snippet: infinite loop with sys_write(1, "ELF!", 4)
    uint8_t* code = elf_data + sizeof(elf64_header_t) + sizeof(elf64_phdr_t);
    int i = 0;
    // mov $1, %rax (sys_write)
    code[i++] = 0x48; code[i++] = 0xC7; code[i++] = 0xC0; code[i++] = 0x01; code[i++] = 0x00; code[i++] = 0x00; code[i++] = 0x00;
    // mov $1, %rdi (stdout)
    code[i++] = 0x48; code[i++] = 0xC7; code[i++] = 0xC7; code[i++] = 0x01; code[i++] = 0x00; code[i++] = 0x00; code[i++] = 0x00;
    // lea msg(%rip), %rsi
    code[i++] = 0x48; code[i++] = 0x8D; code[i++] = 0x35; code[i++] = 0x07; code[i++] = 0x00; code[i++] = 0x00; code[i++] = 0x00;
    // mov $4, %rdx (size)
    code[i++] = 0x48; code[i++] = 0xC7; code[i++] = 0xC2; code[i++] = 0x04; code[i++] = 0x00; code[i++] = 0x00; code[i++] = 0x00;
    // syscall
    code[i++] = 0x0F; code[i++] = 0x05;
    // jmp back
    code[i++] = 0xEB; code[i++] = 0xED; // relative jump -19
    // "ELF!\0"
    code[i++] = 'E'; code[i++] = 'L'; code[i++] = 'F'; code[i++] = '!'; code[i++] = 0;

    ramfs_node_t* new_file = kmalloc(sizeof(ramfs_node_t));
    memset(new_file, 0, sizeof(ramfs_node_t));
    strncpy(new_file->name, name, 128);
    new_file->type = VFS_FILE;
    new_file->size = elf_size;
    new_file->data = elf_data;

    new_file->next = root->children;
    root->children = new_file;
}

vfs_node_t* ramfs_create(void) {
    ramfs_ops.read = ramfs_read;
    ramfs_ops.write = ramfs_write;
    ramfs_ops.finddir = ramfs_finddir;

    ramfs_node_t* root = kmalloc(sizeof(ramfs_node_t));
    memset(root, 0, sizeof(ramfs_node_t));
    strncpy(root->name, "root", 128);
    root->type = VFS_DIRECTORY;

    // Add some test files
    ramfs_add_file(root, "hello.txt", "Hello from RAMFS!");
    ramfs_add_file(root, "readme.md", "# AstraFlux OS\nThis is a test file.");
    ramfs_add_dummy_elf(root, "test.elf");

    return ramfs_to_vfs(root);
}
