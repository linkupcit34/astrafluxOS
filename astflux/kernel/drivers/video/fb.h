#ifndef FB_H
#define FB_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint64_t address;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t bpp;
} fb_info_t;

/**
 * @brief Initializes the Framebuffer driver.
 */
void fb_init(void);

/**
 * @brief Returns information about the current framebuffer.
 */
int sys_fb_get_info(fb_info_t* info);

/**
 * @brief Returns a pointer to the current framebuffer info (internal use).
 */
fb_info_t* fb_get_info(void);

#endif
