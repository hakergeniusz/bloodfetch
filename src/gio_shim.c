#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef int gint;
typedef unsigned int guint;
typedef int gboolean;
typedef char gchar;
typedef unsigned long gsize;
typedef void GSettings;
typedef void GSettingsSchema;
typedef void GSettingsSchemaSource;
typedef void GVariant;
typedef void GDBusConnection;
typedef void GError;
typedef void (*GFunc)(void);

static void *gio_handle;

typedef GSettingsSchemaSource *(*schema_source_get_default_fn)(void);
typedef GSettingsSchema *(*schema_source_lookup_fn)(GSettingsSchemaSource *, const char *, gboolean);
typedef gboolean (*schema_has_key_fn)(GSettingsSchema *, const char *);
typedef GSettings *(*settings_new_full_fn)(GSettingsSchema *, void *, const char *);
typedef GVariant *(*settings_get_value_fn)(GSettings *, const char *);
typedef const char *(*variant_get_type_string_fn)(GVariant *);
typedef gchar *(*variant_dup_string_fn)(GVariant *, gsize *);
typedef int32_t (*variant_get_int32_fn)(GVariant *);
typedef void (*variant_unref_fn)(GVariant *);
typedef void (*g_free_fn)(void *);
typedef void (*object_unref_fn)(void *);
typedef GDBusConnection *(*bus_get_sync_fn)(int, void *, GError **);
typedef GVariant *(*dbus_call_sync_fn)(GDBusConnection *, const char *, const char *, const char *, const char *, GVariant *, const void *, int, int, void *, GError **);
typedef GVariant *(*variant_new_fn)(const char *, ...);
typedef GVariant *(*variant_ref_sink_fn)(GVariant *);
typedef gchar *(*variant_print_fn)(GVariant *, gboolean);
typedef void (*error_free_fn)(GError *);

static schema_source_get_default_fn p_schema_source_get_default;
static schema_source_lookup_fn p_schema_source_lookup;
static schema_has_key_fn p_schema_has_key;
static settings_new_full_fn p_settings_new_full;
static settings_get_value_fn p_settings_get_value;
static variant_get_type_string_fn p_variant_get_type_string;
static variant_dup_string_fn p_variant_dup_string;
static variant_get_int32_fn p_variant_get_int32;
static variant_unref_fn p_variant_unref;
static g_free_fn p_g_free;
static object_unref_fn p_object_unref;
static bus_get_sync_fn p_bus_get_sync;
static dbus_call_sync_fn p_dbus_call_sync;
static variant_new_fn p_variant_new;
static variant_ref_sink_fn p_variant_ref_sink;
static variant_print_fn p_variant_print;
static error_free_fn p_error_free;
static GDBusConnection *session_bus;
static GSettingsSchemaSource *schema_source;

static int load_gio(void) {
    if (gio_handle) return 1;
    gio_handle = dlopen("libgio-2.0.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!gio_handle) gio_handle = dlopen("libgio-2.0.so", RTLD_LAZY | RTLD_LOCAL);
    if (!gio_handle) return 0;
#define SYM(field, sym) do { if (!(p_##field = (field##_fn)dlsym(gio_handle, sym))) return 0; } while (0)
    SYM(schema_source_get_default, "g_settings_schema_source_get_default");
    SYM(schema_source_lookup, "g_settings_schema_source_lookup");
    SYM(schema_has_key, "g_settings_schema_has_key");
    SYM(settings_new_full, "g_settings_new_full");
    SYM(settings_get_value, "g_settings_get_value");
    SYM(variant_get_type_string, "g_variant_get_type_string");
    SYM(variant_dup_string, "g_variant_dup_string");
    SYM(variant_get_int32, "g_variant_get_int32");
    SYM(variant_unref, "g_variant_unref");
    SYM(g_free, "g_free");
    SYM(object_unref, "g_object_unref");
    SYM(bus_get_sync, "g_bus_get_sync");
    SYM(dbus_call_sync, "g_dbus_connection_call_sync");
    SYM(variant_print, "g_variant_print");
    SYM(error_free, "g_error_free");
#undef SYM
    p_variant_new = (variant_new_fn)dlsym(gio_handle, "g_variant_new");
    p_variant_ref_sink = (variant_ref_sink_fn)dlsym(gio_handle, "g_variant_ref_sink");
    if (!p_variant_new || !p_variant_ref_sink) return 0;
    schema_source = p_schema_source_get_default();
    return schema_source != NULL;
}

static GSettingsSchema *lookup_schema(const char *schema) {
    if (!load_gio()) return NULL;
    return p_schema_source_lookup(schema_source, schema, 1);
}

int bf_settings_get_string(const char *schema, const char *key, char *out, unsigned long cap) {
    GSettingsSchema *sc = lookup_schema(schema);
    if (!sc || !p_schema_has_key(sc, key)) return 0;
    GSettings *settings = p_settings_new_full(sc, NULL, NULL);
    if (!settings) return 0;
    GVariant *v = p_settings_get_value(settings, key);
    if (!v) return 0;
    int ok = 0;
    const char *type = p_variant_get_type_string(v);
    if (type && strcmp(type, "s") == 0) {
        gsize len = 0;
        gchar *s = p_variant_dup_string(v, &len);
        if (s) {
            size_t n = len < cap - 1 ? len : cap - 1;
            memcpy(out, s, n);
            out[n] = 0;
            p_g_free(s);
            ok = 1;
        }
    }
    p_variant_unref(v);
    return ok;
}

int bf_settings_get_int(const char *schema, const char *key, int *out) {
    GSettingsSchema *sc = lookup_schema(schema);
    if (!sc || !p_schema_has_key(sc, key)) return 0;
    GSettings *settings = p_settings_new_full(sc, NULL, NULL);
    if (!settings) return 0;
    GVariant *v = p_settings_get_value(settings, key);
    if (!v) return 0;
    int ok = 0;
    const char *type = p_variant_get_type_string(v);
    if (type && strcmp(type, "i") == 0) {
        *out = p_variant_get_int32(v);
        ok = 1;
    }
    p_variant_unref(v);
    return ok;
}

static GDBusConnection *get_bus(void) {
    if (session_bus) return session_bus;
    if (!load_gio()) return NULL;
    GError *err = NULL;
    session_bus = p_bus_get_sync(2, NULL, &err); /* G_BUS_TYPE_SESSION */
    if (err) p_error_free(err);
    return session_bus;
}

int bf_dbus_property_string(const char *dest, const char *path, const char *iface, const char *prop, char *out, unsigned long cap) {
    GDBusConnection *bus = get_bus();
    if (!bus) return 0;
    GVariant *params = p_variant_new("(ss)", iface, prop);
    if (!params) return 0;
    params = p_variant_ref_sink(params);
    GError *err = NULL;
    GVariant *reply = p_dbus_call_sync(bus, dest, path, "org.freedesktop.DBus.Properties", "Get", params, NULL, 0, 500, NULL, &err);
    if (err) p_error_free(err);
    if (!reply) return 0;
    const char *type = p_variant_get_type_string(reply);
    int ok = 0;
    if (type && strcmp(type, "(v)") == 0) {
        gchar *printed = p_variant_print(reply, 0);
        if (printed) {
            gchar *q1 = strchr(printed, '\'');
            if (q1) {
                gchar *q2 = strchr(q1 + 1, '\'');
                if (q2 && q2 > q1) {
                    size_t len = (size_t)(q2 - q1 - 1);
                    size_t n = len < cap - 1 ? len : cap - 1;
                    memcpy(out, q1 + 1, n);
                    out[n] = 0;
                    ok = 1;
                }
            }
            p_g_free(printed);
        }
    }
    p_variant_unref(reply);
    return ok;
}

int bf_gdbus_call_text(const char *dest, const char *path, const char *iface, const char *method, char *out, unsigned long cap) {
    GDBusConnection *bus = get_bus();
    if (!bus) return 0;
    GError *err = NULL;
    GVariant *params = p_variant_new("()");
    if (params) params = p_variant_ref_sink(params);
    GVariant *reply = p_dbus_call_sync(bus, dest, path, iface, method, params, NULL, 0, 3000, NULL, &err);
    if (err) p_error_free(err);
    if (!reply) return 0;
    gchar *printed = p_variant_print(reply, 1);
    int ok = 0;
    if (printed) {
        size_t len = strlen(printed);
        if (len < cap) {
            memcpy(out, printed, len + 1);
            ok = 1;
        }
        p_g_free(printed);
    }
    p_variant_unref(reply);
    return ok;
}

#include <time.h>
int bf_format_local_time(long long epoch_secs, int full, char *out, unsigned long cap) {
    time_t t = (time_t)epoch_secs;
    struct tm tm;
    if (!localtime_r(&t, &tm)) return 0;
    char buf[128];
    if (full) {
        strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tm);
        long off = tm.tm_gmtoff;
        char sign = off < 0 ? '-' : '+';
        if (off < 0) off = -off;
        char tail[64];
        snprintf(tail, sizeof(tail), "%c%02ld%02ld", sign, off / 3600, (off % 3600) / 60);
        strncat(buf, tail, sizeof(buf) - strlen(buf) - 1);
    } else {
        strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
    }
    size_t len = strlen(buf);
    if (len >= cap) len = cap - 1;
    memcpy(out, buf, len);
    out[len] = 0;
    return 1;
}


#include <cpuid.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <fcntl.h>

#if defined(__x86_64__) && defined(__GNUC__)
#include "cpu_tables.inc"
#include "logo_data.inc"
static int bf_match_pattern_core(const char *pattern, const char *brand) {
    size_t p = 0, b = 0;
    size_t plen = strlen(pattern), blen = strlen(brand);
    while (p < plen && b < blen) {
        if (pattern[p] == '#') {
            if (!(brand[b] >= '0' && brand[b] <= '9')) return 0;
            p++; b++;
        } else if (pattern[p] == '[') {
            p++;
            int found = 0;
            while (p < plen && pattern[p] != ']') {
                if (pattern[p] == brand[b]) found = 1;
                p++;
            }
            if (!found) return 0;
            if (p < plen) p++;
            b++;
        } else {
            if (pattern[p] != brand[b]) return 0;
            p++; b++;
        }
    }
    return p == plen;
}
static int bf_match_pattern(const char *pattern, const char *brand) {
    if (!pattern || !pattern[0]) return 1;
    if (!brand || !brand[0]) return 0;
    for (size_t i = 0; brand[i]; i++) {
        if (bf_match_pattern_core(pattern, brand + i)) return 1;
    }
    return 0;
}
static unsigned long long bf_xgetbv0(void) {
    unsigned int a, d;
    __asm__ volatile("xgetbv" : "=a"(a), "=d"(d) : "c"(0));
    return ((unsigned long long)d << 32) | a;
}
int bf_cpu_identify(const char *brand, char *march, unsigned long mcap, char *code, unsigned long ccap, char *tech, unsigned long tcap) {
    if (march && mcap) march[0] = 0;
    if (code && ccap) code[0] = 0;
    if (tech && tcap) tech[0] = 0;
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    __cpuid(0, eax, ebx, ecx, edx);
    unsigned int max_leaf = eax;
    char vendor[13];
    memcpy(vendor, &ebx, 4); memcpy(vendor + 4, &edx, 4); memcpy(vendor + 8, &ecx, 4);
    vendor[12] = 0;
    int ok = 0;
    if (max_leaf >= 1) {
        __cpuid(1, eax, ebx, ecx, edx);
        int sse2 = (edx >> 26) & 1;
        int sse4_2 = (ecx >> 20) & 1;
        int pclmul = (ecx >> 1) & 1;
        int popcnt = (ecx >> 23) & 1;
        int fma = (ecx >> 12) & 1;
        int osxsave = (ecx >> 27) & 1;
        unsigned int ebx7 = 0;
        if (max_leaf >= 7) __cpuid_count(7, 0, eax, ebx7, ecx, edx);
        int avx2 = (ebx7 >> 5) & 1;
        int bmi2 = (ebx7 >> 8) & 1;
        int avx512f = (ebx7 >> 16) & 1;
        int avx512bw = (ebx7 >> 30) & 1;
        int avx512dq = (ebx7 >> 17) & 1;
        unsigned long long xcr0 = 0;
        if (osxsave) xcr0 = bf_xgetbv0();
        int avx_os = osxsave && ((xcr0 & 6) == 6);
        int avx512_os = avx_os && ((xcr0 & 0xe6) == 0xe6);
        const char *lev = "unknown";
        if (avx512f && avx512bw && avx512dq && avx512_os) lev = "x86_64-v4";
        else if (avx2 && fma && bmi2 && avx_os) lev = "x86_64-v3";
        else if (sse4_2 && popcnt && pclmul) lev = "x86_64-v2";
        else if (sse2) lev = "x86_64-v1";
        if (march && mcap) { strncpy(march, lev, mcap - 1); march[mcap - 1] = 0; }
        ok = 1;
        __cpuid(1, eax, ebx, ecx, edx);
        int family = (eax >> 8) & 0xF;
        int model = (eax >> 4) & 0xF;
        int stepping = eax & 0xF;
        int xfamily = (eax >> 20) & 0xFF;
        int ext_family = (family < 0xF && strcmp(vendor, "AuthenticAMD") == 0) ? family : family + xfamily;
        int xmodel = (eax >> 16) & 0xF;
        int ext_model = model + (xmodel << 4);
        const BfCpuEntry *table = NULL;
        size_t count = 0;
        if (strcmp(vendor, "GenuineIntel") == 0) { table = BF_CPU_INTEL; count = sizeof(BF_CPU_INTEL)/sizeof(BF_CPU_INTEL[0]); }
        else if (strcmp(vendor, "AuthenticAMD") == 0) { table = BF_CPU_AMD; count = sizeof(BF_CPU_AMD)/sizeof(BF_CPU_AMD[0]); }
        else if (strcmp(vendor, "CentaurHauls") == 0) { table = BF_CPU_CENTAUR; count = sizeof(BF_CPU_CENTAUR)/sizeof(BF_CPU_CENTAUR[0]); }
        if (table) {
            const BfCpuEntry *best = NULL;
            int best_score = -1;
            for (size_t i = 0; i < count; i++) {
                const BfCpuEntry *e = &table[i];
                if (e->family != family) continue;
                if (!(e->model == model || e->model == -1)) continue;
                if (!(e->stepping == stepping || e->stepping == -1)) continue;
                if (!(e->ext_family == ext_family || e->ext_family == -1)) continue;
                if (!(e->ext_model == ext_model || e->ext_model == -1)) continue;
                int score = 0;
                if (e->model == model) score += 2;
                if (e->stepping == stepping) score += 2;
                if (e->ext_family == ext_family) score += 2;
                if (e->ext_model == ext_model) score += 2;
                if (e->pattern && e->pattern[0]) {
                    if (bf_match_pattern(e->pattern, brand)) score += e->score;
                    else continue;
                }
                if (score > best_score) { best_score = score; best = e; }
            }
            if (best && best_score > 0) {
                if (code && ccap) { strncpy(code, best->name, ccap - 1); code[ccap - 1] = 0; }
                if (tech && tcap) { strncpy(tech, best->technology, tcap - 1); tech[tcap - 1] = 0; }
            }
        }
    }
    return ok;
}
#else
int bf_cpu_identify(const char *brand, char *march, unsigned long mcap, char *code, unsigned long ccap, char *tech, unsigned long tcap) {
    (void)brand; (void)march; (void)mcap; (void)code; (void)ccap; (void)tech; (void)tcap;
    return 0;
}
#endif

long long bf_statx_btime_ms(const char *path) {
#ifdef SYS_statx
    struct statx stx;
    if (syscall(SYS_statx, AT_FDCWD, path, 0, STATX_BTIME, &stx) == 0 && (stx.stx_mask & STATX_BTIME) && stx.stx_btime.tv_sec > 685065600LL) {
        return (long long)stx.stx_btime.tv_sec * 1000LL + (long long)((unsigned long long)stx.stx_btime.tv_nsec / 1000000ULL);
    }
#endif
    (void)path;
    return 0;
}

#include <sys/ioctl.h>
#include <termios.h>
long long bf_terminal_size(void) {
    struct winsize ws;
    int fd = 1;
    if (ioctl(fd, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0 || ws.ws_row == 0) {
        fd = open("/dev/tty", O_RDWR | O_CLOEXEC);
        if (fd < 0) return 0;
        if (ioctl(fd, TIOCGWINSZ, &ws) != 0) { close(fd); return 0; }
        close(fd);
    }
    if (ws.ws_col == 0 || ws.ws_row == 0) return 0;
    unsigned long long a = ws.ws_col & 0xffff, b = ws.ws_row & 0xffff, c = ws.ws_xpixel & 0xffff, d = ws.ws_ypixel & 0xffff;
    return (long long)((a << 48) | (b << 32) | (c << 16) | d);
}

#include <stdlib.h>
int bf_realpath(const char *path, char *out, unsigned long cap) {
    char *resolved = realpath(path, NULL);
    if (!resolved) return 0;
    size_t len = strlen(resolved);
    if (len >= cap) len = cap - 1;
    memcpy(out, resolved, len);
    out[len] = 0;
    free(resolved);
    return 1;
}

#include "logo_data.inc"
int bf_logo_lookup(const char *name, char *out, unsigned long cap) {
    if (!name || !out || cap == 0) return 0;
    size_t nlen = strlen(name);
    char lower[256];
    if (nlen >= sizeof(lower)) nlen = sizeof(lower) - 1;
    for (size_t i = 0; i < nlen; i++) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        lower[i] = c;
    }
    lower[nlen] = 0;
    for (size_t i = 0; i < sizeof(BF_LOGOS)/sizeof(BF_LOGOS[0]); i++) {
        if (strcmp(BF_LOGOS[i].name, lower) == 0) {
            size_t len = strlen(BF_LOGOS[i].art);
            if (len >= cap) len = cap - 1;
            memcpy(out, BF_LOGOS[i].art, len);
            out[len] = 0;
            return 1;
        }
    }
    return 0;
}

#include <drm.h>
#include <drm_mode.h>
int bf_drm_current(char *out, unsigned long cap) {
    for (int n = 0; n < 16; n++) {
        char path[64];
        snprintf(path, sizeof(path), "/dev/dri/card%d", n);
        int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        struct drm_mode_card_res res;
        memset(&res, 0, sizeof(res));
        if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) != 0 || res.count_crtcs == 0) { close(fd); continue; }
        unsigned int *crtcs = calloc(res.count_crtcs ? res.count_crtcs : 1, sizeof(unsigned int));
        unsigned int *fbs = calloc(res.count_fbs ? res.count_fbs : 1, sizeof(unsigned int));
        unsigned int *conns = calloc(res.count_connectors ? res.count_connectors : 1, sizeof(unsigned int));
        unsigned int *encs = calloc(res.count_encoders ? res.count_encoders : 1, sizeof(unsigned int));
        if (!crtcs || !fbs || !conns || !encs) { free(crtcs); free(fbs); free(conns); free(encs); close(fd); continue; }
        res.fb_id_ptr = (unsigned long)fbs;
        res.crtc_id_ptr = (unsigned long)crtcs;
        res.connector_id_ptr = (unsigned long)conns;
        res.encoder_id_ptr = (unsigned long)encs;
        unsigned int crtc_count = res.count_crtcs;
        if (ioctl(fd, DRM_IOCTL_MODE_GETRESOURCES, &res) != 0) { free(crtcs); free(fbs); free(conns); free(encs); close(fd); continue; }
        if (res.count_crtcs < crtc_count) crtc_count = res.count_crtcs;
        for (unsigned int i = 0; i < crtc_count; i++) {
            struct drm_mode_crtc crtc;
            memset(&crtc, 0, sizeof(crtc));
            crtc.crtc_id = crtcs[i];
            if (ioctl(fd, DRM_IOCTL_MODE_GETCRTC, &crtc) == 0 && crtc.mode_valid && crtc.mode.hdisplay > 0 && crtc.mode.vdisplay > 0 && crtc.mode.htotal > 0 && crtc.mode.vtotal > 0) {
                double refresh = (double)crtc.mode.clock * 1000.0 / ((double)crtc.mode.htotal * (double)crtc.mode.vtotal);
                int mhz = (int)(refresh * 1000.0 + 0.5);
                snprintf(out, cap, "%u %u %d", crtc.mode.hdisplay, crtc.mode.vdisplay, mhz);
                free(crtcs); free(fbs); free(conns); free(encs);
                close(fd);
                return 1;
            }
        }
        free(crtcs); free(fbs); free(conns); free(encs);
        close(fd);
    }
    if (out && cap) out[0] = 0;
    return 0;
}
static char *bf_dconf_data;
static size_t bf_dconf_len;
static int bf_dconf_loaded;
int bf_dconf_lookup(const char *key, char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    if (!bf_dconf_loaded) {
        bf_dconf_loaded = 1;
        char path[4096];
        const char *cfg = getenv("XDG_CONFIG_HOME");
        if (cfg && cfg[0]) snprintf(path, sizeof(path), "%s/dconf/user", cfg);
        else {
            const char *home = getenv("HOME");
            if (home && home[0]) snprintf(path, sizeof(path), "%s/.config/dconf/user", home);
            else path[0] = 0;
        }
        if (path[0]) {
            FILE *f = fopen(path, "rb");
            if (f) {
                fseek(f, 0, SEEK_END);
                long sz = ftell(f);
                fseek(f, 0, SEEK_SET);
                if (sz > 0 && sz < 64 * 1024 * 1024) {
                    bf_dconf_data = (char *)malloc((size_t)sz);
                    if (bf_dconf_data) {
                        bf_dconf_len = fread(bf_dconf_data, 1, (size_t)sz, f);
                    }
                }
                fclose(f);
            }
        }
    }
    if (!bf_dconf_data || !key || !key[0]) return 0;
    size_t klen = strlen(key);
    for (size_t i = 0; i + klen < bf_dconf_len; i++) {
        if (memcmp(bf_dconf_data + i, key, klen) != 0) continue;
        if (bf_dconf_data[i + klen] != 0) continue;
        if (i > 0) {
            unsigned char prev = (unsigned char)bf_dconf_data[i - 1];
            if (prev != 0) {
                if (!((prev >= 'a' && prev <= 'z') && i > 1 && bf_dconf_data[i - 2] == 0)) continue;
            }
        }
        size_t p = i + klen + 1;
        while (p < bf_dconf_len && bf_dconf_data[p] == 0) p++;
        if (p >= bf_dconf_len) continue;
        size_t end = p;
        int printable = 1;
        while (end < bf_dconf_len && bf_dconf_data[end] != 0) {
            unsigned char c = (unsigned char)bf_dconf_data[end];
            if (c < 0x20 || c >= 0x7f) { printable = 0; break; }
            end++;
        }
        if (!printable || end == p) continue;
        size_t len = end - p;
        if (len >= cap) len = cap - 1;
        memcpy(out, bf_dconf_data + p, len);
        out[len] = 0;
        return 1;
    }
    return 0;
}
static void *bf_dbus_handle;
typedef void *(*dbus_bus_get_fn)(int, void *);
typedef void *(*dbus_msg_new_fn)(const char *, const char *, const char *, const char *);
typedef void *(*dbus_send_reply_fn)(void *, void *, int, void *);
typedef int (*dbus_marshal_fn)(void *, char **, int *);
typedef void (*dbus_msg_unref_fn)(void *);
typedef void (*dbus_free_fn)(void *);
typedef int (*dbus_error_is_set_fn)(const void *);
typedef void (*dbus_error_free_fn)(void *);

static dbus_bus_get_fn p_dbus_bus_get;
static int bf_load_dbus(void) {
    if (bf_dbus_handle) return 1;
    bf_dbus_handle = dlopen("libdbus-1.so.3", RTLD_LAZY | RTLD_LOCAL);
    if (!bf_dbus_handle) bf_dbus_handle = dlopen("libdbus-1.so", RTLD_LAZY | RTLD_LOCAL);
    if (!bf_dbus_handle) return 0;
    p_dbus_bus_get = (dbus_bus_get_fn)dlsym(bf_dbus_handle, "dbus_bus_get");
    dbus_msg_new_fn p_new = (dbus_msg_new_fn)dlsym(bf_dbus_handle, "dbus_message_new_method_call");
    dbus_send_reply_fn p_send = (dbus_send_reply_fn)dlsym(bf_dbus_handle, "dbus_connection_send_with_reply_and_block");
    dbus_marshal_fn p_marshal = (dbus_marshal_fn)dlsym(bf_dbus_handle, "dbus_message_marshal");
    dbus_msg_unref_fn p_unref = (dbus_msg_unref_fn)dlsym(bf_dbus_handle, "dbus_message_unref");
    dbus_free_fn p_free = (dbus_free_fn)dlsym(bf_dbus_handle, "dbus_free");
    dbus_error_is_set_fn p_err_set = (dbus_error_is_set_fn)dlsym(bf_dbus_handle, "dbus_error_is_set");
    dbus_error_free_fn p_err_free = (dbus_error_free_fn)dlsym(bf_dbus_handle, "dbus_error_free");
    (void)p_err_set; (void)p_err_free;
    if (!p_dbus_bus_get || !p_new || !p_send || !p_marshal || !p_unref || !p_free) return 0;
    /* stash resolved function pointers in static slots via a small struct */
    static void *slots[6];
    slots[0] = (void *)p_new; slots[1] = (void *)p_send; slots[2] = (void *)p_marshal;
    slots[3] = (void *)p_unref; slots[4] = (void *)p_free; slots[5] = (void *)p_err_free;
    /* store address in a static global below */
    extern void *bf_dbus_slots[6];
    for (int i = 0; i < 6; i++) bf_dbus_slots[i] = slots[i];
    return 1;
}
void *bf_dbus_slots[6];

static int parse_mode_bytes(const unsigned char *data, size_t len, int *w, int *h, int *mhz) {
    size_t marker = (size_t)-1;
    for (size_t i = 0; i + 10 < len; i++) {
        if (memcmp(data + i, "is-current", 10) == 0) {
            /* check following bytes for boolean variant true within 64 bytes */
            size_t lim = i + 10 + 80 < len ? i + 10 + 80 : len;
            int is_true = 0;
            for (size_t j = i + 10; j + 5 < lim; j++) {
                if (data[j] == 'b') {
                    if (data[j + 4] == 1) { is_true = 1; break; }
                    if (data[j + 4] == 0) { is_true = 0; break; }
                }
            }
            if (!is_true) continue;
            marker = i;
            break;
        }
    }
    if (marker == (size_t)-1) return 0;
    /* scan backwards for the last WxH@refresh ascii pattern before marker */
    size_t start = marker > 4096 ? marker - 4096 : 0;
    int best_w = 0, best_h = 0, best_mhz = 0;
    for (size_t i = start; i < marker; i++) {
        if (data[i] < '0' || data[i] > '9') continue;
        if (i > start && data[i - 1] >= '0' && data[i - 1] <= '9') continue;
        size_t j = i;
        int wv = 0, hv = 0, rv = 0, rf = 0;
        while (j < marker && data[j] >= '0' && data[j] <= '9') { wv = wv * 10 + (data[j] - '0'); j++; }
        if (j >= marker || data[j] != 'x' || j == i) continue;
        j++;
        size_t hs = j;
        while (j < marker && data[j] >= '0' && data[j] <= '9') { hv = hv * 10 + (data[j] - '0'); j++; }
        if (j >= marker || data[j] != '@' || j == hs) continue;
        j++;
        size_t rs = j;
        while (j < marker && data[j] >= '0' && data[j] <= '9') { rv = rv * 10 + (data[j] - '0'); j++; }
        if (j < marker && data[j] == '.') {
            j++;
            while (j < marker && data[j] >= '0' && data[j] <= '9') {
                if (rf < 3) rv = rv * 10 + (data[j] - '0');
                rf++;
                j++;
            }
        }
        if (j == rs || wv <= 0 || hv <= 0) continue;
        while (rf < 3) { rv *= 10; rf++; }
        if (j < marker) {
            /* reject trailing alnum or +vrr suffix? accept base mode */
        }
        best_w = wv; best_h = hv; best_mhz = rv;
    }
    if (best_w <= 0 || best_h <= 0) return 0;
    *w = best_w; *h = best_h; *mhz = best_mhz;
    return 1;
}

int bf_mutter_mode(char *out, unsigned long cap) {
    if (!bf_load_dbus()) return 0;
    void *conn = p_dbus_bus_get(0, NULL);
    if (!conn) return 0;
    dbus_msg_new_fn p_new = (dbus_msg_new_fn)bf_dbus_slots[0];
    dbus_send_reply_fn p_send = (dbus_send_reply_fn)bf_dbus_slots[1];
    dbus_marshal_fn p_marshal = (dbus_marshal_fn)bf_dbus_slots[2];
    dbus_msg_unref_fn p_unref = (dbus_msg_unref_fn)bf_dbus_slots[3];
    dbus_free_fn p_free = (dbus_free_fn)bf_dbus_slots[4];
    void *msg = p_new("org.gnome.Mutter.DisplayConfig", "/org/gnome/Mutter/DisplayConfig", "org.gnome.Mutter.DisplayConfig", "GetCurrentState");
    if (!msg) return 0;
    void *err = 0; /* DBusError is 64 bytes-ish; allocate large zeroed buffer */
    unsigned char errbuf[256]; memset(errbuf, 0, sizeof(errbuf));
    void *reply = p_send(conn, msg, 500, errbuf);
    p_unref(msg);
    if (!reply) return 0;
    char *marshaled = NULL; int mlen = 0;
    int ok = 0;
    if (p_marshal(reply, &marshaled, &mlen) && marshaled && mlen > 0) {
        int w = 0, h = 0, mhz = 0;
        if (parse_mode_bytes((const unsigned char *)marshaled + 12, (size_t)mlen > 12 ? (size_t)mlen - 12 : 0, &w, &h, &mhz)) {
            snprintf(out, cap, "%d %d %d", w, h, mhz);
            ok = 1;
        }
        p_free(marshaled);
    }
    p_unref(reply);
    return ok;
}
#include <dirent.h>
int bf_readdir_csv(const char *path, char *out, unsigned long cap) {
    if (!path || !out || cap == 0) return 0;
    DIR *d = opendir(path);
    if (!d) return 0;
    size_t used = 0;
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        const char *name = ent->d_name;
        if (name[0] == '.') continue;
        size_t len = strlen(name);
        if (used + len + 2 >= cap) break;
        if (used > 0) out[used++] = ',';
        memcpy(out + used, name, len);
        used += len;
    }
    closedir(d);
    out[used] = 0;
    return 1;
}
#include <errno.h>
#include <linux/videodev2.h>
int bf_camera_info(int index, char *out, unsigned long cap) {
    char path[64];
    snprintf(path, sizeof(path), "/dev/video%d", index);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        if (errno == ENOENT) return 0;
        if (errno == ENXIO) return 0;
        return -1;
    }
    struct v4l2_capability capv;
    memset(&capv, 0, sizeof(capv));
    if (ioctl(fd, VIDIOC_QUERYCAP, &capv) < 0 || !(capv.capabilities & V4L2_CAP_VIDEO_CAPTURE)) {
        close(fd);
        return 0;
    }
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
    if (ioctl(fd, VIDIOC_G_FMT, &fmt) < 0) {
        close(fd);
        return 0;
    }
    close(fd);
    const char *cs = "";
    switch (fmt.fmt.pix.colorspace) {
        case 1: cs = "SMPTE 170M"; break;
        case 2: cs = "SMPTE 240M"; break;
        case 4: cs = "BT.878"; break;
        case 5: cs = "NTSC"; break;
        case 6: cs = "EBU 3213"; break;
        case 7: cs = "JPEG"; break;
        case 3: case 8: cs = "sRGB"; break;
        case 9: cs = "Adobe RGB"; break;
        case 10: cs = "BT.2020"; break;
        case 11: cs = "RAW"; break;
        case 12: cs = "DCI-P3"; break;
        default: cs = ""; break;
    }
    snprintf(out, cap, "%s\n%s\n%s\n%u\n%u", (char *)capv.card, (char *)capv.bus_info, cs, fmt.fmt.pix.width, fmt.fmt.pix.height);
    return 1;
}
