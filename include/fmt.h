#ifndef BAREMETAL32_FMT_H
#define BAREMETAL32_FMT_H

#include <stdarg.h>
#include <stddef.h>

typedef void (*fmt_putc_fn)(char c, void *ctx);

int fmt_vprintf(fmt_putc_fn putc_fn, void *ctx, const char *format, va_list args);
int fmt_snprintf(char *buf, size_t size, const char *format, ...);

#endif
