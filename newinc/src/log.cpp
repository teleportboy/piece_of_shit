#include "log.h"
#include "uart0.h"
#include "SEGGER_RTT.h"
#include <stdarg.h>
#include <stdint.h>

static void out(const char *s, int n) {
    uart0Write(s, n);
    SEGGER_RTT_Write(0, s, static_cast<unsigned>(n));
}

void logInit(void) {
    SEGGER_RTT_Init();
}

void logStr(const char *s) {
    int n = 0;
    while (s[n]) n++;
    out(s, n);
}

// Unsigned -> ASCII in the given base. Returns digit count.
static int utoaBase(uint32_t v, char *buf, unsigned base, int upper) {
    const char *dig = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    char tmp[32];
    int i = 0;
    if (v == 0) tmp[i++] = '0';
    while (v) { tmp[i++] = dig[v % base]; v /= base; }
    int n = 0;
    while (i) buf[n++] = tmp[--i];
    return n;
}

void logPrintf(const char *fmt, ...) {
    char buf[256];
    int p = 0;
    va_list ap;
    va_start(ap, fmt);
    for (const char *f = fmt; *f && p < 250; f++) {
        if (*f != '%') { buf[p++] = *f; continue; }
        f++;
        int zero = 0, width = 0;
        if (*f == '0') { zero = 1; f++; }
        while (*f >= '0' && *f <= '9') { width = width * 10 + (*f - '0'); f++; }
        char tmp[40];
        int tn = 0;
        switch (*f) {
            case 'd': {
                int v = va_arg(ap, int);
                if (v < 0) { buf[p++] = '-'; v = -v; }
                tn = utoaBase(static_cast<uint32_t>(v), tmp, 10, 0);
            } break;
            case 'u': tn = utoaBase(va_arg(ap, unsigned), tmp, 10, 0); break;
            case 'x': tn = utoaBase(va_arg(ap, unsigned), tmp, 16, 0); break;
            case 'X': tn = utoaBase(va_arg(ap, unsigned), tmp, 16, 1); break;
            case 'c': tmp[0] = static_cast<char>(va_arg(ap, int)); tn = 1; break;
            case 's': {
                const char *s = va_arg(ap, const char *);
                if (!s) s = "(null)";
                while (*s && p < 250) buf[p++] = *s++;
                continue;
            }
            case '%': buf[p++] = '%'; continue;
            default:  buf[p++] = '%'; if (*f) buf[p++] = *f; continue;
        }
        for (int i = tn; i < width && p < 250; i++) buf[p++] = zero ? '0' : ' ';
        for (int i = 0; i < tn && p < 250; i++) buf[p++] = tmp[i];
    }
    va_end(ap);
    out(buf, p);
}
