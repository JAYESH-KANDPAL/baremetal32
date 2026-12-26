#include "cpu.h"
#include "string.h"
#include <stddef.h>
#include <stdint.h>

static int cpuid_is_supported(void)
{
    uint32_t before;
    uint32_t after;

    __asm__ volatile (
        "pushfl\n\t"
        "popl %0\n\t"
        "movl %0, %1\n\t"
        "xorl $0x00200000, %1\n\t"
        "pushl %1\n\t"
        "popfl\n\t"
        "pushfl\n\t"
        "popl %1\n\t"
        "pushl %0\n\t"
        "popfl"
        : "=&r"(before), "=&r"(after)
        :
        : "cc"
    );

    return ((before ^ after) & 0x00200000u) != 0u;
}

static void cpuid_exec(uint32_t leaf,
                       uint32_t *eax,
                       uint32_t *ebx,
                       uint32_t *ecx,
                       uint32_t *edx)
{
    __asm__ volatile (
        "cpuid"
        : "=a"(*eax), "=b"(*ebx), "=c"(*ecx), "=d"(*edx)
        : "a"(leaf), "c"(0u)
    );
}

void cpu_detect(struct cpu_info *out)
{
    uint32_t eax;
    uint32_t ebx;
    uint32_t ecx;
    uint32_t edx;

    if (out == NULL)
        return;

    memset(out, 0, sizeof(*out));
    if (!cpuid_is_supported()) {
        memcpy(out->vendor, "unknown", 8u);
        return;
    }

    out->has_cpuid = 1;
    cpuid_exec(0u, &eax, &ebx, &ecx, &edx);
    out->max_leaf = eax;

    memcpy(&out->vendor[0], &ebx, 4u);
    memcpy(&out->vendor[4], &edx, 4u);
    memcpy(&out->vendor[8], &ecx, 4u);
    out->vendor[12] = '\0';

    if (out->max_leaf >= 1u) {
        uint32_t base_family;
        uint32_t base_model;
        uint32_t ext_family;
        uint32_t ext_model;

        cpuid_exec(1u, &eax, &ebx, &ecx, &edx);
        out->stepping = eax & 0x0Fu;
        base_model = (eax >> 4) & 0x0Fu;
        base_family = (eax >> 8) & 0x0Fu;
        ext_model = (eax >> 16) & 0x0Fu;
        ext_family = (eax >> 20) & 0xFFu;

        out->family = (base_family == 0x0Fu) ? (base_family + ext_family) : base_family;
        if (base_family == 0x06u || base_family == 0x0Fu)
            out->model = (ext_model << 4) | base_model;
        else
            out->model = base_model;

        out->features_ecx = ecx;
        out->features_edx = edx;
    }
}
