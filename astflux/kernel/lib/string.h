#ifndef STRING_H
#define STRING_H

#include <stdint.h>
#include <stddef.h>

void* memset(void* dest, int ch, size_t count);
void* memcpy(void* dest, const void* src, size_t count);
size_t strlen(const char* str);
int strcmp(const char* s1, const char* s2);
char* strncpy(char* dest, const char* src, size_t n);
char* strcpy(char* dest, const char* src);
char* strchr(const char* str, int c);
char* strrchr(const char* str, int c);
char* strtok(char* str, const char* delim);
char* strtok_r(char* str, const char* delim, char** saveptr);
char* itoa(int64_t value, char* str, int base);
char* utoa(uint64_t value, char* str, int base);
char* strcat(char* dest, const char* src);

#endif
