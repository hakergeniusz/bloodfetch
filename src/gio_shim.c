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

/* ---- generic command capture, OpenCL, codec, wifi helpers ---- */
#include <stdlib.h>
#include <dirent.h>
#include <sys/socket.h>
#include <sys/poll.h>
#include <linux/netlink.h>
#include <linux/genetlink.h>
#include <linux/nl80211.h>

int bf_run_cmd(const char *cmd, char *out, unsigned long cap) {
    if (!cmd || !out || cap == 0) return -1;
    out[0] = 0;
    FILE *f = popen(cmd, "r");
    if (!f) return -1;
    size_t used = 0;
    while (used + 1 < cap) {
        size_t n = fread(out + used, 1, cap - 1 - used, f);
        if (n == 0) break;
        used += n;
    }
    out[used] = 0;
    pclose(f);
    return 0;
}

static const char *bf_pci_vendor(unsigned int id) {
    switch (id) {
        case 0x106b: return "Apple";
        case 0x1002: case 0x1022: case 0x1dd8: return "AMD";
        case 0x8086: case 0x8087: case 0x03e7: return "Intel";
        case 0x0955: case 0x10de: case 0x12d2: return "NVIDIA";
        case 0x1ed5: return "Moore Threads";
        case 0x17cb: case 0x5143: return "Qualcomm";
        case 0x14c3: return "MTK";
        case 0x15ad: return "VMware";
        case 0x1af4: return "RedHat";
        case 0x1ab8: return "Parallels";
        case 0x1414: return "Microsoft";
        case 0x108e: return "Oracle";
        case 0x182f: case 0x14e4: return "Broadcom";
        case 0x0014: return "Loongson";
        case 0x0731: return "Jingjia Micro";
        case 0x19e5: return "Huawei";
        case 0x1d17: return "Zhaoxin";
        case 0x1234: return "QEMU";
        default: return NULL;
    }
}

typedef int cl_int;
typedef unsigned int cl_uint;
typedef unsigned long cl_ulong;
typedef unsigned long cl_bitfield;
typedef int (*cl_get_platform_ids_fn)(cl_uint, void **, cl_uint *);
typedef int (*cl_get_platform_info_fn)(void *, cl_uint, size_t, void *, size_t *);
typedef int (*cl_get_device_ids_fn)(void *, cl_ulong, cl_uint, void **, cl_uint *);
typedef int (*cl_get_device_info_fn)(void *, cl_uint, size_t, void *, size_t *);

int bf_opencl_info(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    void *h = dlopen("libOpenCL.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!h) h = dlopen("libOpenCL.so", RTLD_LAZY | RTLD_LOCAL);
    if (!h) return 0;
    cl_get_platform_ids_fn get_platform_ids = (cl_get_platform_ids_fn)dlsym(h, "clGetPlatformIDs");
    cl_get_platform_info_fn get_platform_info = (cl_get_platform_info_fn)dlsym(h, "clGetPlatformInfo");
    cl_get_device_ids_fn get_device_ids = (cl_get_device_ids_fn)dlsym(h, "clGetDeviceIDs");
    cl_get_device_info_fn get_device_info = (cl_get_device_info_fn)dlsym(h, "clGetDeviceInfo");
    if (!get_platform_ids || !get_platform_info || !get_device_ids || !get_device_info) { dlclose(h); return 0; }
    void *platforms[32];
    cl_uint num_platforms = 0;
    if (get_platform_ids(32, platforms, &num_platforms) != 0 || num_platforms == 0) { dlclose(h); return 0; }
    char version[512] = "";
    char pname[512] = "";
    char pvendor[512] = "";
    size_t used = 0;
    for (cl_uint pi = 0; pi < num_platforms && pi < 32; pi++) {
        void *plat = platforms[pi];
        char rawver[512] = "";
        if (get_platform_info(plat, 0x0901, sizeof(rawver), rawver, NULL) != 0) continue;
        char pretty[512];
        const char *p = rawver;
        if (strncasecmp(p, "OpenCL ", 7) == 0) p += 7;
        snprintf(pretty, sizeof(pretty), "%s", p);
        size_t plen = strlen(pretty);
        while (plen > 0 && (pretty[plen-1] == ' ')) pretty[--plen] = 0;
        while (*pretty == ' ') memmove(pretty, pretty + 1, strlen(pretty));
        if (strcmp(version, rawver) < 0) {
            snprintf(version, sizeof(version), "%s", pretty);
            char tbuf[512];
            if (get_platform_info(plat, 0x0902, sizeof(tbuf), tbuf, NULL) == 0) snprintf(pname, sizeof(pname), "%s", tbuf);
            else pname[0] = 0;
            if (get_platform_info(plat, 0x0903, sizeof(tbuf), tbuf, NULL) == 0) snprintf(pvendor, sizeof(pvendor), "%s", tbuf);
            else pvendor[0] = 0;
        }
        void *devices[32];
        cl_uint num_devices = 32;
        if (get_device_ids(plat, 1UL << 2, 32, devices, &num_devices) != 0) continue;
        for (cl_uint di = 0; di < num_devices && di < 32; di++) {
            void *dev = devices[di];
            char dname[512] = "";
            if (get_device_info(dev, 0x102B, sizeof(dname), dname, NULL) != 0) continue;
            char dvendor[512] = "";
            char driver[512] = "";
            char dver[512] = "";
            get_device_info(dev, 0x102C, sizeof(dvendor), dvendor, NULL);
            get_device_info(dev, 0x102D, sizeof(driver), driver, NULL);
            get_device_info(dev, 0x102F, sizeof(dver), dver, NULL);
            size_t dl = strlen(dver);
            while (dl > 0 && dver[dl-1] == ' ') dver[--dl] = 0;
            if (dl == 0) snprintf(dver, sizeof(dver), "OpenCL");
            cl_uint vendor_id = 0;
            int has_vendor_id = get_device_info(dev, 0x1001, sizeof(vendor_id), &vendor_id, NULL) == 0;
            const char *vendor = has_vendor_id ? bf_pci_vendor(vendor_id & 0xffff) : NULL;
            if (!vendor) vendor = dvendor;
            char *sp = strchr(driver, ' ');
            const char *driver_out = (sp && sp[1]) ? sp + 1 : driver;
            cl_uint units = 0;
            int has_units = get_device_info(dev, 0x1002, sizeof(units), &units, NULL) == 0;
            cl_uint freq = 0;
            get_device_info(dev, 0x100C, sizeof(freq), &freq, NULL);
            cl_uint unified = 0;
            int has_unified = get_device_info(dev, 0x1035, sizeof(unified), &unified, NULL) == 0;
            cl_ulong mem = 0;
            int has_mem = get_device_info(dev, 0x101F, sizeof(mem), &mem, NULL) == 0;
            const char *type = has_unified ? (unified ? "Integrated" : "Discrete") : "Unknown";
            int n = snprintf(out + used, used < cap ? cap - used : 0,
                "G\t%llu\t%s\t%s\t%s\t%s\t%s\t%s\t%u\t%u\t%llu\n",
                (unsigned long long)(uintptr_t)dev, type, vendor, dname, driver_out, dver,
                has_units ? "" : "-", has_units ? units : 0, freq,
                has_mem ? (unsigned long long)mem : 0ULL);
            if (n > 0 && used + (size_t)n < cap) used += (size_t)n; else break;
        }
    }
    if (version[0] || pname[0]) {
        char line[2048];
        int n = snprintf(line, sizeof(line), "P\t%s\t%s\t%s\n", version, pname, pvendor);
        if (n > 0 && used + (size_t)n < cap) {
            memmove(out + n, out, used);
            memcpy(out, line, (size_t)n);
            used += (size_t)n;
        }
    }
    out[used] = 0;
    dlclose(h);
    return 1;
}

typedef void *(*va_get_display_drm_fn)(int);
typedef int (*va_initialize_fn)(void *, int *, int *);
typedef int (*va_terminate_fn)(void *);
typedef int (*va_max_num_fn)(void *);
typedef int (*va_query_profiles_fn)(void *, int *, int *);
typedef int (*va_query_entrypoints_fn)(void *, int, int *, int *);
typedef const char *(*va_query_vendor_fn)(void *);
typedef int (*va_get_config_attrs_fn)(void *, int, int, void *, int);

struct bf_va_attrib { int type; unsigned int value; };

static unsigned int bf_va_profile_type(int profile) {
    switch (profile) {
        case 11: return 1u << 2;
        case 12: return 1u << 3;
        case 0: case 1: return 1u << 5;
        case 2: case 3: case 4: return 1u << 6;
        case 5: case 6: case 7: case 13: case 15: case 16: case 36: case 40: return 1u << 7;
        case 8: case 9: case 10: return 1u << 10;
        case 14: return 1u << 11;
        case 17: case 18: case 23: case 24: case 25: case 26: case 27: case 28: case 29: case 30: case 31: case 34: return 1u << 12;
        case 19: case 20: case 21: case 22: return 1u << 13;
        case 32: case 33: case 39: return 1u << 14;
        case 37: case 38: return 1u << 15;
        default: return 0;
    }
}

static int bf_va_entrypoint_show(int ep) {
    if (ep == 1 || ep == 3 || ep == 4) return 1;
    if (ep == 6 || ep == 8 || ep == 11) return 2;
    return 0;
}

static int bf_va_profile_has_output(va_query_entrypoints_fn qep, va_get_config_attrs_fn gca,
        void *display, int maxep, int *eps, int profile, int want_type) {
    int num = maxep;
    if (qep(display, profile, eps, &num) != 0 || num <= 0) return 0;
    if (num > maxep) num = maxep;
    for (int i = 0; i < num; i++) {
        if (bf_va_entrypoint_show(eps[i]) != want_type) continue;
        struct bf_va_attrib attrib;
        attrib.type = 0; attrib.value = 0;
        if (gca(display, profile, eps[i], &attrib, 1) == 0 &&
            attrib.value != 0x80000000u && attrib.value != 0) return 1;
    }
    return 0;
}

int bf_codec_info(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    void *vah = dlopen("libva.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!vah) vah = dlopen("libva.so", RTLD_LAZY | RTLD_LOCAL);
    if (!vah) return 0;
    void *drmh = dlopen("libva-drm.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!drmh) drmh = dlopen("libva-drm.so", RTLD_LAZY | RTLD_LOCAL);
    if (!drmh) { dlclose(vah); return 0; }
    va_get_display_drm_fn get_display = (va_get_display_drm_fn)dlsym(drmh, "vaGetDisplayDRM");
    va_initialize_fn init = (va_initialize_fn)dlsym(vah, "vaInitialize");
    va_terminate_fn terminate = (va_terminate_fn)dlsym(vah, "vaTerminate");
    va_max_num_fn max_profiles = (va_max_num_fn)dlsym(vah, "vaMaxNumProfiles");
    va_max_num_fn max_entrypoints = (va_max_num_fn)dlsym(vah, "vaMaxNumEntrypoints");
    va_query_profiles_fn query_profiles = (va_query_profiles_fn)dlsym(vah, "vaQueryConfigProfiles");
    va_query_entrypoints_fn query_entrypoints = (va_query_entrypoints_fn)dlsym(vah, "vaQueryConfigEntrypoints");
    va_query_vendor_fn query_vendor = (va_query_vendor_fn)dlsym(vah, "vaQueryVendorString");
    va_get_config_attrs_fn get_attrs = (va_get_config_attrs_fn)dlsym(vah, "vaGetConfigAttributes");
    if (!get_display || !init || !terminate || !max_profiles || !max_entrypoints ||
        !query_profiles || !query_entrypoints || !query_vendor || !get_attrs) {
        dlclose(drmh); dlclose(vah); return 0;
    }
    DIR *dir = opendir("/dev/dri");
    if (!dir) { dlclose(drmh); dlclose(vah); return 0; }
    char *names[64];
    int nnames = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && nnames < 64) {
        if (strncmp(ent->d_name, "renderD", 7) == 0) names[nnames++] = strdup(ent->d_name);
    }
    closedir(dir);
    for (int a = 0; a < nnames; a++) for (int b = a + 1; b < nnames; b++) {
        if (strcmp(names[a], names[b]) > 0) { char *t = names[a]; names[a] = names[b]; names[b] = t; }
    }
    int initialized = 0;
    size_t used = 0;
    for (int ni = 0; ni < nnames; ni++) {
        char path[128];
        snprintf(path, sizeof(path), "/dev/dri/%s", names[ni]);
        int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;
        void *display = get_display(fd);
        if (!display) { close(fd); continue; }
        int major = 0, minor = 0;
        if (init(display, &major, &minor) != 0) { terminate(display); close(fd); continue; }
        int maxp = max_profiles(display);
        int maxep = max_entrypoints(display);
        if (maxp <= 0 || maxep <= 0) { terminate(display); close(fd); continue; }
        int *profiles = (int *)calloc((size_t)maxp, sizeof(int));
        int *eps = (int *)calloc((size_t)maxep, sizeof(int));
        int nump = maxp;
        if (!profiles || !eps) { free(profiles); free(eps); terminate(display); close(fd); continue; }
        if (query_profiles(display, profiles, &nump) == 0) {
            unsigned int decoders = 0, encoders = 0;
            if (nump > maxp) nump = maxp;
            for (int i = 0; i < nump; i++) {
                unsigned int type = bf_va_profile_type(profiles[i]);
                if ((decoders & type) == 0 && bf_va_profile_has_output(query_entrypoints, get_attrs, display, maxep, eps, profiles[i], 1) && type) decoders |= type;
                if ((encoders & type) == 0 && bf_va_profile_has_output(query_entrypoints, get_attrs, display, maxep, eps, profiles[i], 2) && type) encoders |= type;
            }
            if (decoders || encoders) {
                const char *gpu = query_vendor(display);
                int n = snprintf(out + used, cap - used, "C\t%s\t%u\t%u\n", gpu ? gpu : "", encoders, decoders);
                if (n > 0 && used + (size_t)n < cap) used += (size_t)n;
            }
        }
        free(profiles); free(eps);
        terminate(display);
        initialized = 1;
        close(fd);
    }
    for (int i = 0; i < nnames; i++) free(names[i]);
    dlclose(drmh); dlclose(vah);
    return initialized ? 1 : 0;
}

/* ---- nl80211 wifi detection ---- */
struct bf_nl {
    int fd;
    unsigned int port_id;
    unsigned int seq;
    unsigned short family_id;
};

static void bf_put_nlmsg(unsigned char *buf, size_t *len, unsigned short type, unsigned short flags, unsigned int seq, unsigned int pid) {
    struct nlmsghdr h;
    memset(&h, 0, sizeof(h));
    h.nlmsg_len = 0;
    h.nlmsg_type = type;
    h.nlmsg_flags = flags;
    h.nlmsg_seq = seq;
    h.nlmsg_pid = pid;
    memcpy(buf + *len, &h, sizeof(h));
    *len += sizeof(h);
}
static void bf_patch_len(unsigned char *buf, size_t len) {
    unsigned int l = (unsigned int)len;
    memcpy(buf, &l, 4);
}
static void bf_put_genl(unsigned char *buf, size_t *len, unsigned char cmd, unsigned char ver) {
    buf[*len] = cmd; buf[*len+1] = ver; buf[*len+2] = 0; buf[*len+3] = 0;
    *len += 4;
}
static void bf_put_attr(unsigned char *buf, size_t *len, unsigned short type, const void *data, size_t dlen) {
    unsigned short l = (unsigned short)(4 + dlen);
    memcpy(buf + *len, &l, 2);
    memcpy(buf + *len + 2, &type, 2);
    if (dlen) memcpy(buf + *len + 4, data, dlen);
    *len += 4 + dlen;
    size_t pad = (4 - (l % 4)) % 4;
    while (pad--) buf[(*len)++] = 0;
}
static unsigned int bf_read_u32(const unsigned char *p) { unsigned int v; memcpy(&v, p, 4); return v; }
static int bf_read_i32(const unsigned char *p) { int v; memcpy(&v, p, 4); return v; }
static unsigned short bf_read_u16(const unsigned char *p) { unsigned short v; memcpy(&v, p, 2); return v; }

static int bf_nl_send(int fd, const unsigned char *buf, size_t len) {
    struct sockaddr_nl sa;
    memset(&sa, 0, sizeof(sa));
    sa.nl_family = AF_NETLINK;
    return sendto(fd, buf, len, 0, (struct sockaddr *)&sa, sizeof(sa)) == (ssize_t)len;
}
static int bf_nl_recv(int fd, unsigned char *buf, size_t cap) {
    struct pollfd pfd;
    pfd.fd = fd; pfd.events = POLLIN;
    if (poll(&pfd, 1, 250) <= 0) return -1;
    ssize_t n = recvfrom(fd, buf, cap, 0, NULL, NULL);
    return n > 0 ? (int)n : -1;
}

typedef int (*bf_attr_cb)(unsigned short type, const unsigned char *data, size_t len, void *ctx);
static int bf_each_attr(const unsigned char *p, size_t remain, bf_attr_cb cb, void *ctx) {
    while (remain >= 4) {
        unsigned short len = bf_read_u16(p);
        unsigned short type = bf_read_u16(p + 2) & 0x3fff;
        if (len < 4 || len > remain) return 0;
        if (cb(type, p + 4, len - 4, ctx)) return 1;
        size_t aligned = (len + 3) & ~3u;
        if (aligned > remain) break;
        p += aligned; remain -= aligned;
    }
    return 0;
}

static int bf_nl_open(struct bf_nl *nl) {
    memset(nl, 0, sizeof(*nl));
    nl->fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_GENERIC);
    if (nl->fd < 0) return 0;
    struct sockaddr_nl addr;
    memset(&addr, 0, sizeof(addr));
    addr.nl_family = AF_NETLINK;
    if (bind(nl->fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(nl->fd); nl->fd = -1; return 0; }
    socklen_t alen = sizeof(addr);
    if (getsockname(nl->fd, (struct sockaddr *)&addr, &alen) != 0) { close(nl->fd); nl->fd = -1; return 0; }
    nl->port_id = addr.nl_pid;
    nl->seq = 1;
    unsigned char req[128]; size_t len = 0;
    bf_put_nlmsg(req, &len, GENL_ID_CTRL, NLM_F_REQUEST | NLM_F_ACK, nl->seq, nl->port_id);
    bf_put_genl(req, &len, CTRL_CMD_GETFAMILY, 1);
    bf_put_attr(req, &len, CTRL_ATTR_FAMILY_NAME, "nl80211", 8);
    bf_patch_len(req, len);
    if (!bf_nl_send(nl->fd, req, len)) { close(nl->fd); nl->fd = -1; return 0; }
    unsigned char resp[8192];
    for (int tries = 0; tries < 4; tries++) {
        int n = bf_nl_recv(nl->fd, resp, sizeof(resp));
        if (n <= 0) break;
        size_t off = 0;
        while (off + 16 <= (size_t)n) {
            unsigned int mlen = bf_read_u32(resp + off);
            if (mlen < 16 || off + mlen > (size_t)n) break;
            unsigned short mtype = bf_read_u16(resp + off + 4);
            unsigned int mseq = bf_read_u32(resp + off + 8);
            const unsigned char *payload = resp + off + 16;
            size_t plen = mlen - 16;
            if (mseq == nl->seq && mtype == GENL_ID_CTRL && plen >= 4 && payload[0] == CTRL_CMD_NEWFAMILY) {
                const unsigned char *ap = payload + 4; size_t ar = plen - 4;
                while (ar >= 4) {
                    unsigned short al = bf_read_u16(ap);
                    unsigned short at = bf_read_u16(ap + 2) & 0x3fff;
                    if (al < 4 || al > ar) break;
                    if (at == 1 && al - 4 >= 2) { nl->family_id = bf_read_u16(ap + 4); return 1; }
                    size_t aa = (al + 3) & ~3u;
                    if (aa > ar) break;
                    ap += aa; ar -= aa;
                }
            }
            off += (mlen + 3) & ~3u;
        }
    }
    close(nl->fd); nl->fd = -1;
    return 0;
}

struct bf_wifi_item {
    char ifname[64];
    char inf_status[16];
    char status[16];
    char ssid[256];
    char bssid[32];
    char protocol[64];
    char security[64];
    int has_quality;
    double quality;
    int has_rx, has_tx;
    double rx_rate, tx_rate;
    unsigned short channel;
    unsigned short width;
    unsigned short frequency;
    int temp_status;
    int temp_connected;
};

static double bf_wifi_rssi_quality(int rssi) {
    if (rssi >= -50) return 100.0;
    if (rssi <= -100) return 0.0;
    return (double)((rssi + 100) * 2);
}
static unsigned short bf_wifi_freq_channel(unsigned short f) {
    if (f == 2484) return 14;
    if (f >= 2412 && f <= 2472 && (f - 2407) % 5 == 0) return (unsigned short)((f - 2407) / 5);
    if (f >= 4910 && f <= 4980 && (f - 4000) % 5 == 0) return (unsigned short)((f - 4000) / 5);
    if (f >= 5000 && f <= 5895 && (f - 5000) % 5 == 0) return (unsigned short)((f - 5000) / 5);
    if (f == 5935) return 2;
    if (f >= 5955 && f <= 7115 && (f - 5950) % 5 == 0) return (unsigned short)((f - 5950) / 5);
    return 0;
}
static unsigned short bf_wifi_width_mhz(unsigned int w) {
    switch (w) {
        case 0: case 1: return 20;
        case 2: return 40;
        case 3: case 4: return 80;
        case 5: return 160;
        case 6: return 5;
        case 7: return 10;
        case 8: return 1;
        case 9: return 2;
        case 10: return 4;
        case 11: return 8;
        case 12: return 16;
        case 13: return 320;
        default: return 0;
    }
}

struct bf_sec { int privacy, wep, wpa, wpa2, wpa3, owe, eap; };

static void bf_wifi_parse_rsn(const unsigned char *ie, size_t len, struct bf_sec *sec) {
    if (len < 8) return;
    sec->wpa2 = 1;
    size_t pos = 6;
    if (pos + 2 > len) return;
    size_t pairwise = bf_read_u16(ie + pos); pos += 2;
    if (pos + pairwise * 4 > len) return;
    pos += pairwise * 4;
    if (pos + 2 > len) return;
    size_t akm = bf_read_u16(ie + pos); pos += 2;
    for (size_t i = 0; i < akm && pos + 4 <= len; i++, pos += 4) {
        if (ie[pos] == 0x00 && ie[pos+1] == 0x0f && ie[pos+2] == 0xac) {
            unsigned char t = ie[pos+3];
            if (t == 1 || t == 5 || t == 11 || t == 12) sec->eap = 1;
            else if (t == 8) sec->wpa3 = 1;
            else if (t == 18) sec->owe = 1;
        }
    }
    if (sec->owe) sec->wpa2 = 0;
}
static void bf_wifi_parse_wpa(const unsigned char *ie, size_t len, struct bf_sec *sec) {
    if (len < 8) return;
    if (!(ie[0] == 0x00 && ie[1] == 0x50 && ie[2] == 0xf2 && ie[3] == 0x01)) return;
    sec->wpa = 1;
    size_t pos = 6;
    if (pos + 4 > len) return;
    pos += 4;
    if (pos + 2 > len) return;
    size_t pairwise = bf_read_u16(ie + pos); pos += 2 + pairwise * 4;
    if (pos + 2 > len) return;
    size_t akm = bf_read_u16(ie + pos); pos += 2;
    for (size_t i = 0; i < akm && pos + 4 <= len; i++, pos += 4) {
        if (ie[pos] == 0x00 && ie[pos+1] == 0x50 && ie[pos+2] == 0xf2 && ie[pos+3] == 1) sec->eap = 1;
    }
}
static void bf_wifi_parse_ies(const unsigned char *ies, size_t len, struct bf_wifi_item *item, struct bf_sec *sec) {
    size_t pos = 0;
    while (pos + 2 <= len) {
        unsigned char id = ies[pos], ilen = ies[pos+1];
        pos += 2;
        if (pos + ilen > len) break;
        if (id == 0) {
            size_t n = ilen < sizeof(item->ssid) - 1 ? ilen : sizeof(item->ssid) - 1;
            memcpy(item->ssid, ies + pos, n); item->ssid[n] = 0;
        } else if (id == 48) bf_wifi_parse_rsn(ies + pos, ilen, sec);
        else if (id == 221) bf_wifi_parse_wpa(ies + pos, ilen, sec);
        pos += ilen;
    }
}
static void bf_wifi_apply_sec(struct bf_wifi_item *item, struct bf_sec *sec) {
    char buf[96] = "";
    if (sec->wep) strcat(buf, "WEP/");
    if (sec->wpa) strcat(buf, "WPA/");
    if (sec->wpa2) strcat(buf, "WPA2/");
    if (sec->wpa3) strcat(buf, "WPA3/");
    if (sec->owe) strcat(buf, "OWE/");
    if (sec->eap) strcat(buf, "802.1X/");
    size_t l = strlen(buf);
    if (l > 0) { buf[l-1] = 0; snprintf(item->security, sizeof(item->security), "%s", buf); }
    else snprintf(item->security, sizeof(item->security), "%s", sec->privacy ? "WEP" : "Insecure");
}

struct bf_bss_ctx { struct bf_wifi_item *item; struct bf_sec sec; int status; };
static int bf_bss_status_cb(unsigned short type, const unsigned char *data, size_t len, void *ctx) {
    struct bf_bss_ctx *b = (struct bf_bss_ctx *)ctx;
    if (type == 9 && len >= 4) { b->status = (int)bf_read_u32(data); return 1; }
    return 0;
}
static int bf_bss_attr_cb(unsigned short type, const unsigned char *data, size_t len, void *vctx) {
    struct bf_bss_ctx *ctx = (struct bf_bss_ctx *)vctx;
    struct bf_wifi_item *item = ctx->item;
    switch (type) {
        case 1: if (len >= 6) snprintf(item->bssid, sizeof(item->bssid), "%02X:%02X:%02X:%02X:%02X:%02X", data[0], data[1], data[2], data[3], data[4], data[5]); break;
        case 2: if (len >= 4) { item->frequency = (unsigned short)bf_read_u32(data); item->channel = bf_wifi_freq_channel(item->frequency); } break;
        case 7: if (len >= 4) { int mbm = bf_read_i32(data); item->quality = bf_wifi_rssi_quality(mbm / 100); item->has_quality = 1; } break;
        case 5: if (len >= 2) ctx->sec.privacy = (bf_read_u16(data) & (1u << 4)) != 0; break;
        case 6: case 11: bf_wifi_parse_ies(data, len, item, &ctx->sec); break;
        default: break;
    }
    return 0;
}
static int bf_scan_top_cb(unsigned short type, const unsigned char *data, size_t len, void *vctx) {
    if (type != 47) return 0; /* BSS */
    struct bf_bss_ctx bctx;
    memset(&bctx, 0, sizeof(bctx));
    bctx.item = (struct bf_wifi_item *)vctx;
    bf_each_attr(data, len, bf_bss_status_cb, &bctx);
    if (bctx.status != 1) return 0; /* associated */
    bf_each_attr(data, len, bf_bss_attr_cb, &bctx);
    bf_wifi_apply_sec(bctx.item, &bctx.sec);
    bctx.item->temp_connected = 1;
    return 1;
}

struct bf_rate_ctx { struct bf_wifi_item *item; int is_tx; };
static int bf_rate_info_cb(unsigned short type, const unsigned char *data, size_t len, void *vctx) {
    struct bf_rate_ctx *rctx = (struct bf_rate_ctx *)vctx;
    struct bf_wifi_item *item = rctx->item;
    switch (type) {
        case 3: if (!item->width) item->width = 40; break;
        case 8: case 9: if (!item->width) item->width = 80; break;
        case 10: if (!item->width) item->width = 160; break;
        case 18: if (!item->width) item->width = 320; break;
        case 11: if (!item->width) item->width = 10; break;
        case 12: if (!item->width) item->width = 5; break;
        case 25: if (!item->width) item->width = 1; break;
        case 26: if (!item->width) item->width = 2; break;
        case 27: if (!item->width) item->width = 4; break;
        case 28: if (!item->width) item->width = 8; break;
        case 29: if (!item->width) item->width = 16; break;
        case 30: snprintf(item->protocol, sizeof(item->protocol), "802.11bn (Wi-Fi 8)"); break;
        case 23: snprintf(item->protocol, sizeof(item->protocol), "802.11ah (Wi-Fi HaLow)"); break;
        case 19: snprintf(item->protocol, sizeof(item->protocol), "802.11be (Wi-Fi 7)"); break;
        case 13: snprintf(item->protocol, sizeof(item->protocol), "802.11ax (Wi-Fi 6)"); break;
        case 6: snprintf(item->protocol, sizeof(item->protocol), "802.11ac (Wi-Fi 5)"); break;
        case 2: snprintf(item->protocol, sizeof(item->protocol), "802.11n (Wi-Fi 4)"); break;
        case 5: if (len >= 4) { double r = bf_read_u32(data) / 10.0; if (rctx->is_tx) { item->tx_rate = r; item->has_tx = 1; } else { item->rx_rate = r; item->has_rx = 1; } } break;
        case 1: if (len >= 2 && !(rctx->is_tx ? item->has_tx : item->has_rx)) { double r = bf_read_u16(data) / 10.0; if (rctx->is_tx) { item->tx_rate = r; item->has_tx = 1; } else { item->rx_rate = r; item->has_rx = 1; } } break;
        default: break;
    }
    return 0;
}
static int bf_sta_top_cb(unsigned short type, const unsigned char *data, size_t len, void *vctx) {
    if (type != 21) return 0; /* STA_INFO */
    struct bf_wifi_item *item = (struct bf_wifi_item *)vctx;
    const unsigned char *p = data; size_t remain = len;
    while (remain >= 4) {
        unsigned short al = bf_read_u16(p);
        unsigned short at = bf_read_u16(p + 2) & 0x3fff;
        if (al < 4 || al > remain) break;
        const unsigned char *payload = p + 4; size_t plen = al - 4;
        if (at == 7 && plen >= 1 && !item->has_quality) {
            item->quality = bf_wifi_rssi_quality((int)(signed char)payload[0]); item->has_quality = 1;
        } else if (at == 8 || at == 14) {
            struct bf_rate_ctx rctx; rctx.item = item; rctx.is_tx = (at == 8);
            if ((at == 8 && !item->has_tx) || (at == 14 && !item->has_rx) || item->width == 0)
                bf_each_attr(payload, plen, bf_rate_info_cb, &rctx);
        }
        size_t aa = (al + 3) & ~3u;
        if (aa > remain) break;
        p += aa; remain -= aa;
    }
    return 0;
}
static int bf_iface_top_cb(unsigned short type, const unsigned char *data, size_t len, void *vctx) {
    struct bf_wifi_item *item = (struct bf_wifi_item *)vctx;
    if (type == 159 && len >= 4) { item->width = bf_wifi_width_mhz(bf_read_u32(data)); return 1; }
    return 0;
}

static int bf_nl_exchange(struct bf_nl *nl, unsigned short flags, unsigned char cmd,
        unsigned short attr_type, const void *attr_data, size_t attr_len,
        bf_attr_cb top_cb, void *ctx) {
    nl->seq++;
    unsigned char req[256]; size_t len = 0;
    bf_put_nlmsg(req, &len, nl->family_id, flags, nl->seq, nl->port_id);
    bf_put_genl(req, &len, cmd, 0);
    bf_put_attr(req, &len, attr_type, attr_data, attr_len);
    bf_patch_len(req, len);
    if (!bf_nl_send(nl->fd, req, len)) return 0;
    unsigned char *resp = (unsigned char *)malloc(65536);
    if (!resp) return 0;
    int stopped = 0;
    for (int rounds = 0; rounds < 128 && !stopped; rounds++) {
        int n = bf_nl_recv(nl->fd, resp, 65536);
        if (n <= 0) break;
        size_t off = 0;
        int done = 0;
        while (off + 16 <= (size_t)n) {
            unsigned int mlen = bf_read_u32(resp + off);
            if (mlen < 16 || off + mlen > (size_t)n) break;
            unsigned short mtype = bf_read_u16(resp + off + 4);
            unsigned int mseq = bf_read_u32(resp + off + 8);
            if (mseq == nl->seq) {
                if (mtype == 2) { done = 1; break; }
                if (mtype == 3) { done = 1; break; }
                if (mtype == nl->family_id) {
                    const unsigned char *payload = resp + off + 16;
                    size_t plen = mlen - 16;
                    if (plen >= 4 && top_cb) {
                        if (bf_each_attr(payload + 4, plen - 4, top_cb, ctx)) { stopped = 1; break; }
                    }
                }
            }
            off += (mlen + 3) & ~3u;
        }
        if (done) break;
    }
    free(resp);
    return stopped;
}

struct bf_iface_entry { int index; char name[64]; };
static int bf_iface_cmp(const void *a, const void *b) {
    const struct bf_iface_entry *x = (const struct bf_iface_entry *)a;
    const struct bf_iface_entry *y = (const struct bf_iface_entry *)b;
    return x->index - y->index;
}

int bf_wifi_info(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    struct bf_nl nl;
    if (!bf_nl_open(&nl)) return 0;
    DIR *dir = opendir("/sys/class/net");
    if (!dir) { close(nl.fd); return 0; }
    struct bf_iface_entry ifaces[64];
    int nif = 0;
    struct dirent *ent;
    while ((ent = readdir(dir)) != NULL && nif < 64) {
        if (ent->d_name[0] == '.') continue;
        char path[256];
        snprintf(path, sizeof(path), "/sys/class/net/%s/phy80211", ent->d_name);
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        snprintf(path, sizeof(path), "/sys/class/net/%s/ifindex", ent->d_name);
        FILE *f = fopen(path, "r");
        int idx = 0;
        if (f) { if (fscanf(f, "%d", &idx) != 1) idx = 0; fclose(f); }
        ifaces[nif].index = idx;
        snprintf(ifaces[nif].name, sizeof(ifaces[nif].name), "%s", ent->d_name);
        nif++;
    }
    closedir(dir);
    qsort(ifaces, (size_t)nif, sizeof(ifaces[0]), bf_iface_cmp);
    size_t used = 0;
    for (int i = 0; i < nif; i++) {
        struct bf_wifi_item item;
        memset(&item, 0, sizeof(item));
        snprintf(item.ifname, sizeof(item.ifname), "%s", ifaces[i].name);
        char path[256];
        char state[64] = "";
        snprintf(path, sizeof(path), "/sys/class/net/%s/operstate", item.ifname);
        FILE *f = fopen(path, "r");
        if (f) { if (fgets(state, sizeof(state), f)) { size_t l = strlen(state); while (l && (state[l-1] == '\n' || state[l-1] == '\r')) state[--l] = 0; } fclose(f); }
        if (state[0] == 'u') {
            snprintf(item.inf_status, sizeof(item.inf_status), "up");
            unsigned int ifindex = (unsigned int)ifaces[i].index;
            if (bf_nl_exchange(&nl, NLM_F_REQUEST | NLM_F_DUMP | NLM_F_ACK, 32, 3, &ifindex, 4, bf_scan_top_cb, &item)) {
                snprintf(item.status, sizeof(item.status), "connected");
                bf_nl_exchange(&nl, NLM_F_REQUEST | NLM_F_ACK, 5, 3, &ifindex, 4, bf_iface_top_cb, &item);
                bf_nl_exchange(&nl, NLM_F_REQUEST | NLM_F_DUMP | NLM_F_ACK, 17, 3, &ifindex, 4, bf_sta_top_cb, &item);
            } else {
                snprintf(item.status, sizeof(item.status), "disconnected");
            }
        } else if (state[0]) {
            snprintf(item.status, sizeof(item.status), "disconnected");
            snprintf(path, sizeof(path), "/sys/class/net/%s/flags", item.ifname);
            f = fopen(path, "r");
            unsigned int flags = 0;
            if (f) { if (fscanf(f, "%x", &flags) != 1) flags = 0; fclose(f); }
            snprintf(item.inf_status, sizeof(item.inf_status), "%s", (flags & 1) ? "up" : "down");
        } else {
            snprintf(item.inf_status, sizeof(item.inf_status), "unknown");
            snprintf(item.status, sizeof(item.status), "disconnected");
        }
        char qbuf[32] = "-", rxbuf[32] = "-", txbuf[32] = "-";
        if (item.has_quality) snprintf(qbuf, sizeof(qbuf), "%.1f", item.quality);
        if (item.has_rx) snprintf(rxbuf, sizeof(rxbuf), "%.1f", item.rx_rate);
        if (item.has_tx) snprintf(txbuf, sizeof(txbuf), "%.1f", item.tx_rate);
        int n = snprintf(out + used, cap - used, "W\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%u\t%u\t%u\n",
            item.ifname, item.inf_status, item.status, item.ssid, item.bssid, item.protocol,
            item.security, qbuf, rxbuf, txbuf, item.channel, item.width, item.frequency);
        if (n > 0 && used + (size_t)n < cap) used += (size_t)n; else break;
    }
    close(nl.fd);
    return 1;
}

/* ---- brightness: backlight sysfs + DDC/CI ---- */
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <limits.h>

static void bf_edid_name(const unsigned char *edid, char *out, size_t cap) {
    out[0] = 0;
    for (int i = 0x36; i < 0x7e; i += 0x12) {
        if (edid[i] == 0 && edid[i+3] == 0xFC) {
            const unsigned char *raw = edid + i + 5;
            int end = 0;
            while (end < 13 && raw[end] != 0x0a && raw[end] != 0) end++;
            if (end > 0) { size_t n = (size_t)end < cap - 1 ? (size_t)end : cap - 1; memcpy(out, raw, n); out[n] = 0; return; }
        }
    }
    char vendor[4];
    vendor[0] = (char)(((edid[8] >> 2) & 0x1f) + 'A' - 1);
    vendor[1] = (char)((((edid[8] & 3) << 3) | ((edid[9] & 0xe0) >> 5)) + 'A' - 1);
    vendor[2] = (char)((edid[9] & 0x1f) + 'A' - 1);
    vendor[3] = 0;
    unsigned int model = edid[10] | ((unsigned int)edid[11] << 8);
    snprintf(out, cap, "%s%04X", vendor, model);
}

static int bf_i2c_read_edid(int fd, unsigned char *edid) {
    unsigned char offset = 0;
    unsigned char buf[128];
    struct i2c_msg msgs[2];
    memset(msgs, 0, sizeof(msgs));
    msgs[0].addr = 0x50; msgs[0].len = 1; msgs[0].buf = &offset;
    msgs[1].addr = 0x50; msgs[1].flags = I2C_M_RD; msgs[1].len = 128; msgs[1].buf = buf;
    struct i2c_rdwr_ioctl_data transfer;
    transfer.msgs = msgs; transfer.nmsgs = 2;
    if (ioctl(fd, I2C_RDWR, &transfer) != 2) return 0;
    memcpy(edid, buf, 128);
    return 1;
}

static int bf_i2c_read_vcp(int fd, unsigned int *cur, unsigned int *max) {
    unsigned char req[5] = {0x51, 0x82, 0x01, 0x10, 0};
    unsigned char addr = 0x6e;
    for (int i = 0; i < 4; i++) addr ^= req[i];
    req[4] = addr;
    struct i2c_msg msg;
    memset(&msg, 0, sizeof(msg));
    msg.addr = 0x37; msg.len = 5; msg.buf = req;
    struct i2c_rdwr_ioctl_data transfer;
    transfer.msgs = &msg; transfer.nmsgs = 1;
    if (ioctl(fd, I2C_RDWR, &transfer) != 1) return 0;
    usleep(10000);
    unsigned char resp[12];
    memset(resp, 0, sizeof(resp));
    msg.flags = I2C_M_RD; msg.len = 12; msg.buf = resp;
    transfer.msgs = &msg; transfer.nmsgs = 1;
    if (ioctl(fd, I2C_RDWR, &transfer) != 1) return 0;
    if (!(resp[0] == 0x6e && resp[1] == 0x88 && resp[2] == 0x02 && resp[3] == 0x00 &&
          resp[4] == 0x10 && resp[5] == 0x00)) return 0;
    unsigned char csum = 0x50;
    for (int i = 0; i < 10; i++) csum ^= resp[i];
    if (csum != resp[10]) return 0;
    *max = ((unsigned int)resp[6] << 8) | resp[7];
    *cur = ((unsigned int)resp[8] << 8) | resp[9];
    return 1;
}

static int bf_brightness_ddcci_enabled = 1;
void bf_set_ddcci_enabled(int v) { bf_brightness_ddcci_enabled = v ? 1 : 0; }
int bf_brightness_info(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    size_t used = 0;
    int count = 0;
    DIR *dir = opendir("/sys/class/backlight");
    if (dir) {
        struct dirent *ent;
        while ((ent = readdir(dir)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            char path[512];
            snprintf(path, sizeof(path), "/sys/class/backlight/%s/brightness", ent->d_name);
            FILE *f = fopen(path, "r");
            long current = -1;
            if (f) { if (fscanf(f, "%ld", &current) != 1) current = -1; fclose(f); }
            if (current < 0) continue;
            snprintf(path, sizeof(path), "/sys/class/backlight/%s/max_brightness", ent->d_name);
            f = fopen(path, "r");
            long maxv = -1;
            if (f) { if (fscanf(f, "%ld", &maxv) != 1) maxv = -1; fclose(f); }
            if (maxv < 0) continue;
            char name[128];
            snprintf(name, sizeof(name), "%s", ent->d_name);
            snprintf(path, sizeof(path), "/sys/class/backlight/%s/device/edid", ent->d_name);
            f = fopen(path, "rb");
            if (f) {
                unsigned char edid[128];
                if (fread(edid, 1, 128, f) == 128) bf_edid_name(edid, name, sizeof(name));
                fclose(f);
            }
            int n = snprintf(out + used, cap - used, "B\t%s\t%ld\t%ld\t0\t1\n", name, current, maxv);
            if (n > 0 && used + (size_t)n < cap) { used += (size_t)n; count++; }
        }
        closedir(dir);
    }
    if (count == 0 && bf_brightness_ddcci_enabled) {
        for (int bus = 0; bus < 100 && count < 32; bus++) {
            char path[64];
            snprintf(path, sizeof(path), "/dev/i2c-%d", bus);
            int fd = open(path, O_RDWR | O_CLOEXEC);
            if (fd < 0) continue;
            unsigned int cur = 0, maxv = 0;
            if (bf_i2c_read_vcp(fd, &cur, &maxv) && maxv != 0 && cur <= maxv) {
                char name[128];
                unsigned char edid[128];
                if (bf_i2c_read_edid(fd, edid)) bf_edid_name(edid, name, sizeof(name));
                else snprintf(name, sizeof(name), "I2C-%d", bus);
                if (!name[0]) snprintf(name, sizeof(name), "I2C-%d", bus);
                int n = snprintf(out + used, cap - used, "B\t%s\t%u\t%u\t0\t0\n", name, cur, maxv);
                if (n > 0 && used + (size_t)n < cap) { used += (size_t)n; count++; }
            }
            close(fd);
        }
    }
    return count > 0 ? 1 : 0;
}

/* ---- command module runner: merged stdout+stderr ---- */
#include <sys/wait.h>
int bf_run_command(const char *shell, const char *param, const char *text, char *out, unsigned long cap) {
    if (!out || cap == 0) return 127;
    out[0] = 0;
    if (!shell || !text) return 127;
    int fds[2];
    if (pipe(fds) != 0) return 127;
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return 127; }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], 1);
        dup2(fds[1], 2);
        close(fds[1]);
        if (param && param[0]) {
            char *argv[4];
            argv[0] = (char *)shell; argv[1] = (char *)param; argv[2] = (char *)text; argv[3] = NULL;
            execvp(shell, argv);
        } else {
            char *argv[3];
            argv[0] = (char *)shell; argv[1] = (char *)text; argv[2] = NULL;
            execvp(shell, argv);
        }
        _exit(127);
    }
    close(fds[1]);
    size_t used = 0;
    while (used + 1 < cap) {
        ssize_t n = read(fds[0], out + used, cap - 1 - used);
        if (n <= 0) break;
        used += (size_t)n;
    }
    out[used] = 0;
    /* drain any remaining output if cap was reached, to avoid child SIGPIPE/hang */
    char drain[1024];
    while (read(fds[0], drain, sizeof(drain)) > 0) {}
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    if (WIFEXITED(status)) return WEXITSTATUS(status);
    return 127;
}

#include "help_data.inc"
int bf_help_raw(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    size_t len = strlen(BF_HELP_RAW);
    if (len >= cap) len = cap - 1;
    memcpy(out, BF_HELP_RAW, len);
    out[len] = 0;
    return 1;
}
int bf_option_help(const char *cmd, char *out, unsigned long cap) {
    if (!cmd || !out || cap == 0) return 0;
    for (size_t i = 0; BF_OPTION_HELP[i].name; i++) {
        if (strcasecmp(BF_OPTION_HELP[i].name, cmd) == 0) {
            size_t len = strlen(BF_OPTION_HELP[i].text);
            if (len >= cap) len = cap - 1;
            memcpy(out, BF_OPTION_HELP[i].text, len);
            out[len] = 0;
            return 1;
        }
    }
    return 0;
}

#include "logo_color_data.inc"
int bf_logo_color_lookup(const char *name, char *out, unsigned long cap) {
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
    for (size_t i = 0; i < sizeof(BF_LOGO_COLORS)/sizeof(BF_LOGO_COLORS[0]); i++) {
        if (strcmp(BF_LOGO_COLORS[i].name, lower) == 0) {
            size_t len = strlen(BF_LOGO_COLORS[i].art);
            if (len >= cap) len = cap - 1;
            memcpy(out, BF_LOGO_COLORS[i].art, len);
            out[len] = 0;
            return 1;
        }
    }
    return 0;
}

#include "misc_data.inc"
int bf_misc_text(const char *name, char *out, unsigned long cap) {
    if (!name || !out || cap == 0) return 0;
    for (size_t i = 0; BF_MISC_TEXTS[i].name; i++) {
        if (strcmp(BF_MISC_TEXTS[i].name, name) == 0) {
            size_t len = strlen(BF_MISC_TEXTS[i].text);
            if (len >= cap) len = cap - 1;
            memcpy(out, BF_MISC_TEXTS[i].text, len);
            out[len] = 0;
            return 1;
        }
    }
    return 0;
}
int bf_read_stdin(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    size_t used = 0;
    while (used + 1 < cap) {
        ssize_t n = read(0, out + used, cap - 1 - used);
        if (n <= 0) break;
        used += (size_t)n;
    }
    out[used] = 0;
    return 1;
}

#include "logo_template_data.inc"
int bf_logo_template_lookup(const char *name, char *out, unsigned long cap) {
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
    for (size_t i = 0; i < sizeof(BF_LOGO_PALETTES)/sizeof(BF_LOGO_PALETTES[0]); i++) {
        if (strcmp(BF_LOGO_PALETTES[i].name, lower) == 0) {
            size_t len = strlen(BF_LOGO_PALETTES[i].payload);
            if (len >= cap) len = cap - 1;
            memcpy(out, BF_LOGO_PALETTES[i].payload, len);
            out[len] = 0;
            return 1;
        }
    }
    return 0;
}

#include "display_names_data.inc"
int bf_display_name(const char *module, const char *lang, char *out, unsigned long cap) {
    if (!module || !lang || !out || cap == 0) return 0;
    int lang_idx = 0;
    for (int i = 0; i < 21; i++) {
        if (strcasecmp(BF_LANGUAGE_CODES[i], lang) == 0) { lang_idx = i; break; }
    }
    for (size_t i = 0; BF_DISPLAY_NAMES[i].module; i++) {
        if (strcasecmp(BF_DISPLAY_NAMES[i].module, module) == 0) {
            const char *text = BF_DISPLAY_NAMES[i].names[lang_idx];
            if (!text) return 0;
            size_t len = strlen(text);
            if (len >= cap) len = cap - 1;
            memcpy(out, text, len);
            out[len] = 0;
            return 1;
        }
    }
    return 0;
}

/* ---- watch loop signal handling and interruptible pause ---- */
#include <signal.h>
#include <time.h>
static volatile sig_atomic_t bf_watch_stop = 0;
static void bf_watch_sighandler(int sig) { (void)sig; bf_watch_stop = 1; }
void bf_watch_install_handlers(void) {
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = bf_watch_sighandler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
}
int bf_watch_pause(unsigned int ms) {
    if (bf_watch_stop) return 1;
    struct timespec req;
    req.tv_sec = ms / 1000;
    req.tv_nsec = (long)(ms % 1000) * 1000000L;
    while (!bf_watch_stop) {
        struct timespec rem;
        if (nanosleep(&req, &rem) == 0) break;
        req = rem;
    }
    return bf_watch_stop ? 1 : 0;
}
int bf_watch_stop_requested(void) { return bf_watch_stop ? 1 : 0; }

/* ---- local IPv4 address enumeration via getifaddrs ---- */
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <net/if.h>
int bf_ipv4_list(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    struct ifaddrs *ifas = NULL;
    if (getifaddrs(&ifas) != 0 || !ifas) return 0;
    size_t used = 0;
    for (struct ifaddrs *ifa = ifas; ifa; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET) continue;
        struct sockaddr_in *sin = (struct sockaddr_in *)ifa->ifa_addr;
        char ip[INET_ADDRSTRLEN];
        if (!inet_ntop(AF_INET, &sin->sin_addr, ip, sizeof(ip))) continue;
        int prefix = 0;
        if (ifa->ifa_netmask) {
            struct sockaddr_in *mask = (struct sockaddr_in *)ifa->ifa_netmask;
            uint32_t m = ntohl(mask->sin_addr.s_addr);
            while (m & 0x80000000u) { prefix++; m <<= 1; }
        }
        int n = snprintf(out + used, cap - used, "%s\t%s/%d\n", ifa->ifa_name, ip, prefix);
        if (n > 0 && used + (size_t)n < cap) used += (size_t)n; else break;
    }
    freeifaddrs(ifas);
    return 1;
}
