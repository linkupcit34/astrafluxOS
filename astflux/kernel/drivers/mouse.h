#ifndef MOUSE_H
#define MOUSE_H

#include <stdint.h>

void mouse_init(void);
void mouse_get_status(int* x, int* y, int* buttons);

#endif
