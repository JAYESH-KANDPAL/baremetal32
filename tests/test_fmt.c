#include "fmt.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    char buf[64];
    int n;

    n = fmt_snprintf(buf, sizeof(buf), "hello %s!", "world");
    assert(n == 12);
    assert(strcmp(buf, "hello world!") == 0);

    n = fmt_snprintf(buf, sizeof(buf), "%s", (const char *)NULL);
    assert(strcmp(buf, "(null)") == 0);

    n = fmt_snprintf(buf, sizeof(buf), "%d %i %u", -42, 7, 2026u);
    assert(strcmp(buf, "-42 7 2026") == 0);

    n = fmt_snprintf(buf, sizeof(buf), "%d", INT32_MIN);
    assert(strcmp(buf, "-2147483648") == 0);

    n = fmt_snprintf(buf, sizeof(buf), "0x%08x 0x%X %% %c", 0xBEEFu, 0xCAFEu, 'K');
    assert(strcmp(buf, "0x0000beef 0xCAFE % K") == 0);

    n = fmt_snprintf(buf, sizeof(buf), "%p", (void *)(uintptr_t)0x1234ABCDu);
    assert(strcmp(buf, "0x1234abcd") == 0);

    /* Truncation returns total characters that would have been written. */
    n = fmt_snprintf(buf, 6u, "abcdefghij");
    assert(n == 10);
    assert(strcmp(buf, "abcde") == 0);

    puts("test_fmt: all assertions passed");
    return 0;
}
