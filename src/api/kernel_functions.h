// Функции API только для kernel space

#ifndef INCL_API_KF
#define INCL_API_KF

#include "../libs/pci.h"

typedef void (*intr_handler)();

void _int_reg_handler(int number, unsigned short segm_sel, unsigned short flags, intr_handler handler);

// value: 0 - включает, 1 - выключает
void _pic_update_mask(unsigned char mst_sl, unsigned char bit, unsigned char value);

void _intr_enable();

void _intr_disable();

void _pci_find_devices(unsigned int device_index);

unsigned short _pci_config_read_word(unsigned int bus, unsigned int dev, unsigned int func, unsigned char offset, unsigned int device_index);

unsigned int _pci_config_read_dword(unsigned int bus, unsigned int dev, unsigned int func, unsigned char offset, unsigned int device_index);

void _pci_config_write_word(unsigned int bus, unsigned int dev, unsigned int func, unsigned char offset, unsigned short word, unsigned int device_index);

struct pci_common_header _pci_config_get_common_header(unsigned int bus, unsigned int dev, unsigned int func, unsigned int device_index);

struct pci_header_0_t _pci_config_get_header_0(unsigned int bus, unsigned int dev, unsigned int func, unsigned int device_index);

struct pci_command_register _pci_config_get_command(unsigned int bus, unsigned int dev, unsigned int func, unsigned int device_index);

struct pci_status_register _pci_config_get_status(unsigned int bus, unsigned int dev, unsigned int func, unsigned int device_index);

void _pci_config_set_command(unsigned int bus, unsigned int dev, unsigned int func, struct pci_command_register cmd, unsigned int device_index);

void _gfx_set_pixel(unsigned short x, unsigned short y, unsigned char color, unsigned int device_index);

void _gfx_draw_line(unsigned short x1, unsigned short y1, unsigned short x2, unsigned short y2, unsigned char color, unsigned int device_index);

void _gfx_draw_rect(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char color, unsigned int device_index);

void _gfx_fill_rect(unsigned short x, unsigned short y, unsigned short w, unsigned short h, unsigned char color, unsigned int device_index);

void _gfx_clear(unsigned char color, unsigned int device_index);

void _gfx_set_mode(unsigned char mode, unsigned int device_index);

void _mouse_get_position(signed char* pos, unsigned int device_index);

unsigned char _mouse_get_buttons(unsigned int device_index);

#include "general_functions.h"

#include "../kernel/driver_manager/driver_manager.h"
#include "../kernel/panic.h"

#endif
