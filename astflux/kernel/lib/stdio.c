#include "stdio.h"
#include "string.h"

int vsprintf(char* str, const char* format, va_list arg) {
    return vsnprintf(str, (size_t)-1, format, arg);
}

int vsnprintf(char* str, size_t size, const char* format, va_list arg) {
    if (!str || !format) return 0;

    char* ptr = str;
    char* end = (size != (size_t)-1) ? str + size - 1 : (char*)-1;
    const char* f = format;

    while (*f && (ptr < end)) {
        if (*f == '%') {
            f++;
            int is_long = 0;
            int width = 0;
            int zero_pad = 0;

            // Simple width and zero padding support
            if (*f == '0') {
                zero_pad = 1;
                f++;
            }
            while (*f >= '0' && *f <= '9') {
                width = width * 10 + (*f - '0');
                f++;
            }

            if (*f == 'l') {
                is_long = 1;
                f++;
            }

            if (!*f) {
                if (ptr < end) *ptr++ = '%';
                break;
            }

            switch (*f) {
                case 'c':
                    if (ptr < end) *ptr++ = (char)va_arg(arg, int);
                    break;
                case 's': {
                    char* s = va_arg(arg, char*);
                    if (!s) s = "(null)";
                    while (*s && (ptr < end)) *ptr++ = *s++;
                    break;
                }
                case 'd': {
                    char buf[64];
                    if (is_long)
                        itoa(va_arg(arg, int64_t), buf, 10);
                    else
                        itoa(va_arg(arg, int), buf, 10);
                    
                    int len = strlen(buf);
                    while (len < width && (ptr < end)) {
                        *ptr++ = zero_pad ? '0' : ' ';
                        len++;
                    }
                    
                    char* b = buf;
                    while (*b && (ptr < end)) *ptr++ = *b++;
                    break;
                }
                case 'x': {
                    char buf[64];
                    if (is_long)
                        utoa(va_arg(arg, uint64_t), buf, 16);
                    else
                        utoa(va_arg(arg, unsigned int), buf, 16);
                    
                    int len = strlen(buf);
                    while (len < width && (ptr < end)) {
                        *ptr++ = zero_pad ? '0' : ' ';
                        len++;
                    }
                    
                    char* b = buf;
                    while (*b && (ptr < end)) *ptr++ = *b++;
                    break;
                }
                case 'p': {
                    if (ptr < end) *ptr++ = '0';
                    if (ptr < end) *ptr++ = 'x';
                    char buf[64];
                    utoa(va_arg(arg, uint64_t), buf, 16);
                    char* b = buf;
                    while (*b && (ptr < end)) *ptr++ = *b++;
                    break;
                }
                case 'u': {
                    char buf[64];
                    if (is_long)
                        utoa(va_arg(arg, uint64_t), buf, 10);
                    else
                        utoa(va_arg(arg, unsigned int), buf, 10);
                    char* b = buf;
                    while (*b && (ptr < end)) *ptr++ = *b++;
                    break;
                }
                case '%':
                    if (ptr < end) *ptr++ = '%';
                    break;
                default:
                    if (ptr < end) *ptr++ = '%';
                    if (is_long && (ptr < end)) *ptr++ = 'l';
                    if (ptr < end) *ptr++ = *f;
                    break;
            }
        } else {
            if (ptr < end) *ptr++ = *f;
        }
        f++;
    }

    if (size > 0 && ptr <= end) {
        *ptr = '\0';
    } else if (size > 0) {
        str[size - 1] = '\0';
    }
    
    return (int)(ptr - str);
}

int sprintf(char* str, const char* format, ...) {
    va_list arg;
    va_start(arg, format);
    int done = vsprintf(str, format, arg);
    va_end(arg);
    return done;
}

int snprintf(char* str, size_t size, const char* format, ...) {
    va_list arg;
    va_start(arg, format);
    int done = vsnprintf(str, size, format, arg);
    va_end(arg);
    return done;
}

int ksprintf(char* str, const char* format, ...) {
    va_list arg;
    va_start(arg, format);
    int done = vsprintf(str, format, arg);
    va_end(arg);
    return done;
}
