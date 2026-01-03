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

char* strcpy(char* dest, const char* src) {
    char* d = dest;
    while ((*d++ = *src++));
    return dest;
}

char* strchr(const char* str, int c) {
    while (*str) {
        if (*str == (char)c) return (char*)str;
        str++;
    }
    if (c == '\0') return (char*)str;
    return NULL;
}

char* strrchr(const char* str, int c) {
    char* last = NULL;
    while (*str) {
        if (*str == (char)c) last = (char*)str;
        str++;
    }
    if (c == '\0') return (char*)str;
    return last;
}

static char* strtok_saved_ptr = NULL;

char* strtok(char* str, const char* delim) {
    return strtok_r(str, delim, &strtok_saved_ptr);
}

char* strtok_r(char* str, const char* delim, char** saveptr) {
    if (str) *saveptr = str;
    if (!*saveptr) return NULL;

    // Skip leading delimiters
    while (**saveptr) {
        int is_delim = 0;
        for (const char* d = delim; *d; d++) {
            if (**saveptr == *d) {
                is_delim = 1;
                break;
            }
        }
        if (!is_delim) break;
        (*saveptr)++;
    }

    if (!**saveptr) {
        *saveptr = NULL;
        return NULL;
    }

    char* start = *saveptr;
    while (**saveptr) {
        int is_delim = 0;
        for (const char* d = delim; *d; d++) {
            if (**saveptr == *d) {
                is_delim = 1;
                break;
            }
        }
        if (is_delim) {
            **saveptr = '\0';
            (*saveptr)++;
            return start;
        }
        (*saveptr)++;
    }

    *saveptr = NULL;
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
    uint64_t u_value;

    if (value < 0 && base == 10) {
        *ptr++ = '-';
        ptr1++;
        u_value = (uint64_t)-(value + 1) + 1; // Safely handle INT64_MIN
    } else {
        u_value = (uint64_t)value;
    }

    do {
        *ptr++ = "0123456789abcdefghijklmnopqrstuvwxyz"[u_value % base];
        u_value /= base;
    } while (u_value);

    *ptr-- = '\0';
    while (ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
    }
    return str;
}

char* strcat(char* dest, const char* src) {
    char* d = dest;
    while (*d) d++;
    while ((*d++ = *src++));
    return dest;
}

char* utoa(uint64_t value, char* str, int base) {
    if (base < 2 || base > 36) {
        *str = '\0';
        return str;
    }

    char* ptr = str;
    char* ptr1 = str;
    char tmp_char;

    do {
        *ptr++ = "0123456789abcdefghijklmnopqrstuvwxyz"[value % base];
        value /= base;
    } while (value);

    *ptr-- = '\0';
    while (ptr1 < ptr) {
        tmp_char = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = tmp_char;
    }
    return str;
}
