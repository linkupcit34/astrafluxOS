#ifndef INCL_DRIVER_MOUSE
#define INCL_DRIVER_MOUSE

extern struct dev_info;
extern void* mouse_funcs[];
int mouse_init(struct dev_info* device);

#endif
