/* HyFetch color conversion helpers, ported from rustfetch main src/hyfetch.rs
 * (MIT; OKHSL math from palette 0.7.6, ANSI-256 mapping from ansi_colours). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

#include "hyfetch_presets.inc"

int bf_hyfetch_preset_lookup(const char *name, char *out, unsigned long cap) {
    if (!name || !out || cap == 0) return 0;
    out[0] = 0;
    for (size_t i = 0; i < sizeof(BF_HYFETCH_PRESETS) / sizeof(BF_HYFETCH_PRESETS[0]); i++) {
        if (strcmp(BF_HYFETCH_PRESETS[i].name, name) == 0) {
            snprintf(out, cap, "%s", BF_HYFETCH_PRESETS[i].colors);
            return 1;
        }
    }
    return 0;
}

unsigned long bf_hyfetch_preset_count(void) {
    return (unsigned long)(sizeof(BF_HYFETCH_PRESETS) / sizeof(BF_HYFETCH_PRESETS[0]));
}

int bf_hyfetch_preset_name_at(unsigned long index, char *out, unsigned long cap) {
    if (!out || cap == 0 || index >= sizeof(BF_HYFETCH_PRESETS) / sizeof(BF_HYFETCH_PRESETS[0])) return 0;
    snprintf(out, cap, "%s", BF_HYFETCH_PRESETS[index].name);
    return 1;
}

#define BFH_PI 3.14159265358979323846f

static float bfh_toe(float l) {
    const float k_1 = (float)(0.206);
    const float k_2 = (float)(0.03);
    const float k_3 = (1.0f + k_1) / (1.0f + k_2);
    return 0.5f * (k_3 * l - k_1 + sqrtf((k_3 * l - k_1) * (k_3 * l - k_1) + (float)4.0 * k_2 * k_3 * l));
}

static float bfh_toe_inv(float l_r) {
    const float k_1 = (float)(0.206);
    const float k_2 = (float)(0.03);
    const float k_3 = (1.0f + k_1) / (1.0f + k_2);
    return (l_r * l_r + k_1 * l_r) / (k_3 * (l_r + k_2));
}

static void bfh_oklab_to_rgb(float l, float a, float b, float *r, float *g, float *bl) {
    const float l_ = l + (float)(0.3963377774) * a + (float)(0.2158037573) * b;
    const float m_ = l - (float)(0.1055613458) * a - (float)(0.0638541728) * b;
    const float s_ = l - (float)(0.0894841775) * a - (float)(1.2914855480) * b;
    const float ll = l_ * l_ * l_;
    const float mm = m_ * m_ * m_;
    const float ss = s_ * s_ * s_;
    *r = (float)(4.0767416621) * ll - (float)(3.3077115913) * mm + (float)(0.2309699292) * ss;
    *g = (float)(-1.2684380046) * ll + (float)(2.6097574011) * mm - (float)(0.3413193965) * ss;
    *bl = (float)(-0.0041960863) * ll - (float)(0.7034186147) * mm + (float)(1.7076147010) * ss;
}

static void bfh_rgb_to_oklab(float r, float g, float b, float *lo, float *ao, float *bo) {
    const float l = (float)(0.4122214708) * r + (float)(0.5363325363) * g + (float)(0.0514459929) * b;
    const float m = (float)(0.2119034982) * r + (float)(0.6806995451) * g + (float)(0.1073969566) * b;
    const float s = (float)(0.0883024619) * r + (float)(0.2817188376) * g + (float)(0.6299787005) * b;
    const float lc = cbrtf(l);
    const float mc = cbrtf(m);
    const float sc = cbrtf(s);
    *lo = (float)(0.2104542553) * lc + (float)(0.7936177850) * mc - (float)(0.0040720468) * sc;
    *ao = (float)(1.9779984951) * lc - (float)(2.4285922050) * mc + (float)(0.4505937099) * sc;
    *bo = (float)(0.0259040371) * lc + (float)(0.7827717662) * mc - (float)(0.8086757660) * sc;
}

typedef struct { float lightness; float chroma; } BfhLc;

static float bfh_max_saturation(float a, float b) {
    float k_0, k_1, k_2, k_3, k_4, w_l, w_m, w_s;
    if ((float)(-1.88170328) * a - (float)(0.80936493) * b > 1.0f) {
        k_0 = (float)(1.19086277); k_1 = (float)(1.76576728); k_2 = (float)(0.59662641); k_3 = (float)(0.75515197); k_4 = (float)(0.56771245);
        w_l = (float)(4.0767416621); w_m = (float)(-3.3077115913); w_s = (float)(0.2309699292);
    } else if ((float)(1.81444104) * a - (float)(1.19445276) * b > 1.0f) {
        k_0 = (float)(0.73956515); k_1 = (float)(-0.45954404); k_2 = (float)(0.08285427); k_3 = (float)(0.12541070); k_4 = (float)(0.14503204);
        w_l = (float)(-1.2684380046); w_m = (float)(2.6097574011); w_s = (float)(-0.3413193965);
    } else {
        k_0 = (float)(1.35733652); k_1 = (float)(-0.00915799); k_2 = (float)(-1.15130210); k_3 = (float)(-0.50559606); k_4 = (float)(0.00692167);
        w_l = (float)(-0.0041960863); w_m = (float)(-0.7034186147); w_s = (float)(1.7076147010);
    }
    const float saturation = k_0 + k_1 * a + k_2 * b + k_3 * (a * a) + k_4 * a * b;
    const float k_l = (float)(0.3963377774) * a + (float)(0.2158037573) * b;
    const float k_m = (float)(-0.1055613458) * a - (float)(0.0638541728) * b;
    const float k_s = (float)(-0.0894841775) * a - (float)(1.2914855480) * b;
    const float l_ = 1.0f + saturation * k_l;
    const float m_ = 1.0f + saturation * k_m;
    const float s_ = 1.0f + saturation * k_s;
    const float l = l_ * l_ * l_;
    const float m = m_ * m_ * m_;
    const float s = s_ * s_ * s_;
    const float l_ds = (float)(3.0) * k_l * (l_ * l_);
    const float m_ds = (float)(3.0) * k_m * (m_ * m_);
    const float s_ds = (float)(3.0) * k_s * (s_ * s_);
    const float l_ds2 = (float)(6.0) * (k_l * k_l) * l_;
    const float m_ds2 = (float)(6.0) * (k_m * k_m) * m_;
    const float s_ds2 = (float)(6.0) * (k_s * k_s) * s_;
    const float f = w_l * l + w_m * m + w_s * s;
    const float f1 = w_l * l_ds + w_m * m_ds + w_s * s_ds;
    const float f2 = w_l * l_ds2 + w_m * m_ds2 + w_s * s_ds2;
    return saturation - f * f1 / (f1 * f1 - (float)(0.5) * f * f2);
}

static BfhLc bfh_find_cusp(float a, float b) {
    const float saturation = bfh_max_saturation(a, b);
    float r, g, bl;
    bfh_oklab_to_rgb(1.0f, saturation * a, saturation * b, &r, &g, &bl);
    const float max_l = cbrtf(1.0f / fmaxf(fmaxf(r, g), bl));
    BfhLc out = { max_l, max_l * saturation };
    return out;
}

static float bfh_find_gamut_intersection(float a, float b, float l1, float c1, float l0, BfhLc cusp) {
    if ((l1 - l0) * cusp.chroma - (cusp.lightness - l0) * c1 <= 0.0f) {
        return cusp.chroma * l0 / (c1 * cusp.lightness + cusp.chroma * (l0 - l1));
    }
    const float t = cusp.chroma * (l0 - 1.0f) / (c1 * (cusp.lightness - 1.0f) + cusp.chroma * (l0 - l1));
    const float dl = l1 - l0;
    const float dc = c1;
    const float k_l = (float)(0.3963377774) * a + (float)(0.2158037573) * b;
    const float k_m = (float)(-0.1055613458) * a - (float)(0.0638541728) * b;
    const float k_s = (float)(-0.0894841775) * a - (float)(1.2914855480) * b;
    const float l_dt = dl + dc * k_l;
    const float m_dt = dl + dc * k_m;
    const float s_dt = dl + dc * k_s;
    const float lightness = l0 * (1.0f - t) + t * l1;
    const float chroma = t * c1;
    const float l_ = lightness + chroma * k_l;
    const float m_ = lightness + chroma * k_m;
    const float s_ = lightness + chroma * k_s;
    const float l = l_ * l_ * l_;
    const float m = m_ * m_ * m_;
    const float s = s_ * s_ * s_;
    const float ldt = (float)(3.0) * l_dt * (l_ * l_);
    const float mdt = (float)(3.0) * m_dt * (m_ * m_);
    const float sdt = (float)(3.0) * s_dt * (s_ * s_);
    const float ldt2 = (float)(6.0) * l_dt * l_dt * l_;
    const float mdt2 = (float)(6.0) * m_dt * m_dt * m_;
    const float sdt2 = (float)(6.0) * s_dt * s_dt * s_;
    const float r = (float)(4.0767416621) * l - (float)(3.3077115913) * m + (float)(0.2309699292) * s - 1.0f;
    const float r1 = (float)(4.0767416621) * ldt - (float)(3.3077115913) * mdt + (float)(0.2309699292) * sdt;
    const float r2 = (float)(4.0767416621) * ldt2 - (float)(3.3077115913) * mdt2 + (float)(0.2309699292) * sdt2;
    const float u_r = r1 / (r1 * r1 - (float)(0.5) * r * r2);
    float t_r = -r * u_r;
    const float g = (float)(-1.2684380046) * l + (float)(2.6097574011) * m - (float)(0.3413193965) * s - 1.0f;
    const float g1 = (float)(-1.2684380046) * ldt + (float)(2.6097574011) * mdt - (float)(0.3413193965) * sdt;
    const float g2 = (float)(-1.2684380046) * ldt2 + (float)(2.6097574011) * mdt2 - (float)(0.3413193965) * sdt2;
    const float u_g = g1 / (g1 * g1 - (float)(0.5) * g * g2);
    float t_g = -g * u_g;
    const float bb = (float)(-0.0041960863) * l - (float)(0.7034186147) * m + (float)(1.7076147010) * s - 1.0f;
    const float b1 = (float)(-0.0041960863) * ldt - (float)(0.7034186147) * mdt + (float)(1.7076147010) * sdt;
    const float b2 = (float)(-0.0041960863) * ldt2 - (float)(0.7034186147) * mdt2 + (float)(1.7076147010) * sdt2;
    const float u_b = b1 / (b1 * b1 - (float)(0.5) * bb * b2);
    float t_b = -bb * u_b;
    const float flt_max = (float)(10e5);
    if (u_r < 0.0f) t_r = flt_max;
    if (u_g < 0.0f) t_g = flt_max;
    if (u_b < 0.0f) t_b = flt_max;
    return t + fminf(t_r, fminf(t_g, t_b));
}

static void bfh_st_mid(float a, float b, float *so, float *to) {
    const float s = (float)(0.11516993) + 1.0f / (
        (float)(7.44778970) + (float)(4.15901240) * b
            + a * ((float)(-2.19557347) + (float)(1.75198401) * b
                + a * ((float)(-2.13704948) - (float)(10.02301043) * b
                    + a * ((float)(-4.24894561) + (float)(5.38770819) * b + (float)(4.69891013) * a)))
    );
    const float t = (float)(0.11239642) + 1.0f / (
        (float)(1.61320320) - (float)(0.68124379) * b
            + a * ((float)(0.40370612) + (float)(0.90148123) * b
                + a * ((float)(-0.27087943) + (float)(0.61223990) * b
                    + a * ((float)(0.00299215) - (float)(0.45399568) * b - (float)(0.14661872) * a)))
    );
    *so = s;
    *to = t;
}

typedef struct { float zero; float mid; float max; } BfhChroma;

static BfhChroma bfh_chroma_values(float lightness, float a, float b) {
    const BfhLc cusp = bfh_find_cusp(a, b);
    const float max_chroma = bfh_find_gamut_intersection(a, b, lightness, 1.0f, lightness, cusp);
    const float s = cusp.chroma / cusp.lightness;
    const float t = cusp.chroma / (1.0f - cusp.lightness);
    const float k = max_chroma / fminf(lightness * s, (1.0f - lightness) * t);
    float s_mid, t_mid;
    bfh_st_mid(a, b, &s_mid, &t_mid);
    const float c_a = lightness * s_mid;
    const float c_b = (1.0f - lightness) * t_mid;
    const float c_mid = (float)(0.9) * k
        * sqrtf(sqrtf(1.0f / (1.0f / (c_a * c_a * c_a * c_a) + 1.0f / (c_b * c_b * c_b * c_b))));
    const float c_a2 = lightness * (float)(0.4);
    const float c_b2 = (1.0f - lightness) * (float)(0.8);
    const float c_zero = sqrtf(1.0f / (1.0f / (c_a2 * c_a2) + 1.0f / (c_b2 * c_b2)));
    BfhChroma out = { c_zero, c_mid, max_chroma };
    return out;
}

static float bfh_hue_from_cartesian(float a, float b) {
    return (BFH_PI + atan2f(-b, -a)) * (180.0f / BFH_PI);
}

static float bfh_into_linear(uint8_t byte) {
    const float value = (float)byte / 255.0f;
    if (value <= (float)(0.04045)) return (float)(1.0 / 12.92) * value;
    return powf(fmaf(value, (float)(1.0 / 1.055), (float)(0.055 / 1.055)), (float)(2.4));
}

static uint8_t bfh_from_linear(float value) {
    const float encoded = value <= (float)(0.0031308)
        ? (float)(12.92) * value
        : fmaf(powf(value, (float)(1.0 / 2.4)), (float)(1.055), (float)(-0.055));
    return (uint8_t)fminf(fmaxf(roundf(encoded * 255.0f), 0.0f), 255.0f);
}

static uint32_t bfh_clamp_min_lightness(uint32_t color, float requested) {
    const float r = bfh_into_linear((uint8_t)((color >> 16) & 0xff));
    const float g = bfh_into_linear((uint8_t)((color >> 8) & 0xff));
    const float b = bfh_into_linear((uint8_t)(color & 0xff));
    float l, a, bb;
    bfh_rgb_to_oklab(r, g, b, &l, &a, &bb);
    const float lr0 = bfh_toe(l);
    const float chroma = hypotf(a, bb);
    float hue = 0.0f, saturation = 0.0f;
    if (!(chroma == 0.0f || l == 1.0f || l == 0.0f)) {
        hue = bfh_hue_from_cartesian(a, bb);
        const BfhChroma cs = bfh_chroma_values(l, a / chroma, bb / chroma);
        const float mid = (float)(0.8);
        const float mid_inv = (float)(1.25);
        if (chroma < cs.mid) {
            const float k_1 = mid * cs.zero;
            const float k_2 = 1.0f - k_1 / cs.mid;
            const float t = chroma / (k_1 + k_2 * chroma);
            saturation = t * mid;
        } else {
            const float k_0 = cs.mid;
            const float k_1 = (1.0f - mid) * (cs.mid * mid_inv) * (cs.mid * mid_inv) / cs.zero;
            const float k_2 = 1.0f - k_1 / (cs.max - cs.mid);
            const float t = (chroma - k_0) / (k_1 + k_2 * (chroma - k_0));
            saturation = mid + (1.0f - mid) * t;
        }
    }
    saturation = fminf(fmaxf(saturation, 0.0f), 1.0f);
    const float lr = fminf(fmaxf(lr0, 0.0f), 1.0f);
    const float clamped = fmaxf(lr, requested);
    float lo, ao, bo;
    if (clamped == 1.0f) {
        lo = 1.0f; ao = 0.0f; bo = 0.0f;
    } else if (clamped == 0.0f) {
        lo = 0.0f; ao = 0.0f; bo = 0.0f;
    } else {
        const float rad = hue * (BFH_PI / 180.0f);
        const float sin_hue = sinf(rad);
        const float cos_hue = cosf(rad);
        const float a_ = cos_hue;
        const float b_ = sin_hue;
        const float okl = bfh_toe_inv(clamped);
        const BfhChroma cs = bfh_chroma_values(okl, a_, b_);
        const float mid = (float)(0.8);
        const float mid_inv = (float)(1.25);
        float chroma2;
        if (saturation < mid) {
            const float t = mid_inv * saturation;
            const float k_1 = mid * cs.zero;
            const float k_2 = 1.0f - k_1 / cs.mid;
            chroma2 = t * k_1 / (1.0f - k_2 * t);
        } else {
            const float t = (saturation - mid) / (1.0f - mid);
            const float k_0 = cs.mid;
            const float k_1 = (1.0f - mid) * cs.mid * cs.mid * mid_inv * mid_inv / cs.zero;
            const float k_2 = 1.0f - k_1 / (cs.max - cs.mid);
            chroma2 = k_0 + t * k_1 / (1.0f - k_2 * t);
        }
        lo = okl;
        ao = chroma2 * a_;
        bo = chroma2 * b_;
    }
    float rr, gg, bbb;
    bfh_oklab_to_rgb(lo, ao, bo, &rr, &gg, &bbb);
    return ((uint32_t)bfh_from_linear(rr) << 16) | ((uint32_t)bfh_from_linear(gg) << 8) | (uint32_t)bfh_from_linear(bbb);
}

unsigned int bf_hyfetch_clamp_lightness(unsigned int color, double requested) {
    return (unsigned int)bfh_clamp_min_lightness(color, (float)requested);
}

static const uint8_t BFH_ANSI256_FROM_GREY[256] = {
    16, 16, 16, 16, 16, 232, 232, 232, 232, 232, 232, 232, 232, 232, 233, 233,
    233, 233, 233, 233, 233, 233, 233, 233, 234, 234, 234, 234, 234, 234, 234, 234,
    234, 234, 235, 235, 235, 235, 235, 235, 235, 235, 235, 235, 236, 236, 236, 236,
    236, 236, 236, 236, 236, 236, 237, 237, 237, 237, 237, 237, 237, 237, 237, 237,
    238, 238, 238, 238, 238, 238, 238, 238, 238, 238, 239, 239, 239, 239, 239, 239,
    239, 239, 239, 239, 240, 240, 240, 240, 240, 240, 240, 240, 59, 59, 59, 59,
    59, 241, 241, 241, 241, 241, 241, 241, 242, 242, 242, 242, 242, 242, 242, 242,
    242, 242, 243, 243, 243, 243, 243, 243, 243, 243, 243, 244, 244, 244, 244, 244,
    244, 244, 244, 244, 102, 102, 102, 102, 102, 245, 245, 245, 245, 245, 245, 246,
    246, 246, 246, 246, 246, 246, 246, 246, 246, 247, 247, 247, 247, 247, 247, 247,
    247, 247, 247, 248, 248, 248, 248, 248, 248, 248, 248, 248, 145, 145, 145, 145,
    145, 249, 249, 249, 249, 249, 249, 250, 250, 250, 250, 250, 250, 250, 250, 250,
    250, 251, 251, 251, 251, 251, 251, 251, 251, 251, 251, 252, 252, 252, 252, 252,
    252, 252, 252, 252, 188, 188, 188, 188, 188, 253, 253, 253, 253, 253, 253, 254,
    254, 254, 254, 254, 254, 254, 254, 254, 254, 255, 255, 255, 255, 255, 255, 255,
    255, 255, 255, 255, 255, 255, 255, 231, 231, 231, 231, 231, 231, 231, 231, 231,
};

static void bfh_ansi_colors(uint32_t *out) {
    static const uint32_t system[16] = {
        0x000000, 0xcd0000, 0x00cd00, 0xcdcd00, 0x0000ee, 0xcd00cd, 0x00cdcd, 0xe5e5e5,
        0x7f7f7f, 0xff0000, 0x00ff00, 0xffff00, 0x5c5cff, 0xff00ff, 0x00ffff, 0xffffff,
    };
    for (uint32_t i = 0; i < 16; i++) out[i] = system[i];
    static const uint32_t cube[6] = { 0, 95, 135, 175, 215, 255 };
    for (uint32_t i = 16; i < 232; i++) {
        const uint32_t j = i - 16;
        out[i] = (cube[j / 36] << 16) | (cube[(j / 6) % 6] << 8) | cube[j % 6];
    }
    for (uint32_t i = 232; i < 256; i++) {
        const uint32_t gray = (i - 232) * 10 + 8;
        out[i] = (gray << 16) | (gray << 8) | gray;
    }
}

static uint32_t bfh_ansi_distance(uint32_t rgb, uint32_t entry) {
    const int32_t y0 = (int32_t)((entry >> 16) & 0xff);
    const int32_t y1 = (int32_t)((entry >> 8) & 0xff);
    const int32_t y2 = (int32_t)(entry & 0xff);
    const int32_t r0 = (int32_t)((rgb >> 16) & 0xff);
    const int32_t r1 = (int32_t)((rgb >> 8) & 0xff);
    const int32_t r2 = (int32_t)(rgb & 0xff);
    const int32_t r_sum = r0 + y0;
    const int32_t dr = r0 - y0;
    const int32_t dg = r1 - y1;
    const int32_t db = r2 - y2;
    return (uint32_t)((1024 + r_sum) * dr * dr + 2048 * dg * dg + (1534 - r_sum) * db * db);
}

static uint32_t bfh_ansi_luminance(uint8_t r, uint8_t g, uint8_t b) {
    const uint32_t value = 3567664u * (uint32_t)r + 11998547u * (uint32_t)g + 1211005u * (uint32_t)b;
    return (value + (1u << 23)) >> 24;
}

static void bfh_cube_threshold(uint8_t value, uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t e, uint8_t *idx, uint32_t *out) {
    if (value < a) { *idx = 0; *out = 0; }
    else if (value < b) { *idx = 1; *out = 95; }
    else if (value < c) { *idx = 2; *out = 135; }
    else if (value < d) { *idx = 3; *out = 175; }
    else if (value < e) { *idx = 4; *out = 215; }
    else { *idx = 5; *out = 255; }
}

static uint8_t bfh_ansi_cube(uint32_t rgb, uint32_t *packed) {
    uint8_t ri, gi, bi;
    uint32_t r, g, b;
    const uint8_t r0 = (uint8_t)((rgb >> 16) & 0xff);
    const uint8_t g0 = (uint8_t)((rgb >> 8) & 0xff);
    const uint8_t b0 = (uint8_t)(rgb & 0xff);
    bfh_cube_threshold(r0, 38, 115, 155, 196, 235, &ri, &r);
    bfh_cube_threshold(g0, 36, 116, 154, 195, 235, &gi, &g);
    bfh_cube_threshold(b0, 35, 115, 155, 195, 235, &bi, &b);
    *packed = (r << 16) | (g << 8) | b;
    return (uint8_t)(ri * 36 + gi * 6 + bi + 16);
}

unsigned int bf_hyfetch_ansi256(unsigned int color) {
    uint32_t palette[256];
    bfh_ansi_colors(palette);
    const uint8_t r = (uint8_t)((color >> 16) & 0xff);
    const uint8_t g = (uint8_t)((color >> 8) & 0xff);
    const uint8_t b = (uint8_t)(color & 0xff);
    const uint32_t gray_index = BFH_ANSI256_FROM_GREY[bfh_ansi_luminance(r, g, b)];
    const uint32_t gray_distance = bfh_ansi_distance(color, palette[gray_index]);
    uint32_t cube_rgb;
    const uint8_t cube_index = bfh_ansi_cube(color, &cube_rgb);
    if (bfh_ansi_distance(color, cube_rgb) < gray_distance) return cube_index;
    return gray_index;
}

unsigned long bf_hyfetch_random_index(unsigned long len) {
    if (len == 0) return 0;
    struct timespec ts;
    uint64_t nanos = 0;
    if (clock_gettime(CLOCK_REALTIME, &ts) == 0) nanos = (uint64_t)ts.tv_nsec;
    uint64_t state = nanos ^ (((uint64_t)getpid()) << 32) ^ 0x9e3779b97f4a7c15ULL;
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return (unsigned long)(state % (uint64_t)len);
}
