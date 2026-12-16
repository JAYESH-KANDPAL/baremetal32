#include "fmt.h"
#include <stdint.h>

struct fmt_state {
    fmt_putc_fn putc_fn;
    void *ctx;
    int count;
};

static void emit_char(struct fmt_state *st, char c)
{
    st->putc_fn(c, st->ctx);
    ++st->count;
}

static void emit_pad(struct fmt_state *st, char pad, int count)
{
    while (count > 0) {
        emit_char(st, pad);
        --count;
    }
}

static void emit_unsigned(struct fmt_state *st,
                          uint32_t value,
                          uint32_t base,
                          int uppercase,
                          int width,
                          char pad_char)
{
    char buf[32];
    int len = 0;
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";

    if (value == 0) {
        buf[len++] = '0';
    } else {
        while (value != 0 && len < (int)sizeof(buf)) {
            buf[len++] = digits[value % base];
            value /= base;
        }
    }

    if (width > len)
        emit_pad(st, pad_char, width - len);

    while (len > 0)
        emit_char(st, buf[--len]);
}

static void emit_signed(struct fmt_state *st,
                        int32_t value,
                        int width,
                        char pad_char)
{
    uint32_t mag;
    int negative = value < 0;

    mag = negative ? (0u - (uint32_t)value) : (uint32_t)value;

    if (negative && pad_char == '0') {
        emit_char(st, '-');
        if (width > 0)
            --width;
        emit_unsigned(st, mag, 10u, 0, width, '0');
        return;
    }

    if (negative) {
        char buf[32];
        int len = 0;

        if (mag == 0) {
            buf[len++] = '0';
        } else {
            while (mag != 0 && len < (int)sizeof(buf)) {
                buf[len++] = (char)('0' + (mag % 10u));
                mag /= 10u;
            }
        }
        if (width > len + 1)
            emit_pad(st, ' ', width - (len + 1));
        emit_char(st, '-');
        while (len > 0)
            emit_char(st, buf[--len]);
        return;
    }

    emit_unsigned(st, mag, 10u, 0, width, pad_char);
}

int fmt_vprintf(fmt_putc_fn putc_fn, void *ctx, const char *format, va_list args)
{
    struct fmt_state st;

    if (putc_fn == NULL || format == NULL)
        return 0;

    st.putc_fn = putc_fn;
    st.ctx = ctx;
    st.count = 0;

    while (*format != '\0') {
        char pad_char = ' ';
        int width = 0;

        if (*format != '%') {
            emit_char(&st, *format++);
            continue;
        }

        ++format;
        if (*format == '\0')
            break;

        if (*format == '0') {
            pad_char = '0';
            ++format;
        }
        while (*format >= '0' && *format <= '9') {
            width = width * 10 + (*format - '0');
            ++format;
        }
        if (*format == '\0')
            break;

        switch (*format) {
        case '%':
            emit_char(&st, '%');
            break;
        case 'c':
            emit_char(&st, (char)va_arg(args, int));
            break;
        case 's': {
            const char *s = va_arg(args, const char *);
            int slen = 0;

            if (s == NULL)
                s = "(null)";
            while (s[slen] != '\0')
                ++slen;
            if (width > slen)
                emit_pad(&st, ' ', width - slen);
            while (*s != '\0')
                emit_char(&st, *s++);
            break;
        }
        case 'd':
        case 'i':
            emit_signed(&st, (int32_t)va_arg(args, int), width, pad_char);
            break;
        case 'u':
            emit_unsigned(&st, (uint32_t)va_arg(args, unsigned int),
                          10u, 0, width, pad_char);
            break;
        case 'x':
            emit_unsigned(&st, (uint32_t)va_arg(args, unsigned int),
                          16u, 0, width, pad_char);
            break;
        case 'X':
            emit_unsigned(&st, (uint32_t)va_arg(args, unsigned int),
                          16u, 1, width, pad_char);
            break;
        case 'p':
            emit_char(&st, '0');
            emit_char(&st, 'x');
            emit_unsigned(&st, (uint32_t)(uintptr_t)va_arg(args, void *),
                          16u, 0, 8, '0');
            break;
        default:
            emit_char(&st, '%');
            emit_char(&st, *format);
            break;
        }

        ++format;
    }

    return st.count;
}

struct sn_ctx {
    char *buf;
    size_t cap;
    size_t pos;
};

static void sn_putc(char c, void *raw_ctx)
{
    struct sn_ctx *ctx = (struct sn_ctx *)raw_ctx;

    if (ctx->cap > 0 && ctx->pos + 1 < ctx->cap)
        ctx->buf[ctx->pos] = c;
    ++ctx->pos;
}

int fmt_snprintf(char *buf, size_t size, const char *format, ...)
{
    struct sn_ctx ctx;
    va_list args;
    int total;

    ctx.buf = buf;
    ctx.cap = size;
    ctx.pos = 0;

    va_start(args, format);
    total = fmt_vprintf(sn_putc, &ctx, format, args);
    va_end(args);

    if (buf != NULL && size > 0) {
        size_t term = (ctx.pos < size) ? ctx.pos : (size - 1);
        buf[term] = '\0';
    }
    return total;
}
