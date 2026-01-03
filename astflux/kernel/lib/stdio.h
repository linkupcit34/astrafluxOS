#ifndef STDIO_H
#define STDIO_H

#include <stdarg.h>
#include <stddef.h>

int vsprintf(char* str, const char* format, va_list arg);
int vsnprintf(char* str, size_t size, const char* format, va_list arg);
int sprintf(char* str, const char* format, ...);
int snprintf(char* str, size_t size, const char* format, ...);
int ksprintf(char* str, const char* format, ...);

#endif
