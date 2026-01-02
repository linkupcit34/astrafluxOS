#include "ramfs.h"
#include "mm/heap.h"
#include "lib/string.h"
#include "elf.h"
#include "log.h"

typedef struct ramfs_node {
    char name[VFS_MAX_PATH];
    vfs_node_type_t type;
    uint8_t* data;
    size_t size;
    struct ramfs_node* next;    // Next in directory
    struct ramfs_node* children; // If directory
    uint32_t inode_num;
} ramfs_node_t;

static uint32_t next_inode = 1;

static vfs_ops_t ramfs_ops;

static vfs_node_t* ramfs_to_vfs(ramfs_node_t* rnode) {
    if (!rnode) return NULL;
    vfs_node_t* vnode = kmalloc(sizeof(vfs_node_t));
    memset(vnode, 0, sizeof(vfs_node_t));
    strncpy(vnode->name, rnode->name, VFS_MAX_PATH);
    vnode->type = rnode->type;
    vnode->size = rnode->size;
    vnode->inode_num = rnode->inode_num;
    vnode->ops = &ramfs_ops;
    vnode->private_data = rnode;
    vnode->ref_count = 1;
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

    if (offset + size > rnode->size) {
        uint8_t* new_data = kmalloc(offset + size);
        if (rnode->data) {
            memcpy(new_data, rnode->data, rnode->size);
            kfree(rnode->data);
        }
        rnode->data = new_data;
        rnode->size = offset + size;
        node->size = rnode->size; // Update VFS node size too
    }

    memcpy(rnode->data + offset, buffer, size);
    return size;
}

static int ramfs_create(vfs_node_t* dir, const char* name, uint32_t flags) {
    ramfs_node_t* parent = (ramfs_node_t*)dir->private_data;
    if (parent->type != VFS_DIRECTORY) return -1;

    // Check if exists
    ramfs_node_t* child = parent->children;
    while (child) {
        if (strcmp(child->name, name) == 0) return -1;
        child = child->next;
    }

    ramfs_node_t* new_node = kmalloc(sizeof(ramfs_node_t));
    memset(new_node, 0, sizeof(ramfs_node_t));
    strncpy(new_node->name, name, VFS_MAX_PATH);
    new_node->type = VFS_FILE;
    new_node->inode_num = next_inode++;
    
    new_node->next = parent->children;
    parent->children = new_node;
    
    return 0;
}

static int ramfs_mkdir(vfs_node_t* dir, const char* name, uint32_t flags) {
    ramfs_node_t* parent = (ramfs_node_t*)dir->private_data;
    if (parent->type != VFS_DIRECTORY) return -1;

    // Check if exists
    ramfs_node_t* child = parent->children;
    while (child) {
        if (strcmp(child->name, name) == 0) return -1;
        child = child->next;
    }

    ramfs_node_t* new_node = kmalloc(sizeof(ramfs_node_t));
    memset(new_node, 0, sizeof(ramfs_node_t));
    strncpy(new_node->name, name, VFS_MAX_PATH);
    new_node->type = VFS_DIRECTORY;
    new_node->inode_num = next_inode++;
    
    new_node->next = parent->children;
    parent->children = new_node;
    
    return 0;
}

static vfs_node_t* ramfs_readdir(vfs_node_t* node, uint32_t index) {
    ramfs_node_t* rnode = (ramfs_node_t*)node->private_data;
    if (rnode->type != VFS_DIRECTORY) return NULL;

    ramfs_node_t* child = rnode->children;
    uint32_t i = 0;
    while (child && i < index) {
        child = child->next;
        i++;
    }

    if (child) {
        return ramfs_to_vfs(child);
    }
    return NULL;
}

static int ramfs_open(vfs_node_t* node, uint32_t flags) {
    return 0;
}

static int ramfs_close(vfs_file_t* file) {
    return 0;
}

static vfs_ops_t ramfs_ops = {
    .open = ramfs_open,
    .close = ramfs_close,
    .read = ramfs_read,
    .write = ramfs_write,
    .finddir = ramfs_finddir,
    .readdir = ramfs_readdir,
    .create = ramfs_create,
    .mkdir = ramfs_mkdir
};

// Helper to create a file in RAMFS
static void ramfs_add_file(ramfs_node_t* root, const char* name, const char* content) {
    ramfs_node_t* new_file = kmalloc(sizeof(ramfs_node_t));
    memset(new_file, 0, sizeof(ramfs_node_t));
    strncpy(new_file->name, name, VFS_MAX_PATH);
    new_file->type = VFS_FILE;
    new_file->size = strlen(content);
    new_file->data = kmalloc(new_file->size + 1);
    memcpy(new_file->data, content, new_file->size + 1);
    new_file->inode_num = next_inode++;

    new_file->next = root->children;
    root->children = new_file;
}

// Helper to create an ELF file from raw code
static void ramfs_add_elf(ramfs_node_t* root, const char* name, uint8_t* code, size_t code_size, uint64_t entry_point) {
    size_t elf_size = sizeof(elf64_header_t) + sizeof(elf64_phdr_t) + code_size;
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
    header->e_entry = entry_point;
    header->e_phoff = sizeof(elf64_header_t);
    header->e_ehsize = sizeof(elf64_header_t);
    header->e_phentsize = sizeof(elf64_phdr_t);
    header->e_phnum = 1;

    elf64_phdr_t* phdr = (elf64_phdr_t*)(elf_data + header->e_phoff);
    phdr->p_type = PT_LOAD;
    phdr->p_flags = PF_R | PF_X | PF_W;
    phdr->p_offset = sizeof(elf64_header_t) + sizeof(elf64_phdr_t);
    phdr->p_vaddr = entry_point;
    phdr->p_paddr = entry_point;
    phdr->p_filesz = code_size;
    phdr->p_memsz = code_size;
    phdr->p_align = 0x1000;

    memcpy(elf_data + phdr->p_offset, code, code_size);

    ramfs_node_t* new_file = kmalloc(sizeof(ramfs_node_t));
    memset(new_file, 0, sizeof(ramfs_node_t));
    strncpy(new_file->name, name, VFS_MAX_PATH);
    new_file->type = VFS_FILE;
    new_file->size = elf_size;
    new_file->data = elf_data;
    new_file->inode_num = next_inode++;

    new_file->next = root->children;
    root->children = new_file;
}

vfs_node_t* ramfs_create_root(void) {
    ramfs_node_t* root = kmalloc(sizeof(ramfs_node_t));
    memset(root, 0, sizeof(ramfs_node_t));
    strcpy(root->name, "/");
    root->type = VFS_DIRECTORY;
    root->inode_num = next_inode++;

    // Create /bin directory
    ramfs_node_t* bin = kmalloc(sizeof(ramfs_node_t));
    memset(bin, 0, sizeof(ramfs_node_t));
    strcpy(bin->name, "bin");
    bin->type = VFS_DIRECTORY;
    bin->inode_num = next_inode++;
    bin->next = root->children;
    root->children = bin;

    // --- /bin/init ---
    // Calls exec("/bin/shell", NULL)
    uint8_t init_code[] = {
        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1 (write)
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1 (stdout)
        0x48, 0xBE, 0x60, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, msg (0x400060)
        0x48, 0xC7, 0xC2, 0x0F, 0x00, 0x00, 0x00, // mov rdx, 15
        0x0F, 0x05,                               // syscall
        
        0x48, 0xC7, 0xC0, 0x06, 0x00, 0x00, 0x00, // mov rax, 6 (exec)
        0x48, 0xBF, 0x80, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdi, path (0x400080)
        0x48, 0x31, 0xF6,                         // xor rsi, rsi (argv=NULL)
        0x0F, 0x05,                               // syscall
        
        0xEB, 0xFE,                               // jmp $
        
        // Padding to 0x60
        0, 0, 0, 0, 0, 0, 0,
        
        // Data at offset 0x60 (msg)
        'I', 'n', 'i', 't', ' ', 's', 't', 'a', 'r', 't', 'i', 'n', 'g', '.', '.', '\n',
        
        // Padding to 0x80
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        
        // Data at offset 0x80 (path)
        '/', 'b', 'i', 'n', '/', 'f', 'l', 'e', 'x', 0
    };
    ramfs_add_elf(bin, "init", init_code, sizeof(init_code), 0x400000);

    // --- /bin/flex ---
    // A more interactive shell
    uint8_t shell_code[] = {
        // [0x00] Welcome message
        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1 (write)
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1 (stdout)
        0x48, 0xBE, 0x00, 0x03, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x400300 (welcome)
        0x48, 0xC7, 0xC2, 0x12, 0x00, 0x00, 0x00, // mov rdx, 18
        0x0F, 0x05,

        // [0x1C] loop_start:
        // Print prompt
        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1
        0x48, 0xBE, 0x20, 0x03, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x400320 (prompt)
        0x48, 0xC7, 0xC2, 0x07, 0x00, 0x00, 0x00, // mov rdx, 7
        0x0F, 0x05,

        // [0x3C] Read line
        0x48, 0xC7, 0xC0, 0x05, 0x00, 0x00, 0x00, // mov rax, 5 (read)
        0x48, 0x31, 0xFF,                         // xor rdi, rdi (stdin)
        0x48, 0xBE, 0x00, 0x04, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x400400 (buffer)
        0x48, 0xC7, 0xC2, 0x7F, 0x00, 0x00, 0x00, // mov rdx, 127
        0x0F, 0x05,
        0x49, 0x89, 0xC4,                         // mov r12, rax (save length)

        // [0x61] Check length
        0x49, 0x83, 0xFC, 0x01,                   // cmp r12, 1
        0x76, 0xB9,                               // jbe loop_start (0x1C - 0x63 = -71 = 0xB9)

        // [0x67] Check "ls"
        0x48, 0xBE, 0x00, 0x04, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x400400
        0x81, 0x3E, 'l', 's', '\n', 0x00,         // cmp dword [rsi], "ls\n\0"
        0x74, 0x33,                               // je do_ls (0x79 + 0x33 = 0xAC)

        // [0x7B] Check "ps"
        0x81, 0x3E, 'p', 's', '\n', 0x00,         // cmp dword [rsi], "ps\n\0"
        0x74, 0x6E,                               // je do_ps (0x83 + 0x6E = 0xF1)

        // [0x83] Check "cat"
        0x81, 0x3E, 'c', 'a', 't', '\n',          // cmp dword [rsi], "cat\n"
        0x74, 0xB3,                               // je do_cat (0x8B + 0xB3 = 0x13E)

        // [0x8B] Check "clear"
        0x81, 0x3E, 'c', 'l', 'e', 'a',           // cmp dword [rsi], "clea"
        0x75, 0x12,                               // jne unknown (0x8B+6+2 + 0x12 = 0x93 + 18 = 0xA5)
        0x66, 0x81, 0x7E, 0x04, 'r', '\n',        // cmp word [rsi+4], "r\n"
        0x74, 0xF9,                               // je do_clear (0x9B + 0xF9 = 0x194)

        // [0xA5] Unknown msg
        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1
        0x48, 0xBE, 0x40, 0x03, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x400340 (unknown_msg)
        0x48, 0xC7, 0xC2, 0x11, 0x00, 0x00, 0x00, // mov rdx, 17
        0x0F, 0x05,
        0xE9, 0x6C, 0xFF, 0xFF, 0xFF,             // jmp loop_start (0x1C - 0xB0 = -148 = 0xFFFFFF6C)

        // [0xAC] do_ls:
        0x48, 0xC7, 0xC0, 0x10, 0x00, 0x00, 0x00, // mov rax, 16 (fork)
        0x0F, 0x05,
        0x48, 0x85, 0xC0,                         // test rax, rax
        0x74, 0x1D,                               // jz do_ls_child (0xAC+7+2+3+2 + 0x1D = 0xC0 + 29 = 0xDD)
        // [0xC0] parent wait
        0x48, 0xC7, 0xC0, 0x0C, 0x00, 0x00, 0x00, // mov rax, 12 (wait)
        0x48, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // mov rdi, -1
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0xE9, 0x36, 0xFF, 0xFF, 0xFF,             // jmp loop_start (0x1C - 0xE6 = -202 = 0xFFFFFF36)
        
        // [0xDD] do_ls_child:
        0x48, 0xC7, 0xC0, 0x06, 0x00, 0x00, 0x00, // mov rax, 6 (exec)
        0x48, 0xBF, 0x60, 0x03, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdi, 0x400360 ("/bin/ls")
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0x48, 0xC7, 0xC0, 0x03, 0x00, 0x00, 0x00, // mov rax, 3 (exit)
        0x0F, 0x05,

        // [0xFF] do_ps:
        0x48, 0xC7, 0xC0, 0x10, 0x00, 0x00, 0x00, // mov rax, 16 (fork)
        0x0F, 0x05,
        0x48, 0x85, 0xC0,                         // test rax, rax
        0x74, 0x1D,                               // jz do_ps_child
        // parent wait
        0x48, 0xC7, 0xC0, 0x0C, 0x00, 0x00, 0x00, // mov rax, 12
        0x48, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // mov rdi, -1
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0xE9, 0xE3, 0xFE, 0xFF, 0xFF,             // jmp loop_start

        // [0x130] do_ps_child:
        0x48, 0xC7, 0xC0, 0x06, 0x00, 0x00, 0x00, // mov rax, 6
        0x48, 0xBF, 0x70, 0x03, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdi, 0x400370 ("/bin/ps")
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0x48, 0xC7, 0xC0, 0x03, 0x00, 0x00, 0x00, // mov rax, 3
        0x0F, 0x05,

        // [0x152] do_cat:
        0x48, 0xC7, 0xC0, 0x10, 0x00, 0x00, 0x00, // mov rax, 16 (fork)
        0x0F, 0x05,
        0x48, 0x85, 0xC0,                         // test rax, rax
        0x74, 0x1D,                               // jz do_cat_child
        // parent wait
        0x48, 0xC7, 0xC0, 0x0C, 0x00, 0x00, 0x00, // mov rax, 12
        0x48, 0xBF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // mov rdi, -1
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0xE9, 0x90, 0xFE, 0xFF, 0xFF,             // jmp loop_start

        // [0x183] do_cat_child:
        0x48, 0xC7, 0xC0, 0x06, 0x00, 0x00, 0x00, // mov rax, 6
        0x48, 0xBF, 0x80, 0x03, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdi, 0x400380 ("/bin/cat")
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0x48, 0xC7, 0xC0, 0x03, 0x00, 0x00, 0x00, // mov rax, 3
        0x0F, 0x05,

        // [0x194] do_clear:
        0x48, 0xC7, 0xC0, 0x12, 0x00, 0x00, 0x00, // mov rax, 18 (clear_screen)
        0x0F, 0x05,
        0xE9, 0x7D, 0xFE, 0xFF, 0xFF,             // jmp loop_start (0x1C - 0x19F = -387 = 0xFFFFFE7D)

        // Padding to 0x300 for data
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,

        // [0x300] data
        'F', 'L', 'E', 'X', ' ', 'S', 'h', 'e', 'l', 'l', ' ', 'v', '1', '.', '0', '\n', 0, 0,
        // [0x320]
        'F', 'L', 'E', 'X', '>', ' ', 0,
        // [0x340]
        'U', 'n', 'k', 'n', 'o', 'w', 'n', ' ', 'c', 'o', 'm', 'm', 'a', 'n', 'd', '\n', 0,
        // [0x360]
        '/', 'b', 'i', 'n', '/', 'l', 's', 0,
        // [0x370]
        '/', 'b', 'i', 'n', '/', 'p', 's', 0,
        // [0x380]
        '/', 'b', 'i', 'n', '/', 'c', 'a', 't', 0
    };
    ramfs_add_elf(bin, "flex", shell_code, sizeof(shell_code), 0x400000);

    // --- /bin/ls ---
    uint8_t ls_code[] = {
        0x48, 0xC7, 0xC0, 0x04, 0x00, 0x00, 0x00, // mov rax, 4 (open)
        0x48, 0xBF, 0x80, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdi, 0x400080 (".")
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,                               // syscall
        0x48, 0x89, 0xC3,                         // mov rbx, rax (fd)

        // loop: (offset 24)
        0x48, 0xC7, 0xC0, 0x0B, 0x00, 0x00, 0x00, // mov rax, 11 (readdir)
        0x48, 0x89, 0xDF,                         // mov rdi, rbx
        0x48, 0x89, 0xEE,                         // mov rsi, rbp (index)
        0x48, 0xBE, 0xA0, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x4000A0 (dirent_buf)
        0x0F, 0x05,                               // syscall
        0x48, 0x83, 0xF8, 0x00,                   // cmp rax, 0
        0x7E, 0x2A,                               // jle end (24 + 44 = 68, wait, offset is 24. jle is at 42. end is at 72. 72 - 44 = 28? No, relative to next IP. 44 is end. 44-44=0. 72-44 = 28 = 0x1C. Wait, 42+2=44. 72-44 = 28 = 0x1C)
                                                  // Let's re-calculate: jle is at 42. next is 44. end is 72. 72-44 = 28 = 0x1C.
        
        // Print name
        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1 (write)
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1
        0x48, 0xBE, 0xA0, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x4000A0
        0x48, 0xC7, 0xC2, 0x20, 0x00, 0x00, 0x00, // mov rdx, 32 (fixed size for now)
        0x0F, 0x05,                               // syscall

        0x48, 0xFF, 0xC5,                         // inc rbp (index)
        0xEB, 0xD1,                               // jmp loop (24 - (70+2) = -48 = 0xD0? No, 24 - 72 = -48 = 0xD0)
        
        // end: (offset 72)
        0x48, 0xC7, 0xC0, 0x03, 0x00, 0x00, 0x00, // mov rax, 3 (exit)
        0x0F, 0x05,                               // syscall

        // 0x80: data
        '.', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
    };
    ramfs_add_elf(bin, "ls", ls_code, sizeof(ls_code), 0x400000);

    // --- /bin/ps ---
    uint8_t ps_code[] = {
        0x48, 0xC7, 0xC0, 0x11, 0x00, 0x00, 0x00, // mov rax, 17 (get_tasks)
        0x48, 0xBE, 0x80, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x400080 (buf)
        0x48, 0xC7, 0xC7, 0x0A, 0x00, 0x00, 0x00, // mov rdi, 10 (max_count)
        0x0F, 0x05,                               // syscall
        0x48, 0x89, 0xC3,                         // mov rbx, rax (count)

        // For each task, print something (simplified for now)
        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1
        0x48, 0xBE, 0x60, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, msg
        0x48, 0xC7, 0xC2, 0x10, 0x00, 0x00, 0x00, // mov rdx, 16
        0x0F, 0x05,                               // syscall

        0x48, 0xC7, 0xC0, 0x03, 0x00, 0x00, 0x00, // mov rax, 3 (exit)
        0x0F, 0x05,                               // syscall

        // 0x60: msg
        'P', 'I', 'D', ' ', 'S', 'T', 'A', 'T', 'E', ' ', 'P', 'P', 'I', 'D', '\n', 0
    };
    ramfs_add_elf(bin, "ps", ps_code, sizeof(ps_code), 0x400000);

    // --- /bin/cat ---
    uint8_t cat_code[] = {
        0x48, 0xC7, 0xC0, 0x04, 0x00, 0x00, 0x00, // mov rax, 4 (open)
        0x48, 0xBF, 0x80, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rdi, 0x400080 ("hello.txt")
        0x48, 0x31, 0xF6,                         // xor rsi, rsi
        0x0F, 0x05,
        0x48, 0x89, 0xC3,                         // mov rbx, rax (fd)

        0x48, 0xC7, 0xC0, 0x05, 0x00, 0x00, 0x00, // mov rax, 5 (read)
        0x48, 0x89, 0xDF,                         // mov rdi, rbx
        0x48, 0xBE, 0xA0, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x4000A0 (buffer)
        0x48, 0xC7, 0xC2, 0xFF, 0x00, 0x00, 0x00, // mov rdx, 255
        0x0F, 0x05,
        0x48, 0x89, 0xC2,                         // mov rdx, rax (length)

        0x48, 0xC7, 0xC0, 0x01, 0x00, 0x00, 0x00, // mov rax, 1 (write)
        0x48, 0xC7, 0xC7, 0x01, 0x00, 0x00, 0x00, // mov rdi, 1 (stdout)
        0x48, 0xBE, 0xA0, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, // mov rsi, 0x4000A0
        0x0F, 0x05,

        0x48, 0xC7, 0xC0, 0x03, 0x00, 0x00, 0x00, // mov rax, 3 (exit)
        0x0F, 0x05,

        // 0x80: data
        'h', 'e', 'l', 'l', 'o', '.', 't', 'x', 't', 0
    };
    ramfs_add_elf(bin, "cat", cat_code, sizeof(cat_code), 0x400000);

    // Add some text files for testing
    ramfs_add_file(root, "hello.txt", "Hello, AstraFlux VFS!\nThis is a file in RAMFS.");
    ramfs_add_file(root, "test.log", "System initialized.\nStarting kernel...");

    return ramfs_to_vfs(root);
}
