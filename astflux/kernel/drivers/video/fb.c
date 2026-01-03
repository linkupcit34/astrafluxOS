#include "fb.h"
#include "../../log.h"
#include "../../lib/string.h"
#include "../../mm/vmm.h"
#include "../../task.h"

static fb_info_t current_fb;
int fb_available = 0;

void fb_init_info(uint64_t addr, uint32_t width, uint32_t height, uint32_t pitch, uint32_t bpp) {
    current_fb.address = addr;
    current_fb.width = width;
    current_fb.height = height;
    current_fb.pitch = pitch;
    current_fb.bpp = bpp;
    fb_available = 1;
    
    log_info("FB: Framebuffer initialized at %p (%dx%d, %d bpp)", addr, width, height, bpp);
}

int sys_fb_get_info(fb_info_t* info) {
    if (!fb_available) return -1;
    if (!info) return -1;
    
    // Map the framebuffer into the user process address space
    // We map it identity (physical = virtual) for simplicity, with USER flags.
    task_t* curr = task_get_current();
    if (curr && curr->pml4) {
        uint64_t fb_size = current_fb.height * current_fb.pitch;
        for (uint64_t i = 0; i < fb_size; i += 4096) {
            vmm_map(curr->pml4, current_fb.address + i, current_fb.address + i, VMM_USER | VMM_WRITABLE | VMM_PRESENT);
        }
    }

    memcpy(info, &current_fb, sizeof(fb_info_t));
    return 0;
}

fb_info_t* fb_get_info(void) {
    if (!fb_available) return NULL;
    return &current_fb;
}
