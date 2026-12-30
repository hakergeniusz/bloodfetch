#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <strings.h>
#include <sys/stat.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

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

long long bf_local_wall_epoch(int year, int month, int day, int hour, int minute, int second) {
    struct tm tm;
    memset(&tm, 0, sizeof(tm));
    tm.tm_year = year - 1900;
    tm.tm_mon = month - 1;
    tm.tm_mday = day;
    tm.tm_hour = hour;
    tm.tm_min = minute;
    tm.tm_sec = second;
    tm.tm_isdst = -1;
    time_t t = mktime(&tm);
    if (t <= 0) return 0;
    struct tm back;
    if (!localtime_r(&t, &back)) return 0;
    if (back.tm_year != year - 1900 || back.tm_mon != month - 1 || back.tm_mday != day ||
        back.tm_hour != hour || back.tm_min != minute || back.tm_sec != second) return 0;
    return (long long)t;
}

int bf_time_age(unsigned long long birth_ms, unsigned long long now_ms, char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    unsigned int years = 0, days = 0;
    double frac = 0.0;
    if (birth_ms != 0 && now_ms >= birth_ms) {
        time_t birth_s = (time_t)(birth_ms / 1000);
        struct tm birth_tm;
        if (localtime_r(&birth_s, &birth_tm)) {
            time_t now_s = (time_t)(now_ms / 1000);
            struct tm now_tm;
            if (localtime_r(&now_s, &now_tm)) {
                years = (unsigned int)(now_tm.tm_year - birth_tm.tm_year);
                if (now_tm.tm_yday < birth_tm.tm_yday) years--;
                struct tm b2 = birth_tm;
                b2.tm_year += (int)years;
                time_t b2_s = mktime(&b2);
                long long diff_s = (long long)now_s - (long long)b2_s;
                if (diff_s < 0) diff_s = 0;
                days = (unsigned int)(diff_s / 86400);
                struct tm b3 = b2;
                b3.tm_year += 1;
                time_t b3_s = mktime(&b3);
                long long denom = (long long)b3_s - (long long)b2_s;
                frac = denom > 0 ? ((double)diff_s / (double)denom + years) : (double)years;
            }
        }
    }
    snprintf(out, cap, "%u\t%u\t%.10f", years, days, frac);
    return 1;
}

#include <locale.h>
int bf_datetime_fields(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    static int locale_done = 0;
    if (!locale_done) { setlocale(LC_TIME, ""); locale_done = 1; }
    time_t t = time(NULL);
    struct tm tmv;
    if (!localtime_r(&t, &tmv)) return 0;
    char month_pretty[16], month_name[64], month_short[64], weekday[64], weekday_short[64];
    char hour_pretty[16], hour12_pretty[16], minute_pretty[16], second_pretty[16];
    char offset[32], tzname_buf[64], day_pretty[16], ampm[32];
    strftime(month_pretty, sizeof(month_pretty), "%m", &tmv);
    strftime(month_name, sizeof(month_name), "%B", &tmv);
    strftime(month_short, sizeof(month_short), "%b", &tmv);
    strftime(weekday, sizeof(weekday), "%A", &tmv);
    strftime(weekday_short, sizeof(weekday_short), "%a", &tmv);
    strftime(hour_pretty, sizeof(hour_pretty), "%H", &tmv);
    strftime(hour12_pretty, sizeof(hour12_pretty), "%I", &tmv);
    strftime(minute_pretty, sizeof(minute_pretty), "%M", &tmv);
    strftime(second_pretty, sizeof(second_pretty), "%S", &tmv);
    strftime(offset, sizeof(offset), "%z", &tmv);
    strftime(tzname_buf, sizeof(tzname_buf), "%Z", &tmv);
    strftime(day_pretty, sizeof(day_pretty), "%d", &tmv);
    strftime(ampm, sizeof(ampm), "%p", &tmv);
    unsigned year = (unsigned)(tmv.tm_year + 1900);
    unsigned hour = (unsigned)tmv.tm_hour;
    unsigned hour12 = hour % 12 ? hour % 12 : 12;
    snprintf(out, cap,
             "%u\t%02u\t%u\t%s\t%s\t%s\t%u\t%s\t%s\t%u\t%u\t%u\t%u\t%s\t%u\t%s\t%u\t%s\t%u\t%s\t%s\t%s\t%s\t%s",
             year, year % 100, (unsigned)(tmv.tm_mon + 1), month_pretty, month_name, month_short,
             (unsigned)(tmv.tm_yday / 7 + 1), weekday, weekday_short,
             (unsigned)(tmv.tm_yday + 1), (unsigned)tmv.tm_mday,
             tmv.tm_wday == 0 ? 7u : (unsigned)tmv.tm_wday,
             hour, hour_pretty, hour12, hour12_pretty,
             (unsigned)tmv.tm_min, minute_pretty, (unsigned)tmv.tm_sec, second_pretty,
             offset, tzname_buf, day_pretty, ampm);
    return 1;
}


#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <fcntl.h>

#if defined(__x86_64__) && defined(__GNUC__)
#include <cpuid.h>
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
int bf_run_command_stream(const char *shell, const char *param, const char *text, int stream, char *out, unsigned long cap) {
    if (!out || cap == 0) return 127;
    out[0] = 0;
    if (!shell || !text) return 127;
    int fds[2];
    if (pipe(fds) != 0) return 127;
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return 127; }
    if (pid == 0) {
        close(fds[0]);
        if (stream == 0 || stream == 2) dup2(fds[1], 1);
        else { int dn = open("/dev/null", O_WRONLY); if (dn >= 0) { dup2(dn, 1); close(dn); } }
        if (stream == 1 || stream == 2) dup2(fds[1], 2);
        else { int dn = open("/dev/null", O_WRONLY); if (dn >= 0) { dup2(dn, 2); close(dn); } }
        close(fds[1]);
        const char *lang = getenv("LANG");
        if (lang && lang[0]) {
            int keep = (strcasecmp(lang, "C") == 0) || (strncasecmp(lang, "C.", 2) == 0) || (strncasecmp(lang, "en_US", 5) == 0);
            if (!keep) setenv("LANG", "C.UTF-8", 1);
        }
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
#include "hyfetch_shim.inc"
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

int bf_ipv6_list(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    struct in6_addr valid[128];
    int valid_count = 0;
    FILE *f = fopen("/proc/net/if_inet6", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f) && valid_count < 128) {
            char hex[64];
            unsigned int ifidx = 0, prefix = 0, scope = 0, flags = 0;
            char name[64];
            if (sscanf(line, "%63s %x %x %x %x %63s", hex, &ifidx, &prefix, &scope, &flags, name) != 6) continue;
            if (strlen(hex) < 32) continue;
            struct in6_addr a;
            int ok = 1;
            for (int i = 0; i < 16; i++) {
                unsigned int byte = 0;
                if (sscanf(hex + i * 2, "%2x", &byte) != 1) { ok = 0; break; }
                a.s6_addr[i] = (unsigned char)byte;
            }
            if (!ok) continue;
            int global = (a.s6_addr[0] & 0xE0) == 0x20;
            int ula = (a.s6_addr[0] & 0xFE) == 0xFC;
            if ((!global && !ula) || (flags & (0x01u | 0x04u | 0x08u | 0x20u | 0x40u))) continue;
            valid[valid_count++] = a;
        }
        fclose(f);
    }
    struct ifaddrs *ifas = NULL;
    if (getifaddrs(&ifas) != 0 || !ifas) return 0;
    size_t used = 0;
    for (struct ifaddrs *ifa = ifas; ifa; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET6) continue;
        if (!(ifa->ifa_flags & IFF_RUNNING)) continue;
        struct sockaddr_in6 *sin6 = (struct sockaddr_in6 *)ifa->ifa_addr;
        char ip[INET6_ADDRSTRLEN];
        if (!inet_ntop(AF_INET6, &sin6->sin6_addr, ip, sizeof(ip))) continue;
        int prefix = 0;
        if (ifa->ifa_netmask) {
            struct sockaddr_in6 *mask = (struct sockaddr_in6 *)ifa->ifa_netmask;
            const unsigned char *m = mask->sin6_addr.s6_addr;
            for (int i = 0; i < 16; i++) {
                unsigned char b = m[i];
                while (b & 0x80) { prefix++; b <<= 1; }
            }
        }
        const char *type = "unknown";
        int secondary = 0;
        unsigned char b0 = sin6->sin6_addr.s6_addr[0];
        if ((b0 & 0xFE) == 0xFC) type = "ula";
        else if ((b0 & 0xE0) == 0x20) type = "gua";
        else if (b0 == 0xfe && (sin6->sin6_addr.s6_addr[1] & 0xc0) == 0x80) type = "lla";
        if (strcmp(type, "unknown") != 0) {
            secondary = 1;
            for (int i = 0; i < valid_count; i++) {
                if (memcmp(valid[i].s6_addr, sin6->sin6_addr.s6_addr, 16) == 0) { secondary = 0; break; }
            }
        }
        int n = snprintf(out + used, cap - used, "%s\t%s/%d\t%s\t%d\n", ifa->ifa_name, ip, prefix, type, secondary);
        if (n > 0 && used + (size_t)n < cap) used += (size_t)n; else break;
    }
    freeifaddrs(ifas);
    return 1;
}

/* ---- logo source resolution, terminal response, raw and simple image logos ---- */
#include <sys/stat.h>
#include <sys/wait.h>
#include <wordexp.h>

static int bf_write_all(int fd, const void *buf, size_t len) {
    const char *p = (const char *)buf;
    while (len > 0) {
        ssize_t n = write(fd, p, len);
        if (n <= 0) return 0;
        p += n; len -= (size_t)n;
    }
    return 1;
}

static int bf_path_is_file(const char *path) {
    struct stat st;
    return path && path[0] && stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static int bf_read_file_all(const char *path, unsigned char **out, size_t *out_len) {
    *out = NULL; *out_len = 0;
    int fd;
    if (strcmp(path, "-") == 0) fd = 0;
    else fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    struct stat st;
    size_t cap = 4096;
    if (fstat(fd, &st) == 0 && st.st_size > 0) cap = (size_t)st.st_size + 1;
    unsigned char *buf = (unsigned char *)malloc(cap);
    if (!buf) { if (fd != 0) close(fd); return 0; }
    size_t used = 0;
    for (;;) {
        if (used == cap) {
            cap *= 2;
            unsigned char *nb = (unsigned char *)realloc(buf, cap);
            if (!nb) { free(buf); if (fd != 0) close(fd); return 0; }
            buf = nb;
        }
        ssize_t n = read(fd, buf + used, cap - used);
        if (n <= 0) break;
        used += (size_t)n;
    }
    if (fd != 0) close(fd);
    if (used == 0) { free(buf); return 0; }
    *out = buf; *out_len = used;
    return 1;
}

/* ffLogoPrint updateLogoPath without media-cover */
int bf_logo_resolve_path(const char *source, char *out, unsigned long cap) {
    if (!source || !out || cap == 0) return 0;
    out[0] = 0;
    if (bf_path_is_file(source)) {
        snprintf(out, cap, "%s", source);
        return 1;
    }
    if (strcmp(source, "-") == 0) {
        snprintf(out, cap, "%s", source);
        return 1;
    }
    wordexp_t exp;
    if (wordexp(source, &exp, 0) == 0) {
        if (exp.we_wordc >= 1) {
            size_t idx = exp.we_wordc > 1 ? (size_t)(time(NULL) % (time_t)exp.we_wordc) : 0;
            if (bf_path_is_file(exp.we_wordv[idx])) {
                snprintf(out, cap, "%s", exp.we_wordv[idx]);
                wordfree(&exp);
                return 1;
            }
        }
        wordfree(&exp);
    }
    const char *home = getenv("HOME");
    const char *xdg = getenv("XDG_DATA_HOME");
    const char *dirs[8]; int nd = 0;
    static char xdgpath[4096], homepath[4096];
    if (xdg && xdg[0]) { snprintf(xdgpath, sizeof(xdgpath), "%s", xdg); dirs[nd++] = xdgpath; }
    else if (home && home[0]) { snprintf(homepath, sizeof(homepath), "%s/.local/share", home); dirs[nd++] = homepath; }
    dirs[nd++] = "/usr/local/share";
    dirs[nd++] = "/usr/share";
    char full[8192];
    for (int i = 0; i < nd; i++) {
        snprintf(full, sizeof(full), "%s/fastfetch/logos/%s", dirs[i], source);
        if (bf_path_is_file(full)) { snprintf(out, cap, "%s", full); return 1; }
    }
    return 0;
}

/* terminal response querying (ports ffGetTerminalResponse + terminalsize_linux) */
static int bf_ftty = -1;
static struct termios bf_old_term;
static void bf_restore_term(void) {
    if (bf_ftty >= 0) tcsetattr(bf_ftty, TCSAFLUSH, &bf_old_term);
}
static const char *bf_wait_term_resp(void) {
    int r = poll(&(struct pollfd){ .fd = bf_ftty, .events = POLLIN }, 1, 1000);
    if (r <= 0) return "poll(/dev/tty) timeout or failed";
    return NULL;
}
/* kind: 0 = CPR (\e[6n) returns X,Y; 1 = size (\e[18t) returns rows,cols; 2 = pixels (\e[14t) returns ypix,xpix */
static const char *bf_term_request(const char *request, int kind, unsigned short *first, unsigned short *second) {
    if (bf_ftty < 0) {
        bf_ftty = open("/dev/tty", O_RDWR | O_NOCTTY | O_CLOEXEC);
        if (bf_ftty < 0) return "open(\"/dev/tty\", O_RDWR | O_NOCTTY | O_CLOEXEC) failed";
        if (tcgetattr(bf_ftty, &bf_old_term) == -1) return "tcgetattr(STDIN_FILENO, &oldTerm) failed";
        struct termios new_term = bf_old_term;
        new_term.c_lflag &= (tcflag_t) ~(ICANON | ECHO);
        if (tcsetattr(bf_ftty, TCSAFLUSH, &new_term) == -1) return "tcsetattr(STDIN_FILENO, TCSAFLUSH, &newTerm)";
        atexit(bf_restore_term);
    }
    bf_write_all(bf_ftty, request, strlen(request));
    char buffer[1024];
    size_t bytes = 0;
    const char *err = bf_wait_term_resp();
    if (err) return err;
    while (1) {
        if (bytes > 0) {
            err = bf_wait_term_resp();
            if (err) return err;
        }
        ssize_t n = read(bf_ftty, buffer + bytes, sizeof(buffer) - bytes - 1);
        if (n <= 0) return "read(STDIN_FILENO, buffer, sizeof(buffer) - 1) failed";
        bytes += (size_t)n;
        buffer[bytes] = '\0';
        unsigned short a = 0, b = 0;
        if (kind == 0) {
            char *p = buffer;
            while (*p && (*p < '0' || *p > '9')) p++;
            if (*p >= '0' && *p <= '9' && sscanf(p, "%hu;%hu", &a, &b) == 2) {
                *first = b; /* X */ *second = a; /* Y */
                return NULL;
            }
        } else if (kind == 1) {
            if (sscanf(buffer, "\033[8;%hu;%hut", &a, &b) == 2) { *first = a; *second = b; return NULL; }
        } else {
            if (sscanf(buffer, "\033[4;%hu;%hut", &a, &b) == 2) { *first = a; *second = b; return NULL; }
        }
        if (bytes >= sizeof(buffer) - 1) return "vsscanf(buffer, format, args) failed";
    }
}

static const char *bf_cpr_query(unsigned short *x, unsigned short *y) {
    return bf_term_request("\033[6n", 0, x, y);
}

static int bf_logo_term_size(unsigned short *rows, unsigned short *cols, unsigned short *xpix, unsigned short *ypix) {
    struct winsize ws;
    memset(&ws, 0, sizeof(ws));
    int fd = 1;
    if (!isatty(fd)) fd = open("/dev/tty", O_RDWR | O_NOCTTY | O_CLOEXEC);
    if (fd >= 0) {
        if (ioctl(fd, TIOCGWINSZ, &ws) != 0) memset(&ws, 0, sizeof(ws));
        if (fd != 1) close(fd);
    }
    if (ws.ws_row == 0 || ws.ws_col == 0) {
        unsigned short r = 0, c = 0;
        if (bf_term_request("\033[18t", 1, &r, &c) == NULL) { ws.ws_row = r; ws.ws_col = c; }
    }
    if (ws.ws_ypixel == 0 || ws.ws_xpixel == 0) {
        unsigned short yp = 0, xp = 0;
        if (bf_term_request("\033[14t", 2, &yp, &xp) == NULL) { ws.ws_ypixel = yp; ws.ws_xpixel = xp; }
    }
    *rows = ws.ws_row; *cols = ws.ws_col; *xpix = ws.ws_xpixel; *ypix = ws.ws_ypixel;
    return (*rows > 0 && *cols > 0) ? 1 : 0;
}

static void bf_state_write(char *out, size_t cap, unsigned int w, unsigned int h, int flags) {
    if (out && cap) snprintf(out, cap, "%u %u %d", w, h, flags);
}

/* ffLogoPrintCharsRaw: direct binary write, state out "logo_width logo_height post_flags" */
int bf_logo_raw_print(const char *source, unsigned int width, unsigned int height, int position,
        unsigned int pad_left, unsigned int pad_right, unsigned int pad_top, int show_errors,
        char *out_state, unsigned long state_cap) {
    if (out_state && state_cap) out_state[0] = 0;
    char resolved[4096];
    if (!bf_logo_resolve_path(source, resolved, sizeof(resolved))) {
        if (show_errors) fprintf(stderr, "Logo: Failed to resolve logo source: %s\n", source);
        return 0;
    }
    unsigned char *data = NULL;
    size_t length = 0;
    if (!bf_read_file_all(resolved, &data, &length)) {
        if (show_errors) fprintf(stderr, "Logo: Failed to load file content from logo source: %s\n", source);
        return 0;
    }
    unsigned int w = 0, h = 0;
    int post_flags = 0;
    /* position: 0 left, 1 top, 2 right, 3 auto (auto = left when not tty, matching ffLogoResolveAutoPosition) */
    if (position == 3) {
        unsigned int cols = 0;
        if (isatty(1)) {
            struct winsize ws; memset(&ws, 0, sizeof(ws));
            if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) cols = ws.ws_col;
        }
        unsigned int lw = width + pad_left + pad_right;
        position = (cols == 0 || (lw <= cols && cols - lw >= 32)) ? 0 : 1;
    }
    if (width == 0 || height == 0) {
        if (position == 2 && width == 0) {
            if (show_errors) fputs("Logo (image-raw): Must set logo width when using position right\n", stderr);
            free(data);
            return 0;
        }
        char *buf = NULL; size_t buflen = 0;
        FILE *m = open_memstream(&buf, &buflen);
        if (position == 0) fprintf(m, "\033[2J\033[3J\033[%u;%uH", pad_top + 1, pad_left + 1);
        else if (position == 1) {
            for (unsigned int i = 0; i < pad_top; i++) fputc('\n', m);
            for (unsigned int i = 0; i < pad_left; i++) fputc(' ', m);
        } else if (position == 2) {
            fprintf(m, "\033[2J\033[3J\033[%u;9999999H\033[%uD", pad_top + 1, pad_right + width);
        }
        fwrite(data, 1, length, m);
        fflush(m);
        bf_write_all(1, buf, buflen);
        fclose(m); free(buf);
        if (position == 0 || position == 2) {
            unsigned short x = 0, y = 0;
            const char *err = bf_cpr_query(&x, &y);
            if (err) {
                if (show_errors) fprintf(stderr, "\nLogo (image-raw): fail to query cursor position: %s\n", err);
                free(data);
                bf_state_write(out_state, state_cap, 0, 0, 0);
                return 1;
            }
            if (width + pad_left > x) x = (unsigned short)(width + pad_left);
            if (position == 0) w = x + pad_right - 1;
            h = y;
            post_flags |= 1; /* emit \e[H after start reset */
        } else {
            post_flags |= 2; /* emit paddingRight newlines after start reset */
        }
    } else {
        char *buf = NULL; size_t buflen = 0;
        FILE *m = open_memstream(&buf, &buflen);
        for (unsigned int i = 0; i < pad_top; i++) fputc('\n', m);
        if (position == 2) fprintf(m, "\033[9999999C\033[%uD", pad_right + width);
        else if (pad_left) fprintf(m, "\033[%uC", pad_left);
        fwrite(data, 1, length, m);
        fputc('\n', m);
        if (position == 0) {
            w = width + pad_left + pad_right;
            h = pad_top + height;
            fprintf(m, "\033[%uA", h);
        } else if (position == 1) {
            for (unsigned int i = 0; i < pad_right; i++) fputc('\n', m);
        } else if (position == 2) {
            fprintf(m, "\033[%uA", height);
        }
        fflush(m);
        bf_write_all(1, buf, buflen);
        fclose(m); free(buf);
    }
    free(data);
    bf_state_write(out_state, state_cap, w, h, post_flags);
    return 1;
}

static char *bf_base64_encode(const unsigned char *data, size_t len, size_t *outlen) {
    static const char tbl[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t n = ((len + 2) / 3) * 4;
    char *out = (char *)malloc(n + 1);
    if (!out) return NULL;
    size_t o = 0;
    for (size_t i = 0; i < len; i += 3) {
        unsigned v = ((unsigned)data[i]) << 16;
        if (i + 1 < len) v |= ((unsigned)data[i + 1]) << 8;
        if (i + 2 < len) v |= (unsigned)data[i + 2];
        out[o++] = tbl[(v >> 18) & 63];
        out[o++] = tbl[(v >> 12) & 63];
        out[o++] = i + 1 < len ? tbl[(v >> 6) & 63] : '=';
        out[o++] = i + 2 < len ? tbl[v & 63] : '=';
    }
    out[o] = 0;
    if (outlen) *outlen = o;
    return out;
}

static int bf_process_append_stdout(char *const argv[], char **out, size_t *outlen) {
    *out = NULL; *outlen = 0;
    int fds[2];
    if (pipe(fds) != 0) return -1;
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return -1; }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], 1);
        close(fds[1]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, 2); close(devnull); }
        execvp(argv[0], argv);
        _exit(127);
    }
    close(fds[1]);
    size_t cap = 4096, used = 0;
    char *buf = (char *)malloc(cap);
    if (!buf) { close(fds[0]); waitpid(pid, NULL, 0); return -1; }
    for (;;) {
        if (used + 1 >= cap) { cap *= 2; char *nb = (char *)realloc(buf, cap); if (!nb) { free(buf); close(fds[0]); waitpid(pid, NULL, 0); return -1; } buf = nb; }
        ssize_t n = read(fds[0], buf + used, cap - used - 1);
        if (n <= 0) break;
        used += (size_t)n;
    }
    close(fds[0]);
    int status = 0;
    waitpid(pid, &status, 0);
    if (!WIFEXITED(status)) { free(buf); return -2; }
    int code = WEXITSTATUS(status);
    if (code == 127) { free(buf); return -3; }
    while (used > 0) {
        unsigned char c = (unsigned char)buf[used - 1];
        if (c==' '||c=='\t'||c=='\n'||c=='\r'||c==0x0b||c==0x0c) used--; else break;
    }
    buf[used] = 0;
    *out = buf; *outlen = used;
    return 0;
}

static int bf_parse_icat_csi(const char *data, size_t length, size_t pos, size_t *end, unsigned *first, unsigned *second) {
    if (pos + 2 >= length || data[pos] != '\033' || data[pos + 1] != '[') return 0;
    unsigned values[2] = {0,0}; unsigned count = 0;
    size_t i = pos + 2;
    while (i < length) {
        char c = data[i];
        if (c >= '0' && c <= '9') { if (count == 0) count = 1; values[count - 1] = values[count - 1] * 10 + (unsigned)(c - '0'); ++i; }
        else if (c == ';' && count == 1) { count = 2; ++i; }
        else break;
    }
    if (i >= length) return 0;
    if (data[i] == 'C' && count == 1) { *end = i + 1; *first = values[0]; *second = 0; return 1; }
    if (data[i] == 'H' && count == 2) { *end = i + 1; *first = values[0]; *second = values[1]; return 2; }
    return 0;
}

static void bf_append_icat_output(char **outbuf, size_t *outlen, const char *output, size_t olen, unsigned pad_left) {
    size_t pos = 0, offset = 0;
    if (olen > 0 && output[0] == '\r') {
        size_t cursor = 1, end = 0; unsigned first = 0, second = 0;
        int kind = bf_parse_icat_csi(output, olen, cursor, &end, &first, &second);
        if (kind == 1) { offset = first; cursor = end; }
        else if (kind == 2 && second >= pad_left + 1) { offset = second - pad_left - 1; cursor = end; }
        if (cursor + 1 < olen && output[cursor] == '\033' && output[cursor + 1] == '_') pos = cursor;
    }
    if (pos == 0) {
        *outbuf = (char *)malloc(olen + 1);
        memcpy(*outbuf, output, olen); (*outbuf)[olen] = 0; *outlen = olen;
        return;
    }
    char pre[64]; int plen = 0;
    if (offset > 0) plen = snprintf(pre, sizeof(pre), "\033[%uC", (unsigned)offset);
    size_t tail = olen - pos;
    *outbuf = (char *)malloc((size_t)plen + tail + 1);
    if (plen) memcpy(*outbuf, pre, (size_t)plen);
    memcpy(*outbuf + plen, output + pos, tail);
    (*outbuf)[plen + tail] = 0; *outlen = (size_t)plen + tail;
}

/* simple image printers: kind 0 iterm, 1 kitty-direct, 2 kitty-icat */
#define BF_SIMPLE_FAIL() do { bf_state_write(out_state, state_cap, 0, 0, start_emitted ? 4 : 0); return 0; } while (0)
#define BF_EMIT_START() do { if (start_seq && !start_emitted) { bf_write_all(1, start_seq, strlen(start_seq)); start_emitted = 1; } } while (0)
int bf_logo_image_simple(int kind, const char *source, unsigned int width, unsigned int height,
        int preserve_aspect, int position, unsigned int pad_left, unsigned int pad_right,
        unsigned int pad_top, int show_errors, const char *start_seq, char *out_state, unsigned long state_cap) {
    if (out_state && state_cap) out_state[0] = 0;
    unsigned int w = 0, h = 0;
    int start_emitted = 0;
    /* resolve auto position for simple image types */
    if (position == 3) {
        unsigned int cols = 0;
        if (isatty(1)) { struct winsize ws; memset(&ws, 0, sizeof(ws)); if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) cols = ws.ws_col; }
        unsigned int lw = width + pad_left + pad_right;
        position = (cols == 0 || (lw <= cols && cols - lw >= 32)) ? 0 : 1;
    }
    if (kind == 0) {
        if (!bf_path_is_file(source)) {
            if (show_errors) fputs("Logo (iterm): Failed to load image file\n", stderr);
            BF_SIMPLE_FAIL();
        }
        unsigned char *data = NULL; size_t dlen = 0;
        if (!bf_read_file_all(source, &data, &dlen)) {
            if (show_errors) fputs("Logo (iterm): Failed to load image file\n", stderr);
            BF_SIMPLE_FAIL();
        }
        BF_EMIT_START();
        size_t blen = 0;
        char *b64 = bf_base64_encode(data, dlen, &blen);
        free(data);
        if (!b64) BF_SIMPLE_FAIL();
        int in_tmux = 0;
        const char *term = getenv("TERM");
        if (term && (strncmp(term, "screen", 6) == 0 || strncmp(term, "tmux", 4) == 0)) in_tmux = 1;
        char *buf = NULL; size_t buflen = 0;
        FILE *m = open_memstream(&buf, &buflen);
        if (width == 0 || height == 0) {
            if (position == 0) fprintf(m, "\033[2J\033[3J\033[%u;%uH", pad_top + 1, pad_left + 1);
            else if (position == 1) {
                for (unsigned i = 0; i < pad_top; i++) fputc('\n', m);
                for (unsigned i = 0; i < pad_left; i++) fputc(' ', m);
            } else if (position == 2) {
                if (width == 0) {
                    if (show_errors) fputs("Logo (iterm): Must set logo width when using position right\n", stderr);
                    fclose(m); free(buf); free(b64); BF_SIMPLE_FAIL();
                }
                fprintf(m, "\033[2J\033[3J\033[%u;9999999H\033[%uD", pad_top + 1, pad_right + width);
            }
            if (in_tmux) fputs("\033Ptmux;\033", m);
            if (width) fprintf(m, "\033]1337;File=inline=1;width=%u:%s\a", width, b64);
            else fprintf(m, "\033]1337;File=inline=1:%s\a", b64);
            if (in_tmux) fputs("\033\\", m);
            fflush(m);
            BF_EMIT_START();
            bf_write_all(1, buf, buflen);
            fclose(m); free(buf); free(b64);
            if (position == 0 || position == 2) {
                unsigned short x = 0, y = 0;
                const char *err = bf_cpr_query(&x, &y);
                if (err) {
                    fprintf(stderr, "\nLogo (iterm): fail to query cursor position: %s\n", err);
                    bf_state_write(out_state, state_cap, 0, 0, start_emitted ? 4 : 0);
                    return 1;
                }
                if (x < pad_left + width) x = (unsigned short)(pad_left + width);
                if (position == 0) w = x + pad_right - 1;
                h = y;
                bf_write_all(1, " \033[H", 5);
            } else if (position == 1) {
                for (unsigned i = 0; i < pad_right; i++) bf_write_all(1, "\n", 1);
            }
            bf_state_write(out_state, state_cap, w, h, start_emitted ? 4 : 0);
            return 1;
        }
        for (unsigned i = 0; i < pad_top; i++) fputc('\n', m);
        if (position == 2) fprintf(m, "\033[9999999C\033[%uD", pad_right + width);
        else if (pad_left) fprintf(m, "\033[%uC", pad_left);
        if (in_tmux) fputs("\033Ptmux;\033", m);
        fprintf(m, "\033]1337;File=inline=1;width=%u;height=%u;preserveAspectRatio=%u:%s\a", width, height, preserve_aspect ? 1u : 0u, b64);
        if (in_tmux) fputs("\033\\", m);
        fputc('\n', m);
        if (position == 0) { w = width + pad_left + pad_right; h = pad_top + height; fprintf(m, "\033[%uA", h); }
        else if (position == 1) { for (unsigned i = 0; i < pad_right; i++) fputc('\n', m); }
        else if (position == 2) { fputs("\033[1G", m); fprintf(m, "\033[%uA", height); }
        fflush(m);
        BF_EMIT_START();
        bf_write_all(1, buf, buflen);
        fclose(m); free(buf); free(b64);
        bf_state_write(out_state, state_cap, w, h, start_emitted ? 4 : 0);
        return 1;
    } else if (kind == 1) {
        if (!bf_path_is_file(source)) {
            if (show_errors) fputs("Logo (kitty-direct): Failed to load image file\n", stderr);
            BF_SIMPLE_FAIL();
        }
        BF_EMIT_START();
        size_t blen = 0;
        char *b64 = bf_base64_encode((const unsigned char *)source, strlen(source), &blen);
        if (!b64) BF_SIMPLE_FAIL();
        int in_tmux = 0;
        const char *term = getenv("TERM");
        if (term && (strncmp(term, "screen", 6) == 0 || strncmp(term, "tmux", 4) == 0)) in_tmux = 1;
        char *buf = NULL; size_t buflen = 0;
        FILE *m = open_memstream(&buf, &buflen);
        if (width == 0 || height == 0) {
            if (position == 0) fprintf(m, "\033[2J\033[3J\033[%u;%uH", pad_top + 1, pad_left + 1);
            else if (position == 1) {
                for (unsigned i = 0; i < pad_top; i++) fputc('\n', m);
                for (unsigned i = 0; i < pad_left; i++) fputc(' ', m);
            } else if (position == 2) {
                if (width == 0) {
                    if (show_errors) fputs("Logo (iterm): Must set logo width when using position right\n", stderr);
                    fclose(m); free(buf); free(b64); BF_SIMPLE_FAIL();
                }
                fprintf(m, "\033[2J\033[3J\033[%u;9999999H\033[%uD", pad_top + 1, pad_right + width);
            }
            if (in_tmux) fputs("\033Ptmux;\033", m);
            if (width) fprintf(m, "\033_Ga=T,f=100,t=f,c=%u;%s", width, b64);
            else fprintf(m, "\033_Ga=T,f=100,t=f;%s", b64);
            if (in_tmux) fputc('\033', m);
            fputs("\033\\", m);
            if (in_tmux) fputs("\033\\", m);
            fflush(m);
            BF_EMIT_START();
            bf_write_all(1, buf, buflen);
            fclose(m); free(buf); free(b64);
            if (position == 0 || position == 2) {
                unsigned short x = 0, y = 0;
                const char *err = bf_cpr_query(&x, &y);
                if (err) {
                    if (show_errors) fprintf(stderr, "\nLogo (kitty-direct): fail to query cursor position: %s\n", err);
                    bf_state_write(out_state, state_cap, 0, 0, start_emitted ? 4 : 0);
                    return 1;
                }
                if (x < pad_left + width) x = (unsigned short)(pad_left + width);
                if (position == 0) w = x + pad_right - 1;
                h = y;
                bf_write_all(1, "\033[H", 3);
            } else if (position == 1) {
                for (unsigned i = 0; i < pad_right; i++) bf_write_all(1, "\n", 1);
            }
            bf_state_write(out_state, state_cap, w, h, start_emitted ? 4 : 0);
            return 1;
        }
        for (unsigned i = 0; i < pad_top; i++) fputc('\n', m);
        if (position == 2) fprintf(m, "\033[9999999C\033[%uD", pad_right + width);
        else if (pad_left) fprintf(m, "\033[%uC", pad_left);
        if (in_tmux) fputs("\033Ptmux;\033", m);
        fprintf(m, "\033_Ga=T,f=100,t=f,c=%u,r=%u;%s\033\\", width, height, b64);
        if (in_tmux) fputs("\033\\", m);
        fputc('\n', m);
        if (position == 0) { w = width + pad_left + pad_right; h = pad_top + height; fprintf(m, "\033[%uA", h); }
        else if (position == 1) { for (unsigned i = 0; i < pad_right; i++) fputc('\n', m); }
        else if (position == 2) { fputs("\033[1G", m); fprintf(m, "\033[%uA", height); }
        fflush(m);
        BF_EMIT_START();
            bf_write_all(1, buf, buflen);
        fclose(m); free(buf); free(b64);
        bf_state_write(out_state, state_cap, w, h, start_emitted ? 4 : 0);
        return 1;
    } else if (kind == 2) {
        if (!bf_path_is_file(source)) {
            if (show_errors) fputs("Logo (kitty-icat): Failed to load image file\n", stderr);
            BF_SIMPLE_FAIL();
        }
        BF_EMIT_START();
        if (position == 1 && width) {
            if (show_errors) fputs("Logo (kitty-icat): position top is not supported when logo width is set\n", stderr);
            BF_SIMPLE_FAIL();
        }
        if (position == 2) {
            if (show_errors) fputs("Logo (kitty-icat): position right is not supported\n", stderr);
            BF_SIMPLE_FAIL();
        }
        char *prefix = NULL; size_t prelen = 0;
        FILE *m = open_memstream(&prefix, &prelen);
        if (position == 0) fprintf(m, "\033[2J\033[3J\033[%u;%uH", pad_top + 1, pad_left + 1);
        else if (position == 1) {
            if (width == 0) {
                for (unsigned i = 0; i < pad_top; i++) fputc('\n', m);
                for (unsigned i = 0; i < pad_left; i++) fputc(' ', m);
            }
        }
        fflush(m);
        char place[64];
        char *out = NULL; size_t olen = 0;
        int rc;
        if (width) {
            snprintf(place, sizeof(place), "--place=%ux%u@%ux%u", width, height == 0 ? 9999u : height, pad_left, pad_top);
            char *argv[] = { "kitten", "icat", "-n", "--stdin=no", "--align=center", place, "--scale-up", (char *)source, NULL };
            rc = bf_process_append_stdout(argv, &out, &olen);
        } else {
            char *argv[] = { "kitten", "icat", "-n", "--stdin=no", "--align=left", (char *)source, NULL };
            rc = bf_process_append_stdout(argv, &out, &olen);
        }
        if (rc != 0) {
            const char *err = rc == -3 ? "command not found" : (rc == -2 ? "child process exited abnormally" : "posix_spawnp() failed");
            if (show_errors) fprintf(stderr, "Logo (kitty-icat): running `kitten icat` failed %s\n", err);
            fclose(m); free(prefix); if (out) free(out);
            BF_SIMPLE_FAIL();
        }
        if (olen == 0) {
            if (show_errors) fputs("Logo (kitty-icat): `kitten icat` returned empty output\n", stderr);
            fclose(m); free(prefix); free(out);
            BF_SIMPLE_FAIL();
        }
        char *combined = NULL; size_t clen = 0;
        bf_append_icat_output(&combined, &clen, out, olen, pad_left);
        free(out);
        fflush(m);
        BF_EMIT_START();
        bf_write_all(1, prefix, prelen);
        if (clen) bf_write_all(1, combined, clen);
        free(combined);
        fclose(m); free(prefix);
        if (position == 0) {
            unsigned short x = 0, y = 0;
            const char *err = bf_cpr_query(&x, &y);
            if (err) {
                fprintf(stderr, "\nLogo (kitty-icat): fail to query cursor position: %s\n", err);
                bf_state_write(out_state, state_cap, 0, 0, 0);
                return 1;
            }
            if (x < pad_left + width) x = (unsigned short)(pad_left + width);
            w = x + pad_right - 1;
            h = y;
            bf_write_all(1, "\033[H", 3);
        } else if (position == 1) {
            for (unsigned i = 0; i < pad_right; i++) bf_write_all(1, "\n", 1);
        }
        bf_state_write(out_state, state_cap, w, h, start_emitted ? 4 : 0);
        return 1;
    }
    BF_SIMPLE_FAIL();
}

#undef BF_SIMPLE_FAIL
#undef BF_EMIT_START

/* ---- slow image path: ImageMagick7 decode, sixel/kitty/chafa rendering ---- */
#include <MagickCore/MagickCore.h>
typedef struct ChafaSymbolMap ChafaSymbolMap;
typedef struct ChafaCanvasConfig ChafaCanvasConfig;
typedef struct ChafaCanvas ChafaCanvas;
typedef struct ChafaTermInfo ChafaTermInfo;
typedef unsigned char guint8;
typedef struct BfGString { char *str; unsigned long len; unsigned long allocated_len; } BfGString;
typedef struct BfGError { unsigned int domain; int code; char *message; } BfGError;
enum { BF_CHAFA_PIXEL_RGBA8_UNASSOCIATED = 4, BF_CHAFA_CANVAS_MODE_MAX = 8, BF_CHAFA_COLOR_SPACE_MAX = 2, BF_CHAFA_DITHER_MODE_MAX = 4 };

static void *bf_magick_handle = NULL;
static MagickBooleanType (*bf_MagickCoreGenesis)(const char *, const MagickBooleanType);
static void (*bf_MagickCoreTerminus)(void);
static ExceptionInfo *(*bf_AcquireExceptionInfo)(void);
static void (*bf_DestroyExceptionInfo)(ExceptionInfo *);
static ImageInfo *(*bf_AcquireImageInfo)(void);
static void (*bf_DestroyImageInfo)(ImageInfo *);
static Image *(*bf_ReadImage)(const ImageInfo *, ExceptionInfo *);
static void (*bf_DestroyImageList)(Image *);
static size_t (*bf_CopyMagickString)(char *, const char *, size_t);
static void *(*bf_ImageToBlob)(const ImageInfo *, Image *, size_t *, ExceptionInfo *);
static Image *(*bf_ResizeImage)(const Image *, size_t, size_t, FilterType, ExceptionInfo *);
static Image *(*bf_CoalesceImages)(const Image *, ExceptionInfo *);
static MagickBooleanType (*bf_SetImageAlphaChannel)(Image *, const AlphaChannelOption, ExceptionInfo *);
static Image *(*bf_ConstituteImage)(const size_t, const size_t, const char *, const StorageType, const void *, ExceptionInfo *);
static void (*bf_DestroyImage)(Image *);

static int bf_magick_load(void) {
    if (bf_magick_handle) return 1;
    static const char *names[] = {
        "libMagickCore-7.Q16HDRI.so", "libMagickCore-7.Q16HDRI.so.10",
        "libMagickCore-7.Q16.so", "libMagickCore-7.Q16.so.10",
        "libMagickCore-7.so", "libMagickCore-7.so.10",
        "libMagickCore-7.Q16HDRI.so.11", "libMagickCore-7.Q16.so.11",
        NULL
    };
    for (int i = 0; names[i]; i++) {
        bf_magick_handle = dlopen(names[i], RTLD_LAZY | RTLD_LOCAL);
        if (bf_magick_handle) break;
    }
    if (!bf_magick_handle) return 0;
    #define BF_MSYM(var, name) do { *(void **)(&var) = dlsym(bf_magick_handle, name); if (!var) { bf_magick_handle = NULL; return 0; } } while (0)
    BF_MSYM(bf_MagickCoreGenesis, "MagickCoreGenesis");
    BF_MSYM(bf_MagickCoreTerminus, "MagickCoreTerminus");
    BF_MSYM(bf_AcquireExceptionInfo, "AcquireExceptionInfo");
    BF_MSYM(bf_DestroyExceptionInfo, "DestroyExceptionInfo");
    BF_MSYM(bf_AcquireImageInfo, "AcquireImageInfo");
    BF_MSYM(bf_DestroyImageInfo, "DestroyImageInfo");
    BF_MSYM(bf_ReadImage, "ReadImage");
    BF_MSYM(bf_DestroyImageList, "DestroyImageList");
    BF_MSYM(bf_CopyMagickString, "CopyMagickString");
    BF_MSYM(bf_ImageToBlob, "ImageToBlob");
    BF_MSYM(bf_ResizeImage, "ResizeImage");
    BF_MSYM(bf_CoalesceImages, "CoalesceImages");
    BF_MSYM(bf_SetImageAlphaChannel, "SetImageAlphaChannel");
    BF_MSYM(bf_ConstituteImage, "ConstituteImage");
    BF_MSYM(bf_DestroyImage, "DestroyImage");
    #undef BF_MSYM
    return 1;
}

static void *bf_zlib_handle = NULL;
static int (*bf_compressBound)(unsigned long) = NULL;
static int (*bf_compress2)(unsigned char *, unsigned long *, const unsigned char *, unsigned long, int) = NULL;
static int bf_zlib_load(void) {
    if (bf_zlib_handle) return bf_compress2 != NULL;
    bf_zlib_handle = dlopen("libz.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!bf_zlib_handle) bf_zlib_handle = dlopen("libz.so", RTLD_LAZY | RTLD_LOCAL);
    if (!bf_zlib_handle) return 0;
    *(void **)(&bf_compressBound) = dlsym(bf_zlib_handle, "compressBound");
    *(void **)(&bf_compress2) = dlsym(bf_zlib_handle, "compress2");
    return bf_compressBound && bf_compress2;
}

/* returns 0 success, 1 init error, 2 run error */
static int bf_magick_encode(const char *source, const char *magick, int magick_len,
        unsigned int *pix_w, unsigned int *pix_h, unsigned char **out_blob, size_t *out_len) {
    *out_blob = NULL; *out_len = 0;
    if (!bf_magick_load()) return 1;
    int result = 2;
    ExceptionInfo *exception = NULL;
    Image *image = NULL;
    ImageInfo *info_out = NULL;
    void *blob = NULL;
    size_t length = 0;
    bf_MagickCoreGenesis(NULL, MagickFalse);
    exception = bf_AcquireExceptionInfo();
    if (!exception) goto cleanup;
    ImageInfo *info_in = bf_AcquireImageInfo();
    if (!info_in) goto cleanup;
    bf_CopyMagickString(info_in->filename, source, strlen(source) + 1);
    image = bf_ReadImage(info_in, exception);
    bf_DestroyImageInfo(info_in);
    if (!image) goto cleanup;
    if (*pix_w == 0 && *pix_h == 0) {
        *pix_w = (unsigned int)image->columns;
        *pix_h = (unsigned int)image->rows;
    } else if (*pix_w == 0) {
        *pix_w = (unsigned int)((double)image->columns / (double)image->rows * *pix_h);
    } else if (*pix_h == 0) {
        *pix_h = (unsigned int)((double)image->rows / (double)image->columns * *pix_w);
    }
    if (*pix_w == 0 || *pix_h == 0) goto cleanup;
    {
        Image *resized = bf_ResizeImage(image, *pix_w, *pix_h, UndefinedFilter, exception);
        bf_DestroyImageList(image);
        image = resized;
        if (!image) goto cleanup;
    }
    info_out = bf_AcquireImageInfo();
    if (!info_out) goto cleanup;
    bf_CopyMagickString(info_out->magick, magick, (size_t)magick_len);
    if (strcmp(magick, "RGBA") == 0) image->depth = 8;
    blob = bf_ImageToBlob(info_out, image, &length, exception);
    if (!blob || length == 0) goto cleanup;
    *out_blob = (unsigned char *)blob;
    *out_len = length;
    blob = NULL;
    result = 0;
cleanup:
    if (info_out) bf_DestroyImageInfo(info_out);
    if (image) bf_DestroyImageList(image);
    if (exception) bf_DestroyExceptionInfo(exception);
    if (blob) free(blob);
    bf_MagickCoreTerminus();
    bf_magick_handle = NULL; /* leak library like fastfetch */
    return result;
}


static unsigned int bf_anim_index(int32_t requested, unsigned int frame_count) {
    if (frame_count == 0) return 0;
    if (requested < 0) {
        uint32_t back = (uint32_t)(-(int64_t)requested);
        return back <= frame_count ? frame_count - back : 0;
    }
    uint32_t index = (uint32_t)(requested - 1);
    return index < frame_count ? index : frame_count - 1;
}

static int bf_magick_encode_frame(const char *source, long animation_frame, const char *magick, int magick_len,
        unsigned int *pix_w, unsigned int *pix_h, unsigned char **out_blob, size_t *out_len) {
    *out_blob = NULL; *out_len = 0;
    if (!bf_magick_load()) return 1;
    int result = 2;
    ExceptionInfo *exception = NULL;
    Image *raw = NULL;
    Image *images = NULL;
    Image *chosen = NULL;
    ImageInfo *info_out = NULL;
    unsigned char *rgba = NULL; size_t rgba_len = 0;
    bf_MagickCoreGenesis(NULL, MagickFalse);
    exception = bf_AcquireExceptionInfo();
    if (!exception) goto cleanup;
    ImageInfo *info_in = bf_AcquireImageInfo();
    if (!info_in) goto cleanup;
    bf_CopyMagickString(info_in->filename, source, strlen(source) + 1);
    raw = bf_ReadImage(info_in, exception);
    bf_DestroyImageInfo(info_in);
    if (!raw) { result = 3; goto cleanup; }
    for (Image *im = raw; im; im = im->next) {
        im->background_color.red = 0;
        im->background_color.green = 0;
        im->background_color.blue = 0;
        im->background_color.alpha = 0;
        im->background_color.alpha_trait = BlendPixelTrait;
        if (im->alpha_trait == UndefinedPixelTrait) {
            bf_SetImageAlphaChannel(im, OpaqueAlphaChannel, exception);
        }
        if (im->delay == 0 && im->dispose == BackgroundDispose) im->dispose = NoneDispose;
    }
    images = bf_CoalesceImages(raw, exception);
    bf_DestroyImageList(raw);
    raw = NULL;
    if (!images) { result = 4; goto cleanup; }
    unsigned int frame_count = 0;
    for (Image *im = images; im; im = im->next) frame_count++;
    if (frame_count == 0) goto cleanup;
    Image *first = images;
    if (*pix_w == 0 && *pix_h == 0) {
        *pix_w = (unsigned int)first->columns;
        *pix_h = (unsigned int)first->rows;
    } else if (*pix_w == 0) {
        *pix_w = (unsigned int)((double)first->columns / (double)first->rows * *pix_h);
    } else if (*pix_h == 0) {
        *pix_h = (unsigned int)((double)first->rows / (double)first->columns * *pix_w);
    }
    if (*pix_w == 0 || *pix_h == 0) { result = 5; goto cleanup; }
    unsigned int idx = bf_anim_index((int32_t)animation_frame, frame_count);
    chosen = images;
    for (unsigned int i = 0; i < idx && chosen; i++) chosen = chosen->next;
    if (!chosen) goto cleanup;
    Image *resized = bf_ResizeImage(chosen, *pix_w, *pix_h, UndefinedFilter, exception);
    if (!resized) { result = 6; goto cleanup; }
    info_out = bf_AcquireImageInfo();
    if (!info_out) { bf_DestroyImageList(resized); goto cleanup; }
    bf_CopyMagickString(info_out->magick, "RGBA", 5);
    resized->depth = 8;
    void *blob = bf_ImageToBlob(info_out, resized, &rgba_len, exception);
    bf_DestroyImageList(resized);
    if (!blob || rgba_len == 0) { if (blob) free(blob); result = 7; goto cleanup; }
    rgba = (unsigned char *)blob;
    if (rgba_len != (size_t)(*pix_w) * (*pix_h) * 4) { result = 7; goto cleanup; }
    for (size_t i = 0; i + 3 < rgba_len; i += 4) {
        if (rgba[i + 3] == 0) { rgba[i] = 0; rgba[i + 1] = 0; rgba[i + 2] = 0; }
    }
    if (strcmp(magick, "RGBA") == 0) {
        *out_blob = rgba; *out_len = rgba_len;
        rgba = NULL;
        result = 0;
    } else {
        bf_DestroyImageInfo(info_out); info_out = NULL;
        Image *wrapped = bf_ConstituteImage(*pix_w, *pix_h, "RGBA", CharPixel, rgba, exception);
        if (!wrapped) { result = 8; goto cleanup; }
        info_out = bf_AcquireImageInfo();
        if (!info_out) { bf_DestroyImage(wrapped); goto cleanup; }
        bf_CopyMagickString(info_out->magick, magick, (size_t)magick_len);
        size_t slen = 0;
        void *sblob = bf_ImageToBlob(info_out, wrapped, &slen, exception);
        bf_DestroyImage(wrapped);
        if (!sblob || slen == 0) { if (sblob) free(sblob); result = 9; goto cleanup; }
        *out_blob = (unsigned char *)sblob; *out_len = slen;
        result = 0;
    }
cleanup:
    if (rgba) free(rgba);
    if (info_out) bf_DestroyImageInfo(info_out);
    if (images) bf_DestroyImageList(images);
    if (raw) bf_DestroyImageList(raw);
    if (exception) bf_DestroyExceptionInfo(exception);
    bf_MagickCoreTerminus();
    bf_magick_handle = NULL;
    return result;
}


static const char *bf_anim_error(int code) {
    switch (code) {
        case 1: return "Image Magick library not found";
        case 3: return "failed to load the image source";
        case 4: return "failed to compose the animation frames";
        case 5: return "invalid target dimensions";
        case 6: return "failed to resize the animation frame";
        case 7: return "failed to export the animation frame";
        case 8: return "failed to wrap the animation frame";
        case 9: return "failed to encode the animation frame as sixel";
        default: return "Failed to load / convert the image source";
    }
}

typedef struct BfAnimFrameBuf {
    unsigned char *data;
    size_t len;
    int32_t delay_ms;
} BfAnimFrameBuf;

static int bf_magick_animation_frames(const char *source, unsigned int req_w, unsigned int req_h,
        BfAnimFrameBuf **frames_out, unsigned int *count_out, int32_t *loop_out,
        unsigned int *pix_w_out, unsigned int *pix_h_out) {
    *frames_out = NULL; *count_out = 0; *loop_out = -1; *pix_w_out = req_w; *pix_h_out = req_h;
    if (!bf_magick_load()) return 1;
    int result = 2;
    ExceptionInfo *exception = NULL;
    Image *raw = NULL;
    Image *images = NULL;
    BfAnimFrameBuf *frames = NULL;
    bf_MagickCoreGenesis(NULL, MagickFalse);
    exception = bf_AcquireExceptionInfo();
    if (!exception) goto cleanup;
    ImageInfo *info_in = bf_AcquireImageInfo();
    if (!info_in) goto cleanup;
    bf_CopyMagickString(info_in->filename, source, strlen(source) + 1);
    raw = bf_ReadImage(info_in, exception);
    bf_DestroyImageInfo(info_in);
    if (!raw) { result = 3; goto cleanup; }
    for (Image *im = raw; im; im = im->next) {
        im->background_color.red = 0;
        im->background_color.green = 0;
        im->background_color.blue = 0;
        im->background_color.alpha = 0;
        im->background_color.alpha_trait = BlendPixelTrait;
        if (im->alpha_trait == UndefinedPixelTrait) bf_SetImageAlphaChannel(im, OpaqueAlphaChannel, exception);
        if (im->delay == 0 && im->dispose == BackgroundDispose) im->dispose = NoneDispose;
    }
    images = bf_CoalesceImages(raw, exception);
    bf_DestroyImageList(raw);
    raw = NULL;
    if (!images) { result = 4; goto cleanup; }
    unsigned int frame_count = 0;
    for (Image *im = images; im; im = im->next) frame_count++;
    if (frame_count == 0) { result = 4; goto cleanup; }
    Image *first = images;
    unsigned int pw = req_w, ph = req_h;
    if (pw == 0 && ph == 0) { pw = (unsigned int)first->columns; ph = (unsigned int)first->rows; }
    else if (pw == 0) { pw = (unsigned int)((double)first->columns / (double)first->rows * ph); }
    else if (ph == 0) { ph = (unsigned int)((double)first->rows / (double)first->columns * pw); }
    if (pw == 0 || ph == 0) { result = 5; goto cleanup; }
    int32_t loop_count;
    if (first->iterations == 0) loop_count = 0;
    else if (first->iterations == 1) loop_count = -1;
    else {
        size_t loops = first->iterations - 1;
        loop_count = loops > (size_t)INT32_MAX ? INT32_MAX : (int32_t)loops;
    }
    int32_t min_gap = 10;
    for (Image *im = images; im; im = im->next) {
        int32_t raw_cs;
        if (im->ticks_per_second <= 0) raw_cs = (int32_t)im->delay;
        else raw_cs = (int32_t)((uint64_t)im->delay * 100u / (uint64_t)im->ticks_per_second);
        if (raw_cs > 0) { min_gap = 0; break; }
    }
    frames = (BfAnimFrameBuf *)calloc(frame_count, sizeof(BfAnimFrameBuf));
    if (!frames) goto cleanup;
    unsigned int idx = 0;
    for (Image *im = images; im; im = im->next, idx++) {
        int32_t raw_cs;
        if (im->ticks_per_second <= 0) raw_cs = (int32_t)im->delay;
        else raw_cs = (int32_t)((uint64_t)im->delay * 100u / (uint64_t)im->ticks_per_second);
        int32_t gap = (int32_t)((uint32_t)raw_cs > (uint32_t)min_gap ? (uint32_t)raw_cs : (uint32_t)min_gap) * 10;
        frames[idx].delay_ms = gap > 0 ? gap : -1;
        Image *resized = bf_ResizeImage(im, pw, ph, UndefinedFilter, exception);
        if (!resized) { result = 6; goto cleanup; }
        ImageInfo *out_info = bf_AcquireImageInfo();
        if (!out_info) { bf_DestroyImageList(resized); result = 7; goto cleanup; }
        bf_CopyMagickString(out_info->magick, "RGBA", 5);
        resized->depth = 8;
        size_t blen = 0;
        void *blob = bf_ImageToBlob(out_info, resized, &blen, exception);
        bf_DestroyImageInfo(out_info);
        bf_DestroyImageList(resized);
        if (!blob || blen != (size_t)pw * ph * 4) { if (blob) free(blob); result = 7; goto cleanup; }
        unsigned char *rgba = (unsigned char *)blob;
        for (size_t k = 0; k + 3 < blen; k += 4) {
            if (rgba[k + 3] == 0) { rgba[k] = 0; rgba[k+1] = 0; rgba[k+2] = 0; }
        }
        frames[idx].data = rgba;
        frames[idx].len = blen;
    }
    *frames_out = frames; frames = NULL;
    *count_out = frame_count;
    *loop_out = loop_count;
    *pix_w_out = pw; *pix_h_out = ph;
    result = 0;
cleanup:
    if (frames) {
        for (unsigned int i = 0; i < *count_out; i++) free(frames[i].data);
        free(frames);
    }
    if (images) bf_DestroyImageList(images);
    if (raw) bf_DestroyImageList(raw);
    if (exception) bf_DestroyExceptionInfo(exception);
    bf_MagickCoreTerminus();
    bf_magick_handle = NULL;
    return result;
}

/* kitty animation (FKA1) serialization/emission */
static void bf_buf_append(char **buf, size_t *len, size_t *cap, const void *data, size_t n) {
    if (*len + n + 1 > *cap) {
        size_t nc = *cap ? *cap * 2 : 256;
        while (nc < *len + n + 1) nc *= 2;
        char *nb = (char *)realloc(*buf, nc);
        if (!nb) return;
        *buf = nb; *cap = nc;
    }
    memcpy(*buf + *len, data, n);
    *len += n;
    (*buf)[*len] = 0;
}
static void bf_buf_u32(char **buf, size_t *len, size_t *cap, uint32_t v) { bf_buf_append(buf, len, cap, &v, 4); }
static void bf_buf_i32(char **buf, size_t *len, size_t *cap, int32_t v) { bf_buf_append(buf, len, cap, &v, 4); }
typedef struct BfKittyFrameInfo { int32_t delay_ms; uint32_t payload_len; uint8_t compressed; } BfKittyFrameInfo;
static void bf_serialize_kitty_anim(char **out, size_t *outlen, uint32_t width, uint32_t height,
        uint32_t frame_count, int32_t loop_count, const BfKittyFrameInfo *frames, const char *payload, size_t payload_len) {
    char *buf = NULL; size_t len = 0, cap = 0;
    bf_buf_append(&buf, &len, &cap, "FKA1", 4);
    bf_buf_u32(&buf, &len, &cap, width);
    bf_buf_u32(&buf, &len, &cap, height);
    bf_buf_u32(&buf, &len, &cap, frame_count);
    bf_buf_i32(&buf, &len, &cap, loop_count);
    for (uint32_t i = 0; i < frame_count; i++) {
        bf_buf_i32(&buf, &len, &cap, frames[i].delay_ms);
        bf_buf_u32(&buf, &len, &cap, frames[i].payload_len);
        bf_buf_append(&buf, &len, &cap, &frames[i].compressed, 1);
    }
    bf_buf_append(&buf, &len, &cap, payload, payload_len);
    *out = buf; *outlen = len;
}
static int bf_parse_kitty_anim(const char *data, size_t length, uint32_t *width, uint32_t *height,
        uint32_t *frame_count, int32_t *loop_count, BfKittyFrameInfo **frames_out, const char **payload_out, size_t *payload_len_out) {
    if (length < 20 || memcmp(data, "FKA1", 4) != 0) return 0;
    size_t off = 4;
    memcpy(width, data + off, 4); off += 4;
    memcpy(height, data + off, 4); off += 4;
    memcpy(frame_count, data + off, 4); off += 4;
    memcpy(loop_count, data + off, 4); off += 4;
    if (*frame_count == 0) return 0;
    BfKittyFrameInfo *frames = (BfKittyFrameInfo *)calloc(*frame_count, sizeof(BfKittyFrameInfo));
    if (!frames) return 0;
    size_t total = 0;
    for (uint32_t i = 0; i < *frame_count; i++) {
        if (off + 9 > length) { free(frames); return 0; }
        memcpy(&frames[i].delay_ms, data + off, 4); off += 4;
        memcpy(&frames[i].payload_len, data + off, 4); off += 4;
        frames[i].compressed = (uint8_t)data[off++];
        total += frames[i].payload_len;
    }
    if (off + total > length) { free(frames); return 0; }
    *frames_out = frames;
    *payload_out = data + off;
    *payload_len_out = total;
    return 1;
}
static uint32_t bf_kitty_image_id(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    uint32_t id = (uint32_t)((uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u);
    id ^= (uint32_t)getpid() * 2654435761u;
    id ^= (uint32_t)((uintptr_t)&id >> 4);
    id &= 0xFFFFFF;
    return id ? id : 1;
}
static void bf_append_kitty_chunk(char **buf, size_t *len, size_t *cap, const char **blob, size_t *remaining,
        int print_escape, const char *control_prefix) {
    uint32_t chunk = *remaining > 4096 ? 4096 : (uint32_t)*remaining;
    if (print_escape) bf_buf_append(buf, len, cap, "\033_G", 3);
    else bf_buf_append(buf, len, cap, ",", 1);
    if (control_prefix) { bf_buf_append(buf, len, cap, control_prefix, strlen(control_prefix)); bf_buf_append(buf, len, cap, ",", 1); }
    bf_buf_append(buf, len, cap, chunk != *remaining ? "m=1" : "m=0", 3);
    bf_buf_append(buf, len, cap, ";", 1);
    bf_buf_append(buf, len, cap, *blob, chunk);
    bf_buf_append(buf, len, cap, "\033\\", 2);
    *remaining -= chunk; *blob += chunk;
}
static void bf_emit_kitty_animation(char **out, size_t *outlen, uint32_t width, uint32_t height,
        uint32_t frame_count, int32_t loop_count, const BfKittyFrameInfo *frames, const char *payload, uint32_t image_id) {
    char *buf = NULL; size_t len = 0, cap = 0;
    const char *pos = payload;
    char head[256];
    for (uint32_t i = 0; i < frame_count; i++) {
        size_t flen = frames[i].payload_len;
        int n;
        if (i == 0) n = snprintf(head, sizeof(head), "\033_Ga=T,f=32,s=%u,v=%u,i=%u,q=2", width, height, image_id);
        else n = snprintf(head, sizeof(head), "\033_Ga=f,f=32,s=%u,v=%u,i=%u,z=%d,X=1,q=2", width, height, image_id,
                frames[i].delay_ms > 0 ? (int)frames[i].delay_ms : 0);
        bf_buf_append(&buf, &len, &cap, head, (size_t)n);
        if (frames[i].compressed) bf_buf_append(&buf, &len, &cap, ",o=z", 4);
        bf_append_kitty_chunk(&buf, &len, &cap, &pos, &flen, 0, NULL);
        while (flen > 0) {
            bf_append_kitty_chunk(&buf, &len, &cap, &pos, &flen, 1, i == 0 ? "q=2" : "a=f,q=2");
        }
        if (i == 0) {
            int gap = frames[i].delay_ms > 0 ? (int)frames[i].delay_ms : 0;
            n = snprintf(head, sizeof(head), "\033_Ga=a,i=%u,r=1,z=%d,q=2\033\\", image_id, gap);
            bf_buf_append(&buf, &len, &cap, head, (size_t)n);
        }
    }
    int32_t loops = 1;
    if (loop_count > 0) loops = loop_count < INT32_MAX ? loop_count + 1 : INT32_MAX;
    int n = snprintf(head, sizeof(head), "\033_Ga=a,i=%u,v=%d,q=2\033\\", image_id, (int)loops);
    bf_buf_append(&buf, &len, &cap, head, (size_t)n);
    n = snprintf(head, sizeof(head), "\033_Ga=a,i=%u,s=3,q=2\033\\", image_id);
    bf_buf_append(&buf, &len, &cap, head, (size_t)n);
    *out = buf; *outlen = len;
}
static unsigned char *bf_compress_blob_dup(const unsigned char *data, size_t len, size_t *outlen, int *compressed) {
    *compressed = 0;
    if (bf_zlib_load()) {
        unsigned long bound = (unsigned long)bf_compressBound((unsigned long)len);
        unsigned char *comp = (unsigned char *)malloc(bound ? bound : 1);
        if (comp) {
            unsigned long olen = bound;
            if (bf_compress2(comp, &olen, data, (unsigned long)len, 6) == 0) {
                *outlen = (size_t)olen; *compressed = 1; return comp;
            }
            free(comp);
        }
    }
    unsigned char *copy = (unsigned char *)malloc(len ? len : 1);
    memcpy(copy, data, len);
    *outlen = len;
    return copy;
}

static int bf_logo_get_char_dims(double *char_w, double *char_h) {
    unsigned short rows = 0, cols = 0, xpix = 0, ypix = 0;
    if (bf_logo_term_size(&rows, &cols, &xpix, &ypix)) {
        *char_w = (double)xpix / (double)cols;
        *char_h = (double)ypix / (double)rows;
    } else {
        *char_w = 0.0; *char_h = 0.0;
    }
    return *char_w > 1.0 && *char_h > 1.0;
}

static int bf_logo_resolve_auto_pos(int requested_pos, unsigned int logo_width_chars, unsigned int pad_left, unsigned int pad_right) {
    if (requested_pos != 3) return requested_pos;
    unsigned int cols = 0;
    if (isatty(1)) {
        struct winsize ws; memset(&ws, 0, sizeof(ws));
        if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) cols = ws.ws_col;
    }
    unsigned int lw = logo_width_chars + pad_left + pad_right;
    return (cols == 0 || (lw <= cols && cols - lw >= 32)) ? 0 : 1;
}

static void bf_logo_result_write(const char *start_seq, const char *padding_top,
        int position, unsigned int pad_left, unsigned int pad_right, unsigned int char_width,
        unsigned int logo_height, const unsigned char *payload, size_t len,
        unsigned int *out_w, unsigned int *out_h) {
    if (start_seq) bf_write_all(1, start_seq, strlen(start_seq));
    if (padding_top && padding_top[0]) bf_write_all(1, padding_top, strlen(padding_top));
    char posbuf[64];
    if (position == 2) {
        int n = snprintf(posbuf, sizeof(posbuf), "\033[9999999C\033[%uD", pad_right + char_width);
        bf_write_all(1, posbuf, (size_t)n);
    } else if (pad_left) {
        int n = snprintf(posbuf, sizeof(posbuf), "\033[%uC", pad_left);
        bf_write_all(1, posbuf, (size_t)n);
    }
    bf_write_all(1, payload, len);
    if (position != 1) {
        int n = snprintf(posbuf, sizeof(posbuf), "\033[1G\033[%uA", logo_height);
        bf_write_all(1, posbuf, (size_t)n);
    }
    if (position != 0) {
        *out_w = 0; *out_h = 0;
    } else {
        *out_w = char_width + pad_left + pad_right;
        *out_h = logo_height;
    }
}


/* ---- image logo cache (fastfetch-compatible layout) ---- */
static int bf_mk_wcwidth(uint32_t wc);
#include <pwd.h>
static int bf_mkdir_p(const char *path) {
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    while (len > 1 && tmp[len - 1] == '/') tmp[--len] = 0;
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0755);
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return 0;
    return 1;
}
static uint64_t bf_cache_mtime(const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    if (st.st_mtim.tv_sec <= 0) return 0;
    return (uint64_t)st.st_mtim.tv_sec * 1000ull + (uint64_t)st.st_mtim.tv_nsec / 1000000ull;
}
static int bf_cache_dir_build(char *out, size_t cap, const char *real_src, unsigned pw, unsigned ph) {
    char root[3072];
    const char *xdg = getenv("XDG_CACHE_HOME");
    if (xdg && xdg[0]) {
        snprintf(root, sizeof(root), "%s", xdg);
        size_t l = strlen(root);
        if (l > 0 && root[l - 1] != '/') { root[l] = '/'; root[l+1] = 0; }
    } else {
        const char *home = NULL;
        struct passwd *pw_ent = getpwuid(getuid());
        if (pw_ent && pw_ent->pw_dir) home = pw_ent->pw_dir;
        if (!home || !home[0]) home = getenv("HOME");
        if (!home) home = "/tmp";
        snprintf(root, sizeof(root), "%s%s", home, home[strlen(home)-1]=='/' ? "" : "/");
        size_t l = strlen(root);
        if (l + 8 < sizeof(root)) memcpy(root + l, ".cache/", 8);
    }
    int n = snprintf(out, cap, "%sfastfetch/images%s/%ux%u/", root, real_src, pw, ph);
    return n > 0 && (size_t)n < cap;
}
static int bf_cache_write_file(const char *dir, const char *name, const void *data, size_t len, int mode) {
    if (mode == 0) return 0;
    if (!bf_mkdir_p(dir)) return 0;
    char path[4608];
    snprintf(path, sizeof(path), "%s%s", dir, name);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return 0;
    int ok = len == 0 || bf_write_all(fd, data, len);
    close(fd);
    return ok;
}
static int bf_cache_read_data(const char *dir, const char *name, void *buf, size_t len) {
    char path[4608];
    snprintf(path, sizeof(path), "%s%s", dir, name);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    size_t got = 0;
    while (got < len) {
        ssize_t n = read(fd, (char *)buf + got, len - got);
        if (n <= 0) break;
        got += (size_t)n;
    }
    close(fd);
    return got == len;
}
static int bf_cache_read_blob(const char *dir, const char *name, char **out, size_t *outlen, int require_nonempty) {
    *out = NULL; *outlen = 0;
    char path[4608];
    snprintf(path, sizeof(path), "%s%s", dir, name);
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 0;
    struct stat st;
    size_t cap = 4096;
    if (fstat(fd, &st) == 0 && st.st_size > 0) cap = (size_t)st.st_size + 1;
    char *buf = (char *)malloc(cap);
    if (!buf) { close(fd); return 0; }
    size_t used = 0;
    for (;;) {
        if (used + 1 >= cap) {
            cap *= 2;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); close(fd); return 0; }
            buf = nb;
        }
        ssize_t n = read(fd, buf + used, cap - used - 1);
        if (n <= 0) break;
        used += (size_t)n;
    }
    close(fd);
    if (require_nonempty && used == 0) { free(buf); return 0; }
    buf[used] = 0;
    *out = buf; *outlen = used;
    return 1;
}
static void bf_cache_remove_files(const char *dir) {
    static const char *files[] = { "mtime", "width", "height", "sixel", "kittyc", "kittyu", "kittyanim", "chafa", "frame", NULL };
    char path[4608];
    for (int i = 0; files[i]; i++) {
        snprintf(path, sizeof(path), "%s%s", dir, files[i]);
        unlink(path);
    }
}
static uint64_t bf_cache_read_u64(const char *dir, const char *name, uint64_t def) {
    uint64_t v = def;
    if (!bf_cache_read_data(dir, name, &v, sizeof(v))) return def;
    return v;
}
static uint32_t bf_cache_read_u32(const char *dir, const char *name, uint32_t def) {
    uint32_t v = def;
    if (!bf_cache_read_data(dir, name, &v, sizeof(v))) return def;
    return v;
}
static int32_t bf_cache_read_i32(const char *dir, const char *name, int32_t def) {
    int32_t v = def;
    if (!bf_cache_read_data(dir, name, &v, sizeof(v))) return def;
    return v;
}
static unsigned int bf_chafa_cache_max_width(const char *data, size_t len, unsigned width_floor, unsigned pad_left) {
    unsigned maxw = width_floor;
    size_t i = 0;
    while (i <= len) {
        unsigned linew = pad_left;
        while (i < len) {
            unsigned char b = (unsigned char)data[i];
            if (b == '\n') { i++; break; }
            if (b == '\r' && i + 1 < len && data[i+1] == '\n') { i += 2; break; }
            if (b == '\t') { linew += 4; i++; continue; }
            if (b == 0x1b && i + 1 < len && data[i+1] == '[') {
                size_t j = i + 2;
                while (j < len && ((data[j] >= '0' && data[j] <= '9') || data[j] == ';')) j++;
                if (j < len) { i = j + 1; continue; }
            }
            if (b < 0x80) { linew += 1; i++; continue; }
            unsigned bytes = (b & 0xE0) == 0xC0 ? 2 : (b & 0xF0) == 0xE0 ? 3 : (b & 0xF8) == 0xF0 ? 4 : 0;
            if (bytes && i + bytes <= len) {
                uint32_t cp = (uint32_t)(b & ((1U << (8 - bytes)) - 1));
                for (unsigned k = 1; k < bytes; k++) cp = (cp << 6) | (uint32_t)((unsigned char)data[i+k] & 0x3F);
                int w = bf_mk_wcwidth(cp);
                if (w > 0) linew += (unsigned)w;
                i += bytes;
            } else { linew += 1; i++; }
        }
        if (linew > maxw) maxw = linew;
        if (i >= len) break;
    }
    return maxw;
}

/* kind: 0 sixel, 1 kitty */
int bf_logo_image_slow(int kind, const char *source, unsigned int width_chars, unsigned int height_chars,
        int position, unsigned int pad_left, unsigned int pad_right, unsigned int pad_top,
        int show_errors, const char *start_seq, int cache_mode, long animation_frame, char *out_state, unsigned long state_cap) {
    if (out_state && state_cap) out_state[0] = 0;
    double char_w = 0.0, char_h = 0.0;
    if (!bf_logo_get_char_dims(&char_w, &char_h)) {
        if (show_errors) fputs("Logo: getCharacterPixelDimensions() failed\n", stderr);
        return 0;
    }
    unsigned int pix_w = (unsigned int)ceil((double)width_chars * char_w);
    unsigned int pix_h = (unsigned int)ceil((double)height_chars * char_h);
    char real_src[PATH_MAX];
    if (!realpath(source, real_src)) {
        if (show_errors) fputs("Logo: Querying realpath of the image source failed\n", stderr);
        return 0;
    }
    char cache_dir[4608];
    int cache_dir_ok = bf_cache_dir_build(cache_dir, sizeof(cache_dir), real_src, pix_w, pix_h);
    uint64_t source_mtime = bf_cache_mtime(source);
    int source_unchanged = 0;
    if (cache_mode != 0 && cache_dir_ok && cache_mode == 1 && source_mtime != 0) {
        if (bf_cache_read_u64(cache_dir, "mtime", 0) == source_mtime) {
            source_unchanged = 1;
            if (kind == 1 && animation_frame == 0) {
                char *kdata = NULL; size_t klen = 0;
                int served = 0;
                if (bf_cache_read_blob(cache_dir, "kittyanim", &kdata, &klen, 1)) {
                    uint32_t aw = 0, ah = 0, fc = 0; int32_t lc = -1;
                    BfKittyFrameInfo *fr = NULL; const char *pl = NULL; size_t pllen = 0;
                    if (bf_parse_kitty_anim(kdata, klen, &aw, &ah, &fc, &lc, &fr, &pl, &pllen)) {
                        uint32_t cw = width_chars; if (cw == 0) cw = bf_cache_read_u32(cache_dir, "width", 0);
                        uint32_t ch = height_chars; if (ch == 0) ch = bf_cache_read_u32(cache_dir, "height", 0);
                        if (cw != 0 && ch != 0) {
                            char *emitted = NULL; size_t elen = 0;
                            bf_emit_kitty_animation(&emitted, &elen, aw, ah, fc, lc, fr, pl, bf_kitty_image_id());
                            int rpos = bf_logo_resolve_auto_pos(position, cw, pad_left, pad_right);
                            unsigned int logo_height = ch + pad_top - 1;
                            char *padding_top = NULL;
                            if (pad_top) {
                                padding_top = (char *)malloc(pad_top + 1);
                                memset(padding_top, '\n', pad_top);
                                padding_top[pad_top] = 0;
                            }
                            unsigned int ow = 0, oh = 0;
                            bf_logo_result_write(start_seq, padding_top, rpos, pad_left, pad_right, cw, logo_height, (const unsigned char *)emitted, elen, &ow, &oh);
                            bf_state_write(out_state, state_cap, ow, oh, 0);
                            free(padding_top); free(emitted); free(fr); free(kdata);
                            return 1;
                        }
                        free(fr);
                    }
                    free(kdata);
                }
                if (served) return 1;
                goto skip_still_cache_check;
            }
            int32_t cached_frame = bf_cache_read_i32(cache_dir, "frame", 1);
            if (cached_frame == (int32_t)animation_frame) {
                uint32_t cw = width_chars;
                if (cw == 0) cw = bf_cache_read_u32(cache_dir, "width", 0);
                uint32_t ch = height_chars;
                if (ch == 0) ch = bf_cache_read_u32(cache_dir, "height", 0);
                int have_payload = 0;
                char *cached = NULL; size_t clen = 0;
                if (cw != 0 && ch != 0) {
                    if (kind == 0) {
                        if (bf_cache_read_blob(cache_dir, "sixel", &cached, &clen, 0)) have_payload = 1;
                    } else {
                        if (!bf_cache_read_blob(cache_dir, "kittyc", &cached, &clen, 0))
                            have_payload = bf_cache_read_blob(cache_dir, "kittyu", &cached, &clen, 0);
                        else have_payload = 1;
                    }
                }
                if (have_payload) {
                    int rpos = bf_logo_resolve_auto_pos(position, cw, pad_left, pad_right);
                    unsigned int logo_height = ch + pad_top - 1;
                    char *padding_top = NULL;
                    if (pad_top) {
                        padding_top = (char *)malloc(pad_top + 1);
                        memset(padding_top, '\n', pad_top);
                        padding_top[pad_top] = 0;
                    }
                    unsigned int ow = 0, oh = 0;
                    bf_logo_result_write(start_seq, padding_top, rpos, pad_left, pad_right, cw, logo_height, (const unsigned char *)cached, clen, &ow, &oh);
                    bf_state_write(out_state, state_cap, ow, oh, 0);
                    free(padding_top); free(cached);
                    return 1;
                }
                free(cached);
            }
        }
    }
skip_still_cache_check:
    if (cache_mode != 0 && cache_dir_ok && !source_unchanged) bf_cache_remove_files(cache_dir);
    int force_static_kitty = 0;
    if (animation_frame == 0 && kind != 1) {
        if (show_errors) fputs("Logo: the kitty graphics protocol is the only one that can play an animation\n", stderr);
        return 0;
    }
    if (animation_frame == 0 && kind == 1) {
        BfAnimFrameBuf *aframes = NULL; unsigned int acount = 0; int32_t aloop = -1;
        unsigned int apw = pix_w, aph = pix_h;
        int ares = bf_magick_animation_frames(source, pix_w, pix_h, &aframes, &acount, &aloop, &apw, &aph);
        if (ares != 0) {
            if (show_errors) fprintf(stderr, "Logo: %s\n", bf_anim_error(ares));
            return 0;
        }
        BfKittyFrameInfo *finfos = (BfKittyFrameInfo *)calloc(acount, sizeof(BfKittyFrameInfo));
        char *payload = NULL; size_t plen = 0, pcap = 0;
        for (unsigned int i = 0; i < acount; i++) {
            size_t clen = 0; int compressed = 0;
            unsigned char *cdata = bf_compress_blob_dup(aframes[i].data, aframes[i].len, &clen, &compressed);
            size_t blen64 = 0;
            char *b64 = bf_base64_encode(cdata, clen, &blen64);
            free(cdata);
            finfos[i].delay_ms = aframes[i].delay_ms;
            finfos[i].payload_len = (uint32_t)blen64;
            finfos[i].compressed = (uint8_t)compressed;
            bf_buf_append(&payload, &plen, &pcap, b64, blen64);
            free(b64);
        }
        char *serialized = NULL; size_t slen = 0;
        bf_serialize_kitty_anim(&serialized, &slen, apw, aph, acount, aloop, finfos, payload, plen);
        if (cache_mode != 0 && cache_dir_ok) bf_cache_write_file(cache_dir, "kittyanim", serialized, slen, cache_mode);
        free(serialized);
        if (acount == 1) {
            for (unsigned int i = 0; i < acount; i++) free(aframes[i].data);
            free(aframes); free(finfos); free(payload);
            force_static_kitty = 1;
        } else {
            unsigned int char_width = (unsigned int)ceil((double)apw / char_w);
            unsigned int char_height = (unsigned int)ceil((double)aph / char_h);
            int rpos = bf_logo_resolve_auto_pos(position, char_width, pad_left, pad_right);
            unsigned int logo_height = char_height + pad_top - 1;
            char *emitted = NULL; size_t elen = 0;
            bf_emit_kitty_animation(&emitted, &elen, apw, aph, acount, aloop, finfos, payload, bf_kitty_image_id());
            if (cache_mode != 0 && cache_dir_ok) {
                if (width_chars == 0) bf_cache_write_file(cache_dir, "width", &char_width, sizeof(char_width), cache_mode);
                if (height_chars == 0) bf_cache_write_file(cache_dir, "height", &char_height, sizeof(char_height), cache_mode);
                bf_cache_write_file(cache_dir, "mtime", &source_mtime, sizeof(source_mtime), cache_mode);
            }
            char *padding_top = NULL;
            if (pad_top) {
                padding_top = (char *)malloc(pad_top + 1);
                memset(padding_top, '\n', pad_top);
                padding_top[pad_top] = 0;
            }
            unsigned int ow = 0, oh = 0;
            bf_logo_result_write(start_seq, padding_top, rpos, pad_left, pad_right, char_width, logo_height, (const unsigned char *)emitted, elen, &ow, &oh);
            bf_state_write(out_state, state_cap, ow, oh, 0);
            free(padding_top); free(emitted);
            for (unsigned int i = 0; i < acount; i++) free(aframes[i].data);
            free(aframes); free(finfos); free(payload);
            return 1;
        }
    }
    unsigned char *blob = NULL; size_t blen = 0;
    int enc = 0;
    if (kind == 0) {
        enc = animation_frame != 1 ? bf_magick_encode_frame(source, animation_frame, "SIXEL", 6, &pix_w, &pix_h, &blob, &blen) : bf_magick_encode(source, "SIXEL", 6, &pix_w, &pix_h, &blob, &blen);
    } else {
        if (animation_frame == 0) {
            enc = bf_magick_encode(source, "RGBA", 5, &pix_w, &pix_h, &blob, &blen);
        } else {
            enc = animation_frame != 1 ? bf_magick_encode_frame(source, animation_frame, "RGBA", 5, &pix_w, &pix_h, &blob, &blen) : bf_magick_encode(source, "RGBA", 5, &pix_w, &pix_h, &blob, &blen);
        }
        if (enc == 0 && blen != (size_t)pix_w * pix_h * 4) {
            free(blob); blob = NULL;
            if (show_errors) fputs("Logo: Image Magick did not return an RGBA8 buffer\n", stderr);
            return 0;
        }
    }
    if (enc != 0) {
        if (show_errors) fprintf(stderr, "Logo: %s\n", bf_anim_error(enc));
        if (blob) free(blob);
        return 0;
    }
    (void)force_static_kitty;
    unsigned int char_width = (unsigned int)ceil((double)pix_w / char_w);
    unsigned int char_height = (unsigned int)ceil((double)pix_h / char_h);
    position = bf_logo_resolve_auto_pos(position, char_width, pad_left, pad_right);
    unsigned int logo_height = char_height + pad_top - 1;
    char *padding_top = NULL; size_t ptlen = 0;
    if (pad_top) {
        padding_top = (char *)malloc(pad_top + 1);
        memset(padding_top, '\n', pad_top);
        padding_top[pad_top] = 0;
    }
    if (kind == 0) {
        if (blen == 0) {
            free(padding_top); free(blob);
            if (show_errors) fputs("Logo: Failed to load / convert the image source\n", stderr);
            return 0;
        }
        unsigned int ow = 0, oh = 0;
        if (cache_mode != 0 && cache_dir_ok) {
            bf_cache_write_file(cache_dir, "sixel", blob, blen, cache_mode);
            if (width_chars == 0) bf_cache_write_file(cache_dir, "width", &char_width, sizeof(char_width), cache_mode);
            if (height_chars == 0) bf_cache_write_file(cache_dir, "height", &char_height, sizeof(char_height), cache_mode);
            int32_t fr = (int32_t)animation_frame;
            bf_cache_write_file(cache_dir, "frame", &fr, sizeof(fr), cache_mode);
            bf_cache_write_file(cache_dir, "mtime", &source_mtime, sizeof(source_mtime), cache_mode);
        }
        bf_logo_result_write(start_seq, padding_top, position, pad_left, pad_right, char_width, logo_height, blob, blen, &ow, &oh);
        bf_state_write(out_state, state_cap, ow, oh, 0);
        free(padding_top); free(blob);
        return 1;
    }
    /* kitty graphics */
    size_t kit_len = blen;
    unsigned char *kit_blob = (unsigned char *)malloc(kit_len ? kit_len : 1);
    memcpy(kit_blob, blob, kit_len);
    free(blob);
    int compressed = 0;
    if (bf_zlib_load()) {
        unsigned long bound = (unsigned long)bf_compressBound((unsigned long)kit_len);
        unsigned char *comp = (unsigned char *)malloc(bound ? bound : 1);
        if (comp) {
            unsigned long outlen = bound;
            if (bf_compress2(comp, &outlen, kit_blob, (unsigned long)kit_len, 6) == 0) {
                free(kit_blob);
                kit_blob = comp;
                kit_len = (size_t)outlen;
                compressed = 1;
            } else free(comp);
        }
    }
    size_t b64len = 0;
    char *b64 = bf_base64_encode(kit_blob, kit_len, &b64len);
    free(kit_blob);
    if (!b64) { free(padding_top); return 0; }
    char *res = NULL; size_t reslen = 0;
    FILE *m = open_memstream(&res, &reslen);
    fprintf(m, "\033_Ga=T,f=32,s=%u,v=%u", pix_w, pix_h);
    if (compressed) fputs(",o=z", m);
    const char *cur = b64;
    size_t rem = b64len;
    int first_chunk = 1;
    while (first_chunk || rem > 0) {
        size_t chunk = rem > 4096 ? 4096 : rem;
        if (first_chunk) fputc(',', m);
        else fputs("\033_G", m);
        fputs(chunk != rem ? "m=1" : "m=0", m);
        fputc(';', m);
        fwrite(cur, 1, chunk, m);
        fputs("\033\\", m);
        cur += chunk; rem -= chunk;
        first_chunk = 0;
        if (rem == 0) break;
    }
    fflush(m);
    unsigned int ow = 0, oh = 0;
    if (cache_mode != 0 && cache_dir_ok) {
        bf_cache_write_file(cache_dir, compressed ? "kittyc" : "kittyu", res, reslen, cache_mode);
        if (width_chars == 0) bf_cache_write_file(cache_dir, "width", &char_width, sizeof(char_width), cache_mode);
        if (height_chars == 0) bf_cache_write_file(cache_dir, "height", &char_height, sizeof(char_height), cache_mode);
        int32_t fr = (int32_t)animation_frame;
        bf_cache_write_file(cache_dir, "frame", &fr, sizeof(fr), cache_mode);
        bf_cache_write_file(cache_dir, "mtime", &source_mtime, sizeof(source_mtime), cache_mode);
    }
    bf_logo_result_write(start_seq, padding_top, position, pad_left, pad_right, char_width, logo_height, (const unsigned char *)res, reslen, &ow, &oh);
    bf_state_write(out_state, state_cap, ow, oh, 0);
    fclose(m); free(res); free(padding_top); free(b64);
    return 1;
}

static void *bf_chafa_handle = NULL;
static ChafaSymbolMap *(*bf_chafa_symbol_map_new)(void);
static int (*bf_chafa_symbol_map_apply_selectors)(ChafaSymbolMap *, const char *, BfGError **);
static ChafaCanvasConfig *(*bf_chafa_canvas_config_new)(void);
static void (*bf_chafa_canvas_config_set_geometry)(ChafaCanvasConfig *, gint, gint);
static void (*bf_chafa_canvas_config_set_symbol_map)(ChafaCanvasConfig *, const ChafaSymbolMap *);
static void (*bf_chafa_canvas_config_set_fg_only_enabled)(ChafaCanvasConfig *, int);
static void (*bf_chafa_canvas_config_set_canvas_mode)(ChafaCanvasConfig *, int);
static void (*bf_chafa_canvas_config_set_color_space)(ChafaCanvasConfig *, int);
static void (*bf_chafa_canvas_config_set_dither_mode)(ChafaCanvasConfig *, int);
static ChafaCanvas *(*bf_chafa_canvas_new)(const ChafaCanvasConfig *);
static void (*bf_chafa_canvas_draw_all_pixels)(ChafaCanvas *, int, const guint8 *, int, int, int);
static BfGString *(*bf_chafa_canvas_print)(ChafaCanvas *, ChafaTermInfo *);
static void (*bf_chafa_canvas_unref)(ChafaCanvas *);
static void (*bf_chafa_canvas_config_unref)(ChafaCanvasConfig *);
static void (*bf_chafa_symbol_map_unref)(ChafaSymbolMap *);
static void (*bf_g_error_free)(BfGError *);
static char *(*bf_g_string_free)(BfGString *, int);
static char *bf_chafa_payload = NULL;
static size_t bf_chafa_payload_len = 0;

static int bf_chafa_load(void) {
    if (bf_chafa_handle) return 1;
    bf_chafa_handle = dlopen("libchafa.so", RTLD_LAZY | RTLD_LOCAL);
    if (!bf_chafa_handle) bf_chafa_handle = dlopen("libchafa.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!bf_chafa_handle) return 0;
    #define BF_CSYM(var, name) do { *(void **)(&var) = dlsym(bf_chafa_handle, name); if (!var) return 0; } while (0)
    BF_CSYM(bf_chafa_symbol_map_new, "chafa_symbol_map_new");
    BF_CSYM(bf_chafa_symbol_map_apply_selectors, "chafa_symbol_map_apply_selectors");
    BF_CSYM(bf_chafa_canvas_config_new, "chafa_canvas_config_new");
    BF_CSYM(bf_chafa_canvas_config_set_geometry, "chafa_canvas_config_set_geometry");
    BF_CSYM(bf_chafa_canvas_config_set_symbol_map, "chafa_canvas_config_set_symbol_map");
    BF_CSYM(bf_chafa_canvas_config_set_fg_only_enabled, "chafa_canvas_config_set_fg_only_enabled");
    BF_CSYM(bf_chafa_canvas_config_set_canvas_mode, "chafa_canvas_config_set_canvas_mode");
    BF_CSYM(bf_chafa_canvas_config_set_color_space, "chafa_canvas_config_set_color_space");
    BF_CSYM(bf_chafa_canvas_config_set_dither_mode, "chafa_canvas_config_set_dither_mode");
    BF_CSYM(bf_chafa_canvas_new, "chafa_canvas_new");
    BF_CSYM(bf_chafa_canvas_draw_all_pixels, "chafa_canvas_draw_all_pixels");
    BF_CSYM(bf_chafa_canvas_print, "chafa_canvas_print");
    BF_CSYM(bf_chafa_canvas_unref, "chafa_canvas_unref");
    BF_CSYM(bf_chafa_canvas_config_unref, "chafa_canvas_config_unref");
    BF_CSYM(bf_chafa_symbol_map_unref, "chafa_symbol_map_unref");
    #undef BF_CSYM
    void *glib = dlopen("libglib-2.0.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!glib) glib = dlopen("libglib-2.0.so", RTLD_LAZY | RTLD_LOCAL);
    if (glib) {
        *(void **)(&bf_g_error_free) = dlsym(glib, "g_error_free");
        *(void **)(&bf_g_string_free) = dlsym(glib, "g_string_free");
    }
    return 1;
}

/* chafa renderer; payload stored internally, copy via bf_logo_payload_len/copy */
int bf_logo_chafa_render(const char *source, unsigned int width_chars, unsigned int height_chars,
        int position, unsigned int pad_left, unsigned int pad_right, unsigned int pad_top,
        int show_errors, int fg_only, const char *symbols, long canvas_mode, long color_space, long dither_mode,
        int cache_mode, long animation_frame, int is_auto_type, char *out_state, unsigned long state_cap) {
    (void)pad_top;
    if (out_state && state_cap) out_state[0] = 0;
    if (bf_chafa_payload) { free(bf_chafa_payload); bf_chafa_payload = NULL; bf_chafa_payload_len = 0; }
    double char_w = 0.0, char_h = 0.0;
    if (!bf_logo_get_char_dims(&char_w, &char_h)) {
        if (show_errors) fputs("Logo: getCharacterPixelDimensions() failed\n", stderr);
        return 0;
    }
    unsigned int pix_w = (unsigned int)ceil((double)width_chars * char_w);
    unsigned int pix_h = (unsigned int)ceil((double)height_chars * char_h);
    char real_src[PATH_MAX];
    if (!realpath(source, real_src)) {
        if (show_errors) fputs("Logo: Querying realpath of the image source failed\n", stderr);
        return 0;
    }
    char cache_dir[4608];
    int cache_dir_ok = bf_cache_dir_build(cache_dir, sizeof(cache_dir), real_src, pix_w, pix_h);
    uint64_t source_mtime = bf_cache_mtime(source);
    int source_unchanged = 0;
    if (cache_mode != 0 && cache_dir_ok && cache_mode == 1 && source_mtime != 0) {
        if (bf_cache_read_u64(cache_dir, "mtime", 0) == source_mtime) {
            source_unchanged = 1;
            int32_t cached_frame = bf_cache_read_i32(cache_dir, "frame", 1);
            if (cached_frame == (int32_t)animation_frame) {
                char *cached = NULL; size_t clen = 0;
                if (bf_cache_read_blob(cache_dir, "chafa", &cached, &clen, 1)) {
                    bf_chafa_payload_len = clen;
                    bf_chafa_payload = (char *)malloc(clen + 1);
                    memcpy(bf_chafa_payload, cached, clen);
                    bf_chafa_payload[clen] = 0;
                    int rpos = position;
                    if (position == 3) {
                        unsigned maxw = bf_chafa_cache_max_width(cached, clen, width_chars, pad_left);
                        rpos = bf_logo_resolve_auto_pos(3, maxw, 0, pad_right);
                    }
                    if (out_state && state_cap) snprintf(out_state, state_cap, "%d", rpos);
                    free(cached);
                    return 1;
                }
            }
        }
    }
    if (cache_mode != 0 && cache_dir_ok && !source_unchanged) bf_cache_remove_files(cache_dir);
    if (animation_frame == 0) {
        if (show_errors) fputs("Logo: the kitty graphics protocol is the only one that can play an animation\n", stderr);
        return 0;
    }
    unsigned char *blob = NULL; size_t blen = 0;
    int enc = animation_frame != 1 ? bf_magick_encode_frame(source, animation_frame, "RGBA", 5, &pix_w, &pix_h, &blob, &blen) : bf_magick_encode(source, "RGBA", 5, &pix_w, &pix_h, &blob, &blen);
    if (enc != 0) {
        if (show_errors) fprintf(stderr, "Logo: %s\n", bf_anim_error(enc));
        if (blob) free(blob);
        return 0;
    }
    if (blen != (size_t)pix_w * pix_h * 4) {
        free(blob);
        if (show_errors) fputs("Logo: Image Magick did not return an RGBA8 buffer\n", stderr);
        return 0;
    }
    unsigned int char_width = (unsigned int)ceil((double)pix_w / char_w);
    unsigned int char_height = (unsigned int)ceil((double)pix_h / char_h);
    position = bf_logo_resolve_auto_pos(position, char_width, pad_left, pad_right);
    if (!bf_chafa_load()) {
        free(blob);
        if (show_errors) fputs("Logo: Chafa library not found\n", stderr);
        return 0;
    }
    ChafaSymbolMap *symbol_map = bf_chafa_symbol_map_new();
    BfGError *error = NULL;
    if (!bf_chafa_symbol_map_apply_selectors(symbol_map, symbols, &error)) {
        if (error && error->message) fputs(error->message, stderr);
    }
    ChafaCanvasConfig *cfg = bf_chafa_canvas_config_new();
    bf_chafa_canvas_config_set_geometry(cfg, (int)char_width, (int)char_height);
    bf_chafa_canvas_config_set_symbol_map(cfg, symbol_map);
    if (fg_only) bf_chafa_canvas_config_set_fg_only_enabled(cfg, 1);
    if (canvas_mode >= 0 && canvas_mode < BF_CHAFA_CANVAS_MODE_MAX) bf_chafa_canvas_config_set_canvas_mode(cfg, (int)canvas_mode);
    if (color_space >= 0 && color_space < BF_CHAFA_COLOR_SPACE_MAX) bf_chafa_canvas_config_set_color_space(cfg, (int)color_space);
    if (dither_mode >= 0 && dither_mode < BF_CHAFA_DITHER_MODE_MAX) bf_chafa_canvas_config_set_dither_mode(cfg, (int)dither_mode);
    ChafaCanvas *canvas = bf_chafa_canvas_new(cfg);
    bf_chafa_canvas_draw_all_pixels(canvas, BF_CHAFA_PIXEL_RGBA8_UNASSOCIATED, blob, (int)pix_w, (int)pix_h, (int)pix_w * 4);
    BfGString *str = bf_chafa_canvas_print(canvas, NULL);
    if (str && str->str) {
        bf_chafa_payload_len = (size_t)str->len;
        bf_chafa_payload = (char *)malloc(bf_chafa_payload_len + 1);
        memcpy(bf_chafa_payload, str->str, bf_chafa_payload_len);
        bf_chafa_payload[bf_chafa_payload_len] = 0;
    }
    if (str && bf_g_string_free) bf_g_string_free(str, 1);
    if (error && bf_g_error_free) bf_g_error_free(error);
    bf_chafa_canvas_unref(canvas);
    bf_chafa_canvas_config_unref(cfg);
    bf_chafa_symbol_map_unref(symbol_map);
    free(blob);
    if (!bf_chafa_payload) return 0;
    if (cache_mode != 0 && cache_dir_ok) {
        bf_cache_write_file(cache_dir, "chafa", bf_chafa_payload, bf_chafa_payload_len, cache_mode);
        int32_t fr = (int32_t)animation_frame;
        bf_cache_write_file(cache_dir, "frame", &fr, sizeof(fr), cache_mode);
        bf_cache_write_file(cache_dir, "mtime", &source_mtime, sizeof(source_mtime), cache_mode);
    }
    if (out_state && state_cap) snprintf(out_state, state_cap, "%d", position);
    return 1;
}

long long bf_logo_payload_len(void) { return (long long)bf_chafa_payload_len; }
int bf_logo_payload_copy(long long offset, char *out, unsigned long cap) {
    if (!out || cap == 0 || !bf_chafa_payload || offset < 0 || (size_t)offset >= bf_chafa_payload_len) return 0;
    size_t n = bf_chafa_payload_len - (size_t)offset;
    if (n > cap) n = cap;
    memcpy(out, bf_chafa_payload + offset, n);
    out[n] = 0;
    return (int)n;
}

/* ---- display width using fastfetch's widecharwidth table ---- */
#include "widechar_width.inc"
static int bf_mk_wcwidth(uint32_t wc) {
    int width = widechar_wcwidth(wc);
    switch (width) {
        case widechar_ambiguous:
        case widechar_private_use:
            return 1;
        case widechar_widened_in_9:
            return 2;
        case widechar_nonprint:
        case widechar_combining:
        case widechar_unassigned:
        case widechar_non_character:
            return 0;
        default:
            return width;
    }
}
long long bf_display_width(const char *s, unsigned long len) {
    if (!s || len == 0) return 0;
    long long result = 0;
    const unsigned char *p = (const unsigned char *)s;
    unsigned long rem = len;
    while (rem > 0 && *p) {
        unsigned char first = *p;
        if (first < 0x80) { result += 1; p += 1; rem -= 1; continue; }
        unsigned bytes;
        if ((first & 0xE0) == 0xC0) bytes = 2;
        else if ((first & 0xF0) == 0xE0) bytes = 3;
        else if ((first & 0xF8) == 0xF0) bytes = 4;
        else { result += 1; p += 1; rem -= 1; continue; }
        if (rem < bytes) { result += 1; p += 1; rem -= 1; continue; }
        int ok = 1;
        for (unsigned i = 1; i < bytes; i++) {
            if ((p[i] & 0xC0) != 0x80) { ok = 0; break; }
        }
        if (!ok) { result += 1; p += 1; rem -= 1; continue; }
        uint32_t ucs = (uint32_t)(first & ((1U << (8 - bytes)) - 1));
        for (unsigned i = 1; i < bytes; i++) ucs = (ucs << 6) | (uint32_t)(p[i] & 0x3F);
        int w = bf_mk_wcwidth(ucs);
        if (w > 0) result += w;
        p += bytes; rem -= bytes;
    }
    return result;
}

/* ---- command-raw stdout capture with processing timeout ---- */
int bf_logo_command_raw(const char *cmd, char *out, unsigned long cap, int timeout_ms) {
    if (!out || cap == 0 || !cmd) return -2;
    out[0] = 0;
    int fds[2];
    if (pipe(fds) != 0) return -2;
    pid_t pid = fork();
    if (pid < 0) { close(fds[0]); close(fds[1]); return -2; }
    if (pid == 0) {
        close(fds[0]);
        dup2(fds[1], 1);
        close(fds[1]);
        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) { dup2(devnull, 2); close(devnull); }
        const char *lang = getenv("LANG");
        if (lang && lang[0]) {
            int keep = (strcasecmp(lang, "C") == 0) || (strncasecmp(lang, "C.", 2) == 0) || (strncasecmp(lang, "en_US", 5) == 0);
            if (!keep) setenv("LANG", "C.UTF-8", 1);
        }
        execl("/bin/sh", "/bin/sh", "-c", cmd, (char *)NULL);
        _exit(127);
    }
    close(fds[1]);
    char *buf = (char *)malloc(4096);
    size_t used = 0, memcap = 4096;
    int result = 0;
    if (!buf) { close(fds[0]); waitpid(pid, NULL, 0); return -2; }
    for (;;) {
        if (timeout_ms >= 0) {
            int pr = poll(&(struct pollfd){ .fd = fds[0], .events = POLLIN }, 1, timeout_ms);
            if (pr == 0) { result = -4; break; }
            if (pr < 0) { result = -2; break; }
        }
        char tmp[4096];
        ssize_t n = read(fds[0], tmp, sizeof(tmp));
        if (n < 0) { result = -5; break; }
        if (n == 0) break;
        if (used + (size_t)n + 1 > memcap) {
            size_t nc = memcap * 2;
            while (nc < used + (size_t)n + 1) nc *= 2;
            char *nb = (char *)realloc(buf, nc);
            if (!nb) { result = -2; break; }
            buf = nb; memcap = nc;
        }
        memcpy(buf + used, tmp, (size_t)n);
        used += (size_t)n;
    }
    if (result == -4 || result == -2) kill(pid, SIGTERM);
    int status = 0;
    waitpid(pid, &status, 0);
    close(fds[0]);
    if (result == 0) {
        if (!WIFEXITED(status)) result = -2;
        else {
            int code = WEXITSTATUS(status);
            if (code == 127) result = -3;
        }
    }
    if (result == 0) {
        while (used > 0) {
            unsigned char c = (unsigned char)buf[used - 1];
            if (c==' '||c=='\t'||c=='\n'||c=='\r'||c==0x0b||c==0x0c) used--; else break;
        }
        size_t n = used;
        if (n >= cap) n = cap - 1;
        memcpy(out, buf, n);
        out[n] = 0;
    }
    free(buf);
    return result;
}

/* ---- lossless text file read with PUA placeholders for invalid bytes ---- */
static char *bf_text_payload = NULL;
static size_t bf_text_payload_len = 0;

static void bf_append_utf8_cp(char **buf, size_t *used, size_t *cap, uint32_t cp) {
    if (*used + 4 + 1 > *cap) {
        size_t nc = *cap ? *cap * 2 : 256;
        while (nc < *used + 4 + 1) nc *= 2;
        char *nb = (char *)realloc(*buf, nc);
        if (!nb) return;
        *buf = nb; *cap = nc;
    }
    char *p = *buf + *used;
    if (cp <= 0x7F) { *p++ = (char)cp; }
    else if (cp <= 0x7FF) { *p++ = (char)(0xC0 | (cp >> 6)); *p++ = (char)(0x80 | (cp & 0x3F)); }
    else if (cp <= 0xFFFF) {
        *p++ = (char)(0xE0 | (cp >> 12));
        *p++ = (char)(0x80 | ((cp >> 6) & 0x3F));
        *p++ = (char)(0x80 | (cp & 0x3F));
    } else {
        *p++ = (char)(0xF0 | (cp >> 18));
        *p++ = (char)(0x80 | ((cp >> 12) & 0x3F));
        *p++ = (char)(0x80 | ((cp >> 6) & 0x3F));
        *p++ = (char)(0x80 | (cp & 0x3F));
    }
    *used = (size_t)(p - *buf);
}

/* returns 0 read fail/empty, 1 valid content, 2 placeholder-encoded content */
int bf_logo_read_text_file(const char *path) {
    if (bf_text_payload) { free(bf_text_payload); bf_text_payload = NULL; bf_text_payload_len = 0; }
    unsigned char *data = NULL; size_t len = 0;
    if (!bf_read_file_all(path, &data, &len)) return 0;
    size_t logical = 0;
    while (logical < len && data[logical] != 0) logical++;
    if (logical == 0) {
        free(data);
        bf_text_payload = (char *)malloc(1);
        bf_text_payload[0] = 0;
        bf_text_payload_len = 0;
        return 1;
    }
    size_t cap = logical * 3 + 16;
    char *buf = (char *)malloc(cap);
    if (!buf) { free(data); return 0; }
    size_t used = 0;
    int had_invalid = 0;
    size_t i = 0;
    while (i < logical) {
        unsigned char first = data[i];
        if (first < 0x80) {
            buf[used++] = (char)first;
            i++;
            continue;
        }
        unsigned bytes = 0;
        if ((first & 0xE0) == 0xC0) bytes = 2;
        else if ((first & 0xF0) == 0xE0) bytes = 3;
        else if ((first & 0xF8) == 0xF0) bytes = 4;
        int valid = bytes > 0 && i + bytes <= logical;
        if (valid) {
            for (unsigned j = 1; j < bytes; j++) {
                if ((data[i + j] & 0xC0) != 0x80) { valid = 0; break; }
            }
        }
        if (valid) {
            if (used + bytes + 1 > cap) {
                cap = (used + bytes + 1) * 2;
                char *nb = (char *)realloc(buf, cap);
                if (!nb) { free(buf); free(data); return 0; }
                buf = nb;
            }
            memcpy(buf + used, data + i, bytes);
            used += bytes;
            i += bytes;
        } else {
            had_invalid = 1;
            uint32_t cp = 0xE000u + first;
            bf_append_utf8_cp(&buf, &used, &cap, cp);
            i += 1;
        }
    }
    buf[used] = 0;
    free(data);
    bf_text_payload = buf;
    bf_text_payload_len = used;
    return had_invalid ? 2 : 1;
}

long long bf_logo_text_len(void) { return (long long)bf_text_payload_len; }
int bf_logo_text_copy(long long offset, char *out, unsigned long cap) {
    if (!out || cap == 0 || !bf_text_payload || offset < 0 || (size_t)offset >= bf_text_payload_len) return 0;
    size_t n = bf_text_payload_len - (size_t)offset;
    if (n > cap) n = cap;
    memcpy(out, bf_text_payload + offset, n);
    out[n] = 0;
    return (int)n;
}

void bf_output_text(const char *text, unsigned long len) {
    if (!text || len == 0) return;
    const unsigned char *p = (const unsigned char *)text;
    unsigned long i = 0;
    while (i < len) {
        unsigned char first = p[i];
        if (first < 0x80) {
            char c = (char)first;
            bf_write_all(1, &c, 1);
            i++;
            continue;
        }
        unsigned bytes = 0;
        if ((first & 0xE0) == 0xC0) bytes = 2;
        else if ((first & 0xF0) == 0xE0) bytes = 3;
        else if ((first & 0xF8) == 0xF0) bytes = 4;
        if (bytes && i + bytes <= len) {
            uint32_t cp = (uint32_t)(first & ((1U << (8 - bytes)) - 1));
            for (unsigned j = 1; j < bytes; j++) cp = (cp << 6) | (uint32_t)(p[i + j] & 0x3F);
            if (cp >= 0xE000u && cp <= 0xE0FFu) {
                unsigned char raw = (unsigned char)(cp - 0xE000u);
                bf_write_all(1, &raw, 1);
                i += bytes;
                continue;
            }
            bf_write_all(1, p + i, bytes);
            i += bytes;
            continue;
        }
        bf_write_all(1, p + i, 1);
        i++;
    }
}

/* ---- NVIDIA NVML GPU info (driverSpecific / temp) ---- */
typedef struct { unsigned long long total; unsigned long long free; unsigned long long used; } bf_nvml_memory_t;
typedef struct { unsigned int gpu; unsigned int memory; } bf_nvml_util_t;
int bf_nvidia_gpu_info(int index, char *out, unsigned long cap) {
    if (!out || cap == 0 || index < 0) return 0;
    out[0] = 0;
    void *h = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!h) h = dlopen("libnvidia-ml.so", RTLD_LAZY | RTLD_LOCAL);
    if (!h) return 0;
    int (*p_init)(void) = (int (*)(void))dlsym(h, "nvmlInit_v2");
    if (!p_init) p_init = (int (*)(void))dlsym(h, "nvmlInit");
    int (*p_handle)(unsigned, void **) = (int (*)(unsigned, void **))dlsym(h, "nvmlDeviceGetHandleByIndex_v2");
    if (!p_handle) p_handle = (int (*)(unsigned, void **))dlsym(h, "nvmlDeviceGetHandleByIndex");
    int (*p_temp)(void *, unsigned, unsigned *) = (int (*)(void *, unsigned, unsigned *))dlsym(h, "nvmlDeviceGetTemperature");
    int (*p_mem)(void *, bf_nvml_memory_t *) = (int (*)(void *, bf_nvml_memory_t *))dlsym(h, "nvmlDeviceGetMemoryInfo");
    int (*p_cores)(void *, unsigned *) = (int (*)(void *, unsigned *))dlsym(h, "nvmlDeviceGetNumGpuCores");
    int (*p_util)(void *, bf_nvml_util_t *) = (int (*)(void *, bf_nvml_util_t *))dlsym(h, "nvmlDeviceGetUtilizationRates");
    int (*p_maxclk)(void *, unsigned, unsigned *) = (int (*)(void *, unsigned, unsigned *))dlsym(h, "nvmlDeviceGetMaxClockInfo");
    int (*p_clk)(void *, unsigned, unsigned *) = (int (*)(void *, unsigned, unsigned *))dlsym(h, "nvmlDeviceGetClockInfo");
    int (*p_index)(void *, unsigned *) = (int (*)(void *, unsigned *))dlsym(h, "nvmlDeviceGetIndex");
    int (*p_maxgen)(void *, unsigned *) = (int (*)(void *, unsigned *))dlsym(h, "nvmlDeviceGetMaxPcieLinkGeneration");
    int (*p_maxlanes)(void *, unsigned *) = (int (*)(void *, unsigned *))dlsym(h, "nvmlDeviceGetMaxPcieLinkWidth");
    int (*p_curgen)(void *, unsigned *) = (int (*)(void *, unsigned *))dlsym(h, "nvmlDeviceGetCurrPcieLinkGeneration");
    int (*p_curlanes)(void *, unsigned *) = (int (*)(void *, unsigned *))dlsym(h, "nvmlDeviceGetCurrPcieLinkWidth");
    if (!p_init || !p_handle) { dlclose(h); return 0; }
    if (p_init() != 0) { dlclose(h); return 0; }
    void *dev = NULL;
    if (p_handle((unsigned)index, &dev) != 0 || !dev) { dlclose(h); return 0; }
    unsigned temp = 0, cores = 0, freq = 0, cur = 0;
    unsigned gpu_index = 0, maxgen = 0, maxlanes = 0, curgen = 0, curlanes = 0;
    bf_nvml_memory_t mem = {0,0,0};
    bf_nvml_util_t util = {0,0};
    if (p_temp) p_temp(dev, 0, &temp);
    int (*p_mem2)(void *, void *) = (int (*)(void *, void *))dlsym(h, "nvmlDeviceGetMemoryInfo_v2");
    if (p_mem2) {
        struct { unsigned int version; unsigned long long total, reserved, free, used; } m2;
        memset(&m2, 0, sizeof(m2));
        m2.version = (unsigned int)(sizeof(m2) | (2U << 24U));
        if (p_mem2(dev, &m2) == 0) {
            mem.total = m2.used + m2.free;
            mem.free = m2.free;
            mem.used = m2.used;
        } else if (p_mem) p_mem(dev, &mem);
    } else if (p_mem) p_mem(dev, &mem);
    if (p_cores) p_cores(dev, &cores);
    if (p_util) p_util(dev, &util);
    if (p_maxclk) p_maxclk(dev, 1, &freq);
    if (freq == 0 && p_clk) p_clk(dev, 1, &cur), freq = cur;
    if (p_index) p_index(dev, &gpu_index);
    if (p_maxgen) p_maxgen(dev, &maxgen);
    if (p_maxlanes) p_maxlanes(dev, &maxlanes);
    if (p_curgen) p_curgen(dev, &curgen);
    if (p_curlanes) p_curlanes(dev, &curlanes);
    snprintf(out, cap, "%u %llu %llu %u %u %u %u %u %u %u %u", temp,
             (unsigned long long)mem.total, (unsigned long long)mem.used,
             cores, util.gpu, freq, gpu_index, maxgen, maxlanes, curgen, curlanes);
    dlclose(h);
    return 1;
}


int bf_format_freq(unsigned int mhz, int ndigits, int space, char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    if (mhz == 0) { out[0] = 0; return 0; }
    if (ndigits < 0) {
        snprintf(out, cap, "%u%sMHz", mhz, space ? " " : "");
        return 1;
    }
    snprintf(out, cap, "%.*f%sGHz", ndigits, (double)mhz / 1000.0, space ? " " : "");
    return 1;
}

/* ---- OpenGL / GLX / EGL detection parity ---- */
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <X11/Xlib.h>
#include <GL/gl.h>
#include <GL/glx.h>

#ifndef GL_SHADING_LANGUAGE_VERSION
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#endif

static void *bf_dl_first(const char *a, const char *b) {
    void *h = dlopen(a, RTLD_LAZY | RTLD_LOCAL);
    if (!h && b) h = dlopen(b, RTLD_LAZY | RTLD_LOCAL);
    return h;
}

static int bf_opengl_emit_err(char *out, unsigned long cap, const char *msg) {
    if (!out || cap == 0) return 0;
    snprintf(out, cap, "E\t%s", msg ? msg : "");
    return 1;
}

static int bf_opengl_emit_ok(char *out, unsigned long cap, const char *ver, const char *rend, const char *vend, const char *slv, const char *lib) {
    if (!out || cap == 0) return 0;
    snprintf(out, cap, "O\t%s\t%s\t%s\t%s\t%s",
             ver ? ver : "", rend ? rend : "", vend ? vend : "", slv ? slv : "", lib ? lib : "");
    return 1;
}

typedef const GLubyte *(*bf_glgetstring_fn)(GLenum);
typedef EGLDisplay (*bf_egl_getdisplay_fn)(EGLNativeDisplayType);
typedef EGLDisplay (*bf_egl_getplatformdisplay_fn)(EGLenum, void *, const EGLint *);
typedef EGLBoolean (*bf_egl_initialize_fn)(EGLDisplay, EGLint *, EGLint *);
typedef EGLBoolean (*bf_egl_bindapi_fn)(EGLenum);
typedef EGLBoolean (*bf_egl_getconfigs_fn)(EGLDisplay, EGLConfig *, EGLint, EGLint *);
typedef EGLSurface (*bf_egl_createpbuffer_fn)(EGLDisplay, EGLConfig, const EGLint *);
typedef EGLContext (*bf_egl_createcontext_fn)(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
typedef EGLBoolean (*bf_egl_makecurrent_fn)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
typedef EGLBoolean (*bf_egl_destroycontext_fn)(EGLDisplay, EGLContext);
typedef EGLBoolean (*bf_egl_destroysurface_fn)(EGLDisplay, EGLSurface);
typedef EGLBoolean (*bf_egl_terminate_fn)(EGLDisplay);
typedef const char *(*bf_egl_querystring_fn)(EGLDisplay, EGLint);
typedef void *(*bf_egl_getproc_fn)(const char *);

static int bf_detect_opengl_egl(char *out, unsigned long cap) {
    void *h = bf_dl_first("libEGL.so", "libEGL.so.1");
    if (!h) return bf_opengl_emit_err(out, cap, "dlopen(libEGL.so) failed");
    bf_egl_getproc_fn p_getproc = (bf_egl_getproc_fn)dlsym(h, "eglGetProcAddress");
    bf_egl_querystring_fn p_query = (bf_egl_querystring_fn)dlsym(h, "eglQueryString");
    bf_egl_initialize_fn p_init = (bf_egl_initialize_fn)dlsym(h, "eglInitialize");
    bf_egl_bindapi_fn p_bind = (bf_egl_bindapi_fn)dlsym(h, "eglBindAPI");
    bf_egl_getconfigs_fn p_configs = (bf_egl_getconfigs_fn)dlsym(h, "eglGetConfigs");
    bf_egl_createpbuffer_fn p_pbuf = (bf_egl_createpbuffer_fn)dlsym(h, "eglCreatePbufferSurface");
    bf_egl_createcontext_fn p_ctx = (bf_egl_createcontext_fn)dlsym(h, "eglCreateContext");
    bf_egl_makecurrent_fn p_make = (bf_egl_makecurrent_fn)dlsym(h, "eglMakeCurrent");
    bf_egl_destroycontext_fn p_dctx = (bf_egl_destroycontext_fn)dlsym(h, "eglDestroyContext");
    bf_egl_destroysurface_fn p_dsurf = (bf_egl_destroysurface_fn)dlsym(h, "eglDestroySurface");
    bf_egl_terminate_fn p_term = (bf_egl_terminate_fn)dlsym(h, "eglTerminate");
    bf_egl_getdisplay_fn p_getdisplay = (bf_egl_getdisplay_fn)dlsym(h, "eglGetDisplay");
    if (!p_getproc) { dlclose(h); return bf_opengl_emit_err(out, cap, "dlsym eglGetProcAddress failed"); }
    if (!p_query || !p_init || !p_bind || !p_configs || !p_pbuf || !p_ctx || !p_make || !p_dctx || !p_dsurf || !p_term || !p_getdisplay) {
        dlclose(h); return bf_opengl_emit_err(out, cap, "dlsym egl symbol failed");
    }
    bf_glgetstring_fn p_glget = (bf_glgetstring_fn)p_getproc("glGetString");
    if (!p_glget) { dlclose(h); return bf_opengl_emit_err(out, cap, "eglGetProcAddress(glGetString) returned nullptr"); }
    EGLDisplay display = EGL_NO_DISPLAY;
    bf_egl_getplatformdisplay_fn p_platform = (bf_egl_getplatformdisplay_fn)p_getproc("eglGetPlatformDisplay");
    if (!p_platform) p_platform = (bf_egl_getplatformdisplay_fn)p_getproc("eglGetPlatformDisplayEXT");
    if (p_platform) display = p_platform(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL);
    if (display == EGL_NO_DISPLAY) {
        display = p_getdisplay(EGL_DEFAULT_DISPLAY);
        if (display == EGL_NO_DISPLAY) { dlclose(h); return bf_opengl_emit_err(out, cap, "eglGetDisplay returned EGL_NO_DISPLAY"); }
    }
    EGLint major = 0, minor = 0;
    if (p_init(display, &major, &minor) != EGL_TRUE) { dlclose(h); return bf_opengl_emit_err(out, cap, "eglInitialize returned EGL_FALSE"); }
    EGLBoolean bound = p_bind(EGL_OPENGL_API);
    int gles = (bound != EGL_TRUE);
    EGLConfig config = NULL;
    EGLint config_count = 0;
    p_configs(display, &config, 1, &config_count);
    if (config_count == 0) { p_term(display); dlclose(h); return bf_opengl_emit_err(out, cap, "eglGetConfigs returned 0 configs"); }
    EGLint pb_attr[] = { EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE };
    EGLSurface surface = p_pbuf(display, config, pb_attr);
    if (surface == EGL_NO_SURFACE) { p_term(display); dlclose(h); return bf_opengl_emit_err(out, cap, "eglCreatePbufferSurface returned EGL_NO_SURFACE"); }
    EGLint ctx_attr_gl[] = { EGL_CONTEXT_CLIENT_VERSION, gles ? 2 : 1, EGL_NONE };
    EGLContext ctx = p_ctx(display, config, EGL_NO_CONTEXT, ctx_attr_gl);
    if (ctx == EGL_NO_CONTEXT && gles) {
        EGLint ctx_attr_none[] = { EGL_NONE };
        ctx = p_ctx(display, config, EGL_NO_CONTEXT, ctx_attr_none);
    }
    if (ctx == EGL_NO_CONTEXT) { p_dsurf(display, surface); p_term(display); dlclose(h); return bf_opengl_emit_err(out, cap, "eglCreateContext returned EGL_NO_CONTEXT"); }
    if (p_make(display, surface, surface, ctx) != EGL_TRUE) {
        p_dctx(display, ctx); p_dsurf(display, surface); p_term(display); dlclose(h);
        return bf_opengl_emit_err(out, cap, "eglMakeCurrent returned EGL_FALSE");
    }
    const char *ver = (const char *)p_glget(GL_VERSION);
    const char *rend = (const char *)p_glget(GL_RENDERER);
    const char *vend = (const char *)p_glget(GL_VENDOR);
    const char *slv = (const char *)p_glget(GL_SHADING_LANGUAGE_VERSION);
    const char *egl_ver = p_query(display, EGL_VERSION);
    char lib[128];
    snprintf(lib, sizeof(lib), "EGL %s", egl_ver ? egl_ver : "");
    int ok = bf_opengl_emit_ok(out, cap, ver, rend, vend, slv, lib);
    p_make(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    p_dctx(display, ctx);
    p_dsurf(display, surface);
    p_term(display);
    dlclose(h);
    return ok;
}

typedef Display *(*bf_xopendisplay_fn)(const char *);
typedef int (*bf_xdefaultscreen_fn)(Display *);
typedef Window (*bf_xrootwindow_fn)(Display *, int);
typedef Pixmap (*bf_xcreatepixmap_fn)(Display *, Drawable, unsigned int, unsigned int, unsigned int);
typedef int (*bf_xfreepixmap_fn)(Display *, Pixmap);
typedef int (*bf_xclosedisplay_fn)(Display *);
typedef int (*bf_xfree_fn)(void *);
typedef XVisualInfo *(*bf_glxchoosevisual_fn)(Display *, int, int *);
typedef GLXPixmap (*bf_glxcreateglxpixmap_fn)(Display *, XVisualInfo *, Pixmap);
typedef GLXContext (*bf_glxcreatecontext_fn)(Display *, XVisualInfo *, GLXContext, Bool);
typedef Bool (*bf_glxmakecurrent_fn)(Display *, GLXDrawable, GLXContext);
typedef void (*bf_glxdestroycontext_fn)(Display *, GLXContext);
typedef void (*bf_glxdestroyglxpixmap_fn)(Display *, GLXPixmap);
typedef Bool (*bf_glxqueryversion_fn)(Display *, int *, int *);
typedef void (*(*bf_glxgetprocaddress_fn)(const GLubyte *))(void);

static int bf_detect_opengl_glx(char *out, unsigned long cap) {
    void *h = bf_dl_first("libGLX.so", "libGLX.so.0");
    if (!h) return bf_opengl_emit_err(out, cap, "dlopen(libGLX.so) failed");
    void *hx = bf_dl_first("libX11.so.6", "libX11.so");
    bf_glxgetprocaddress_fn p_getproc = (bf_glxgetprocaddress_fn)dlsym(h, "glXGetProcAddress");
    if (!p_getproc) p_getproc = (bf_glxgetprocaddress_fn)dlsym(h, "glXGetProcAddressARB");
    bf_glxqueryversion_fn p_qver = (bf_glxqueryversion_fn)dlsym(h, "glXQueryVersion");
    bf_glxchoosevisual_fn p_choose = (bf_glxchoosevisual_fn)dlsym(h, "glXChooseVisual");
    bf_glxcreateglxpixmap_fn p_cglxpix = (bf_glxcreateglxpixmap_fn)dlsym(h, "glXCreateGLXPixmap");
    bf_glxcreatecontext_fn p_cctx = (bf_glxcreatecontext_fn)dlsym(h, "glXCreateContext");
    bf_glxmakecurrent_fn p_make = (bf_glxmakecurrent_fn)dlsym(h, "glXMakeCurrent");
    bf_glxdestroycontext_fn p_dctx = (bf_glxdestroycontext_fn)dlsym(h, "glXDestroyContext");
    bf_glxdestroyglxpixmap_fn p_dglxpix = (bf_glxdestroyglxpixmap_fn)dlsym(h, "glXDestroyGLXPixmap");
    bf_xopendisplay_fn p_open = (bf_xopendisplay_fn)dlsym(h, "XOpenDisplay");
    bf_xdefaultscreen_fn p_defscreen = (bf_xdefaultscreen_fn)dlsym(h, "XDefaultScreen");
    bf_xrootwindow_fn p_root = (bf_xrootwindow_fn)dlsym(h, "XRootWindow");
    bf_xcreatepixmap_fn p_createpix = (bf_xcreatepixmap_fn)dlsym(h, "XCreatePixmap");
    bf_xfreepixmap_fn p_freepix = (bf_xfreepixmap_fn)dlsym(h, "XFreePixmap");
    bf_xclosedisplay_fn p_close = (bf_xclosedisplay_fn)dlsym(h, "XCloseDisplay");
    bf_xfree_fn p_xfree = (bf_xfree_fn)dlsym(h, "XFree");
    if (!p_open && hx) {
        p_open = (bf_xopendisplay_fn)dlsym(hx, "XOpenDisplay");
        p_defscreen = (bf_xdefaultscreen_fn)dlsym(hx, "XDefaultScreen");
        p_root = (bf_xrootwindow_fn)dlsym(hx, "XRootWindow");
        p_createpix = (bf_xcreatepixmap_fn)dlsym(hx, "XCreatePixmap");
        p_freepix = (bf_xfreepixmap_fn)dlsym(hx, "XFreePixmap");
        p_close = (bf_xclosedisplay_fn)dlsym(hx, "XCloseDisplay");
        p_xfree = (bf_xfree_fn)dlsym(hx, "XFree");
    }
    if (!p_getproc || !p_qver || !p_choose || !p_cglxpix || !p_cctx || !p_make || !p_dctx || !p_dglxpix || !p_open || !p_defscreen || !p_root || !p_createpix || !p_freepix || !p_close || !p_xfree) {
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "dlsym glx symbol failed");
    }
    bf_glgetstring_fn p_glget = (bf_glgetstring_fn)p_getproc((const GLubyte *)"glGetString");
    if (!p_glget) {
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "glXGetProcAddress(glGetString) returned nullptr");
    }
    Display *display = p_open(NULL);
    if (!display) {
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "XOpenDisplay returned nullptr");
    }
    int screen = p_defscreen(display);
    Window root = p_root(display, screen);
    int attrs[] = { None };
    XVisualInfo *vi = p_choose(display, screen, attrs);
    if (!vi) {
        p_close(display);
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "glXChooseVisual returned nullptr");
    }
    Pixmap pix = p_createpix(display, root, 1, 1, (unsigned int)vi->depth);
    if (pix == None) {
        p_xfree(vi); p_close(display);
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "XCreatePixmap returned None");
    }
    GLXPixmap glxpix = p_cglxpix(display, vi, pix);
    if (glxpix == None) {
        p_freepix(display, pix); p_xfree(vi); p_close(display);
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "glXCreateGLXPixmap returned None");
    }
    GLXContext ctx = p_cctx(display, vi, NULL, True);
    if (!ctx) {
        p_dglxpix(display, glxpix); p_freepix(display, pix); p_xfree(vi); p_close(display);
        if (hx) dlclose(hx);
        dlclose(h);
        return bf_opengl_emit_err(out, cap, "glXCreateContext returned nullptr");
    }
    int rc = 0;
    int err = 0;
    if (p_make(display, glxpix, ctx) != True) {
        err = 1;
        rc = bf_opengl_emit_err(out, cap, "glXMakeCurrent returned False");
    } else {
        const char *ver = (const char *)p_glget(GL_VERSION);
        const char *rend = (const char *)p_glget(GL_RENDERER);
        const char *vend = (const char *)p_glget(GL_VENDOR);
        const char *slv = (const char *)p_glget(GL_SHADING_LANGUAGE_VERSION);
        int maj = 0, min = 0;
        char lib[64];
        if (p_qver(display, &maj, &min)) snprintf(lib, sizeof(lib), "GLX %d.%d", maj, min);
        else snprintf(lib, sizeof(lib), "GLX");
        rc = bf_opengl_emit_ok(out, cap, ver, rend, vend, slv, lib);
    }
    (void)err;
    p_dctx(display, ctx);
    p_dglxpix(display, glxpix);
    p_freepix(display, pix);
    p_xfree(vi);
    p_close(display);
    if (hx) dlclose(hx);
    dlclose(h);
    return rc;
}

static int bf_suppress_fd2(void) {
    int saved = dup(2);
    int devnull = open("/dev/null", O_WRONLY | O_CLOEXEC);
    if (saved >= 0 && devnull >= 0) dup2(devnull, 2);
    if (devnull >= 0) close(devnull);
    return saved;
}
static void bf_restore_fd2(int saved) {
    if (saved >= 0) { dup2(saved, 2); close(saved); }
}

int bf_opengl_info(const char *library, char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    const char *lib = library ? library : "auto";
    int saved = bf_suppress_fd2();
    int r = 0;
    if (strcmp(lib, "egl") == 0) r = bf_detect_opengl_egl(out, cap);
    else if (strcmp(lib, "glx") == 0) r = bf_detect_opengl_glx(out, cap);
    else {
        char tmp[4096];
        tmp[0] = 0;
        r = bf_detect_opengl_egl(tmp, sizeof(tmp));
        if (tmp[0] == 'O') snprintf(out, cap, "%s", tmp);
        else r = bf_detect_opengl_glx(out, cap);
    }
    bf_restore_fd2(saved);
    return r;
}

static int bf_egl_normalize_vendor(const char *name, char *out, size_t cap) {
    if (name && strstr(name, "Apple")) { snprintf(out, cap, "Apple"); return 1; }
    if (name && strstr(name, "Intel")) { snprintf(out, cap, "Intel"); return 1; }
    if (name && (strstr(name, "AMD") || strstr(name, "ATI"))) { snprintf(out, cap, "AMD"); return 1; }
    if (name && strstr(name, "NVIDIA")) { snprintf(out, cap, "NVIDIA"); return 1; }
    if (name && strstr(name, "MTT")) { snprintf(out, cap, "Moore Threads"); return 1; }
    return 0;
}

int bf_egl_ext_info(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    int saved = bf_suppress_fd2();
    void *h = bf_dl_first("libEGL.so", "libEGL.so.1");
    if (!h) { bf_restore_fd2(saved); return 0; }
    bf_egl_getproc_fn p_getproc = (bf_egl_getproc_fn)dlsym(h, "eglGetProcAddress");
    if (!p_getproc) { dlclose(h); bf_restore_fd2(saved); return 0; }
    PFNEGLQUERYDEVICESEXTPROC p_devices = (PFNEGLQUERYDEVICESEXTPROC)p_getproc("eglQueryDevicesEXT");
    PFNEGLQUERYDEVICESTRINGEXTPROC p_devstr = (PFNEGLQUERYDEVICESTRINGEXTPROC)p_getproc("eglQueryDeviceStringEXT");
    PFNEGLQUERYDEVICEBINARYEXTPROC p_devbin = (PFNEGLQUERYDEVICEBINARYEXTPROC)p_getproc("eglQueryDeviceBinaryEXT");
    if (!p_devices || !p_devstr || !p_devbin) { dlclose(h); bf_restore_fd2(saved); return 0; }
    EGLDeviceEXT devices[16];
    EGLint num = 0;
    size_t used = 0;
    if (p_devices(16, devices, &num) == EGL_TRUE) {
        for (EGLint i = 0; i < num; i++) {
            if (devices[i] == EGL_NO_DEVICE_EXT) continue;
            const char *exts = p_devstr(devices[i], EGL_EXTENSIONS);
            if (exts && strstr(exts, "EGL_MESA_device_software")) continue;
            const char *name = p_devstr(devices[i], EGL_RENDERER_EXT);
            if (!name) continue;
            const char *driver = p_devstr(devices[i], EGL_DRIVER_NAME_EXT);
            uint64_t device_id = 0;
            p_devbin(devices[i], EGL_DEVICE_UUID_EXT, sizeof(device_id), &device_id, NULL);
            char vendor[128] = "";
            if (!bf_egl_normalize_vendor(name, vendor, sizeof(vendor))) {
                const char *v = p_devstr(devices[i], EGL_VENDOR);
                snprintf(vendor, sizeof(vendor), "%s", v ? v : "");
            }
            int n = snprintf(out + used, cap - used, "%s\t%s\t%s\t%llu\n",
                             name, driver ? driver : "", vendor, (unsigned long long)device_id);
            if (n > 0 && used + (size_t)n < cap) used += (size_t)n; else break;
        }
    }
    dlclose(h);
    bf_restore_fd2(saved);
    return used > 0 ? 1 : 0;
}

/* ---- Vulkan video codec detection ---- */
typedef struct {
    uint32_t sType;
    const void *pNext;
    const char *pApplicationName;
    uint32_t applicationVersion;
    const char *pEngineName;
    uint32_t engineVersion;
    uint32_t apiVersion;
} bf_vk_appinfo;

typedef struct {
    uint32_t sType;
    const void *pNext;
    uint32_t flags;
    const bf_vk_appinfo *pApplicationInfo;
    uint32_t enabledLayerCount;
    const char *const *ppEnabledLayerNames;
    uint32_t enabledExtensionCount;
    const char *const *ppEnabledExtensionNames;
} bf_vk_instcreate;

typedef struct {
    uint32_t apiVersion;
    uint32_t driverVersion;
    uint32_t vendorID;
    uint32_t deviceID;
    uint32_t deviceType;
    char deviceName[256];
    unsigned char rest[1536];
} bf_vk_props;

typedef struct {
    char extensionName[256];
    uint32_t specVersion;
} bf_vk_extprops;

typedef struct {
    uint32_t width, height, depth;
} bf_vk_extent3d;

typedef struct {
    uint32_t queueFlags;
    uint32_t queueCount;
    uint32_t timestampValidBits;
    bf_vk_extent3d minImageTransferGranularity;
} bf_vk_qprops;

typedef struct {
    uint32_t sType;
    void *pNext;
    bf_vk_qprops queueFamilyProperties;
} bf_vk_qprops2;

typedef struct {
    uint32_t sType;
    void *pNext;
    uint32_t videoCodecOperations;
} bf_vk_qvideo;

int bf_codec_vulkan_info(int show_encoder, int show_decoder, char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    void *h = bf_dl_first("libvulkan.so", "libvulkan.so.1");
    if (!h) h = bf_dl_first("libvulkan.so.2", "libvulkan.so");
    if (!h) return 0;
    void *(*getproc)(void *, const char *) = (void *(*)(void *, const char *))dlsym(h, "vkGetInstanceProcAddr");
    if (!getproc) { dlclose(h); return 0; }
    int (*create_inst)(const bf_vk_instcreate *, const void *, void **) = (int (*)(const bf_vk_instcreate *, const void *, void **))dlsym(h, "vkCreateInstance");
    void (*destroy_inst)(void *, const void *) = (void (*)(void *, const void *))dlsym(h, "vkDestroyInstance");
    int (*enum_devs)(void *, uint32_t *, void **) = (int (*)(void *, uint32_t *, void **))dlsym(h, "vkEnumeratePhysicalDevices");
    int (*enum_exts)(void *, const char *, uint32_t *, bf_vk_extprops *) = (int (*)(void *, const char *, uint32_t *, bf_vk_extprops *))dlsym(h, "vkEnumerateDeviceExtensionProperties");
    if (!create_inst || !destroy_inst || !enum_devs || !enum_exts) { dlclose(h); return 0; }
    uint32_t api = 0x00400000u;
    int (*enum_ver)(uint32_t *) = (int (*)(uint32_t *))getproc(NULL, "vkEnumerateInstanceVersion");
    if (!enum_ver) enum_ver = (int (*)(uint32_t *))dlsym(h, "vkEnumerateInstanceVersion");
    if (enum_ver) { uint32_t det = 0; if (enum_ver(&det) == 0 && det) api = det; }
    bf_vk_appinfo app = { 0, NULL, "fastfetch", 0, "fastfetch-codec-vulkan", 0, api };
    bf_vk_instcreate ci = { 1, NULL, 0, &app, 0, NULL, 0, NULL };
    void *instance = NULL;
    if (create_inst(&ci, NULL, &instance) != 0 || !instance) { dlclose(h); return 0; }
    void (*get_props)(void *, bf_vk_props *) = (void (*)(void *, bf_vk_props *))getproc(instance, "vkGetPhysicalDeviceProperties");
    void (*get_qprops2)(void *, uint32_t *, bf_vk_qprops2 *) = (void (*)(void *, uint32_t *, bf_vk_qprops2 *))getproc(instance, "vkGetPhysicalDeviceQueueFamilyProperties2");
    if (!get_props || !get_qprops2) { destroy_inst(instance, NULL); dlclose(h); return 0; }
    uint32_t dev_count = 0;
    int r = enum_devs(instance, &dev_count, NULL);
    if (r != 0 || dev_count == 0) { destroy_inst(instance, NULL); dlclose(h); return 0; }
    void **devices = (void **)calloc(dev_count, sizeof(void *));
    r = enum_devs(instance, &dev_count, devices);
    if (r != 0) { free(devices); destroy_inst(instance, NULL); dlclose(h); return 0; }
    int saved = bf_suppress_fd2();
    size_t used = 0;
    for (uint32_t i = 0; i < dev_count; i++) {
        bf_vk_props props;
        memset(&props, 0, sizeof(props));
        get_props(devices[i], &props);
        uint32_t ext_count = 0;
        if (enum_exts(devices[i], NULL, &ext_count, NULL) != 0 || ext_count == 0) continue;
        bf_vk_extprops *exts = (bf_vk_extprops *)calloc(ext_count, sizeof(bf_vk_extprops));
        if (!exts) continue;
        if (enum_exts(devices[i], NULL, &ext_count, exts) != 0) { free(exts); continue; }
        int has_video_dec = 0, has_video_enc = 0, has_queue = 0;
        for (uint32_t e = 0; e < ext_count; e++) {
            if (strcmp(exts[e].extensionName, "VK_KHR_video_decode_queue") == 0) has_video_dec = 1;
            else if (strcmp(exts[e].extensionName, "VK_KHR_video_encode_queue") == 0) has_video_enc = 1;
            else if (strcmp(exts[e].extensionName, "VK_KHR_video_queue") == 0) has_queue = 1;
        }
        free(exts);
        (void)has_queue;
        bool want_dec = show_decoder && has_video_dec;
        bool want_enc = show_encoder && has_video_enc;
        if (!want_dec && !want_enc) continue;
        uint32_t q_count = 0;
        get_qprops2(devices[i], &q_count, NULL);
        if (q_count == 0) continue;
        bf_vk_qprops2 *qp = (bf_vk_qprops2 *)calloc(q_count, sizeof(bf_vk_qprops2));
        bf_vk_qvideo *qv = (bf_vk_qvideo *)calloc(q_count, sizeof(bf_vk_qvideo));
        if (!qp || !qv) { free(qp); free(qv); continue; }
        for (uint32_t q = 0; q < q_count; q++) {
            memset(&qv[q], 0, sizeof(qv[q]));
            qv[q].sType = 1000023012u;
            memset(&qp[q], 0, sizeof(qp[q]));
            qp[q].sType = 1000059005u;
            qp[q].pNext = &qv[q];
        }
        get_qprops2(devices[i], &q_count, qp);
        uint32_t decoders = 0, encoders = 0;
        for (uint32_t q = 0; q < q_count; q++) {
            uint32_t qf = qp[q].queueFamilyProperties.queueFlags;
            uint32_t ops = qv[q].videoCodecOperations;
            if (want_dec && (qf & 0x20u)) {
                if (ops & 0x1u) decoders |= 1u << 7;
                if (ops & 0x2u) decoders |= 1u << 12;
                if (ops & 0x4u) decoders |= 1u << 14;
                if (ops & 0x8u) decoders |= 1u << 13;
            };
            if (want_enc && (qf & 0x40u)) {
                if (ops & 0x10000u) encoders |= 1u << 7;
                if (ops & 0x20000u) encoders |= 1u << 12;
                if (ops & 0x40000u) encoders |= 1u << 14;
            }
        }
        free(qp); free(qv);
        if (!decoders && !encoders) continue;
        int n = snprintf(out + used, cap - used, "C\t%s\t%u\t%u\tVulkan Video\n", props.deviceName, encoders, decoders);
        if (n > 0 && used + (size_t)n < cap) used += (size_t)n; else break;
    }
    bf_restore_fd2(saved);
    free(devices);
    destroy_inst(instance, NULL);
    dlclose(h);
    return used > 0 ? 1 : 0;
}


/* ---- Lua support ---- */
static void *bf_lua_handle;
static lua_State *bf_lua_L;
static int bf_lua_inited;

static lua_State *(*p_luaL_newstate)(void);
static void (*p_luaL_openselectedlibs)(lua_State *, int, int);
static void (*p_luaL_checkany)(lua_State *, int);
static int (*p_luaL_loadbufferx)(lua_State *, const char *, size_t, const char *, const char *);
static const char *(*p_luaL_tolstring)(lua_State *, int, size_t *);
static int (*p_lua_pcallk)(lua_State *, int, int, int, lua_KContext, lua_KFunction);
static int (*p_lua_error)(lua_State *);
static void (*p_lua_createtable)(lua_State *, int, int);
static int (*p_lua_gettop)(lua_State *);
static void (*p_lua_settop)(lua_State *, int);
static int (*p_lua_type)(lua_State *, int);
static int (*p_lua_isinteger)(lua_State *, int);
static int (*p_lua_toboolean)(lua_State *, int);
static lua_Integer (*p_lua_tointegerx)(lua_State *, int, int *);
static lua_Number (*p_lua_tonumberx)(lua_State *, int, int *);
static const char *(*p_lua_tolstring)(lua_State *, int, size_t *);
static lua_Unsigned (*p_lua_rawlen)(lua_State *, int);
static int (*p_lua_rawgeti)(lua_State *, int, lua_Integer);
static int (*p_lua_next)(lua_State *, int);
static void (*p_lua_pushnil)(lua_State *);
static void (*p_lua_pushnumber)(lua_State *, lua_Number);
static void (*p_lua_pushinteger)(lua_State *, lua_Integer);
static const char *(*p_lua_pushlstring)(lua_State *, const char *, size_t);
static void (*p_lua_pushcclosure)(lua_State *, lua_CFunction, int);
static void (*p_lua_pushboolean)(lua_State *, int);
static void (*p_lua_pushvalue)(lua_State *, int);
static void (*p_lua_setfield)(lua_State *, int, const char *);
static void (*p_lua_setglobal)(lua_State *, const char *);
static void (*p_lua_seti)(lua_State *, int, lua_Integer);

static void bf_copy_out(char *out, unsigned long cap, const char *text) {
    if (cap == 0) return;
    if (!text) text = "";
    size_t n = strlen(text);
    if (n >= cap) n = (size_t)cap - 1;
    memcpy(out, text, n);
    out[n] = 0;
}

static int bf_lua_json_encode(lua_State *L);

static int bf_lua_load_state(const char **err_out) {
    if (bf_lua_inited) {
        if (!bf_lua_L) { *err_out = "Lua library is not available"; return 0; }
        return 1;
    }
    bf_lua_inited = 1;
    const char *names[] = {"liblua5.5.so", "liblua-5.5.so", "liblua5.5.so.5.5", "liblua.so.5.5", "liblua.so", NULL};
    for (int i = 0; names[i] && !bf_lua_handle; i++) bf_lua_handle = dlopen(names[i], RTLD_LAZY | RTLD_LOCAL);
    if (!bf_lua_handle) { *err_out = "Lua library is not available"; return 0; }
#define BFLUA_SYM(var, sym) do { *(void **)(&var) = dlsym(bf_lua_handle, sym); if (!var) { *err_out = "dlsym " sym " failed"; return 0; } } while (0)
    BFLUA_SYM(p_luaL_newstate, "luaL_newstate");
    BFLUA_SYM(p_luaL_openselectedlibs, "luaL_openselectedlibs");
    BFLUA_SYM(p_luaL_checkany, "luaL_checkany");
    BFLUA_SYM(p_luaL_loadbufferx, "luaL_loadbufferx");
    BFLUA_SYM(p_luaL_tolstring, "luaL_tolstring");
    BFLUA_SYM(p_lua_pcallk, "lua_pcallk");
    BFLUA_SYM(p_lua_error, "lua_error");
    BFLUA_SYM(p_lua_createtable, "lua_createtable");
    BFLUA_SYM(p_lua_gettop, "lua_gettop");
    BFLUA_SYM(p_lua_settop, "lua_settop");
    BFLUA_SYM(p_lua_type, "lua_type");
    BFLUA_SYM(p_lua_isinteger, "lua_isinteger");
    BFLUA_SYM(p_lua_toboolean, "lua_toboolean");
    BFLUA_SYM(p_lua_tointegerx, "lua_tointegerx");
    BFLUA_SYM(p_lua_tonumberx, "lua_tonumberx");
    BFLUA_SYM(p_lua_tolstring, "lua_tolstring");
    BFLUA_SYM(p_lua_rawlen, "lua_rawlen");
    BFLUA_SYM(p_lua_rawgeti, "lua_rawgeti");
    BFLUA_SYM(p_lua_next, "lua_next");
    BFLUA_SYM(p_lua_pushnil, "lua_pushnil");
    BFLUA_SYM(p_lua_pushnumber, "lua_pushnumber");
    BFLUA_SYM(p_lua_pushinteger, "lua_pushinteger");
    BFLUA_SYM(p_lua_pushlstring, "lua_pushlstring");
    BFLUA_SYM(p_lua_pushcclosure, "lua_pushcclosure");
    BFLUA_SYM(p_lua_pushboolean, "lua_pushboolean");
    BFLUA_SYM(p_lua_pushvalue, "lua_pushvalue");
    BFLUA_SYM(p_lua_setfield, "lua_setfield");
    BFLUA_SYM(p_lua_setglobal, "lua_setglobal");
    BFLUA_SYM(p_lua_seti, "lua_seti");
#undef BFLUA_SYM
    lua_State *L = p_luaL_newstate();
    if (!L) { *err_out = "luaL_newstate() failed"; return 0; }
    p_luaL_openselectedlibs(L, 417, 0);
    p_lua_pushcclosure(L, bf_lua_json_encode, 0);
    p_lua_setglobal(L, "json_encode");
    p_lua_settop(L, 0);
    bf_lua_L = L;
    return 1;
}

struct bf_sb { char *buf; size_t len, cap; };

static int bf_sb_reserve(struct bf_sb *sb, size_t extra) {
    if (sb->len + extra + 1 <= sb->cap) return 1;
    size_t nc = sb->cap ? sb->cap * 2 : 256;
    while (nc < sb->len + extra + 1) nc *= 2;
    char *nb = (char *)realloc(sb->buf, nc);
    if (!nb) return 0;
    sb->buf = nb; sb->cap = nc;
    return 1;
}

static int bf_sb_addn(struct bf_sb *sb, const char *s, size_t n) {
    if (!bf_sb_reserve(sb, n)) return 0;
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = 0;
    return 1;
}

static int bf_sb_adds(struct bf_sb *sb, const char *s) {
    return bf_sb_addn(sb, s, strlen(s));
}

static int bf_sb_indent(struct bf_sb *sb, int depth) {
    if (!bf_sb_adds(sb, "\n")) return 0;
    for (int i = 0; i < depth * 2; i++) if (!bf_sb_addn(sb, " ", 1)) return 0;
    return 1;
}

static int bf_json_number(struct bf_sb *sb, lua_Number num) {
    char tmp[64];
    double d = (double)num;
    if (d == 0.0) {
        snprintf(tmp, sizeof(tmp), signbit(d) ? "-0.0" : "0.0");
        return bf_sb_adds(sb, tmp);
    }
    char best[64] = {0};
    for (int p = 1; p <= 17; p++) {
        snprintf(tmp, sizeof(tmp), "%.*g", p, d);
        if (strtod(tmp, NULL) == d) { strcpy(best, tmp); break; }
    }
    if (!best[0]) snprintf(best, sizeof(best), "%.17g", d);
    /* yyjson uses plain decimals for moderate magnitudes and exponent otherwise */
    if (strchr(best, 'e') || strchr(best, 'E')) {
        char *ep = strchr(best, 'e');
        if (!ep) ep = strchr(best, 'E');
        int exp = atoi(ep + 1);
        if (exp >= -6 && exp <= 15) {
            snprintf(tmp, sizeof(tmp), "%.17f", d);
            char *dot = strchr(tmp, '.');
            if (dot) {
                char *end = tmp + strlen(tmp) - 1;
                while (end > dot && *end == '0') *end-- = 0;
                if (end == dot) end[1] = 0;
                /* integrate exponent into printed decimal more accurately if needed */
                if (exp < 0) {
                    /* fall back to exponent for tiny values */
                    goto use_exp;
                }
            }
            if (strchr(tmp, '.')) return bf_sb_adds(sb, tmp);
        }
        if (exp >= 0 && exp <= 20) {
            /* format as plain integer with .0 */
            char plain[512];
            snprintf(plain, sizeof(plain), "%.0f", d);
            /* verify round trip; if not, use exponent */
            if (strtod(plain, NULL) == d) {
                size_t plen = strlen(plain);
                char out[520];
                if (plen + 2 < sizeof(out)) {
                    memcpy(out, plain, plen);
                    out[plen] = '.'; out[plen + 1] = '0'; out[plen + 2] = 0;
                    return bf_sb_adds(sb, out);
                }
            }
        }
use_exp:
        /* normalize exponent: drop plus sign and leading zeros */
        char out[80]; size_t oi = 0;
        for (const char *p = best; *p && oi + 1 < sizeof(out); p++) {
            if (*p == 'e' || *p == 'E') {
                out[oi++] = 'e';
                const char *q = p + 1;
                int neg = 0;
                if (*q == '+') q++;
                else if (*q == '-') { neg = 1; q++; }
                while (*q == '0' && q[1]) q++;
                if (neg) out[oi++] = '-';
                while (*q && oi + 1 < sizeof(out)) out[oi++] = *q++;
                break;
            }
            out[oi++] = *p;
        }
        out[oi] = 0;
        return bf_sb_adds(sb, out);
    }
    if (!strchr(best, '.')) {
        size_t l = strlen(best);
        if (l + 2 < sizeof(best)) { best[l] = '.'; best[l+1] = '0'; best[l+2] = 0; }
    }
    return bf_sb_adds(sb, best);
}

static int bf_json_string(struct bf_sb *sb, const char *str, size_t len) {
    if (!bf_sb_adds(sb, "\"")) return 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)str[i];
        const char *esc = NULL;
        char ubuf[8];
        switch (c) {
            case '"': esc = "\\\""; break;
            case '\\': esc = "\\\\"; break;
            case '\b': esc = "\\b"; break;
            case '\f': esc = "\\f"; break;
            case '\n': esc = "\\n"; break;
            case '\r': esc = "\\r"; break;
            case '\t': esc = "\\t"; break;
            default:
                if (c < 0x20) { snprintf(ubuf, sizeof(ubuf), "\\u%04x", (unsigned)c); esc = ubuf; }
                break;
        }
        if (esc) { if (!bf_sb_adds(sb, esc)) return 0; }
        else { if (!bf_sb_addn(sb, (const char *)&str[i], 1)) return 0; }
    }
    return bf_sb_adds(sb, "\"");
}

static int bf_json_value(lua_State *L, int idx, struct bf_sb *sb, int pretty, int depth) {
    if (depth > 15) {
        p_lua_pushlstring(L, "yyjson: recursion depth exceeded; possible circular reference", strlen("yyjson: recursion depth exceeded; possible circular reference"));
        p_lua_error(L);
        return 0;
    }
    if (idx < 0) idx = p_lua_gettop(L) + idx + 1;
    int type = p_lua_type(L, idx);
    switch (type) {
        case LUA_TNIL: return bf_sb_adds(sb, "null");
        case LUA_TBOOLEAN: return bf_sb_adds(sb, p_lua_toboolean(L, idx) ? "true" : "false");
        case LUA_TNUMBER: {
            if (p_lua_isinteger(L, idx)) {
                char tmp[64];
                snprintf(tmp, sizeof(tmp), "%lld", (long long)p_lua_tointegerx(L, idx, NULL));
                return bf_sb_adds(sb, tmp);
            }
            return bf_json_number(sb, p_lua_tonumberx(L, idx, NULL));
        }
        case LUA_TSTRING: {
            size_t len = 0;
            const char *s = p_lua_tolstring(L, idx, &len);
            return bf_json_string(sb, s, len);
        }
        case LUA_TTABLE: {
            lua_Unsigned len = p_lua_rawlen(L, idx);
            int is_array = 1;
            if (len == 0) {
                p_lua_pushnil(L);
                is_array = 0;
                if (p_lua_next(L, idx) != 0) {
                    p_lua_settop(L, -3);
                }
            } else {
                p_lua_pushnil(L);
                while (p_lua_next(L, idx) != 0) {
                    if (p_lua_type(L, -2) != LUA_TNUMBER) {
                        is_array = 0;
                        p_lua_settop(L, -3);
                        break;
                    }
                    int isnum = 0;
                    lua_Integer k = p_lua_tointegerx(L, -2, &isnum);
                    if (!isnum || (lua_Unsigned)k > len) {
                        is_array = 0;
                        p_lua_settop(L, -3);
                        break;
                    }
                    p_lua_settop(L, -2);
                }
            }
            if (is_array) {
                if (len == 0) return bf_sb_adds(sb, "[]");
                if (!bf_sb_adds(sb, "[")) return 0;
                for (lua_Unsigned i = 1; i <= len; i++) {
                    if (i > 1) { if (!bf_sb_adds(sb, ",")) return 0; }
                    if (pretty) { if (!bf_sb_indent(sb, depth + 1)) return 0; }
                    p_lua_rawgeti(L, idx, (lua_Integer)i);
                    if (!bf_json_value(L, -1, sb, pretty, depth + 1)) return 0;
                    p_lua_settop(L, -2);
                }
                if (pretty) { if (!bf_sb_indent(sb, depth)) return 0; }
                return bf_sb_adds(sb, "]");
            } else {
                int count = 0;
                p_lua_pushnil(L);
                int first = 1;
                if (!bf_sb_adds(sb, "{")) return 0;
                while (p_lua_next(L, idx) != 0) {
                    if (!first) { if (!bf_sb_adds(sb, ",")) return 0; }
                    if (pretty) { if (!bf_sb_indent(sb, depth + 1)) return 0; }
                    size_t klen = 0;
                    const char *kstr = p_luaL_tolstring(L, -2, &klen);
                    char *kcopy = (char *)malloc(klen + 1);
                    if (!kcopy) return 0;
                    memcpy(kcopy, kstr, klen); kcopy[klen] = 0;
                    p_lua_settop(L, -2);
                    if (!bf_json_string(sb, kcopy, klen)) { free(kcopy); return 0; }
                    free(kcopy);
                    if (!bf_sb_adds(sb, pretty ? ": " : ":")) return 0;
                    if (!bf_json_value(L, -1, sb, pretty, depth + 1)) return 0;
                    p_lua_settop(L, -2);
                    first = 0;
                    count++;
                }
                if (count == 0) {
                    /* remove opening brace and write {} */
                    sb->len -= 1; sb->buf[sb->len] = 0;
                    return bf_sb_adds(sb, "{}");
                }
                if (pretty) { if (!bf_sb_indent(sb, depth)) return 0; }
                return bf_sb_adds(sb, "}");
            }
        }
        default: return bf_sb_adds(sb, "null");
    }
}

static int bf_lua_json_encode(lua_State *L) {
    p_luaL_checkany(L, 1);
    int pretty = 0;
    if (p_lua_type(L, 2) == LUA_TBOOLEAN) pretty = p_lua_toboolean(L, 2);
    struct bf_sb sb = {0};
    if (!bf_json_value(L, 1, &sb, pretty, 0)) {
        free(sb.buf);
        p_lua_pushlstring(L, "yyjson: encoding failed", strlen("yyjson: encoding failed"));
        return p_lua_error(L);
    }
    p_lua_pushlstring(L, sb.buf ? sb.buf : "", sb.len);
    free(sb.buf);
    return 1;
}

/* pending format args */
static char **bf_lua_arg_names;
static char **bf_lua_arg_values;
static size_t bf_lua_arg_count, bf_lua_arg_cap;

void bf_lua_clear_args(void) {
    for (size_t i = 0; i < bf_lua_arg_count; i++) {
        free(bf_lua_arg_names[i]);
        free(bf_lua_arg_values[i]);
    }
    bf_lua_arg_count = 0;
}

void bf_lua_add_arg(const char *name, const char *value) {
    if (bf_lua_arg_count == bf_lua_arg_cap) {
        size_t nc = bf_lua_arg_cap ? bf_lua_arg_cap * 2 : 16;
        char **nn = (char **)realloc(bf_lua_arg_names, nc * sizeof(char *));
        char **nv = (char **)realloc(bf_lua_arg_values, nc * sizeof(char *));
        if (!nn || !nv) { free(nn); free(nv); return; }
        bf_lua_arg_names = nn; bf_lua_arg_values = nv; bf_lua_arg_cap = nc;
    }
    /* normalize name: -x -> X */
    size_t nlen = strlen(name);
    char *norm = (char *)malloc(nlen + 1);
    if (!norm) return;
    size_t oi = 0; int upper = 0;
    for (size_t i = 0; i < nlen; i++) {
        unsigned char c = (unsigned char)name[i];
        if (c == '-') { upper = 1; }
        else if (upper) { norm[oi++] = (char)toupper(c); upper = 0; }
        else norm[oi++] = (char)c;
    }
    norm[oi] = 0;
    bf_lua_arg_names[bf_lua_arg_count] = norm;
    bf_lua_arg_values[bf_lua_arg_count] = strdup(value ? value : "");
    bf_lua_arg_count++;
}

static const char *bf_lua_strip_error(const char *err) {
    if (!err) return NULL;
    for (const char *colon = strchr(err, ':'); colon; colon = strchr(colon + 1, ':')) {
        const char *line = colon + 1;
        while (*line >= '0' && *line <= '9') ++line;
        if (line > colon + 1 && line[0] == ':' && line[1] == ' ') return line + 2;
    }
    return err;
}

int bf_lua_preload(const char *script, char *out, unsigned long cap) {
    if (cap) out[0] = 0;
    const char *err = NULL;
    if (!bf_lua_load_state(&err)) { bf_copy_out(out, cap, err); return 1; }
    lua_State *L = bf_lua_L;
    p_lua_settop(L, 0);
    if (p_luaL_loadbufferx(L, script, strlen(script), "@general.preload.lua", NULL) != LUA_OK ||
        p_lua_pcallk(L, 0, 0, 0, 0, NULL) != LUA_OK) {
        const char *msg = p_lua_tolstring(L, -1, NULL);
        bf_copy_out(out, cap, msg ? msg : "the script raised an error that is not a string");
        p_lua_settop(L, 0);
        return 1;
    }
    p_lua_settop(L, 0);
    return 0;
}

int bf_lua_render(const char *script, char *out, unsigned long cap) {
    if (cap) out[0] = 0;
    const char *err = NULL;
    if (!bf_lua_load_state(&err)) {
        char msg[256]; snprintf(msg, sizeof(msg), "Lua init error: %s", err);
        bf_copy_out(out, cap, msg);
        return 1;
    }
    lua_State *L = bf_lua_L;
    p_lua_settop(L, 0);
    if (p_luaL_loadbufferx(L, script, strlen(script), "", NULL) != LUA_OK) {
        const char *e = bf_lua_strip_error(p_lua_tolstring(L, -1, NULL));
        char msg[1024]; snprintf(msg, sizeof(msg), "Lua load error: %s", e ? e : "unknown");
        bf_copy_out(out, cap, msg);
        p_lua_settop(L, 0);
        return 1;
    }
    p_lua_createtable(L, 0, 0);
    for (size_t i = 0; i < bf_lua_arg_count; i++) {
        p_lua_pushlstring(L, bf_lua_arg_values[i], strlen(bf_lua_arg_values[i]));
        p_lua_setfield(L, -2, bf_lua_arg_names[i]);
    }
    if (p_lua_pcallk(L, 1, LUA_MULTRET, 0, 0, NULL) != LUA_OK) {
        const char *e = bf_lua_strip_error(p_lua_tolstring(L, -1, NULL));
        char msg[1024]; snprintf(msg, sizeof(msg), "Lua runtime error: %s", e ? e : "unknown");
        bf_copy_out(out, cap, msg);
        p_lua_settop(L, 0);
        return 1;
    }
    int nresults = p_lua_gettop(L);
    if (nresults == 0) {
        bf_copy_out(out, cap, "Lua result error: no result");
        p_lua_settop(L, 0);
        return 1;
    }
    const char *res = p_lua_tolstring(L, 1, NULL);
    if (res) {
        bf_copy_out(out, cap, res);
    } else {
        p_luaL_tolstring(L, 1, NULL);
        const char *sval = p_lua_tolstring(L, -1, NULL);
        bf_copy_out(out, cap, sval ? sval : "");
    }
    p_lua_settop(L, 0);
    return 0;
}


/* ---- JSON syntax validation via libyyjson ---- */
typedef struct bf_yyjson_read_err {
    int code;
    const char *msg;
    size_t pos;
} bf_yyjson_read_err;

int bf_json_validate(const char *text, unsigned long len, int flags, char *out, unsigned long cap) {
    if (cap) out[0] = 0;
    static void *h = NULL;
    static void *(*p_read_opts)(char *, size_t, int, const void *, bf_yyjson_read_err *) = NULL;
    static int (*p_locate)(const char *, size_t, size_t, size_t *, size_t *, size_t *) = NULL;
    if (!h) {
        h = dlopen("libyyjson.so.0", RTLD_LAZY | RTLD_LOCAL);
        if (!h) h = dlopen("libyyjson.so", RTLD_LAZY | RTLD_LOCAL);
        if (!h) return 0;
        *(void **)(&p_read_opts) = dlsym(h, "yyjson_read_opts");
        *(void **)(&p_locate) = dlsym(h, "yyjson_locate_pos");
        if (!p_read_opts || !p_locate) { h = NULL; return 0; }
    }
    bf_yyjson_read_err err;
    memset(&err, 0, sizeof(err));
    void *doc = p_read_opts((char *)text, (size_t)len, flags, NULL, &err);
    if (doc) return 0;
    size_t row = 0, col = 0;
    if (len > 0) {
        if (!p_locate(text, (size_t)len, err.pos, &row, &col, NULL)) col = err.pos;
    }
    snprintf(out, cap, "%zu\t%zu\t%zu\t%s", row, col, err.pos, err.msg ? err.msg : "unknown error");
    return 1;
}

int bf_file_utf16_bom(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char b[2] = {0, 0};
    size_t n = fread(b, 1, 2, f);
    fclose(f);
    if (n == 2 && ((b[0] == 0xFF && b[1] == 0xFE) || (b[0] == 0xFE && b[1] == 0xFF))) return 1;
    return 0;
}


static int bf_ds_is_de(const char *name) {
    return strcasecmp(name, "gnome-shell") == 0 || strcasecmp(name, "gnome-session-binary") == 0 ||
           strcasecmp(name, "plasmashell") == 0 || strcasecmp(name, "xfce4-session") == 0 ||
           strcasecmp(name, "cinnamon") == 0 || strcasecmp(name, "mate-session") == 0;
}

static int bf_ds_is_wm(const char *name) {
    char low[256];
    size_t n = strlen(name);
    if (n >= sizeof(low)) n = sizeof(low) - 1;
    for (size_t i = 0; i < n; i++) low[i] = (char)tolower((unsigned char)name[i]);
    low[n] = 0;
    if (strcmp(low, "kwin") == 0 || strncmp(low, "kwin_", 5) == 0) return 1;
    size_t l = strlen(low);
    if (l >= 11 && strcmp(low + l - 11, "-kwin_wayland") == 0) return 1;
    if (l >= 8 && strcmp(low + l - 8, "-kwin_x11") == 0) return 1;
    if (strcmp(low, "gnome-shell") == 0 || strcmp(low, "gnome shell") == 0 || strcmp(low, "gnome-session-binary") == 0 || strcmp(low, "mutter") == 0) return 1;
    if (strcmp(low, "cinnamon") == 0 || strncmp(low, "cinnamon-", 9) == 0 || strcmp(low, "muffin") == 0 || strcmp(low, "mutter (muffin)") == 0) return 1;
    if (strcmp(low, "sway") == 0 || strcmp(low, "weston") == 0 || strcmp(low, "wayfire") == 0 || strcmp(low, "openbox") == 0) return 1;
    if (strcmp(low, "xfwm4") == 0 || strcmp(low, "marco") == 0 || strcmp(low, "metacity (marco)") == 0) return 1;
    if (strcmp(low, "hyprland") == 0 || strcmp(low, "dwm") == 0 || strcmp(low, "bspwm") == 0 || strcmp(low, "qtile") == 0 || strcmp(low, "icewm") == 0) return 1;
    return 0;
}

int bf_scan_ds_names(char *out, unsigned long cap) {
    if (!out || cap == 0) return 0;
    out[0] = 0;
    DIR *d = opendir("/proc");
    if (!d) return 0;
    int dfd = dirfd(d);
    uid_t uid = getuid();
    char de_name[256] = {0}, wm_name[256] = {0};
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
        if ((ent->d_type != DT_DIR && ent->d_type != DT_UNKNOWN) || !isdigit((unsigned char)ent->d_name[0])) continue;
        struct stat st;
        if (fstatat(dfd, ent->d_name, &st, 0) != 0 || st.st_uid != uid) continue;
        char nb[4096];
        char rel[64];
        snprintf(rel, sizeof(rel), "%s/exe", ent->d_name);
        ssize_t nl = readlinkat(dfd, rel, nb, sizeof(nb) - 1);
        const char *name;
        if (nl >= 0) {
            nb[nl] = 0;
            const char *slash = strrchr(nb, '/');
            name = slash ? slash + 1 : nb;
        } else {
            snprintf(rel, sizeof(rel), "%s/comm", ent->d_name);
            int cfd = openat(dfd, rel, O_RDONLY | O_CLOEXEC);
            if (cfd < 0) continue;
            ssize_t cn = read(cfd, nb, sizeof(nb) - 1);
            close(cfd);
            if (cn <= 0) continue;
            nb[cn] = 0;
            while (cn > 0 && (nb[cn - 1] == '\n' || nb[cn - 1] == '\r')) nb[--cn] = 0;
            name = nb;
        }
        if (!name || !name[0]) continue;
        if (!de_name[0] && bf_ds_is_de(name)) {
            snprintf(de_name, sizeof(de_name), "%s", name);
        }
        if (!wm_name[0] && bf_ds_is_wm(name)) {
            snprintf(wm_name, sizeof(wm_name), "%s", name);
        }
        if (de_name[0] && wm_name[0]) break;
    }
    closedir(d);
    snprintf(out, cap, "%s\t%s", de_name, wm_name);
    return 1;
}
