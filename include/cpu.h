#ifndef BAREMETAL32_CPU_H
#define BAREMETAL32_CPU_H

#include <stdint.h>

#define CPU_FEAT_EDX_FPU   (1u << 0)
#define CPU_FEAT_EDX_TSC   (1u << 4)
#define CPU_FEAT_EDX_MSR   (1u << 5)
#define CPU_FEAT_EDX_PAE   (1u << 6)
#define CPU_FEAT_EDX_APIC  (1u << 9)
#define CPU_FEAT_EDX_MMX   (1u << 23)
#define CPU_FEAT_EDX_SSE   (1u << 25)
#define CPU_FEAT_EDX_SSE2  (1u << 26)

struct cpu_info {
    int has_cpuid;
    uint32_t max_leaf;
    char vendor[13];
    uint32_t family;
    uint32_t model;
    uint32_t stepping;
    uint32_t features_edx;
    uint32_t features_ecx;
};

void cpu_detect(struct cpu_info *out);

#endif
