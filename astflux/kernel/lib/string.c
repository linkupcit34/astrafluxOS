#include "string.h"

void* memset(void* dest, int ch, size_t count) {
    unsigned char* p = dest;
    while (count--) {
        *p++ = (unsigned char)ch;
    }
    return dest;
}

void* memcpy(void* dest, const void* src, size_t count) {
    unsigned char* d = dest;
    const unsigned char* s = src;
    while (count--) {
        *d++ = *s++;
    }
    return dest;
}

size_t strlen(const char* str) {
    size_t len = 0;
    while (str[len]) {
        len++;
    }
    return len;
}

int strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++;
        s2++;
    }
    return *(unsigned char*)s1 - *(unsigned char*)s2;
}

char* strncpy(char* dest, const char* src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++)
        dest[i] = src[i];
    for (; i < n; i++)
        dest[i] = '\0';
    return dest;
}

static char* strtok_saved_ptr = NULL;

char* strtok(char* str, const char* delim) {
    if (str) strtok_saved_ptr = str;
    if (!strtok_saved_ptr) return NULL;

    // Skip leading delimiters
    while (*strtok_saved_ptr) {
        int is_delim = 0;
        for (const char* d = delim; *d; d++) {
            if (*strtok_saved_ptr == *d) {
                is_delim = 1;
                break;
            }
        }
        if (!is_delim) break;
        strtok_saved_ptr++;
    }

    if (!*strtok_saved_ptr) {
        strtok_saved_ptr = NULL;
        return NULL;
    }

    char* start = strtok_saved_ptr;
    while (*strtok_saved_ptr) {
        int is_delim = 0;
        for (const char* d = delim; *d; d++) {
            if (*strtok_saved_ptr == *d) {
                is_delim = 1;
                break;
            }
        }
        if (is_delim) {
            *strtok_saved_ptr = '\0';
            strtok_saved_ptr++;
            return start;
        }
        strtok_saved_ptr++;
    }

    strtok_saved_ptr = NULL;
    return start;
}

char* itoa(int64_t value, char* str, int base) {
    if (base < 2 || base > 36) {
        *str = '\0';
        return str;
    }

    char* ptr = str;
    char* ptr1 = str;
    char tmp_char;
    int64_t tmp_value;

    if (value < 0 && base == 10) {
        value = -value;
        *ptr++ = '-';
        ptr1++;
    }

    do {
        tmp_value = value;
        value /= base;
        *ptr++ = "0123456789abcdefghijklmnopqrstuvwxyz"[tmp_value - value * base];
    } while (value);

    *ptr-- = '\0';
    while (ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
    }
    return str;
}

char* utoa(uint64_t value, char* str, int base) {
    if (base < 2 || base > 36) {
        *str = '\0';
        return str;
    }

    char* ptr = str;
    char* ptr1 = str;
    char tmp_char;
    uint64_t tmp_value;

    do {
        tmp_value = value;
        value /= base;
        *ptr++ = "0123456789abcdefghijklmnopqrstuvwxyz"[tmp_value - value * base];
    } while (value);

    *ptr-- = '\0';
    while (ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
    }
    return str;
}
