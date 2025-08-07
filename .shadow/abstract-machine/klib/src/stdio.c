#include <am.h>
#include <klib.h>
#include <klib-macros.h>
#include <stdarg.h>
#include <stddef.h> 

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

static int num_to_str_rev(char *buf, unsigned long long num, int base) {
    if (num == 0) { buf[0] = '0'; return 1; }
    int i = 0;
    while (num > 0) {
        int digit = num % base;
        buf[i++] = (digit < 10) ? (digit + '0') : (digit - 10 + 'a');
        num /= base;
    }
    return i;
}

int vsnprintf(char *out, size_t n, const char *fmt, va_list ap) {
    if (!out || n == 0) return 0;
    char *out_ptr = out;
    char *out_end = out + n - 1;
    int written_count = 0;
    while (*fmt) {
        if (*fmt != '%') {
            if (out_ptr < out_end) *out_ptr++ = *fmt;
            written_count++;
            fmt++;
            continue;
        }
        fmt++;
        char local_buf[40];
        int len;
        switch (*fmt) {
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (s == NULL) s = "(null)";
                while (*s) {
                    if (out_ptr < out_end) *out_ptr++ = *s;
                    s++;
                    written_count++;
                }
                break;
            }
            case 'd': {
                int num = va_arg(ap, int);
                unsigned long unum = (num < 0) ? -num : num;
                if (num < 0) {
                    if (out_ptr < out_end) *out_ptr++ = '-';
                    written_count++;
                }
                len = num_to_str_rev(local_buf, unum, 10);
                written_count += len;
                for (int i = len - 1; i >= 0; i--) {
                    if (out_ptr < out_end) *out_ptr++ = local_buf[i];
                }
                break;
            }
            case 'p':
            case 'x': {
                unsigned long num = va_arg(ap, unsigned long);
                len = num_to_str_rev(local_buf, num, 16);
                written_count += len;
                for (int i = len - 1; i >= 0; i--) {
                    if (out_ptr < out_end) *out_ptr++ = local_buf[i];
                }
                break;
            }
            case 'c': {
                char c = (char)va_arg(ap, int);
                if (out_ptr < out_end) *out_ptr++ = c;
                written_count++;
                break;
            }
            case '%': {
                if (out_ptr < out_end) *out_ptr++ = '%';
                written_count++;
                break;
            }
            default: {
                if (out_ptr < out_end) *out_ptr++ = '%';
                if (out_ptr < out_end && *fmt) *out_ptr++ = *fmt;
                written_count += (*fmt ? 2 : 1);
                break;
            }
        }
        if (*fmt) fmt++;
    }
    *out_ptr = '\0';
    return written_count;
}

int printf(const char *fmt, ...) {
    char buf[2048];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    for (int i = 0; i < n && i < sizeof(buf) - 1; i++) {
        putch(buf[i]);
    }
    return n;
}

int sprintf(char *out, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(out, -1, fmt, ap);
    va_end(ap);
    return n;
}
int snprintf(char *out, size_t n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int ret = vsnprintf(out, n, fmt, ap);
    va_end(ap);
    return ret;
}
int vsprintf(char *out, const char *fmt, va_list ap) {
    return vsnprintf(out, -1, fmt, ap);
}
#endif
