/* Little World's sound: every friend is a small two-operator FM voice on the note of its key. All notes come from
 * C D E G A, so nothing clashes; a whole hand on the keys is pulled onto one C major chord. */
#include "clips.h"
enum { V_ELE, V_COW, V_TRUCK, V_CAR, V_DOG, V_FROG, V_DUCK, V_BIRD, V_CHIME, V_WOOD, V_BASS, V_NK };
typedef struct {
    uint8_t on, kind, held;
    int8_t key;                         /* the panel key that holds it, -1 none */
    uint8_t degree;                     /* 0..4 of C D E G A, 5 = not one of them (bass) */
    float midi, vel, t, pc, pm, amp, f, bend;
} voice_t;
#define NV 16
static voice_t vo[NV];
static volatile uint32_t snd_chord, snd_night;      /* the whole hand is down; it is night (the dog howls) */
static volatile float snd_rain, snd_band, snd_bpm = 96.0f, snd_cap = 0.6f;
static uint32_t snd_seed = 7u;
static float sinT[1025];
static float g_now, rain_now, band_now, duck_now = 1.0f, rn1, rn2;
static float seq_t, kick_t = 9.0f, shak_t = 9.0f;
static uint32_t seq_i;
static volatile uint32_t snd_beat;                  /* counts beats: the world bobs to it */
static float pk_max;

#define RV 5
static const uint16_t RVN[RV] = {1327, 1559, 1801, 2053, 421};
static int16_t rvb[1327 + 1559 + 1801 + 2053 + 421] PLAT_POOL;
static uint16_t rvp[RV];
static float rvl[4];

static inline float snd_noise(void)
{
    snd_seed = snd_seed * 1664525u + 1013904223u;
    return (float)(int32_t)snd_seed * (1.0f / 2147483648.0f);
}
static inline float osc(float p)        /* p in turns, any value >= -64 */
{
    float x = (p + 64.0f) * 1024.0f;
    uint32_t i = (uint32_t)x;
    float fr = x - (float)i;
    i &= 1023u;
    return sinT[i] + (sinT[i + 1] - sinT[i]) * fr;
}
static void snd_init(void)
{
    uint32_t i;
    for (i = 0; i <= 1024u; i++)
        sinT[i] = fm_sinf((float)i * (6.2831853f / 1024.0f));
}

/* call with the audio locked out (plat_lock), or from the render */
static void snd_start(uint32_t kind, float midi, uint32_t degree, float vel, int key)
{
    uint32_t i, b = 0;
    float worst = -1.0f;
    for (i = 0; i < NV; i++) {
        float w = !vo[i].on ? 1e6f : (vo[i].held ? 0.0f : 100.0f) + vo[i].t;
        if (w > worst) {
            worst = w;
            b = i;
        }
    }
    vo[b] = (voice_t){.on = 1, .kind = (uint8_t)kind, .held = key >= 0, .key = (int8_t)key, .degree = (uint8_t)degree,
                      .midi = midi, .vel = vel, .amp = 0.0f, .bend = 1.0f};
}
static void snd_release(int key)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (vo[i].on && vo[i].held && vo[i].key == key)
            vo[i].held = 0;
}

static float cyc(float t, float n) { return t - n * fm_floorf(t / n); }

/* one voice for n frames (a control step): its loudness, brightness and bend from its age */
static void voice_run(voice_t *v, float *o, uint32_t n)
{
    static const float RATIO[V_NK] = {1.0f, 1.0f, 1.0f, 2.0f, 1.0f, 1.0f, 3.0f, 2.0f, 4.0f, 3.0f, 1.0f};
    static const float LEVEL[V_NK] = {0.27f, 0.32f, 0.30f, 0.27f, 0.40f, 0.30f, 0.25f, 0.22f, 0.17f, 0.22f, 0.34f};
    static const float SNAP[6] = {0.0f, -2.0f, 0.0f, 0.0f, -2.0f, 0.0f};    /* D to C, A to G */
    float t = v->t, c, a = 0.0f, ix = 0.0f, bend = 1.0f, nz = 0.0f, tgt, r = RATIO[v->kind], m, da, inc;
    int gate, end = 0;
    uint32_t i;
    switch (v->kind) {
    case V_ELE:                         /* a trumpet that slides up into its note */
        gate = v->held || t < 0.42f;
        a = gate ? 1.0f : 0.0f;
        bend = 1.0f - 0.16f * fm_expf(-t * 26.0f) + (t > 0.2f ? 0.012f * osc(t * 6.5f) : 0.0f);
        ix = 1.1f + 1.3f * fm_expf(-t * 7.0f);
        end = !gate;
        break;
    case V_COW:                         /* mmmoo: opens, then sinks into its note */
        gate = v->held || t < 0.55f;
        a = gate ? fm_minf(1.0f, 0.35f + t * 5.0f) : 0.0f;
        bend = 1.0f + 0.05f * fm_expf(-t * 18.0f);
        ix = fm_minf(1.9f, 0.3f + t * 8.0f);
        end = !gate;
        break;
    case V_BIRD:                        /* two quick whistles; held, it goes on singing */
        c = v->held ? cyc(t, 0.30f) : cyc(t, 0.13f);
        a = (c < 0.01f ? c / 0.01f : 1.0f) * fm_expf(-c * 16.0f);
        bend = 1.0f - 0.12f * fm_expf(-c * 170.0f);
        ix = 0.25f;
        end = !v->held && t > 0.26f;
        break;
    case V_TRUCK:                       /* a round horn; held, the engine chugs through it */
        gate = v->held || t < 0.24f;
        a = gate ? 1.0f : 0.0f;
        ix = 1.7f;
        if (v->held && t > 0.30f) {
            a *= 0.66f + 0.34f * osc(t * 7.0f);
            ix = 1.3f;
        }
        end = !gate;
        break;
    case V_CAR:                         /* two quick toots; held, a bright hum */
        gate = v->held ? !(t > 0.09f && t < 0.13f) : (t < 0.09f || (t > 0.13f && t < 0.26f));
        a = gate ? 1.0f : 0.0f;
        ix = 0.9f;
        if (v->held && t > 0.30f)
            a *= 0.72f + 0.28f * osc(t * 13.0f);
        end = !v->held && t > 0.26f;
        break;
    case V_DOG:
        if (snd_night && v->held && t > 0.02f) {        /* a howl to the moon */
            a = 0.62f;
            ix = 0.35f;
            bend = 1.0f - 0.25f * fm_expf(-t * 9.0f) + 0.006f * osc(t * 5.0f);
            break;
        }
        c = v->held ? cyc(t, 0.42f) : t;
        a = (c < 0.012f ? c / 0.012f : 1.0f) * fm_expf(-c * 9.5f);
        bend = 1.0f + 0.30f * fm_expf(-c * 55.0f);
        ix = 0.7f + 2.0f * fm_expf(-c * 22.0f);
        nz = 0.25f * fm_expf(-c * 60.0f);
        end = !v->held && t > 0.42f;
        break;
    case V_FROG:                        /* rib-bit */
        gate = v->held || t < 0.11f || (t > 0.16f && t < 0.34f);
        a = gate ? 0.62f + 0.38f * osc(t * 26.0f) : 0.0f;
        ix = 2.0f;
        end = !v->held && t > 0.34f;
        break;
    case V_DUCK:
        c = v->held ? cyc(t, 0.36f) : cyc(t, 0.20f);
        a = c < 0.008f ? c / 0.008f : c < 0.10f ? 1.0f : fm_expf(-(c - 0.10f) * 38.0f);
        bend = 1.0f + 0.10f * fm_expf(-c * 45.0f);
        ix = 1.5f;
        end = !v->held && t > 0.34f;
        break;
    case V_CHIME:
        a = fm_expf(-t * 3.2f);
        ix = 0.8f * fm_expf(-t * 9.0f);
        end = t > 1.7f;
        break;
    case V_WOOD:
        a = fm_expf(-t * 17.0f);
        ix = 1.2f * fm_expf(-t * 50.0f);
        end = t > 0.35f;
        break;
    default:                            /* the band's bass */
        a = fm_expf(-t * 3.5f);
        ix = 0.9f * fm_expf(-t * 7.0f) + 0.25f;
        end = t > 0.9f;
        break;
    }
    if (end)
        a = 0.0f;                       /* over: it fades and gives its voice back */
    m = v->midi + (snd_chord ? SNAP[v->degree] : 0.0f);
    tgt = 440.0f / 44117.6f * fm_exp2f((m - 69.0f) * (1.0f / 12.0f));
    v->f = v->f == 0.0f ? tgt : v->f + (tgt - v->f) * 0.12f;
    a *= LEVEL[v->kind] * v->vel;
    if (v->kind == V_BASS)
        a *= band_now;
    da = (a - v->amp) / (float)n;
    /* a gate's edge glides over ~3 ms: no click */
    da = fm_clampf(da, -0.0035f, 0.006f);
    inc = v->f * bend;
    ix *= 0.15915f;                     /* radians to turns */
    for (i = 0; i < n; i++) {
        v->pc += inc;
        v->pm += inc * r;
        v->amp += da;
        o[i] += v->amp * (osc(v->pc + ix * osc(v->pm)) + (nz > 0.01f ? nz * snd_noise() : 0.0f));
    }
    v->pc -= fm_floorf(v->pc);
    v->pm -= fm_floorf(v->pm);
    v->t += (float)n * (1.0f / 44117.6f);
    if (v->t > 60.0f)
        v->t -= 27.3f;                  /* (a key held for a minute) */
    if (end && fm_fabsf(v->amp) < 0.0008f)
        v->on = 0;
}

/* ---- the recorded clips: 4-bit ADPCM at 16 kHz, tuned to the key when they have a note of their own ---- */
typedef struct { const uint8_t *d; uint32_t n, i; float ph, inc, vel, out; int32_t p, a, b; int8_t ix, key, loop; uint8_t on; } play_t;
#define NC 6
static play_t cl[NC];                   /* 0 speaks the words */
static const int16_t ST_[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static void clip_next(play_t *c)
{
    static const int8_t IX_[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int32_t q, st, code;
    if (c->i >= c->n) {
        if (!c->loop) { c->on = 0; return; }
        c->i = 0; c->p = 0; c->ix = 0;
    }
    code = c->d[c->i >> 1] >> (c->i & 1u ? 4 : 0) & 15;
    c->i++;
    st = ST_[(int)c->ix];
    q = st >> 3;
    if (code & 4) q += st;
    if (code & 2) q += st >> 1;
    if (code & 1) q += st >> 2;
    c->p = clamp(code & 8 ? c->p - q : c->p + q, -32768, 32767);
    c->ix = (int8_t)clamp(c->ix + IX_[code & 7], 0, 88);
    c->a = c->b;
    c->b = c->p;
}
/* 1: it plays; 0: that clip was never recorded. midi 0: as recorded. slot 0 is the voice's */
static int clip_start(uint32_t id, float midi, float vel, int key, int word)
{
    play_t *c = &cl[0];
    uint32_t i;
    float up = 0.0f;
    if (id >= C_NCLIP || !CLIP[id].n)
        return 0;
    if (!word) {
        for (c = &cl[1], i = 1; i < NC; i++) {
            if (!cl[i].on) { c = &cl[i]; break; }
            if (cl[i].i > c->i) c = &cl[i];
        }
        if (midi > 0.0f && CLIP[id].midi > 0.0f) {      /* the nearest octave of the key's note: it stays a dog */
            up = midi - CLIP[id].midi;
            up -= 12.0f * fm_floorf(up / 12.0f + 0.5f);
        }
    }
    *c = (play_t){.d = CLIP_D + CLIP[id].off, .n = CLIP[id].n, .inc = 16000.0f / 44117.6f * fm_exp2f(up / 12.0f), .vel = vel, .key = (int8_t)key, .loop = id == C_ENGINE, .on = 1};
    return 1;
}
static float clips_run(float dim)       /* one sample of all of them; the words push the rest down (dim) */
{
    float s = 0.0f;
    uint32_t i;
    for (i = 0; i < NC; i++) {
        play_t *c = &cl[i];
        if (!c->on) continue;
        c->ph += c->inc;
        while (c->ph >= 1.0f && c->on) { c->ph -= 1.0f; clip_next(c); }
        c->out += (((float)c->a + (float)(c->b - c->a) * c->ph) * (1.0f / 32768.0f) - c->out) * 0.6f;
        s += c->out * c->vel * (i ? dim : 1.0f);
    }
    return s;
}

/* the band: three little songs over C, A minor and G, half a beat at a time. Day bounces, rain falls, night is a
 * music box. Everything in them is C D E G A. The beach adds an off-beat, the snow adds bells */
static volatile uint32_t snd_song, snd_place;       /* 0 day, 1 rain, 2 night; 0 farm, 1 beach, 2 snow */
static void band_step(void)
{
    static const int8_t DAY[64] = {76,0,79,0,81,79,76,0, 72,0,76,0,74,72,0,0, 69,0,72,0,81,0,79,0, 74,0,76,0,79,0,0,0,
                                   76,0,79,0,84,0,81,0, 79,0,76,0,72,0,0,0, 81,79,76,0,72,0,74,0, 72,0,0,0,67,0,69,0};
    static const int8_t WET[64] = {84,0,0,79,0,0,76,0, 81,0,0,76,0,0,72,0, 79,0,0,76,0,0,72,0, 74,0,0,79,0,0,0,0,
                                   81,0,0,76,0,0,72,0, 84,0,0,81,0,0,76,0, 79,0,0,74,0,0,72,0, 76,0,0,0,0,0,0,0};
    static const int8_t NIGHT[64] = {79,0,0,0,76,0,0,0, 72,0,0,0,76,0,0,0, 79,0,0,0,81,0,0,0, 79,0,0,0,0,0,0,0,
                                     76,0,0,0,74,0,0,0, 72,0,0,0,74,0,0,0, 76,0,0,0,69,0,0,0, 72,0,0,0,0,0,0,0};
    static const uint8_t RD[8] = {48,45,45,43,48,45,45,48}, RW[8] = {45,48,45,43,45,48,43,45}, RN[8] = {48,45,48,43,45,48,45,48};
    uint32_t e = seq_i % 64u, bar = e / 8u, h = e % 8u, song = snd_song, deg;
    const int8_t *tune = song == 2u ? NIGHT : song == 1u ? WET : DAY;
    float root = (float)(song == 2u ? RN : song == 1u ? RW : RD)[bar];
    if (!(e & 1u))
        snd_beat++;
    if (band_now > 0.02f) {
        if (song == 0u && (h == 0 || h == 4))
            kick_t = 0.0f;
        if (song == 0u || (song == 1u && !(h & 1u)))
            shak_t = 0.0f;
        if (h == 0 || (song == 0u && (h == 3 || h == 6)) || (song == 1u && h == 4))
            snd_start(V_BASS, root + (h == 6 ? 7.0f : 0.0f), 5, h ? 0.55f : 0.8f, -1);
        if (tune[e])
            snd_start(song == 0u ? V_WOOD : V_CHIME, (float)tune[e], 5, (song == 0u ? 0.62f : 0.42f) * band_now, -1);
        if (snd_place == 1u && song != 2u && (h & 1u))
            snd_start(V_WOOD, root + (h & 2u ? 31.0f : 28.0f) - (root == 43.0f ? (h & 2u ? 0.0f : 4.0f) : root == 45.0f ? (h & 2u ? 4.0f : 4.0f) : 0.0f), 5, 0.26f * band_now, -1);
        if (snd_place == 2u && (h == 0 || h == 4) && !clip_start(C_BELLS, 0, 0.22f * band_now, -1, 0)) {
            deg = h ? 96 : 91;
            snd_start(V_CHIME, (float)deg, 5, 0.18f * band_now, -1);
        }
    }
    seq_i++;
}

static void clip_release(int key)
{
    uint32_t i;
    for (i = 1; i < NC; i++)
        if (cl[i].on && cl[i].loop && cl[i].key == key)
            cl[i].on = 0;
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    float buf[32];
    uint32_t i, k, d;
    float gain = (float)master_q12 / 4096.0f * snd_cap;
    for (d = 0; d < n; d += 32u) {
        uint32_t m = n - d < 32u ? n - d : 32u, act = 0;
        float rt = snd_rain, nrm;
        for (i = 0; i < m; i++)
            buf[i] = 0.0f;
        band_now += (snd_band - band_now) * 0.0009f;
        rain_now += (rt - rain_now) * 0.002f;
        seq_t += (float)m / 44117.6f * snd_bpm / 30.0f;
        if (seq_t >= 1.0f) {
            seq_t -= 1.0f;
            band_step();
        }
        for (k = 0; k < NV; k++)
            if (vo[k].on) {
                voice_run(&vo[k], buf, m);
                act += vo[k].kind <= V_BIRD;
            }
        nrm = act > 2u ? fm_rsqrtf(0.5f * (float)act) : 1.0f;    /* many friends at once are not louder */
        for (i = 0; i < m; i++) {
            float s, x, w = 0.0f;
            uint32_t base = 0;
            duck_now += (nrm * (cl[0].on ? 0.42f : 1.0f) - duck_now) * 0.0025f;
            s = buf[i] * duck_now + clips_run(duck_now) * 0.62f;
            if (kick_t < 0.3f) {
                float kf = 52.0f * kick_t + 1.1f * (1.0f - fm_expf(-kick_t * 38.0f));
                s += osc(kf) * 0.30f * band_now * fm_expf(-kick_t * 13.0f);
                kick_t += 1.0f / 44117.6f;
            }
            if (shak_t < 0.08f) {
                float z = snd_noise();
                s += (z - rn1) * 0.035f * band_now * fm_expf(-shak_t * 60.0f);
                rn1 = z;
                shak_t += 1.0f / 44117.6f;
            }
            if (rain_now > 0.003f) {
                float z = snd_noise();
                rn2 += (z - rn2) * 0.35f;
                s += (z - rn2) * 0.035f * rain_now;
            }
            /* a small room */
            x = s * 0.30f;
            for (k = 0; k < 4u; k++) {
                float y = (float)rvb[base + rvp[k]] * (1.0f / 32768.0f);
                rvl[k] += (y - rvl[k]) * 0.45f;
                rvb[base + rvp[k]] = (int16_t)(fm_clampf(x + rvl[k] * 0.78f, -0.99f, 0.99f) * 32767.0f);
                if (++rvp[k] >= RVN[k])
                    rvp[k] = 0;
                base += RVN[k];
                w += y;
            }
            {
                float y = (float)rvb[base + rvp[4]] * (1.0f / 32768.0f), q = w * 0.25f + y * 0.5f;
                rvb[base + rvp[4]] = (int16_t)(fm_clampf(q, -0.99f, 0.99f) * 32767.0f);
                if (++rvp[4] >= RVN[4])
                    rvp[4] = 0;
                w = y - q * 0.5f;
            }
            g_now += (gain - g_now) * 0.003f;
            s = fm_tanhf((s + w * 0.55f) * 1.25f) * g_now;      /* the ceiling: never past the grown-up's limit */
            if (fm_fabsf(s) > pk_max)
                pk_max = fm_fabsf(s);
            lr[2 * (d + i)] = lr[2 * (d + i) + 1] = (int32_t)(s * 8300000.0f);
        }
    }
}
void app_panic(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        vo[i].on = 0;
    for (i = 0; i < NC; i++)
        cl[i].on = 0;
    snd_band = band_now = 0.0f;
}
