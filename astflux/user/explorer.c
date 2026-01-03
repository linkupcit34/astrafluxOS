#include "include/astflux.h"

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    uint32_t composer_pid = (uint32_t)-1;
    while (composer_pid == (uint32_t)-1) {
        composer_pid = get_pid_by_name("composer.elf");
        if (composer_pid == (uint32_t)-1) {
            syscall0(SYS_YIELD);
        }
    }

    uint32_t width = 400;
    uint32_t height = 300;

    ipc_msg_t msg;
    msg.type = GFX_MSG_CREATE_WINDOW;
    msg.data0 = width;
    msg.data1 = height;
    
    msg_send(composer_pid, &msg);
    printf("Explorer: Requested window %ux%u\n", width, height);

    ipc_msg_t response;
    int shmid = -1;
    uint32_t win_id = 0;
    uint32_t* buffer = NULL;

    while (1) {
        if (msg_recv(&response, 1) == 0) {
            if (response.type == GFX_MSG_WINDOW_CREATED) {
                shmid = (int)response.data0;
                win_id = (uint32_t)response.data1;
                printf("Explorer: Window created, id=%u, shmid=%d\n", win_id, shmid);
                break;
            }
        }
    }

    if (shmid != -1) {
        buffer = (uint32_t*)shmat(shmid, NULL, 0);
        surface_t win_surface = { buffer, width, height };
        
        // Draw window content
        gfx_fill_rect(&win_surface, 0, 0, width, height, 0xFFFFFF); // White background
        
        // Draw some dummy content
        gfx_draw_rect(&win_surface, 50, 50, 100, 100, 0xFF0000);    // Red square
        gfx_fill_rect(&win_surface, 180, 80, 150, 120, 0x00FF00);   // Green rectangle
        
        gfx_draw_string(&win_surface, 10, 10, "Hello from AstraFlux GUI!", 0x000000);
        gfx_draw_string(&win_surface, 10, 30, "This is a native window.", 0x333333);

        ipc_msg_t redraw_msg;
        redraw_msg.type = GFX_MSG_REDRAW;
        redraw_msg.data0 = win_id;
        msg_send(composer_pid, &redraw_msg);
    }
    
    while(1) {
        if (msg_recv(&response, 1) == 0) {
            // Future: Handle mouse/key events from composer
        }
    }

    return 0;
}
