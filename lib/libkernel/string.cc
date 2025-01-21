#include "string.h"

namespace libkernel {

int strlen(const char *str) {
    int len = 0;
    while (*str) {
        len++;
        str++;
    }

    return len;
}

int strcmp(const char *str1, const char *str2) {
    while (*str1 && *str2) {
        if (*str1 != *str2) {
            return *str1 - *str2;
        }
        str1++;
        str2++;
    }

    return *str1 - *str2;
}

void strcpy(char *dest, const char *src) {
    while (*src) {
        *dest = *src;
        dest++;
        src++;
    }
    *dest = '\0';
}

void strcat(char *dest, const char *src) {
    while (*dest) {
        dest++;
    }
    while (*src) {
        *dest = *src;
        dest++;
        src++;
    }
    *dest = '\0';
}

char *strtok(char *str, const char *delim) {
    static char *last = NULL;

    if (str) {
        last = str;
    } else {
        if (!last) {
            return NULL;
        }
        str = last;
    }

    // jump over the leading delims
    while (*str) {
        const char *d = delim;
        int is_delim = 0;
        while (*d) {
            if (*str == *d) {
                is_delim = 1;
                break;
            }
            d++;
        }
        if (!is_delim) {
            break;
        }
        str++;
    }
    if (!*str) {
        last = NULL;
        return NULL;
    }

    char *token_start = str;

    while (*str) {
        const char *d = delim;
        while (*d) {
            if (*str == *d) {
                *str = '\0';
                last = str + 1;
                return token_start;
            }
            d++;
        }
        str++;
    }

    last = NULL;
    return token_start;
}

void *memset(void *ptr, int ch, size_t len) {
    char *p = (char*)ptr;
    while (len--) {
        *p = ch;
        p++;
    }

    return ptr;
}

} // namespace libkernel
