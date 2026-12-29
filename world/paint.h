/* Little World's brush: flat, soft-edged shapes (ellipses and convex polygons) through one transform, drawn into a
 * band of the screen at a time. Colours are 0xRRGGBB and pass through the light of the hour. */
#define SCR 240
/* two whole pictures: one is drawn while the other goes out to the screen by itself */
static uint16_t pb[2][SCR * SCR] __attribute__((aligned(4))) PLAT_POOL;
static uint16_t *px_ = pb[0];
static inline __attribute__((always_inline)) uint16_t swap16(uint32_t c) { return (uint16_t)((c >> 8 & 255u) | (c & 255u) << 8); }
static float X_x, X_y, X_a = 1.0f, X_b, X_c, X_d = 1.0f;    /* the transform: x' = a x + c y + x, y' = b x + d y + y */
static float P_al = 1.0f, P_night, P_rain;
static int P_raw;                       /* 1: a light of its own (lamps, stars): the hour does not dim it */

/* the camera: where it looks (from the middle) and how close. A layer nearer than 1 moves more, the sky hardly at all */
static float C_x, C_y, C_z = 1.05f, C_s;        /* C_s: the land sliding by as they travel */
static float L_z = 1.0f, L_x, L_y, P_cl, P_cr = 240.0f;
static void layer(float k)
{
    L_z = 1.0f + (C_z - 1.0f) * k;
    L_x = 120.0f - (120.0f + C_x * k - C_s) * L_z;
    L_y = 150.0f - (150.0f + C_y * k) * L_z;
}
static void at(float x, float y, float sx, float sy, float rot)
{
    float c = fm_cosf(rot), s = fm_sinf(rot);
    X_x = L_z * x + L_x; X_y = L_z * y + L_y; sx *= L_z; sy *= L_z;
    X_a = c * sx; X_b = s * sx; X_c = -s * sy; X_d = c * sy;
}
static void at0(void) { X_x = L_x; X_y = L_y; X_b = X_c = 0.0f; X_a = X_d = L_z; }

static int32_t lt_r, lt_g, lt_b, lt_a, lt_w; /* the hour's light, 1/256 */
static float lt_n = -1.0f, lt_rn = -1.0f;
PLAT_RAM_CODE __attribute__((noinline)) static uint32_t lit(uint32_t rgb)       /* -> r5 g6 b5 */
{
    int32_t r = (int32_t)(rgb >> 16), g = (int32_t)(rgb >> 8 & 255u), b = (int32_t)(rgb & 255u);
    if (!P_raw) {
        if (P_night != lt_n || P_rain != lt_rn) {
            float n = lt_n = P_night;
            lt_rn = P_rain;
            lt_w = (int32_t)(256.0f * 0.30f * P_rain * (1.0f - n));
            lt_r = (int32_t)(256.0f * (1.0f - 0.60f * n)); lt_g = (int32_t)(256.0f * (1.0f - 0.50f * n));
            lt_b = (int32_t)(256.0f * (1.0f - 0.26f * n)); lt_a = (int32_t)(16.0f * n);
        }
        if (lt_w) {
            int32_t y = (r + g + g + b) >> 2;
            r += ((y * 220 >> 8) - r) * lt_w >> 8; g += ((y * 238 >> 8) - g) * lt_w >> 8; b += (y - b) * lt_w >> 8;
        }
        r = r * lt_r >> 8; g = g * lt_g >> 8; b = (b * lt_b >> 8) + lt_a;
        if (b > 255) b = 255;
    }
    return (uint32_t)(r >> 3) << 11 | (uint32_t)(g >> 2) << 5 | (uint32_t)(b >> 3);
}
static inline __attribute__((always_inline)) void blend(uint16_t *p, uint32_t c, uint32_t a)   /* a 0..32 */
{
    uint32_t d = swap16(*p), x, y;
    x = (d | d << 16) & 0x07E0F81Fu;
    y = (c | c << 16) & 0x07E0F81Fu;
    x = (x + ((y - x) * a >> 5)) & 0x07E0F81Fu;
    *p = swap16((x | x >> 16) & 0xFFFFu);
}
/* a run of one colour, two pixels at a time */
static inline __attribute__((always_inline)) void run_(uint16_t *p, int32_t n, uint32_t c2)
{
    uint32_t *q;
    if (n <= 0) return;
    if ((uintptr_t)p & 2u) { *p++ = (uint16_t)c2; n--; }
    for (q = (uint32_t *)(void *)p; n >= 8; n -= 8, q += 4) { q[0] = c2; q[1] = c2; q[2] = c2; q[3] = c2; }
    for (; n >= 2; n -= 2) *q++ = c2;
    if (n) *(uint16_t *)(void *)q = (uint16_t)c2;
}
/* one screen row from its two half rows' spans, in 1/256 pixel: whole pixels in a run, soft ones at the ends */
static int32_t P_a, C_l, C_r = SCR * 256;       /* how solid, 0..32; the clip */
#define AI static inline __attribute__((always_inline))
#if FM_CX
AI float r_sqrt(float x) { return x <= 0.0f ? 0.0f : fm1_cx_sqrt(x); }
#else
AI float r_sqrt(float x) { return fm_sqrtf(x); }
#endif
AI float r_max(float a, float b) { return a > b ? a : b; }
AI float r_min(float a, float b) { return a < b ? a : b; }
AI float r_abs(float a) { return a < 0.0f ? -a : a; }
AI float r_clamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
PLAT_RAM_CODE __attribute__((noinline)) static void row2(uint16_t *row, int32_t l0, int32_t r0, int32_t l1, int32_t r1, uint32_t c, uint32_t c2)
{
    int32_t x, x1, s0, s1, lo, hi;
    if (l0 < C_l) l0 = C_l;
    if (l1 < C_l) l1 = C_l;
    if (r0 > C_r) r0 = C_r;
    if (r1 > C_r) r1 = C_r;
    if (r0 <= l0) { if (r1 <= l1) return; l0 = r0 = l1; }
    else if (r1 <= l1) l1 = r1 = l0;
    lo = l0 < l1 ? l0 : l1; hi = r0 > r1 ? r0 : r1;
    s0 = ((l0 > l1 ? l0 : l1) + 255) >> 8; s1 = (r0 < r1 ? r0 : r1) >> 8;
    x = lo >> 8; x1 = (hi + 255) >> 8;
    if (s1 < s0) s0 = s1 = x1;
    for (;;) {
        for (; x < s0; x++) {
            int32_t a = x << 8, b = a + 256, m, n, v = 0;
            m = l0 > a ? l0 : a; n = r0 < b ? r0 : b; if (n > m) v = n - m;
            m = l1 > a ? l1 : a; n = r1 < b ? r1 : b; if (n > m) v += n - m;
            v = v * P_a >> 9;
            if (v) blend(row + x, c, (uint32_t)v);
        }
        if (x >= x1) return;
        if (P_a >= 32) run_(row + x, s1 - x, c2);
        else for (; x < s1; x++) blend(row + x, c, (uint32_t)P_a);
        x = s1; s0 = x1;
    }
}
static inline __attribute__((always_inline)) int32_t fx(float v) { return (int32_t)(v * 256.0f); }
PLAT_RAM_CODE __attribute__((noinline)) static void el_(float cx, float cy, float rx, float ry, float c, float s, uint32_t rgb)
{
    float ux = rx * c, uy = rx * s, vx = -ry * s, vy = ry * c;
    float Ux = X_a * ux + X_c * uy, Uy = X_b * ux + X_d * uy, Vx = X_a * vx + X_c * vy, Vy = X_b * vx + X_d * vy;
    float X = X_a * cx + X_c * cy + X_x, Y = X_b * cx + X_d * cy + X_y;
    float H2 = Uy * Uy + Vy * Vy, H, sk, w;
    int32_t y, y0, y1;
    uint32_t col;
    uint32_t full;
    if (H2 < 0.01f)
        return;
    H = r_sqrt(H2);
    if (Y + H < 0.0f || Y - H > 240.0f) return;
    y0 = (int32_t)(r_max(Y - H, 0.0f));
    y1 = (int32_t)(r_min(Y + H + 1.0f, 240.0f));
    if (y0 >= y1) return;
    w = r_abs(Ux * Vy - Vx * Uy) / H;
    sk = (Ux * Uy + Vx * Vy) / H2;
    {
        float reach = w + r_abs(sk) * H + 1.0f, ih = 1.0f / H2, d = (float)y0 + 0.25f - Y;
        if (X + reach < P_cl || X - reach > P_cr || (P_a = (int32_t)(P_al * 32.0f + 0.3f)) <= 0) return;
        C_l = (int32_t)(P_cl * 256.0f); C_r = (int32_t)(P_cr * 256.0f);
        col = lit(rgb);
        full = swap16(col);
        for (y = y0; y < y1; y++, d += 1.0f) {
            float q0 = 1.0f - d * d * ih, e = d + 0.5f, q1 = 1.0f - e * e * ih, m = X + sk * d, o = X + sk * e;
            int32_t a = fx(m), b = a, g = fx(o), h = g;
            if (q0 > 0.0f) { q0 = r_sqrt(q0) * w; a = fx(m - q0 + 4096.0f) - (4096 << 8); b = fx(m + q0 + 4096.0f) - (4096 << 8); }
            if (q1 > 0.0f) { q1 = r_sqrt(q1) * w; g = fx(o - q1 + 4096.0f) - (4096 << 8); h = fx(o + q1 + 4096.0f) - (4096 << 8); }
            row2(px_ + y * SCR, a, b, g, h, col, full | (uint32_t)full << 16);
        }
    }
}
static void el(float cx, float cy, float rx, float ry, float rot, uint32_t rgb)
{
    float c = 1.0f, s = 0.0f;
    if (rot != 0.0f) { c = fm_cosf(rot); s = fm_sinf(rot); }
    PLAT_FAR(el_)(cx, cy, rx, ry, c, s, rgb);
}
/* a convex shape: each edge walked once down its half rows */
static int32_t pl_l[SCR * 2], pl_r[SCR * 2];
PLAT_RAM_CODE __attribute__((noinline)) static void poly_(const float *p, uint32_t n, uint32_t rgb)      /* convex, x y pairs */
{
    float q[32], lo = 1e9f, hi = -1e9f, xl = 1e9f, xr = -1e9f;
    int32_t y, h0, h1;
    uint32_t i, col, full;
    for (i = 0; i < n; i++) {
        float a = X_a * p[2 * i] + X_c * p[2 * i + 1] + X_x, b = X_b * p[2 * i] + X_d * p[2 * i + 1] + X_y;
        q[2 * i] = a; q[2 * i + 1] = b;
        if (b < lo) lo = b;
        if (b > hi) hi = b;
        if (a < xl) xl = a;
        if (a > xr) xr = a;
    }
    if (hi <= 0.0f || lo >= 240.0f || xr < P_cl || xl > P_cr || (P_a = (int32_t)(P_al * 32.0f + 0.3f)) <= 0) return;
    C_l = (int32_t)(P_cl * 256.0f); C_r = (int32_t)(P_cr * 256.0f);
    h0 = (int32_t)(r_max(lo, 0.0f)) * 2; h1 = ((int32_t)r_min(hi, 239.99f) + 1) * 2;
    for (y = h0; y < h1; y++) { pl_l[y] = 1 << 24; pl_r[y] = -(1 << 24); }
    for (i = 0; i < n; i++) {
        const float *a = q + 2 * i, *b = q + 2 * (i + 1u < n ? i + 1u : 0u), *t;
        float dx;
        int32_t k, e, x, st;
        if (a[1] > b[1]) { t = a; a = b; b = t; }
        if (b[1] <= 0.25f || a[1] >= 240.0f) continue;
        k = (int32_t)(a[1] * 2.0f + 0.5f + 16384.0f) - 16384;        /* half row k has its line at k/2 + 1/4 */
        e = (int32_t)(b[1] * 2.0f + 0.5f + 16384.0f) - 16384;
        if (k < h0) k = h0;
        if (e > h1) e = h1;
        if (k >= e) continue;
        dx = (b[0] - a[0]) / (b[1] - a[1]);
        x = (int32_t)(r_clamp(a[0] + ((float)k * 0.5f + 0.25f - a[1]) * dx, -4000.0f, 4000.0f) * 1024.0f);
        st = (int32_t)(r_clamp(dx, -4000.0f, 4000.0f) * 512.0f);
        for (; k < e; k++, x += st) {
            int32_t v = x >> 2;
            if (v < pl_l[k]) pl_l[k] = v;
            if (v > pl_r[k]) pl_r[k] = v;
        }
    }
    col = lit(rgb);
    full = swap16(col);
    full |= full << 16;
    for (y = h0 >> 1; y < h1 >> 1; y++)
        row2(px_ + y * SCR, pl_l[2 * y], pl_r[2 * y], pl_l[2 * y + 1], pl_r[2 * y + 1], col, full);
}
static void poly(const float *p, uint32_t n, uint32_t rgb) { PLAT_FAR(poly_)(p, n, rgb); }
static void limb(float x0, float y0, float x1, float y1, float w, uint32_t rgb)     /* a thick round-ended line */
{
    float dx = x1 - x0, dy = y1 - y0, l = dx * dx + dy * dy, k, p[8];
    w *= 0.5f;
    if (l > 0.01f) {
        k = w * fm_rsqrtf(l);
        p[0] = x0 - dy * k; p[1] = y0 + dx * k; p[2] = x1 - dy * k; p[3] = y1 + dx * k;
        p[4] = x1 + dy * k; p[5] = y1 - dx * k; p[6] = x0 + dy * k; p[7] = y0 - dx * k;
        poly(p, 4, rgb);
    }
    el(x0, y0, w, w, 0, rgb);
    el(x1, y1, w, w, 0, rgb);
}
static void box(float x, float y, float w, float h, float r, uint32_t rgb)          /* rounded */
{
    static const float C[4] = {0.0f, 0.5f, 0.866f, 1.0f};
    float p[32];
    uint32_t i, n = 0;
    for (i = 0; i < 4u; i++) { p[n++] = x + w - r + r * C[i]; p[n++] = y + r - r * C[3 - i]; }
    for (i = 0; i < 4u; i++) { p[n++] = x + w - r + r * C[3 - i]; p[n++] = y + h - r + r * C[i]; }
    for (i = 0; i < 4u; i++) { p[n++] = x + r - r * C[i]; p[n++] = y + h - r + r * C[3 - i]; }
    for (i = 0; i < 4u; i++) { p[n++] = x + r - r * C[3 - i]; p[n++] = y + r - r * C[i]; }
    poly(p, 16, rgb);
}
static void tri(float a, float b, float c, float d, float e, float f, uint32_t rgb)
{
    float p[6] = {a, b, c, d, e, f};
    poly(p, 3, rgb);
}
static void smile(float x, float y, float w, float h, float t, uint32_t rgb)
{
    int i;
    float px = x - w, py = y;
    for (i = 1; i <= 5; i++) {
        float u = -1.0f + 0.4f * (float)i, nx = x + w * u, ny = y + h * (1.0f - u * u);
        limb(px, py, nx, ny, t, rgb);
        px = nx;
        py = ny;
    }
}
