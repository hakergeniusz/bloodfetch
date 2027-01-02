/* Runtime CPU dispatcher for multi-version release archives.
 *
 * The release archive ships this small binary as "bloodfetch" next to a
 * bloodfetch.d/ directory containing one compiled bloodfetch per supported
 * CPU level. This program picks the fastest variant the current CPU supports
 * and execs it with the original arguments.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#if defined(__x86_64__) || defined(__amd64__)
#define BF_ARCH "x86_64"
#include <cpuid.h>
#elif defined(__aarch64__) || defined(__arm64__)
#define BF_ARCH "aarch64"
#include <sys/auxv.h>
#else
#error "unsupported architecture for bloodfetch dispatcher"
#endif

#if defined(__x86_64__) || defined(__amd64__)
static const char *const dispatch_levels[] = {"v4", "v3", "v2", "generic", NULL};

static unsigned long long xgetbv0(void) {
    unsigned eax = 0, edx = 0;
    __asm__ volatile("xgetbv" : "=a"(eax), "=d"(edx) : "c"(0));
    return ((unsigned long long)edx << 32) | eax;
}

/* Return index into dispatch_levels: 0 = v4, 1 = v3, 2 = v2, 3 = generic. */
static int detect_level(void) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    unsigned max_leaf = __get_cpuid_max(0, NULL);
    unsigned max_ext = __get_cpuid_max(0x80000000U, NULL);

    if (max_leaf < 1) return 3;
    if (!__get_cpuid(1, &a, &b, &c, &d)) return 3;
    const unsigned ecx1 = c;

    unsigned leaf7_ebx = 0;
    if (max_leaf >= 7) {
        unsigned a7 = 0, b7 = 0, c7 = 0, d7 = 0;
        if (__get_cpuid_count(7, 0, &a7, &b7, &c7, &d7)) leaf7_ebx = b7;
    }

    unsigned ext_ecx = 0, ext_edx = 0;
    if (max_ext >= 0x80000001U) {
        unsigned ae = 0, be = 0, ce = 0, de = 0;
        if (__get_cpuid(0x80000001U, &ae, &be, &ce, &de)) {
            ext_ecx = ce;
            ext_edx = de;
        }
    }

    /* x86-64-v2: CMPXCHG16B, LAHF/SAHF, POPCNT, SSE3, SSSE3, SSE4.1, SSE4.2. */
    const unsigned v2_ecx1 = (1u << 0) | (1u << 9) | (1u << 13) |
                             (1u << 19) | (1u << 20) | (1u << 23);
    int is_v2 = (ecx1 & v2_ecx1) == v2_ecx1 && (ext_ecx & 1u) &&
                (ext_edx & (1u << 11)); /* SYSCALL */
    if (!is_v2) return 3;

    /* x86-64-v3: AVX, AVX2, BMI1, BMI2, F16C, FMA, LZCNT, MOVBE, OSXSAVE. */
    int osxsave = (ecx1 & (1u << 27)) != 0;
    int avx = (ecx1 & (1u << 28)) != 0;
    unsigned long long xcr0 = osxsave ? xgetbv0() : 0;
    int ymm_state = osxsave && avx && (xcr0 & 0x6) == 0x6;
    const unsigned v3_ecx1 = (1u << 12) | (1u << 29); /* FMA, F16C */
    const unsigned v3_ebx7 = (1u << 3) | (1u << 5) | (1u << 8) | (1u << 22);
    int is_v3 = ymm_state && (ecx1 & v3_ecx1) == v3_ecx1 &&
                (leaf7_ebx & v3_ebx7) == v3_ebx7 && (ext_ecx & (1u << 5));
    if (!is_v3) return 2;

    /* x86-64-v4: AVX-512 F/BW/CD/DQ/VL with OS support for ZMM state. */
    const unsigned v4_ebx7 = (1u << 16) | (1u << 17) | (1u << 28) |
                             (1u << 30) | (1u << 31);
    int zmm_state = (xcr0 & 0xe6) == 0xe6;
    if (zmm_state && (leaf7_ebx & v4_ebx7) == v4_ebx7) return 0;
    return 1;
}
#else
#ifndef HWCAP_ASIMDDP
#define HWCAP_ASIMDDP (1UL << 20)
#endif
static const char *const dispatch_levels[] = {"v8.2", "generic", NULL};

/* Return index into dispatch_levels: 0 = v8.2 (dotprod), 1 = generic. */
static int detect_level(void) {
    const unsigned long hwcap = getauxval(AT_HWCAP);
    return (hwcap & HWCAP_ASIMDDP) ? 0 : 1;
}
#endif

static void program_dir(char *out, size_t out_len, const char *argv0) {
    char exe[PATH_MAX];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    if (n > 0) {
        exe[n] = '\0';
    } else if (!realpath(argv0, exe)) {
        snprintf(exe, sizeof(exe), "%s", argv0);
    }
    char *slash = strrchr(exe, '/');
    if (slash) {
        *slash = '\0';
        snprintf(out, out_len, "%s", exe[0] ? exe : "/");
    } else {
        snprintf(out, out_len, ".");
    }
}

int main(int argc, char **argv) {
    (void)argc;
    const char *const *levels = dispatch_levels;

    int start = detect_level();
    const char *forced = getenv("BLOODFETCH_VARIANT");
    if (forced && *forced) {
        for (int i = 0; levels[i]; i++) {
            if (strcmp(forced, levels[i]) == 0) {
                start = i;
                break;
            }
        }
    }
    char dir[PATH_MAX];
    program_dir(dir, sizeof(dir), argv[0]);
    char path[PATH_MAX + 128];

    for (int i = start; levels[i]; i++) {
        snprintf(path, sizeof(path), "%s/bloodfetch.d/bloodfetch-%s-%s",
                 dir, BF_ARCH, levels[i]);
        execv(path, argv);
        if (errno != ENOENT && errno != ENOTDIR) {
            fprintf(stderr, "bloodfetch: cannot execute %s: %s\n", path,
                    strerror(errno));
            return 126;
        }
    }

    fprintf(stderr,
            "bloodfetch: no matching binary found in %s/bloodfetch.d "
            "(expected bloodfetch-%s-<variant>)\n",
            dir, BF_ARCH);
    return 127;
}
