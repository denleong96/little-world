/* SPDX-License-Identifier: MPL-2.0 */
/* Little World for the M-VAVE FM-1: a farm and a road for a two year old. The keyboard is a map: the left keys wake
 * what is on the left of the screen. No menus, no words, no wrong key. */
#ifdef PLAT_HOST
#include <string.h>
#endif
#include "app.h"
#include "fastmath.h"
void scr_send(const uint16_t *px);        /* app.c: a whole picture to the screen, which goes out by itself */
void scr_sync(void);                      /* .. waits for the last one to be gone */
#include "touch.h"
#include "sound.h"
#include "paint.h"

enum { ELE, COW, TRUCK, CAR, DOG, FROG, DUCK, BIRD, NF };
enum { FARM, BEACH, SNOW, NPLACE };
#define PI2 6.2831853f
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
static const uint8_t OWNER[16] = {ELE, ELE, COW, COW, TRUCK, TRUCK, CAR, CAR, DOG, DOG, FROG, FROG, DUCK, DUCK, BIRD, BIRD};
static const uint8_t PENTA[5] = {0, 2, 4, 7, 9};
static const float HOME_X[NF] = {27.0f, 74.0f, 50.0f, 136.0f, 116.0f, 162.0f, 209.0f, 211.0f}, HOME_Y[NF] = {168.0f, 166.0f, 213.0f, 235.0f, 184.0f, 168.0f, 166.0f, 104.0f};
static const uint32_t FIRE[14] = {0xFF5A4F, 0xFF8A3D, 0xFFC23D, 0xF7F06A, 0xB6E35A, 0x5AD47A, 0x4FD6C2,
                                  0x5AC8FF, 0x6C9BFF, 0x9B86FF, 0xD37BFF, 0xFF7AD0, 0xFFA0B0, 0xFFFFFF};

typedef struct {
    float x, y, z, vz, sq, vsq;         /* place; height above it; squash and its speed */
    float dir, spd, ph, act, pop, ear, vear, turn;
    float t_hold;                       /* how long a key has been held, 0 not */
    uint32_t held;                      /* its keys down */
    float blink;
    float trick, glance, gdir, vel, tap_t;    /* its trick, 1 to 0; looking round at a friend; how hard it was pressed */
    uint32_t taps;
    float vpop, ia, run;                /* popping up; its idle business, 1 to 0; its legs going */
    float again, midi;                  /* a held key's sound comes round again; its note */
    int8_t key;
} friend_t;
static friend_t fr[NF];
typedef struct { float x, y, vx, vy, t, life, r, g; uint32_t c; uint8_t k; } bit_t;     /* k 0 a dot, 1 a spark, 2 a ring, 3 a note, 4 a leaf */
#define NB_ 130
static bit_t bits[NB_];
static struct {
    float tod, tod_to;                  /* the hour, 0..24 round: 0 noon, 12 midnight */
    float rain, tempo, size;            /* 0..1, as shown */
    int32_t k2, k3, k4;                 /* the knobs' own counts (they fold: never a dead end) */
    float mill, mill_v, tree, tree_v, bal, bal_to, bal_x;
    float apple[5];                     /* 0 on the tree, > 0 falling or lying, seconds */
    float idle, look, sleep, dance, chase, ride, trip;
    uint8_t rode;
    float lively;                       /* how much he is playing: brings in the band */
    uint32_t keys, btn;
    uint32_t t_white, n_white, last_fr_ms[NF];
    float drops, t, beat;
    uint32_t beat_n;
    float star[11];
    uint32_t cap_ms, cap_on;            /* the grown-ups' volume */
    float beams;
    uint32_t place, place_to;           /* where they are, and where the truck is taking them */
    float trav;                         /* on the way: 0 not, then 0 to 1 as the land slides by */
    float cx, cy, cz, shake, gx, gy, bph, idle_t, groove, visit, wind, meteor, fish;    /* the camera; where everyone looks; the beat; small lives */
    uint32_t focus, lod;
    float draw;                         /* what a picture takes to draw, ms */
    float ms;
    float flower[10], build[NPLACE];    /* what he has grown and built */
    struct { float x, t; uint32_t on; } pump[3];
    float load, drop_t, eat, spray, call_t, fly, chew;
    uint32_t eat_i, presses, last_word, called, song_said, was_night;
    float reply_t, reply_m;
    uint32_t reply_k, say_id;
    float say_t;
} w;
static const uint8_t FLX[10] = {72, 7, 186, 56, 94, 48, 197, 88, 174, 143}, FLY_[10] = {124, 180, 146, 128, 128, 181, 143, 184, 147, 186};
typedef struct { uint32_t magic; uint8_t cap, r[3]; } settings_t;
static settings_t set;
#define SET_MAGIC 0x4C574C31u
static uint32_t rnd = 12345u;
static float rf(void) { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) * (1.0f / 16777216.0f); }
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static float c01(float x) { return fm_clampf(x, 0.0f, 1.0f); }
static float smooth(float x) { x = c01(x); return x * x * (3.0f - 2.0f * x); }
static float fold(int32_t v, int32_t n) { int32_t m = v % (2 * n); if (m < 0) m += 2 * n; return (float)(m > n ? 2 * n - m : m) / (float)n; }

static void bit(uint32_t k, float x, float y, float vx, float vy, float r, float life, float g, uint32_t c)
{
    static uint32_t at_;
    bits[at_++ % NB_] = (bit_t){x, y, vx, vy, 0.0f, life, r, g, c, (uint8_t)k};
}
static const uint32_t MINE[NF] = {0x7FA3D8, 0xF29BA3, 0xF0644C, 0x3FB6DC, 0xF2A04C, 0x8ACB43, 0xF7C93A, 0x6C9BFF};
static void quaver(uint32_t who)         /* its sound floats up as a note in its own colour */
{
    bit(3, fr[who].x + 14.0f * (rf() - 0.3f), fr[who].y - fr[who].z - 44.0f, -8.0f + 16.0f * rf(), -34.0f - 12.0f * rf(), 3.4f, 1.5f, 8.0f, MINE[who]);
}
static void stars_at(float x, float y, uint32_t c)
{
    uint32_t i;
    for (i = 0; i < 7u; i++) bit(1, x, y, 62.0f * fm_cosf((float)i * 0.9f), 62.0f * fm_sinf((float)i * 0.9f), 2.2f, 0.55f, 30.0f, i & 1u ? c : 0xFFF6DA);
}
static void splash(float x, float y, uint32_t n, float v)
{
    while (n--)
        bit(0, x + 14.0f * (rf() - 0.5f), y, 90.0f * v * (rf() - 0.5f), -v * (50.0f + 70.0f * rf()), 1.5f + 1.6f * rf(), 0.7f, 260.0f, 0xCFF3F2);
    bit(2, x, y, 0, 0, 16.0f * v, 0.7f, 0, 0xBFE9E6);
}
static void dust(float x, float y)
{
    bit(0, x, y, -20.0f + 40.0f * rf(), -8.0f - 14.0f * rf(), 3.0f + 2.0f * rf(), 0.6f, 0.0f, 0xF3E3C2);
}
static void firework(uint32_t c)
{
    float x = 34.0f + 172.0f * rf(), y = 26.0f + 42.0f * rf(), a;
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        a = PI2 * (float)i / 16.0f;
        bit(1, x, y, 74.0f * fm_cosf(a), 74.0f * fm_sinf(a), 2.6f, 1.0f, 46.0f, i & 1u ? c : 0xFFF6DA);
        if (!(i & 1u))
            bit(1, x, y, 38.0f * fm_cosf(a + 0.2f), 38.0f * fm_sinf(a + 0.2f), 2.2f, 0.8f, 40.0f, c);
    }
}

static void note(uint32_t kind, uint32_t i, float base, float vel, int key)     /* i: how far up C D E G A */
{
    uint32_t f = plat_lock();
    snd_start(kind, base + 12.0f * (float)(i / 5u) + (float)PENTA[i % 5u], i % 5u, vel, key);
    plat_unlock(f);
}

/* ---------------------------------------------------------------- what the keys do --- */
static void word(uint32_t id, uint32_t gap)      /* the voice: never over itself, never a chatterbox */
{
    uint32_t now = plat_ms(), f;
    if (w.last_word && now - w.last_word < gap)
        return;
    f = plat_lock();
    if (clip_start(id, 0.0f, 1.25f, -1, 1))
        w.last_word = now | 1u;
    plat_unlock(f);
}
static int clip(uint32_t id, float midi, float vel, int key)
{
    uint32_t f = plat_lock();
    int ok = clip_start(id, midi, vel, key, 0);
    plat_unlock(f);
    return ok;
}
static void fresh(void)                  /* the world as it always starts */
{
    w.tod_to = 0.0f;
    if (w.tod > 12.0f)
        w.tod -= 24.0f;
    w.k2 = 0; w.k3 = 5; w.k4 = 4;
}
static void new_day(void)                /* after a sleep: everything to be found and grown again */
{
    uint32_t i;
    for (i = 0; i < 10u; i++) w.flower[i] = i < 3u ? 0.55f : 0.12f;
    for (i = 0; i < 3u; i++) w.pump[i].on = 0;
    for (i = 0; i < NPLACE; i++) w.build[i] = 0.0f;
    for (i = 0; i < 5u; i++) w.apple[i] = 0.0f;
    w.load = 3.0f;
    w.place = w.place_to = FARM;
}
static void touch_world(void)
{
    if (w.sleep > 0.3f || w.idle > 120.0f) {
        fresh();
        new_day();
        word(C_W_HELLO, 500u);
    }
    w.idle = 0.0f;
    w.called = 0;
    w.call_t = 0.0f;
}
static void hop(friend_t *f, float v)
{
    f->vz = v;
    f->vsq = -5.0f;
    f->pop = fm_maxf(f->pop, 0.8f);
}
static void trick(uint32_t who)          /* three quick taps: something silly */
{
    friend_t *f = &fr[who];
    uint32_t i;
    if (f->trick > 0.0f)
        return;
    f->trick = 1.0f;
    w.focus = who;
    stars_at(f->x, f->y - 30.0f, MINE[who]);
    (void)clip(C_GIGGLE, 0.0f, 0.55f, -1);
    switch (who) {
    case ELE: w.spray = 1.6f; f->trick = 0.0f; break;
    case COW: f->vz = P_night > 0.5f ? 335.0f : 235.0f; break;      /* over the moon */
    case DOG: f->vz = 60.0f; break;                                 /* rolls over */
    case CAR: case FROG: f->vz = 235.0f; break;                     /* right over */
    case BIRD: w.fly = fm_maxf(w.fly, 1.7f); f->trick = 0.0f; break;
    case DUCK: splash(f->x, f->y, 12, 1.0f); break;                 /* tail up */
    default: for (i = 0; i < 6u; i++) dust(f->x - 40.0f, f->y); break;      /* the truck on its back wheels */
    }
}
static void poke(uint32_t who, uint32_t step_, float vel)     /* step_ 0 or 1; vel 0.4 a touch .. 1.5 a thump */
{
    static const float HOP[NF] = {58.0f, 78.0f, 74.0f, 92.0f, 108.0f, 156.0f, 74.0f, 100.0f};
    friend_t *f = &fr[who];
    uint32_t now = plat_ms(), other, i;
    f->act = 0.55f;
    f->ia = 0.0f;
    f->vel = vel;
    w.focus = who;
    if (vel > 1.2f) w.shake = 1.0f;
    quaver(who);
    f->taps = f->tap_t > 0.0f ? f->taps + 1u : 1u;
    f->tap_t = 0.55f;
    w.last_fr_ms[who] = now;
    if (!(who == FROG && w.ride > 0.0f) && f->trick <= 0.0f)
        hop(f, HOP[who] * (1.0f + 0.2f * (float)step_) * vel);
    if (vel > 1.2f)                      /* a thump: the neighbours feel it */
        for (i = 0; i < NF; i++)
            if (i != who && fr[i].z <= 0.0f) hop(&fr[i], 34.0f);
    if (f->taps >= 3u) {
        f->taps = 0;
        trick(who);
    }
    switch (who) {
    case TRUCK: w.beams = 1.0f; dust(f->x - 40.0f, f->y); break;
    case CAR: f->vear = -9.0f; dust(f->x - 26.0f, f->y); break;
    case DUCK: splash(f->x, f->y, 5, 0.7f); break;
    case BIRD: w.fly = fm_maxf(w.fly, 0.02f); break;
    case COW:                            /* a pumpkin on the ground is lunch */
        for (i = 0; i < 3u; i++)
            if (w.pump[i].on == 1u && w.pump[i].t > 0.7f) { w.pump[i].on = 2u; w.pump[i].t = 0.0f; break; }
        break;
    case DOG:                            /* so is an apple */
        if (w.eat <= 0.0f)
            for (i = 0; i < 5u; i++)
                if (w.apple[i] > 0.8f) { w.eat = 2.5f; w.eat_i = i; break; }
        break;
    default: break;
    }
    /* a neighbour looks round, and now and then answers with a small note of its own */
    other = who == NF - 1u ? who - 1u : who + 1u;
    if (rf() < 0.4f && who > 0u) other = who - 1u;
    fr[other].glance = 1.3f;
    fr[other].gdir = HOME_X[who] > HOME_X[other] ? 1.0f : -1.0f;
    if (rf() < 0.34f && w.dance <= 0.0f && w.reply_t <= 0.0f && !fr[other].held) {
        w.reply_t = 0.42f;
        w.reply_k = other;
    }
    /* what he does builds something here */
    if (w.place != FARM && w.build[w.place] < 1.0f)
        w.build[w.place] = fm_minf(1.0f, w.build[w.place] + 0.05f);
    /* the voice says who it is: the first time, then about one press in four */
    if (++w.presses % 4u == 1u)
        w.say_id = C_W_ELEPHANT + who, w.say_t = who == COW ? 0.95f : who == ELE ? 0.85f : 0.55f;    /* woof ... Dog */
    /* two friends together do something of their own */
    other = who == DOG ? DUCK : who == DUCK ? DOG : NF;
    if (other < NF && now - w.last_fr_ms[other] < 320u && w.dance <= 0.0f && w.chase <= 0.0f)
        w.chase = 4.2f;
    other = who == FROG ? TRUCK : who == TRUCK ? FROG : NF;
    if (other < NF && now - w.last_fr_ms[other] < 320u && w.dance <= 0.0f && w.ride <= 0.0f) {
        w.ride = 5.2f;
        w.trip = 0.0f;
    }
}

static uint32_t bits_of(uint32_t v) { uint32_t n = 0; for (; v; v &= v - 1u) n++; return n; }

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), now = plat_ms(), i, white = 0, down;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    down = keys & ~w.keys;
    for (i = 0; i < 16u; i++)
        white |= keys & 1u << WK[i];
    if (keys || btn)
        touch_world();
    /* the whole hand: five white keys at once, or four landing together */
    if (bits_of(white) >= 5u || (bits_of(white) >= 4u && now - w.t_white < 90u)) {
        if (!snd_chord)
            for (i = 0; i < NF; i++)
                hop(&fr[i], 90.0f + 8.0f * (float)i);
        snd_chord = 1;
        w.dance = 2.6f;
        w.chase = 0.0f;
    } else if (bits_of(white) < 3u) {
        snd_chord = 0;
    }
    if (bits_of(white) <= 1u)
        w.t_white = now;
    for (i = 0; i < 16u; i++) {
        uint32_t b = 1u << WK[i];
        if (down & b) {
            uint32_t s = i;
            while (s && OWNER[s - 1u] == OWNER[i])
                s--;
            uint32_t who = OWNER[i], tv = touch_vel(WK[i]);
            float v = 0.55f + 0.0045f * (float)(tv ? tv : 100u), m = 48.0f + 12.0f * (float)(i / 5u) + (float)PENTA[i % 5u];
            fr[who].midi = m; fr[who].key = (int8_t)WK[i]; fr[who].again = 0.0f;
            if (!(who == DOG && snd_night) && clip(C_ELEPHANT + who, m, 0.9f * v, WK[i]))
                note(V_WOOD, i, 48.0f, 0.45f * v, -1);      /* its real sound, on a soft note */
            else
                note(who, i, 48.0f, 0.9f * v, WK[i]);
            if (who == TRUCK)
                (void)clip(C_ENGINE, 0.0f, 0.42f, WK[i]);
            poke(who, i - s, 0.35f + 0.0072f * (float)(tv ? tv : 90u));
            fr[OWNER[i]].held |= b;
            w.lively = fm_minf(w.lively + 0.16f, 1.6f);
        }
    }
    for (i = 0; i < 11u; i++)
        if (down & 1u << BK[i]) {
            note(V_CHIME, i, 72.0f, 0.9f, -1);
            w.star[i] = 1.0f;
            w.lively = fm_minf(w.lively + 0.12f, 1.6f);
        }
    for (i = 0; i < NKEYS; i++)
        if (w.keys & ~keys & 1u << i) {
            uint32_t f = plat_lock(), k;
            snd_release((int)i);
            clip_release((int)i);
            plat_unlock(f);
            for (k = 0; k < NF; k++)
                fr[k].held &= ~(1u << i);
        }
    /* the grown-ups: FX and REC held together for three seconds, then SELECT sets the loudest it can go */
    if ((btn & (1u << B_FX | 1u << B_REC)) == (1u << B_FX | 1u << B_REC)) {
        if (!w.cap_ms)
            w.cap_ms = now | 1u;
        else if (now - w.cap_ms > 3000u && !w.cap_on)
            w.cap_on = now | 1u;
    } else {
        w.cap_ms = 0;
    }
    if (w.cap_on && now - w.cap_on > 6000u) {
        w.cap_on = 0;
        (void)plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    }
    for (i = 0; i < NB; i++)
        if (btn & ~w.btn & 1u << i) {
            firework(FIRE[i]);
            note(V_CHIME, i % 5u, 60.0f, 0.8f, -1);
            note(V_CHIME, i % 5u + 2u, 72.0f, 0.6f, -1);
            w.lively = fm_minf(w.lively + 0.08f, 1.6f);
        }
    for (i = 0; i < NE; i++) {
        if ((e = plat_enc((int)i)) == 0)
            continue;
        touch_world();
        e = clamp(e, -6, 6);
        switch (i) {
        case EN_K1: w.tod_to += (float)e; note(V_WOOD, 5u, 60.0f, 0.5f, -1); break;
        case EN_K2: w.k2 += e; note(V_WOOD, 7u, 60.0f, 0.5f, -1); break;
        case EN_K3: w.k3 += e; note(V_WOOD, 3u + (uint32_t)(6.0f * fold(w.k3, 10)), 60.0f, 0.5f, -1);
                    w.lively = fm_maxf(w.lively, 1.0f); break;
        case EN_K4: w.k4 += e; note(V_WOOD, 9u - (uint32_t)(8.0f * fold(w.k4, 10)), 60.0f, 0.5f, -1); break;
        case EN_SELECT:
            if (w.cap_on) {
                set.cap = (uint8_t)clamp((int32_t)set.cap + (e > 0 ? 1 : -1), 1, 8);
                w.cap_on = now | 1u;
                note(V_CHIME, 0u, 60.0f, 1.0f, -1);
            } else {
                w.mill_v = fm_clampf(w.mill_v + 2.4f * (float)e, -16.0f, 16.0f);
                note(V_WOOD, 5u + (rnd >> 20) % 5u, 60.0f, 0.55f, -1);
                (void)rf();
            }
            break;
        case EN_PRESET: {
            uint32_t k;
            w.tree_v += 9.0f * (e > 0 ? 1.0f : -1.0f);
            for (k = 0; k < 5u; k++)
                if (w.apple[k] == 0.0f) {
                    w.apple[k] = 0.001f;
                    break;
                }
            note(V_WOOD, 2u + k, 60.0f, 0.6f, -1);
            break;
        }
        default:
            w.bal_to += 0.09f * (float)e;
            note(V_CHIME, (uint32_t)(4.0f + 4.0f * fold((int32_t)(w.bal_to * 10.0f), 10)), 60.0f, 0.5f, -1);
            break;
        }
    }
    w.keys = keys;
    w.btn = btn;
}

/* ---------------------------------------------------------------- the world moves --- */
static void ease_home(friend_t *f, float home, float dt, float v)
{
    float d = home - f->x, s = v * dt;
    if (fm_fabsf(d) > 150.0f)           /* the short way is over the edge of the screen */
        d = d > 0 ? d - 320.0f : d + 320.0f;
    if (fm_fabsf(d) < 0.5f) { f->x = home; f->spd *= 0.8f; return; }
    s = fm_minf(s, fm_fabsf(d) * 4.0f * dt + 0.1f);
    f->x += d > 0 ? s : -s;
    f->spd = d > 0 ? s / dt : -s / dt;
}
static void wrap(friend_t *f)
{
    if (f->x > 280.0f) f->x -= 320.0f;
    if (f->x < -40.0f) f->x += 320.0f;
}

static void step(float dt)
{
    uint32_t i;
    float n, k = 1.0f - fm_expf(-dt * 5.0f), sz;
    w.t += dt;
    w.idle += dt;
    w.lively = fm_maxf(0.0f, w.lively - dt * (w.idle > 2.0f ? 0.34f : 0.05f));
    w.look += ((w.idle > 10.0f && w.idle < 110.0f ? 1.0f : 0.0f) - w.look) * k * 0.7f;
    if (w.idle > 120.0f) {               /* night falls by itself */
        float to = 12.0f, d = to - w.tod;
        while (d > 12.0f) d -= 24.0f;
        while (d < -12.0f) d += 24.0f;
        w.tod_to = w.tod + (fm_fabsf(d) < 0.02f ? 0.0f : d > 0 ? fm_minf(d, 0.5f) : fm_maxf(d, -0.5f));
    }
    w.sleep += ((w.idle > 128.0f ? 1.0f : 0.0f) - w.sleep) * k * (w.idle > 1.0f ? 0.12f : 1.5f);
    w.tod += (w.tod_to - w.tod) * k * 0.6f;
    if (w.tod > 24.0f && w.tod_to > 24.0f) { w.tod -= 24.0f; w.tod_to -= 24.0f; }
    if (w.tod < 0.0f && w.tod_to < 0.0f) { w.tod += 24.0f; w.tod_to += 24.0f; }
    w.rain += ((w.idle > 126.0f ? 0.0f : fold(w.k2, 8)) - w.rain) * k * 0.5f;
    if (P_night > 0.6f && !w.was_night && w.sleep < 0.2f && w.t > 6.0f) word(w.idle > 100.0f ? C_W_NIGHT : C_W_MOON, 1500u);
    w.was_night = P_night > 0.6f;
    if (w.rain > 0.5f && !w.song_said) { w.song_said = 1; word(w.place == SNOW ? C_W_SNOW : C_W_RAIN, 1500u); }
    if (w.rain < 0.2f) w.song_said = 0;
    snd_song = P_night > 0.6f ? 2u : w.rain > 0.5f ? 1u : 0u;
    snd_place = w.place;
    w.tempo += (fold(w.k3, 10) - w.tempo) * k;
    w.size += (fold(w.k4, 10) - w.size) * k;
    P_night = smooth(0.5f - 0.75f * fm_cosf(w.tod * (PI2 / 24.0f)) + 0.05f);
    P_rain = w.rain;
    snd_night = P_night > 0.6f;
    snd_rain = w.place == SNOW ? 0.0f : w.rain;
    snd_bpm = lerp(66.0f, 132.0f, w.tempo) * (snd_song == 2u ? 0.72f : 1.0f);
    snd_band = lerp(1.05f + 0.25f * smooth(w.lively), 0.55f, w.sleep);     /* the music never stops: it swells as he plays, hushes as they sleep */
    snd_cap = 0.05f + 0.95f * fm_exp2f(((float)set.cap - 8.0f) * 0.55f);
    w.bph += dt * snd_bpm / 60.0f;
    if (snd_beat != w.beat_n) { w.beat_n = snd_beat; w.beat = 1.0f; w.bph = 0.0f; }
    w.bph = fm_minf(w.bph, 1.0f);
    w.groove += ((w.sleep > 0.3f ? 0.0f : 0.45f + 0.55f * c01(w.lively) + (w.dance > 0.0f ? 0.5f : 0.0f)) - w.groove) * k * 0.5f;
    w.beat *= fm_expf(-dt * 7.0f);
    w.beams = fm_maxf(fr[TRUCK].t_hold > 0.0f || w.ride > 0.0f ? 1.0f : 0.0f, w.beams - dt * 1.6f);
    n = lerp(0.8f, 1.5f, w.tempo);       /* the whole world's speed */
    sz = lerp(0.72f, 1.42f, w.size);

    if (w.say_t > 0.0f && (w.say_t -= dt) <= 0.0f)
        word(w.say_id, 2600u);
    for (i = 0; i < NF; i++) {           /* a held key: its sound comes round again */
        static const float EVERY[NF] = {1.7f, 2.1f, 0.0f, 1.0f, 0.55f, 0.85f, 0.5f, 1.0f};
        friend_t *f = &fr[i];
        if (f->t_hold <= 0.0f || EVERY[i] == 0.0f || (i == DOG && snd_night)) { f->again = 0.0f; continue; }
        if ((f->again += dt * lerp(0.8f, 1.5f, w.tempo)) > EVERY[i]) {
            f->again = 0.0f;
            if (clip(C_ELEPHANT + i, f->midi, 0.5f, f->key)) f->act = fm_maxf(f->act, 0.3f);
        }
    }
    /* a friend answers */
    if (w.reply_t > 0.0f && (w.reply_t -= dt) <= 0.0f && w.sleep < 0.3f) {
        uint32_t o = w.reply_k, k2 = o * 2u;
        hop(&fr[o], 40.0f);
        fr[o].act = 0.4f;
        if (!clip(C_ELEPHANT + o, 48.0f + 12.0f * (float)(k2 / 5u) + (float)PENTA[k2 % 5u], 0.34f, -1))
            note(o, k2, 48.0f, 0.34f, -1);
    }
    /* left alone, they call him over, one at a time */
    if (w.idle > 10.0f && w.idle < 60.0f && (w.call_t += dt) > 5.0f) {
        w.call_t = 0.0f;
        w.reply_t = 0.05f;
        w.reply_k = (uint32_t)(rf() * 7.99f);
        if (w.called++ == 1u) word(C_W_COME, 4000u);
    }
    /* the elephant's trunk and the rain make things grow */
    if (fr[ELE].t_hold > 0.3f) w.spray = fm_maxf(w.spray, 0.2f);
    w.spray = fm_maxf(0.0f, w.spray - dt);
    if (w.spray > 0.0f && rf() < dt * 70.0f)
        bit(0, fr[ELE].x + 27.0f * sz, fr[ELE].y - 45.0f * sz - fr[ELE].z, 20.0f + 75.0f * rf(), -70.0f - 60.0f * rf(), 1.5f + 1.5f * rf(), 1.1f, 210.0f, 0xCFF3F2);
    for (i = 0; i < 10u; i++) {
        float g = (w.place != FARM ? 0.0f : w.rain > 0.3f ? 0.085f * w.rain : 0.0f) + (w.spray > 0.0f && FLX[i] < 125 && w.place == FARM ? 0.22f : 0.0f);
        w.flower[i] = fm_minf(1.0f, w.flower[i] + g * dt * (0.7f + 0.06f * (float)i));
    }
    /* the pumpkins that fell off, and the cow who likes them */
    for (i = 0; i < 3u; i++)
        if (w.pump[i].on) {
            w.pump[i].t += dt;
            if (w.pump[i].on == 2u) {
                float d = fr[COW].x + 17.0f - w.pump[i].x;
                w.pump[i].x += fm_clampf(d * 5.0f * dt, -90.0f * dt, 90.0f * dt);
                if (fm_fabsf(d) < 5.0f || w.pump[i].t > 2.5f) {
                    w.pump[i].on = 0;
                    w.chew = 1.8f;
                    stars_at(fr[COW].x + 20.0f, fr[COW].y - 24.0f, 0xF39A3F);
                    if (!clip(C_CRUNCH, 0.0f, 0.8f, -1)) note(V_WOOD, 6u, 48.0f, 0.8f, -1);
                    word(C_W_YUMMY, 2000u);
                }
            }
        }
    w.chew = fm_maxf(0.0f, w.chew - dt);
    if (fr[TRUCK].t_hold <= 0.0f && fm_fabsf(fr[TRUCK].x - HOME_X[TRUCK]) < 2.0f) w.load = fm_minf(3.0f, w.load + dt * 0.35f);
    /* from place to place: the land slides by, everyone runs along */
    if (w.trav > 0.0f) {
        float o = w.trav;
        w.trav += dt / 3.1f;
        if (o < 0.62f && w.trav >= 0.62f) word(w.place_to == FARM ? C_W_HOME : w.place_to == BEACH ? C_W_BEACH : C_W_SNOW, 900u);
        if (o < 0.8f && w.trav >= 0.8f && w.place_to == BEACH) (void)clip(C_WAVE, 0.0f, 0.6f, -1);
        if (rf() < dt * 16.0f) dust(fr[(uint32_t)(rf() * 1.99f) ? ELE : COW].x - 14.0f, 168.0f);
        if (w.trav >= 1.0f) {
            w.trav = 0.0f;
            w.place = w.place_to;
            w.drop_t = -1.2f;
            for (i = 0; i < 3u; i++) w.pump[i].on = 0;
        }
        w.lively = fm_maxf(w.lively, 0.9f);
        w.eat = 0.0f;
    }

    /* the camera: it leans to whoever he pressed, comes close for a trick, and swells with the beat */
    {
        const friend_t *f = &fr[w.focus];
        float z = 1.05f, tx = (f->x - 120.0f) * 0.10f, ty = 0.0f, lim;
        if (f->trick > 0.05f || (w.focus == ELE && w.spray > 0.25f && fr[ELE].t_hold <= 0.0f)) { z = 1.34f; tx = (f->x - 120.0f) * 0.9f; ty = (f->y - f->z - 125.0f) * 0.7f; }
        if (w.focus == BIRD && w.fly > 1.05f) { z = 1.12f; }
        if (w.chase > 0.0f) { z = 1.24f; tx = 60.0f; ty = 22.0f; }
        else if (w.ride > 0.0f) { z = 1.20f; tx = (fr[TRUCK].x - 120.0f) * 0.6f; ty = 18.0f; }
        else if (w.dance > 0.0f) { z = 1.06f + 0.035f * w.beat; tx = 0.0f; ty = 0.0f; }
        else if (w.trav > 0.0f) { z = 1.10f; tx = 0.0f; ty = 10.0f; }
        else if (w.eat > 0.0f && w.eat < 0.71f) { z = 1.28f; tx = fr[DOG].x - 120.0f; ty = 26.0f; }
        else if (w.sleep > 0.5f) { z = 1.07f + 0.02f * fm_sinf(w.t * 0.3f); tx = 0.0f; }
        w.cz += (z - w.cz) * k * 0.75f;
        w.cx += (tx - w.cx) * k * 0.75f;
        w.cy += (ty - w.cy) * k * 0.75f;
        w.shake = fm_maxf(0.0f, w.shake - dt * 3.2f);
        C_z = fm_maxf(w.cz, 1.03f);
        lim = 120.0f * (1.0f - 1.0f / C_z);
        C_x = fm_clampf(w.cx, -lim, lim);
        C_y = fm_clampf(w.cy + 2.6f * w.shake * fm_sinf(w.t * 61.0f), -60.0f, 90.0f * (1.0f - 1.0f / C_z));
        w.gx += (f->x - w.gx) * k; w.gy += (f->y - f->z - 24.0f - w.gy) * k;
    }
    /* small lives: someone always has something to do */
    w.wind = 0.6f + 0.4f * fm_sinf(w.t * 0.37f) + 0.5f * w.rain;
    if (w.sleep < 0.3f && w.trav <= 0.0f && (w.idle_t -= dt) <= 0.0f) {
        uint32_t o = (uint32_t)(rf() * 7.99f);
        w.idle_t = 0.9f + 1.4f * rf();
        if (!fr[o].held && fr[o].ia <= 0.0f && fr[o].act <= 0.0f && fr[o].trick <= 0.0f) {
            fr[o].ia = 1.0f;
            if (o == BIRD) quaver(BIRD);
        }
    }
    for (i = 0; i < NF; i++) fr[i].ia = fm_maxf(0.0f, fr[i].ia - dt * 0.5f);
    w.visit += dt; if (w.visit > 19.0f) w.visit = 0.0f;
    w.fish += dt; if (w.fish > 7.5f) w.fish = 0.0f;
    if (w.fish >= 1.0f && w.fish - dt < 1.0f && w.place != SNOW && w.trav <= 0.0f && w.sleep < 0.4f) splash(222.0f, 176.0f, 4, 0.5f);
    w.meteor += dt; if (w.meteor > 8.0f) w.meteor = 0.0f;
    if (rf() < dt * 0.8f * w.wind && w.sleep < 0.5f && !w.lod)
        bit(4, 250.0f, 60.0f + 90.0f * rf(), -46.0f - 30.0f * rf(), 6.0f, 2.6f, 5.0f, 3.0f, w.place == SNOW ? 0xFFFFFF : w.place == BEACH ? 0xFFF4E4 : rf() < 0.5f ? 0x8CBF4A : 0xF29BA3);

    w.dance = fm_maxf(0.0f, w.dance - dt);
    if (snd_chord) w.dance = fm_maxf(w.dance, 1.2f);
    for (i = 0; i < NF; i++) {
        friend_t *f = &fr[i];
        float was = f->z;
        f->t_hold = f->held ? f->t_hold + dt : 0.0f;
        f->act = fm_maxf(0.0f, f->act - dt);
        f->tap_t = fm_maxf(0.0f, f->tap_t - dt);
        f->glance = fm_maxf(0.0f, f->glance - dt);
        f->trick = fm_maxf(0.0f, f->trick - dt * (i == COW ? 0.8f : 1.15f));
        if (f->pop < 0.0f) f->pop += dt * 0.9f;                     /* waiting its turn to appear */
        else { f->vpop += ((1.0f - f->pop) * 210.0f - f->vpop * 13.0f) * dt; f->pop = fm_maxf(0.0f, f->pop + f->vpop * dt); }
        f->run += (((w.trav > 0.0f && w.trav < 0.94f) ? 1.0f : 0.0f) - f->run) * k * 1.3f;
        if (w.trav > 0.0f && (i == FROG || i == DUCK) && f->z <= 0.0f && w.ride <= 0.0f && i == FROG) hop(f, 95.0f);
        /* up and down, and the squash that comes with it */
        if (f->z > 0.0f || f->vz > 0.0f) {
            f->vz -= 480.0f * dt * n;
            f->z += f->vz * dt * n;
            if (f->z <= 0.0f && was > 0.0f) {
                f->z = 0.0f;
                f->vsq += fm_minf(8.5f, -f->vz * 0.055f);
                if (f->vz < -120.0f && i != FROG && i != DUCK) { dust(f->x - 12.0f, f->y); dust(f->x + 12.0f, f->y); }
                if (f->vz < -230.0f) w.shake = fm_maxf(w.shake, 0.6f);
                f->vz = f->vz < -90.0f && i != FROG ? -0.30f * f->vz : 0.0f;      /* and a little bounce after */
                if (i == FROG && w.ride <= 0.0f) {
                    if (f->vel > 1.1f || w.rain > 0.3f) { if (clip(C_SPLASH, 0.0f, 0.6f, -1)) word(C_W_SPLASH, 6000u); }
                    splash(f->x, f->y + 3.0f, w.rain > 0.3f ? 14 : 6, w.rain > 0.3f ? 1.3f : 0.8f);
                    if (w.rain > 0.3f && f->ph < 2.0f) { f->ph += 1.0f; f->vz = 120.0f - 30.0f * f->ph; } else f->ph = 0.0f;  /* puddle jumping */
                }
            }
        }
        f->vsq += (-f->sq * 260.0f - f->vsq * 13.0f) * dt;
        f->sq = fm_clampf(f->sq + f->vsq * dt, -0.35f, 0.4f);
        f->vear += (-(f->ear - f->spd * 0.006f) * 160.0f - f->vear * 9.0f) * dt;
        f->ear = fm_clampf(f->ear + f->vear * dt, -1.1f, 1.3f);
        f->blink -= dt;
        if (f->blink < -0.13f) f->blink = 1.5f + 4.0f * rf();
        if (w.dance > 0.0f && f->z <= 0.0f && w.beat > 0.8f)
            hop(f, 70.0f + 20.0f * rf());
    }

    {   /* the truck and the car: they drive while a key is down, and come home after */
        friend_t *f = &fr[TRUCK];
        if (f->t_hold > 0.22f || w.trav > 0.0f || (w.ride > 0.0f && w.trip > 0.55f && w.ride > 1.2f)) {
            f->spd += (95.0f * n - f->spd) * k;
            f->x = fm_minf(f->x + f->spd * dt, 172.0f);
            if (rf() < dt * 9.0f) dust(f->x - 40.0f * sz, f->y - 4.0f);
            if (w.place == FARM && w.load >= 1.0f && w.ride <= 0.0f && (w.drop_t += dt) > 0.75f && w.trav <= 0.0f && f->x > 45.0f && f->x < 225.0f) {
                w.drop_t = 0.0f;             /* one falls off the back */
                for (i = 0; i < 3u; i++)
                    if (!w.pump[i].on) {
                        w.pump[i].on = 1u; w.pump[i].t = 0.0f; w.pump[i].x = f->x - 36.0f;
                        w.load -= 1.0f;
                        note(V_WOOD, 3u, 48.0f, 0.7f, -1);
                        word(C_W_UHOH, 3000u);
                        break;
                    }
            }
            if (f->t_hold > 1.5f && w.trav <= 0.0f && w.chase <= 0.0f) {      /* still going: somewhere new */
                w.trav = 0.001f;
                w.place_to = (w.place + 1u) % NPLACE;
                f->t_hold = 0.3f;
            }
        } else ease_home(f, HOME_X[TRUCK], dt, 110.0f * n);
        f->turn += f->spd * dt / (9.0f * sz);
        f = &fr[CAR];
        if (f->t_hold > 0.22f) {
            f->spd += (185.0f * n - f->spd) * k;
            f->x += f->spd * dt;
            if (w.rain > 0.3f) {        /* through the puddles */
                if (rf() < dt * 60.0f)
                    bit(0, f->x - 22.0f, f->y - 3.0f, -50.0f - 90.0f * rf(), -60.0f - 90.0f * rf(), 1.6f + 1.8f * rf(), 0.8f, 280.0f, 0xCFF3F2);
            } else if (rf() < dt * 14.0f) dust(f->x - 30.0f * sz, f->y - 3.0f);
        } else ease_home(f, HOME_X[CAR], dt, 170.0f * n);
        wrap(f);
        f->turn += (f->spd + 120.0f * f->run) * dt / (7.0f * sz);
        if (f->run > 0.4f && rf() < dt * 6.0f) dust(f->x - 30.0f * sz, f->y - 3.0f);
    }
    {   /* the dog chases its tail, or the duck */
        friend_t *f = &fr[DOG], *d = &fr[DUCK];
        int spin = w.eat <= 0.0f && f->t_hold > 0.28f && P_night < 0.6f && w.chase <= 0.0f;
        if (w.chase > 0.0f) {
            float c = fm_sinf((4.2f - w.chase) * 2.99f * 1.5f), v;
            w.chase = w.chase - dt;
            v = d->x;
            d->x += (194.0f + 34.0f * c - d->x) * k * 1.6f;
            d->dir = d->x > v ? 1.0f : -1.0f;
            d->spd = 60.0f;
            v = f->x;
            f->x += (186.0f + 38.0f * fm_sinf((4.2f - w.chase) * 2.99f * 1.5f - 0.75f) - f->x) * k * 1.6f;
            f->y += (189.0f - f->y) * k;
            f->dir = f->x > v ? 1.0f : -1.0f;
            f->ph += dt * 26.0f;
            f->spd = 60.0f;
            if (rf() < dt * 10.0f) dust(f->x, f->y);
            if (rf() < dt * 8.0f) splash(d->x, d->y, 2, 0.6f);
        } else if (w.eat > 0.0f) {      /* to the apple, and crunch */
            static const float AX_[5] = {-13, 8, -2, 15, -20};
            float to = 118.0f + 1.7f * AX_[w.eat_i] - 20.0f, d2 = to - f->x;
            w.eat -= dt;
            f->x += fm_clampf(d2, -95.0f * dt, 95.0f * dt);
            f->dir += (1.0f - f->dir) * k * 2.0f;
            f->ph += dt * 24.0f;
            f->spd = fm_fabsf(d2) > 1.0f ? 60.0f : 0.0f;
            if (fm_fabsf(d2) < 1.5f && w.apple[w.eat_i] > 0.0f) {
                w.apple[w.eat_i] = -14.0f;
                w.eat = 0.7f;
                f->act = 0.7f;
                if (!clip(C_CRUNCH, 0.0f, 0.8f, -1)) note(V_WOOD, 8u, 48.0f, 0.8f, -1);
                word(C_W_YUMMY, 2000u);
                stars_at(f->x + 20.0f, f->y - 14.0f, 0xF0644C);
            }
        } else if (spin) {
            f->ph += dt * 24.0f * n;
            f->turn += dt * 8.5f * n;
            f->dir = fm_cosf(f->turn);
            f->x = HOME_X[DOG] + 9.0f * fm_sinf(f->turn);
            if (rf() < dt * 12.0f) dust(f->x + 20.0f * (rf() - 0.5f), f->y);
            f->spd = 60.0f;
        } else {
            float o = f->x;
            ease_home(f, HOME_X[DOG], dt, 90.0f);
            f->y += (HOME_Y[DOG] - f->y) * k;
            if (fm_fabsf(f->x - o) > 0.3f) { f->ph += dt * 22.0f; f->dir = f->x > o ? 1.0f : -1.0f; }
            else { f->turn = 0.0f; f->dir += ((f->glance > 0.2f ? f->gdir : 1.0f) - f->dir) * k * 2.0f; f->spd = 0.0f; }
        }
        if (w.chase <= 0.0f) {
            if (d->t_hold > 0.25f) {
                float o = d->x;
                d->ph += dt * 1.9f * n;
                d->x += (196.0f + 32.0f * fm_cosf(d->ph) - d->x) * k;
                d->dir += ((d->x > o ? 1.0f : -1.0f) - d->dir) * k * 2.5f;
                d->spd = 40.0f;
                if (rf() < dt * 5.0f) bit(2, d->x - d->dir * 12.0f, d->y + 2.0f, 0, 0, 13.0f, 0.9f, 0, 0xBFE9E6);
            } else {
                float o = d->x;
                d->ph = 0.0f;
                ease_home(d, HOME_X[DUCK], dt, 46.0f);
                d->dir += ((d->x - o > 0.15f ? 1.0f : d->glance > 0.2f && d->x - o > -0.1f ? d->gdir : -1.0f) - d->dir) * k * 2.0f;
            }
        }
    }
    {   /* the elephant and the cow look about; the bird flies its rounds */
        friend_t *f = &fr[ELE], *b = &fr[BIRD];
        f->dir += ((f->glance > 0.2f ? f->gdir : 1.0f) - f->dir) * k * 1.6f;
        f = &fr[COW];
        f->dir += ((f->glance > 0.2f ? f->gdir : 1.0f) - f->dir) * k * 1.6f;
        if (b->t_hold > 0.25f) w.fly = fm_maxf(w.fly, 1.0f);
        if (w.trav > 0.0f) w.fly = fm_maxf(w.fly, 0.3f);
        if (w.fly > 0.05f) {
            float ox = b->x;
            w.fly -= dt;
            b->ph += dt * 2.6f * n;
            b->x += (128.0f + 86.0f * fm_cosf(b->ph) - b->x) * k;
            b->y += (62.0f + 36.0f * fm_sinf(b->ph * 2.0f) - b->y) * k;
            b->z = 0.0f; b->vz = 0.0f;
            b->dir += ((b->x > ox ? 1.0f : -1.0f) - b->dir) * k * 2.0f;
            b->spd = 60.0f;
        } else {
            float ox = b->x;
            w.fly = 0.0f;
            b->ph = 0.0f;
            b->x += fm_clampf(HOME_X[BIRD] - b->x, -110.0f * dt, 110.0f * dt);
            b->y += (HOME_Y[BIRD] - b->y) * k * 0.8f;
            b->spd = fm_fabsf(HOME_X[BIRD] - b->x) > 2.0f ? 60.0f : 0.0f;
            b->dir += ((b->spd > 0.0f ? (b->x > ox ? 1.0f : -1.0f) : b->glance > 0.2f ? b->gdir : -1.0f) - b->dir) * k * 2.0f;
        }
    }
    {   /* the frog rides in the truck */
        friend_t *f = &fr[FROG];
        if (w.ride > 0.0f) {
            float tx = fr[TRUCK].x - 19.0f * sz, ty = fr[TRUCK].y - 25.0f * sz - fr[TRUCK].z, u;
            w.ride -= dt;
            w.trip += dt;
            if (w.ride > 0.75f) {
                u = smooth(w.trip / 0.6f);
                f->x = lerp(HOME_X[FROG], tx, u);
                f->y = lerp(HOME_Y[FROG], ty, u) - 70.0f * u * (1.0f - u) * 4.0f * (w.trip < 0.6f);
            } else {
                u = smooth(1.0f - w.ride / 0.75f);
                f->x = lerp(tx, HOME_X[FROG], u);
                f->y = lerp(ty, HOME_Y[FROG], u) - 70.0f * u * (1.0f - u) * 4.0f;
                if (w.ride <= 0.0f) splash(HOME_X[FROG], HOME_Y[FROG] + 3.0f, 12, 1.0f);
            }
        } else { f->x = HOME_X[FROG]; f->y = HOME_Y[FROG]; }
    }

    w.mill_v += ((0.5f + 1.2f * w.rain) - w.mill_v) * dt * 0.7f;
    w.mill += w.mill_v * dt;
    w.tree_v += (-w.tree * 120.0f - w.tree_v * 5.0f) * dt;
    w.tree += w.tree_v * dt;
    for (i = 0; i < 5u; i++)
        if (w.apple[i] != 0.0f) {        /* > 0: fallen, until the dog has it; < 0: a new one grows */
            float o = w.apple[i];
            w.apple[i] += dt;
            if ((o < 0.0f && w.apple[i] >= 0.0f) || w.apple[i] > 45.0f) w.apple[i] = 0.0f;
        }
    w.bal += (w.bal_to - w.bal) * k * 0.35f;
    for (i = 0; i < 11u; i++)
        w.star[i] = fm_maxf(0.0f, w.star[i] - dt * 0.75f);
    for (i = 0; i < NB_; i++) {
        bit_t *b = &bits[i];
        if (b->t >= b->life) continue;
        b->t += dt;
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        b->vy += b->g * dt;
        if (b->k == 1u) { b->vx *= 1.0f - 2.2f * dt; b->vy *= 1.0f - 2.2f * dt; }
    }
    w.drops += dt * 330.0f;
}

/* ---------------------------------------------------------------- pictures --- */
#define INK 0x3A2A3C
static void eye(float x, float y, float r, const friend_t *f)
{
    float sh = f->blink < 0.0f || w.sleep > 0.5f ? 0.12f : 1.0f, d = f->dir < 0.0f ? -1.0f : 1.0f, gx = 0.0f, gy = 0.0f;
    if (sh > 0.5f && (f->trick > 0.0f || w.dance > 0.0f || (w.chase > 0.0f && f != &fr[DUCK]))) {      /* laughing: two little hills */
        limb(x - r * 1.05f, y + r * 0.35f, x, y - r * 0.6f, r * 0.75f, INK);
        limb(x, y - r * 0.6f, x + r * 1.05f, y + r * 0.35f, r * 0.75f, INK);
        return;
    }
    if (f != &fr[w.focus] && w.look < 0.4f) { gx = fm_clampf((w.gx - f->x) / 50.0f, -1.0f, 1.0f) * d; gy = fm_clampf((w.gy - f->y + 24.0f) / 60.0f, -1.0f, 1.0f); }
    x += gx * r * 0.42f; y += gy * r * 0.35f;
    r *= 1.0f + 0.18f * w.look;
    el(x, y, r, r * sh, 0, INK);
    if (sh > 0.5f) { P_raw = 1; el(x + r * 0.3f, y - r * 0.35f, r * 0.38f, r * 0.38f, 0, 0xFFFFFF); el(x - r * 0.3f, y + r * 0.35f, r * 0.18f, r * 0.18f, 0, 0xB9A9C4); P_raw = 0; }
}
static void place(uint32_t i, float s, float rot)       /* the friend's own transform: feet at 0, 0 */
{
    const friend_t *f = &fr[i];
    float breath = 0.018f * fm_sinf(w.t * (w.sleep > 0.5f ? 1.6f : 2.8f) + (float)i * 1.7f), q = f->sq + breath;
    float sc = s * f->pop * lerp(0.72f, 1.42f, w.size) * 1.0f, st = fm_clampf(f->vz * 0.0008f, -0.10f, 0.15f) * (f->z > 0.5f);
    float gr = w.groove * (f->z > 1.0f || f->trick > 0.0f ? 0.0f : 1.0f), side = ((w.beat_n + i) & 1u) ? 1.0f : -1.0f, lift = fm_sinf(3.1416f * w.bph);
    float u = 1.0f - f->trick, h = i == CAR ? 14.0f : i == TRUCK ? 0.0f : i == DUCK ? 8.0f : 20.0f, d = f->dir;
    if (f->trick > 0.0f)
        rot += i == TRUCK ? -0.42f * fm_sinf(3.1416f * u) : i == DUCK ? 1.75f * fm_sinf(3.1416f * u) * (d < 0.0f ? -1.0f : 1.0f) : (i == CAR ? -PI2 : PI2) * smooth(u * 1.15f) * (d < 0.0f ? -1.0f : 1.0f);
    if (sc < 0.0f) sc = 0.0f;
    q -= st;                             /* it stretches as it flies, and dances to the music when it stands */
    if (f->run < 0.3f) {
        if (i == TRUCK || i == CAR) q += 0.030f * gr * lift; else { q -= 0.055f * gr * lift; rot += 0.050f * gr * side * lift; }
    }
    if (i == TRUCK || i == CAR || i == FROG) d = 1.0f;
    if (fm_fabsf(d) < 0.12f) d = d < 0.0f ? -0.12f : 0.12f;
    h = f->trick > 0.0f ? h : 0.0f;
    at(f->x, f->y - f->z - h * sc - (i <= COW || i == DOG || i == DUCK ? 3.0f * f->run * fm_fabsf(fm_sinf(w.t * 11.0f + (float)i)) : 0.0f), sc * (1.0f + q) * d, sc * (1.0f - q), rot);
    X_x += X_c * h;                      /* it turns about its middle, not its feet */
    X_y += X_d * h;
}
static void sub(float x, float y, float rot)     /* a part of a friend that turns on its own (a head) */
{
    float c = fm_cosf(rot), s = fm_sinf(rot), a = X_a, b = X_b, cc = X_c, d = X_d;
    X_x += a * x + cc * y; X_y += b * x + d * y;
    X_a = a * c + cc * s; X_b = b * c + d * s; X_c = cc * c - a * s; X_d = d * c - b * s;
}
static void leg(float x, float top, float len, float wd, float sw, uint32_t c, uint32_t hoof)     /* swings from the hip */
{
    float a = X_a, b = X_b, cc = X_c, d = X_d, xx = X_x, yy = X_y;
    sub(x, top, sw);
    box(-wd * 0.5f, -2.0f, wd, len + 2.0f, wd * 0.36f, c);
    box(-wd * 0.5f, len - 3.0f, wd, 3.0f, 1.2f, hoof);
    X_a = a; X_b = b; X_c = cc; X_d = d; X_x = xx; X_y = yy;
}
static void shadow(uint32_t i, float r)
{
    float s = lerp(0.72f, 1.42f, w.size) * fm_maxf(0.0f, fr[i].pop);
    at0();
    P_al = 0.25f;
    el(fr[i].x, fr[i].y + 0.5f, r * s * (1.0f - fr[i].z * 0.006f), 3.4f * s, 0, 0x2B2140);
    P_al = 1.0f;
}
static void wheel(float x, float y, float r, float a, uint32_t hub)
{
    el(x, y, r, r, 0, 0x2E2536);
    el(x, y, r * 0.56f, r * 0.56f, 0, hub);
    limb(x - r * 0.4f * fm_cosf(a), y - r * 0.4f * fm_sinf(a), x + r * 0.4f * fm_cosf(a), y + r * 0.4f * fm_sinf(a), r * 0.2f, 0x6B5A66);
    limb(x + r * 0.4f * fm_sinf(a), y - r * 0.4f * fm_cosf(a), x - r * 0.4f * fm_sinf(a), y + r * 0.4f * fm_cosf(a), r * 0.2f, 0x6B5A66);
}
static void draw_frog(void);
static void draw_truck(void)
{
    const friend_t *f = &fr[TRUCK];
    float b = f->ear * 3.0f, jig = fm_fabsf(f->spd) > 20.0f ? 0.8f * fm_sinf(w.t * 34.0f) : 0.0f;
    shadow(TRUCK, 40.0f);
    place(TRUCK, 1.0f, fm_clampf(f->spd, -60.0f, 90.0f) * -0.0004f);
    X_y += jig;
    /* the load: pumpkins */
    if (w.load >= 0.9f) {
    el(-31, -31 - 2.6f * f->z * 0.10f - fm_fabsf(b), 7.5f, 6.5f, 0, 0xE8792B);
    el(-31, -31 - 2.6f * f->z * 0.10f - fm_fabsf(b), 3.2f, 6.5f, 0, 0xF39A3F);
    limb(-31, -37 - 0.26f * f->z, -29.5f, -40 - 0.26f * f->z, 2.4f, 0x5E7F3A);
    }
    if (w.load >= 1.9f) {
    el(-7, -31 - 3.4f * f->z * 0.10f - fm_fabsf(b), 7.5f, 6.5f, 0, 0xE8792B);
    el(-7, -31 - 3.4f * f->z * 0.10f - fm_fabsf(b), 3.2f, 6.5f, 0, 0xF39A3F);
    limb(-7, -37 - 0.34f * f->z, -5.5f, -40 - 0.34f * f->z, 2.4f, 0x5E7F3A);
    }
    if (w.load >= 2.9f) {
    el(-19, -34 - 0.5f * f->z - fm_fabsf(b), 8.5f, 7.5f, 0, 0xF08A32);
    el(-19, -34 - 0.5f * f->z - fm_fabsf(b), 3.6f, 7.5f, 0, 0xF7AB4D);
    limb(-19, -41 - 0.5f * f->z, -17, -45 - 0.5f * f->z, 2.6f, 0x5E7F3A);
    }
    if (w.ride > 0.0f) {                /* the frog behind the bed's side */
        draw_frog();
        place(TRUCK, 1.0f, fm_clampf(f->spd, -60.0f, 90.0f) * -0.0004f);
        X_y += jig;
    }
    box(1, -48, 25, 40, 7, 0xD8432F);                               /* the cab */
    box(20, -30, 21, 22, 6, 0xD8432F);                              /* its nose */
    box(6, -43, 17, 17, 4, 0xCDECEB);                               /* the window, a cat at the wheel */
    el(14, -29, 7.0f, 6.0f, 0, 0x6C6378);
    tri(8, -33, 9, -40, 13.5f, -35, 0x6C6378);
    tri(15.5f, -35, 20, -40, 20.5f, -33, 0x6C6378);
    eye(12.2f, -31, 1.3f, f);
    eye(17.4f, -31, 1.3f, f);
    if (f->ia > 0.0f) el(14.9f, -26.4f, 1.6f, 3.0f * smooth(fm_sinf(3.1416f * f->ia)), 0, 0x6E1F2C);
    el(14.9f, -28.6f, 1.1f, 0.8f, 0, 0xF2A7A0);
    box(3, -26.5f, 23, 5, 1, 0xD8432F);
    box(-43, -28, 45, 17, 3, 0xB53325);                             /* the bed */
    box(-43, -23, 45, 3.4f, 1, 0xF6DDB4);
    box(-44, -12, 86, 5, 2.4f, 0x4A3B4C);
    box(38, -13, 6, 6, 2, 0xE9DFD0);
    P_raw = w.beams > 0.1f;
    el(39.5f, -20, 3.2f, 4.2f, 0, w.beams > 0.1f ? 0xFFF2A8 : 0xF6DDB4);
    P_raw = 0;
    wheel(-26, -8.5f, 9.5f, f->turn, 0xF6DDB4);
    wheel(25, -8.5f, 9.5f, f->turn, 0xF6DDB4);
    if (w.beams > 0.02f && P_night > 0.1f) {
        P_raw = 1;
        P_al = 0.6f * P_night * w.beams;
        { float p[8] = {41, -23, 72, -29, 72, -5, 41, -17}; poly(p, 4, 0xFFF0A0); }
        P_al *= 0.45f;
        { float p[8] = {72, -29, 100, -35, 100, 4, 72, -5}; poly(p, 4, 0xFFF0A0); }
        P_al = 1.0f;
        P_raw = 0;
    }
}
static void draw_car(void)
{
    const friend_t *f = &fr[CAR];
    float e = f->ear, j = fm_fabsf(f->spd) > 40.0f || f->run > 0.4f ? 0.7f * fm_sinf(w.t * 41.0f) : 0.0f;
    shadow(CAR, 29.0f);
    place(CAR, 1.0f, fm_clampf(f->spd, -60.0f, 200.0f) * -0.0004f);
    X_y += j;
    if (f->spd > 110.0f || f->run > 0.6f) { uint32_t z; P_al = 0.5f; for (z = 0; z < 4u; z++) { float o = cyc(w.t * 260.0f + 37.0f * (float)z, 60.0f); limb(-38 - o, -6 - 8 * (float)z, -56 - o, -6 - 8 * (float)z, 1.4f, 0xFFFFFF); } P_al = 1.0f; }
    e = fm_maxf(e, 0.75f * f->run) + 0.35f * fm_sinf(3.1416f * f->ia) * fm_sinf(w.t * 12.0f);
    {   /* the rabbit: its ears stream back as it goes */
        float ex = -7.0f - 13.0f * c01(e), ey = -52.0f + 13.0f * c01(e) - 4.0f * fm_minf(e, 0.0f), fl = e > 0.4f ? 2.0f * fm_sinf(w.t * 30.0f) : 0.0f;
        limb(-6, -34, ex - 1, ey + fl, 5.4f, 0xE7D3BE);
        limb(-1, -35, ex + 6, ey - 1 - fl, 5.4f, 0xF8EBDC);
        limb(-0.6f, -36, ex + 5.6f, ey + 0.5f - fl, 2.2f, 0xF2A7A0);
        limb(-8, -21, -16 - 10 * c01(e), -21 - 3 * c01(e) + fl, 4.5f, 0xF2B632);     /* a scarf */
        el(-2, -20, 8, 7, 0, 0xE7D3BE);
        el(-1, -28, 9.2f, 8.4f, 0, 0xF8EBDC);
        box(-9, -22.5f, 15, 4.6f, 2.2f, 0xF2B632);
        eye(1.8f, -29.5f, 1.7f, f);
        el(6.8f, -26.8f, 1.5f, 1.1f, 0, 0xE58A86);
        el(0.2f, -25.4f, 2.0f, 1.3f, 0, 0xF6C3B4);
    }
    limb(11, -17, 6.5f, -28, 2.4f, 0xE9F6F4);
    box(-30, -19, 60, 13, 6.4f, 0x2F9FC4);
    box(-30, -12.5f, 60, 3.2f, 1.5f, 0xF6F0DC);
    el(-21, -17.5f, 8, 4, 0, 0x2F9FC4);
    el(28, -14.5f, 2.6f, 3.2f, 0, 0xFFF2B8);
    box(-32, -10, 5, 4, 1.8f, 0xE9DFD0);
    wheel(-17, -7, 7.4f, f->turn, 0xF6F0DC);
    wheel(17, -7, 7.4f, f->turn, 0xF6F0DC);
}
static void draw_ele(void)
{
    const friend_t *f = &fr[ELE];
    float up = f->act > 0.0f || w.spray > 0.0f || f->held ? 1.0f : 0.12f + 0.12f * fm_sinf(w.t * 1.3f) + 0.75f * fm_sinf(3.1416f * f->ia), flap = (0.10f + 0.16f * (f->ia > 0.0f || f->act > 0.0f)) * fm_sinf(w.t * (f->act > 0.0f ? 16.0f : f->ia > 0.0f ? 9.0f : 1.8f)) + 0.012f * f->vz * 0.2f;
    static float u_;
    float x = 25, y = -31, a, sw = fm_sinf(w.t * 1.9f);
    int i;
    u_ += (up - u_) * 0.22f;
    if (w.sleep > 0.5f) u_ = 0.0f;
    shadow(ELE, 23.0f);
    place(ELE, 0.80f, 0);
    limb(-19, -26, -26 + sw, -14, 2.4f, 0x7288A0); el(-26 + sw, -13, 2.2f, 3, 0, 0x5C7086);
    leg(-8.5f, -13, 13, 9, 0.55f * f->run * fm_sinf(w.t * 11.0f + 2.4f), 0x7288A0, 0xCFD8E0); leg(12.5f, -13, 13, 9, 0.55f * f->run * fm_sinf(w.t * 11.0f + 5.4f), 0x7288A0, 0xCFD8E0);
    el(-1, -25, 21, 16, 0, 0x93A9BF);
    leg(-14, -15, 15, 10, 0.55f * f->run * fm_sinf(w.t * 11.0f), 0x93A9BF, 0xE9EEF2); leg(7, -15, 15, 10, 0.55f * f->run * fm_sinf(w.t * 11.0f + 3.1f), 0x93A9BF, 0xE9EEF2);
    el(-3, -17, 13, 5, 0, 0xA5B8CB);
    el(17, -36, 12.5f, 12, 0, 0x93A9BF);
    a = lerp(1.35f, 0.75f, u_);              /* the trunk: hangs, or curls up */
    for (i = 0; i < 6; i++) {
        float nx = x + 4.8f * fm_cosf(a), ny = y + 4.8f * fm_sinf(a);
        limb(x, y, nx, ny, 7.6f - 0.7f * (float)i, i & 1 ? 0x8BA1B8 : 0x93A9BF);
        x = nx; y = ny;
        a += lerp(0.06f - 0.03f * (float)i, -0.62f, u_);
    }
    tri(22, -30, 27, -29, 27, -24, 0xFFF8E8);
    eye(20, -39, 2.1f, f);
    el(16, -31, 2.8f, 1.9f, 0, 0xE9A3AB);
    el(5, -36, 10, 12.5f, 0.12f + flap, 0x7288A0);
    el(5.6f, -35, 6.6f, 9, 0.12f + flap, 0xDFA9B4);
}
static void draw_cow(void)
{
    const friend_t *f = &fr[COW];
    float moo = f->act > 0.1f || f->held ? 1.0f : 0.0f, ch = w.chew > 0.0f ? 1.6f * fm_sinf(w.t * 17.0f) : 0.0f, down = 0.0f, sw = fm_sinf(w.t * 2.3f);
    uint32_t i;
    for (i = 0; i < 3u; i++) if (w.pump[i].on == 2u) down = 13.0f;
    down += 15.0f * smooth(fm_sinf(3.1416f * f->ia) * 1.6f);     /* a mouthful of grass */
    if (f->ia > 0.15f && f->ia < 0.8f) ch = 1.3f * fm_sinf(w.t * 13.0f);
    if (w.sleep > 0.5f) down = 6.0f;
    shadow(COW, 21.0f);
    place(COW, 0.80f, 0);
    limb(-21, -27, -26 + 2 * sw, -13, 2.2f, 0xE9DCCB); el(-26 + 2 * sw, -11, 2.6f, 4, 0, 0x5A4038);
    leg(-11, -12, 12, 6, 0.6f * f->run * fm_sinf(w.t * 12.0f + 2.2f), 0xD9CBBB, 0x4A3B4C); leg(13, -12, 12, 6, 0.6f * f->run * fm_sinf(w.t * 12.0f + 5.2f), 0xD9CBBB, 0x4A3B4C);
    el(-1, -14, 6, 4, 0, 0xF0A9A6);
    box(-22, -33, 42, 21, 9, 0xFFF8EC);
    el(-11, -27, 8, 6, 0.3f, 0x6B4A3C); el(7, -20, 6, 4.6f, -0.2f, 0x6B4A3C);
    leg(-16.5f, -14, 14, 7, 0.6f * f->run * fm_sinf(w.t * 12.0f), 0xFFF8EC, 0x4A3B4C); leg(7.5f, -14, 14, 7, 0.6f * f->run * fm_sinf(w.t * 12.0f + 3.1f), 0xFFF8EC, 0x4A3B4C);
    limb(14, -27, 19, -35 + down, 11, 0xFFF8EC);
    limb(12, -25, 21, -24.5f, 2.6f, 0x3E77B5); el(18, -21.5f, 3, 3.2f, 0, 0xF7C93A);
    sub(20, -39 + down, moo * -0.22f);
    limb(-5, -8, -8, -13, 2.8f, 0xE4CFA0); limb(5, -8, 8, -13, 2.8f, 0xE4CFA0);
    el(-10, -4, 5, 2.8f, 0.35f, 0x6B4A3C); el(10, -4, 5, 2.8f, -0.35f, 0xFFF8EC);
    el(0, -1, 9, 10, 0, 0xFFF8EC);
    el(-4.5f, -3, 4.6f, 6, 0.2f, 0x6B4A3C);
    if (moo > 0.0f && ch == 0.0f) el(1, 11.5f, 5.6f, 4.2f, 0, 0x6E1F2C);
    el(1 + ch, 6.5f, 9, 5.8f, 0, 0xF3B2AC);
    if (f->ia > 0.0f && f->ia < 0.62f) { limb(7 + ch, 9, 13 + ch, 7, 1.3f, 0x57A857); limb(7 + ch, 9, 13 + ch, 11, 1.3f, 0x4C8A3F); }
    el(-2 + ch, 5.4f, 1.3f, 1.7f, 0, 0x9A5A5C); el(4.4f + ch, 5.4f, 1.3f, 1.7f, 0, 0x9A5A5C);
    eye(-3.8f, -3.4f, 1.9f, f); eye(4.6f, -3.4f, 1.9f, f);
}
static void draw_bird(void)
{
    const friend_t *f = &fr[BIRD];
    float air = f->spd > 10.0f || f->z > 1.0f ? 1.0f : 0.0f, fl = air > 0.0f ? fm_sinf(w.t * 34.0f) : 0.0f, op = f->act > 0.15f || f->held ? 0.5f + 0.5f * fm_sinf(w.t * 24.0f) : 0.0f;
    place(BIRD, 0.95f, air > 0.0f && w.fly > 0.0f ? 0.25f * fm_sinf(f->ph * 2.0f + 1.5f) : 0.0f);
    if (air == 0.0f) { limb(-2, -3, -2, 1, 1.4f, 0xD9822B); limb(3, -3, 3, 1, 1.4f, 0xD9822B); }
    { float p[8] = {-8, -12, -20, -9, -19, -4, -7, -6}; poly(p, 4, 0x2C62A8); }
    el(0, -10, 10.5f, 9.4f, 0, 0x3C82CC);
    el(3.4f, -8, 7, 6.8f, 0, 0xF08A4B);
    el(5, -17, 7.6f, 7.2f, 0, 0x3C82CC);
    tri(11, -19 - op, 18, -16.6f - 2.4f * op, 11, -15.6f, 0xF7B733);
    tri(11, -16, 16.5f, -14.6f + 2.0f * op, 10.5f, -13.2f, 0xE0962A);
    eye(7.6f, -18, 1.9f, f);
    el(-3, -11 - 5 * fl, 7.6f, 4.8f + 2.0f * fm_fabsf(fl), 0.3f + 0.9f * fl, 0x2C62A8);
}
static void draw_dog(void)
{
    const friend_t *f = &fr[DOG];
    float run = fm_fabsf(f->spd) > 20.0f ? 1.0f : 0.0f, a = f->ph, wag, bark = f->act > 0.0f || f->held ? 1.0f : 0.0f;
    float howl = snd_night && f->t_hold > 0.1f && w.eat <= 0.0f ? 1.0f : 0.0f, up = f->z > 2.0f ? 5.0f : 0.0f;
    float hx = 15.0f - 3.0f * howl, hy = -34.0f - 3.0f * howl - 1.5f * w.look + (w.eat > 0.0f && w.eat < 0.71f ? 16.0f : 0.0f), m;
    if (f->run > 0.3f) { run = 1.0f; a = w.t * 24.0f; bark = fm_maxf(bark, 0.7f); }
    wag = fm_sinf(w.t * (w.sleep > 0.4f ? 0.0f : 6.0f + 12.0f * bark + 6.0f * w.look)) * (3.0f + 5.0f * bark);
    if (w.sleep > 0.5f) hy += 7.0f;
    shadow(DOG, 22.0f);
    place(DOG, 0.86f, 0);
    limb(-17, -21, -26, -31 + wag, 5.6f, 0xC9803A);
    el(-26.5f, -31.5f + wag, 3.4f, 3.4f, 0, 0xFBEBD2);
    limb(-9, -13, -9 - up + 5 * run * fm_sinf(a + 2.2f), -2, 5.6f, 0xA9672C);
    limb(14, -13, 14 + up + 5 * run * fm_sinf(a + 5.0f), -2, 5.6f, 0xA9672C);
    el(0, -19.5f, 20, 11, 0, 0xD9924A);
    el(3, -14.5f, 12, 5.4f, 0, 0xFBEBD2);
    el(-8, -23.5f, 7.5f, 5.0f, -0.25f, 0x7A4526);
    if (f->ia > 0.0f && run == 0.0f && up == 0.0f) { float q = smooth(fm_sinf(3.1416f * f->ia) * 2.0f); limb(-12, -15, lerp(-13, 4, q), lerp(-2.6f, -26, q) + 3.0f * q * fm_sinf(w.t * 30.0f), 6.0f, 0xD9924A); }
    else limb(-13, -13, -13 - up + 5 * run * fm_sinf(a), -2.6f, 6.2f, 0xD9924A);
    limb(9, -13, 9 + up + 5 * run * fm_sinf(a + 3.1f), -2.6f, 6.2f, 0xD9924A);
    limb(12, -24, hx, hy + 3, 12, 0xD9924A);
    limb(9.5f, -23.5f, 18.5f, -20.5f, 3.6f, 0xD8432F);              /* the collar */
    el(19, -18.2f, 2.3f, 2.3f, 0, 0xF7C93A);
    /* the head turns up to the moon as it howls */
    {
        sub(hx, hy, howl > 0.0f ? -0.7f : -0.32f * smooth(fm_sinf(3.1416f * f->ia) * 2.0f) + 0.05f * w.groove * fm_sinf(3.1416f * w.bph));
        m = bark * (0.55f + 0.45f * fm_sinf(w.t * 22.0f)) + howl;
        m = c01(m);
        if (m > 0.05f) { el(8, 7.5f + 1.5f * m, 5.2f, 1.0f + 4.2f * m, 0.15f, 0x6E1F2C); el(8.6f, 9.0f + 2.0f * m, 3.0f, 2.4f * m + 0.2f, 0.15f, 0xF08A86); }
        el(0, 0, 13, 12, 0, 0xD9924A);
        el(3.5f, -4.0f, 4.6f, 8.2f, 0.25f, 0xFBEBD2);
        el(9, 3.4f, 8.6f, 6.0f, 0, 0xFBEBD2);
        el(15, 0.2f, 3.5f, 2.8f, 0, INK);
        eye(6.4f, -4.2f, 2.3f, f);
        el(-8.2f, 1.5f + 0.0f, 5.0f, 10.0f, 0.30f + 0.5f * f->sq + (up > 0.0f ? 0.7f : 0.0f), 0x7A4526);
    }
}
static void draw_frog(void)
{
    const friend_t *f = &fr[FROG];
    float air = c01(f->z / 14.0f), puff = f->t_hold > 0.2f ? 0.75f + 0.25f * fm_sinf(w.t * 9.0f) : 0.0f, s = 0.88f;
    if (w.ride > 0.0f && (w.trip < 0.6f || w.ride < 0.75f)) air = 1.0f;
    if (w.ride <= 0.0f && f->run < 0.25f) {                /* its lily pad, riding the ripples */
        at(HOME_X[FROG], HOME_Y[FROG] + 0.7f * fm_sinf(w.t * 1.9f), 1, 1, 0.02f * fm_sinf(w.t * 1.3f));
        el(0, 2.6f, 25, 7.4f, 0, 0x2F7A4E);
        el(0, 1.0f, 25, 7.2f, 0, 0x57A857);
        tri(3, 1, 27, -5, 27, 3, 0x2E93A0);
        P_al = 0.25f; el(0, 0.5f, 15.0f - 5.0f * air, 3.6f, 0, 0x2B2140); P_al = 1.0f;
    }
    place(FROG, s, 0);
    limb(-11, -7, -14 - 3 * air, -3 + 11 * air, 6, 0x5FA52E);
    limb(11, -7, 14 + 3 * air, -3 + 11 * air, 6, 0x5FA52E);
    el(-15 - 3 * air, -1.6f + 13 * air, 6, 2.6f, 0.8f * air, 0x5FA52E);
    el(15 + 3 * air, -1.6f + 13 * air, 6, 2.6f, -0.8f * air, 0x5FA52E);
    el(-12, -7, 8, 6.4f, 0, 0x74BC38);
    el(12, -7, 8, 6.4f, 0, 0x74BC38);
    el(0, -11.5f, 14, 11.5f, 0, 0x8ACB43);
    el(0, -8, 9.6f, 7.4f, 0, 0xE6EFB0);
    el(-9, -28.5f, 6.8f, 6.8f, 0, 0x8ACB43);
    el(9, -28.5f, 6.8f, 6.8f, 0, 0x8ACB43);
    el(0, -20.5f, 17.5f, 10.4f, 0, 0x8ACB43);
    el(-9, -29, 4.9f, 4.9f, 0, 0xFFFDF0);
    el(9, -29, 4.9f, 4.9f, 0, 0xFFFDF0);
    if (w.sleep > 0.5f || f->blink < 0.0f) { el(-9, -29, 5.2f, 5.2f, 0, 0x74BC38); el(9, -29, 5.2f, 5.2f, 0, 0x74BC38); }
    else { eye(-8.4f, -28.6f, 3.0f, f); eye(8.4f, -28.6f, 3.0f, f); }
    if (f->ia > 0.0f && w.ride <= 0.0f && f->run < 0.3f && puff == 0.0f) {
        float t = 1.0f - f->ia, fx = 24 + 5 * fm_sinf(w.t * 9.0f), fy = -42 + 4 * fm_sinf(w.t * 13.0f), q = t > 0.62f && t < 0.78f ? fm_sinf(3.1416f * (t - 0.62f) / 0.16f) : 0.0f;
        if (q > 0.0f) { limb(0, -18, lerp(0, 24, q), lerp(-18, -42, q), 2.6f, 0xF0808A); el(lerp(0, 24, q), lerp(-18, -42, q), 2.4f, 2.4f, 0, 0xF0808A); }
        if (t < 0.70f) { el(fx, fy, 1.7f, 1.4f, 0, INK); P_al = 0.6f; el(fx - 1.4f, fy - 1.6f, 1.8f, 1.0f, 0.6f, 0xFFFFFF); el(fx + 1.4f, fy - 1.6f, 1.8f, 1.0f, -0.6f, 0xFFFFFF); P_al = 1.0f; }
    }
    if (puff > 0.0f) {
        el(0, -11.5f, 9.0f + 7.5f * puff, 7.0f + 6.5f * puff, 0, 0xF2F6C4);
        P_al = 0.6f; el(-4, -15, 3.6f, 2.4f, -0.5f, 0xFFFFFF); P_al = 1.0f;
    }
    if (f->act > 0.0f && puff == 0.0f && w.ride <= 0.0f) { el(0, -17.5f, 7.5f, 4.4f, 0, 0x6E1F2C); el(0, -15.4f, 4.6f, 2.0f, 0, 0xF08A86); }
    else smile(0, -19.4f, 9.5f, 4.0f, 1.7f, 0x3F6B22);
    el(-13, -20, 2.4f, 1.6f, 0, 0xF2A66E);
    el(13, -20, 2.4f, 1.6f, 0, 0xF2A66E);
}
static void draw_duck(void)
{
    const friend_t *f = &fr[DUCK];
    float q = f->held ? 0.5f + 0.5f * fm_sinf(w.t * 17.0f) : f->act > 0.2f ? 1.0f : 0.0f;
    float fl = (f->z > 0.5f || w.chase > 0.0f || w.dance > 0.0f) ? fm_sinf(w.t * 30.0f) : 0.0f, bob = 1.1f * fm_sinf(w.t * 2.2f);
    float hy = w.sleep > 0.5f ? 6.0f : -1.5f * w.look, hx = w.sleep > 0.5f ? -5.0f : 0.0f;
    at0();
    P_al = f->run > 0.25f ? 0.0f : 0.35f;
    el(fr[DUCK].x, fr[DUCK].y + 3.0f, 23.0f * lerp(0.72f, 1.42f, w.size), 4.2f, 0, 0x1E6C7C);
    P_al = 1.0f;
    if (f->run > 0.3f) fl = fm_sinf(w.t * 26.0f);
    place(DUCK, 0.84f, 1.25f * smooth(fm_sinf(3.1416f * f->ia) * 1.8f) * (f->dir < 0.0f ? -1.0f : 1.0f) * (f->run < 0.3f) + 0.13f * f->run * fm_sinf(w.t * 11.0f));
    if (f->run > 0.25f) { limb(-3, 0, -3 + 6 * fm_sinf(w.t * 22.0f), 6, 2.6f, 0xF0822E); limb(5, 0, 5 - 6 * fm_sinf(w.t * 22.0f), 6, 2.6f, 0xF0822E); }
    X_y += bob * (1.0f - f->run);
    tri(-12, -13, -26, -20, -16, -3, 0xEFB62B);
    el(0, -8.5f, 20, 11.0f, 0, 0xFBCB3C);
    limb(10, -14, 12 + hx, -25 + hy, 11, 0xFBCB3C);
    el(-4, -11 - 3.0f * fm_fabsf(fl), 11, 6.4f, -0.25f + 0.8f * fl, 0xE9A827);
    el(24.5f + hx, -25.6f + hy - 1.6f * q, 6.6f, 2.5f, -0.12f - 0.22f * q, 0xF0822E);
    el(23.5f + hx, -23.2f + hy + 2.6f * q, 5.4f, 2.0f, 0.12f + 0.3f * q, 0xD9671F);
    el(12 + hx, -28 + hy, 10, 9.6f, 0, 0xFBCB3C);
    limb(9 + hx, -37 + hy, 6 + hx, -41 + hy, 2.6f, 0xFBCB3C);
    limb(11 + hx, -37 + hy, 11 + hx, -42 + hy, 2.6f, 0xFBCB3C);
    eye(15 + hx, -30 + hy, 2.2f, f);
    at0();
    P_al = f->run > 0.25f ? 0.0f : 0.55f;                       /* the water over its feet */
    el(fr[DUCK].x, fr[DUCK].y + 4.2f, 25.0f * lerp(0.72f, 1.42f, w.size), 3.4f, 0, 0x4DB3BC);
    P_al = 1.0f;
}

static void grass(uint32_t n, float y0, float y1, float h, uint32_t c1, uint32_t c2);
static void hills_farm(void)
{
    uint32_t i;
    at0();
    el(54, 214, 150, 100, 0, 0xA9C46A);
    el(214, 222, 130, 96, 0, 0x93B75A);
    /* the windmill */
    at(33, 119, 1, 1, 0);
    { float p[8] = {-6.5f, -30, 6.5f, -30, 10, 2, -10, 2}; poly(p, 4, 0xF6E6C8); }
    { float p[8] = {0, -30, 6.5f, -30, 10, 2, 2.5f, 2}; poly(p, 4, 0xE6CFA8); }
    box(-3, -9, 6, 11, 2.8f, 0x8A5A3C);
    el(0, -31, 8.4f, 7, 0, 0xC64B33);
    if (P_night > 0.5f) { P_raw = 1; el(0, -19, 2.6f, 2.9f, 0, 0xFFE08A); P_raw = 0; } else el(0, -19, 2.6f, 2.9f, 0, 0x7FB9C0);
    for (i = 0; i < 4u; i++) {
        at(33, 87, 1, 1, w.mill + (float)i * (PI2 / 4.0f));
        limb(0, 0, 0, -26, 2.0f, 0x7A5238);
        box(0.6f, -26, 7, 18, 1, 0xFFF7E6);
    }
    at(33, 87, 1, 1, 0);
    el(0, 0, 2.6f, 2.6f, 0, 0x7A5238);
    at0();
    el(104, 268, 176, 128, 0, 0x7FAE4B);
    if (!w.lod) grass(30, 150, 188, 6.5f, 0x91BF57, 0x6D9C3F);
}
static void hills_beach(void)
{
    uint32_t i;
    at0();
    { float p[8] = {0, 116, 240, 116, 240, 200, 0, 200}; poly(p, 4, 0x2A9DB5); }
    { float p[8] = {0, 116, 240, 116, 240, 120, 0, 120}; poly(p, 4, 0x7CCFD6); }
    for (i = 0; i < 9u; i++) {
        float x = cyc(31.0f * (float)i + w.t * (3.0f + (float)(i % 3u)), 262.0f) - 14.0f, y = 124 + 3.2f * (float)i;
        limb(x, y, x + 8 + (float)i, y, 1.4f, 0x8FDDE0);
    }
    {   /* a little boat */
        float x = cyc(w.t * 3.5f + 60.0f, 300.0f) - 30.0f, b = fm_sinf(w.t * 1.6f);
        at(x, 122 + b * 0.8f, 1, 1, 0.05f * b);
        tri(1, -20, 1, -3, 13, -3, 0xFFF7E6); tri(-1, -17, -1, -3, -9, -3, 0xF2B632);
        { float p[8] = {-11, -2, 13, -2, 9, 4, -7, 4}; poly(p, 4, 0xC64B33); }
    }
    at(33, 119, 1, 1, 0);                    /* the lighthouse: SELECT turns its lamp */
    el(0, 4, 20, 8, 0, 0x8C7B73);
    { float p[8] = {-6, -34, 6, -34, 9, 2, -9, 2}; poly(p, 4, 0xFFF7E6); }
    { float p[8] = {-6.5f, -28, 6.5f, -28, 7.3f, -20, -7.3f, -20}; poly(p, 4, 0xD8432F); }
    { float p[8] = {-7.9f, -13, 7.9f, -13, 8.6f, -5, -8.6f, -5}; poly(p, 4, 0xD8432F); }
    P_raw = 1; box(-5, -42, 10, 8, 2, 0xFFE08A);
    P_al = 0.30f + 0.3f * P_night;
    { float c = fm_cosf(w.mill), l = 74.0f * fm_fabsf(c), d = c < 0.0f ? -1.0f : 1.0f; if (l > 6.0f) tri(0, -38, d * l, -38 - 13 * fm_fabsf(c), d * l, -38 + 13 * fm_fabsf(c), 0xFFF0A0); }
    P_al = 1.0f; P_raw = 0;
    box(-7, -46, 14, 5, 2.4f, 0xC64B33);
    at0();
    {   /* the edge of the sea comes and goes */
        float t = 2.0f * fm_sinf(w.t * 0.9f);
        el(104, 270 + t, 190, 126, 0, 0xF6FBF4);
        el(104, 273 + t, 190, 126, 0, 0xE3C48C);
        el(104, 276, 190, 126, 0, 0xF0D7A2);
    }
}
static void hills_snow(void)
{
    uint32_t i;
    at0();
    tri(-30, 150, 34, 62, 98, 150, 0xB9CBE2); tri(17, 85, 34, 62, 51, 85, 0xFFFFFF);
    tri(110, 150, 182, 78, 254, 150, 0xA9BEDA); tri(164, 96, 182, 78, 200, 96, 0xFFFFFF);
    el(54, 214, 150, 100, 0, 0xE3ECF6);
    el(214, 222, 130, 96, 0, 0xD3E0EF);
    at(33, 119, 1, 1, 0);                    /* a cabin: SELECT turns the vane and puffs the chimney */
    for (i = 0; i < 4u; i++) { float u = cyc(w.mill * 0.10f + (float)i * 0.25f, 1.0f); P_al = 0.6f * (1.0f - u); el(9 + 7 * u, -34 - 26 * u, 3 + 5 * u, 3 + 4 * u, 0, 0xF7F7FA); }
    P_al = 1.0f;
    box(6, -33, 6, 13, 1, 0x7A4A3A);
    box(-14, -16, 28, 18, 2, 0x9A6240);
    tri(-19, -15, 0, -33, 19, -15, 0xFFFFFF); tri(-13, -15, 0, -27, 13, -15, 0x7A4A3A);
    P_raw = P_night > 0.4f; box(-10, -11, 7, 7, 1.4f, P_night > 0.4f ? 0xFFE08A : 0xBFE3EE); P_raw = 0;
    box(2, -11, 7, 13, 1.6f, 0xC64B33);
    at0();
    el(104, 268, 176, 128, 0, 0xF4F8FC);
}
static void grass(uint32_t n, float y0, float y1, float h, uint32_t c1, uint32_t c2)      /* the wind goes through it */
{
    uint32_t i;
    at0();
    for (i = 0; i < n; i++) {
        float x = -8.0f + cyc((float)(i * 47u), 256.0f), y = y0 + (y1 - y0) * (float)(i * 29u % 31u) / 31.0f;
        float b = 3.2f * w.wind * (0.4f + fm_sinf(w.t * 1.9f - x * 0.045f)), hh = h * (0.7f + 0.3f * (float)(i % 4u));
        tri(x - 1.3f, y, x + b, y - hh, x + 1.3f, y, i & 1u ? c1 : c2);
        tri(x + 0.6f, y, x + 3.0f + b * 0.8f, y - hh * 0.75f, x + 3.0f, y, i & 1u ? c2 : c1);
    }
}
static void hills(void) { if (w.place == BEACH) hills_beach(); else if (w.place == SNOW) hills_snow(); else hills_farm(); }
static void tree(void)                   /* apples, coconuts or snow: PRESETS shakes it */
{
    static const float AX[5] = {-13, 8, -2, 15, -20}, AY[5] = {-41, -48, -34, -33, -32};
    float s = w.tree * 0.055f;
    uint32_t i;
    at(118, 152, 1, 1, s * 0.4f);
    if (w.place == SNOW) {
        limb(0, 2, 0, -12, 7, 0x6B4A3C);
        at(118, 152, 1, 1, s);
        tri(-23, -8, 0, -34, 23, -8, 0x2F6E5B); tri(-19, -22, 0, -46, 19, -22, 0x38806A); tri(-14, -36, 0, -60, 14, -36, 0x429179);
        tri(-7, -48, 0, -60, 7, -48, 0xFFFFFF);
        limb(-17, -23, -5, -24, 3.4f, 0xFFFFFF); limb(6, -10, 18, -9.5f, 3.6f, 0xFFFFFF); limb(2, -37, 11, -37, 3, 0xFFFFFF);
    } else if (w.place == BEACH) {
        limb(-2, 2, 2, -20, 6, 0x9A7048); limb(2, -20, 8, -46, 5, 0x9A7048);
        at(126, 106, 1, 1, s);
        for (i = 0; i < 6u; i++) {
            float a = (float)i * 1.047f + 0.25f, x = 25 * fm_cosf(a), y = -4 + 11 * fm_sinf(a);
            limb(0, 0, x * 0.55f, y * 0.7f - 7, 6, i & 1u ? 0x4C9A4A : 0x3F8641); limb(x * 0.55f, y * 0.7f - 7, x, y + 5, 4.4f, i & 1u ? 0x4C9A4A : 0x3F8641);
        }
    } else {
        limb(0, 2, 0, -24, 8, 0x7A5238); limb(0, -16, 9, -26, 4, 0x7A5238);
        at(118, 152, 1, 1, s);
        el(-12, -34, 15, 13, 0, 0x4C8A3F); el(12, -35, 15, 13, 0, 0x4C8A3F); el(0, -45, 17, 15, 0, 0x5B9C46); el(-4, -36, 14, 11, 0, 0x5B9C46);
    }
    for (i = 0; i < 5u; i++) {
        float t = w.apple[i], y = AY[i], x = AX[i], g = 30.0f - (float)(i % 3u) * 2.5f, q = 1.0f;
        if (w.place == BEACH) { x = 0.3f * AX[i] + 8; y = -43 + 0.2f * (float)(i * 3u % 5u); }
        if (w.place == SNOW) y += 6;
        if (t > 0.0f) {
            float d = 190.0f * t * t, h = g - y, t0 = fm_sqrtf(h / 190.0f);
            if (d > h) { float b = t - t0; d = h - fm_maxf(0.0f, 62.0f * b - 190.0f * b * b); }
            y += d;
            x += (AX[i] * 1.7f - x) * c01(t * 2.0f);
        } else if (t < 0.0f) q = c01(1.0f + t / 14.0f);
        at(118, 152, 1, 1, t > 0.0f ? 0 : s);
        if (w.place == SNOW) {               /* snowballs */
            el(x, y, 4.2f * q, 4.0f * q, 0, 0xFFFFFF); el(x + 1, y + 1.2f, 2.6f * q, 2.0f * q, 0, 0xDCE8F4);
        } else if (w.place == BEACH) {
            el(x, y, 4.4f * q, 4.2f * q, 0, 0x6B4630); el(x - 1.2f, y - 1.2f, 1.2f * q, 1.0f * q, 0, 0xA07A58);
        } else {
            el(x, y, 3.7f * q, 3.7f * q, 0, 0xD8372F); el(x - 1.1f, y - 1.2f, q, q, 0, 0xF7A08E);
        }
    }
}
static void balloon(void)
{
    float x = 104.0f + 26.0f * fm_sinf(w.bal * 3.1f) + 3.0f * fm_sinf(w.t * 0.5f), y = 62.0f + 26.0f * fm_cosf(w.bal * 3.1f + 1.2f) + 2.5f * fm_sinf(w.t * 0.8f);
    float r = 0.05f * fm_sinf(w.t * 0.7f) + 0.5f * (w.bal_to - w.bal);
    at(x, y, 1, 1, fm_clampf(r, -0.35f, 0.35f));
    limb(-7, 13, -4, 25, 1.2f, 0x7A5238);
    limb(7, 13, 4, 25, 1.2f, 0x7A5238);
    el(0, -2, 18, 19, 0, 0xEE6C4D);
    el(0, -2, 12.5f, 19, 0, 0xFBE3B0);
    el(0, -2, 6, 19, 0, 0xEE6C4D);
    { float p[8] = {-9, 13.2f, 9, 13.2f, 5, 17, -5, 17}; poly(p, 4, 0xC9533A); }
    box(-5.5f, 24, 11, 8, 2, 0xB07A45);
    limb(-5, 25, 5, 25, 1.8f, 0x8A5A32);
}
static void sky(void)
{
    static const uint8_t SX[11] = {18, 40, 60, 84, 101, 122, 146, 163, 186, 206, 226}, SY[11] = {58, 24, 74, 36, 66, 20, 56, 28, 72, 40, 62};
    static const uint8_t PX[14] = {8, 30, 52, 72, 92, 112, 134, 155, 176, 196, 214, 232, 66, 140};
    static const uint8_t PY[14] = {36, 78, 12, 58, 14, 48, 80, 10, 50, 16, 84, 22, 94, 34};
    int32_t y, x;
    uint32_t i;
    float a = w.tod * (PI2 / 24.0f), dusk = 4.0f * P_night * (1.0f - P_night);
    {   /* day, dusk and night, top to bottom: worked out only when the light changes */
        static uint32_t row[160][1];
        static float kn = -1.0f, kr = -1.0f;
        if (kn != P_night || kr != P_rain) {
            kn = P_night; kr = P_rain;
            for (y = 0; y < 160; y++) {
                float u = c01((float)y / 140.0f), n = P_night, g = P_rain * (1.0f - n) * 0.75f;
                float r0 = lerp(118, 246, u * u * 0.9f), g0 = lerp(200, 236, u), b0 = lerp(214, 206, u * u);
                float r1 = lerp(24, 74, u), g1 = lerp(28, 72, u), b1 = lerp(72, 128, u);
                static const uint8_t DI[4] = {0, 2, 3, 1};
                r0 = lerp(r0, lerp(138, 186, u), g); g0 = lerp(g0, lerp(160, 200, u), g); b0 = lerp(b0, lerp(178, 206, u), g);
                r0 = lerp(r0, r1, n); g0 = lerp(g0, g1, n); b0 = lerp(b0, b1, n);
                r0 = lerp(r0, lerp(150, 250, u), dusk * 0.6f); g0 = lerp(g0, lerp(110, 160, u), dusk * 0.45f); b0 = lerp(b0, lerp(150, 110, u), dusk * 0.4f);
                row[y][0] = 0;
                for (x = 0; x < 2; x++) {
                    float d = (float)DI[x + 2 * (y & 1)];
                    row[y][0] |= (uint32_t)swap16(((uint32_t)fm_minf(r0 + d * 2.0f, 255.0f) >> 3) << 11 | ((uint32_t)fm_minf(g0 + d, 255.0f) >> 2) << 5 | ((uint32_t)fm_minf(b0 + d * 2.0f, 255.0f) >> 3)) << (16 * x);
                }
            }
        }
        for (y = 0; y < 160; y++) run_(px_ + y * SCR, SCR, row[y][0]);
    }
    at0();
    P_raw = 1;
    if (P_night > 0.15f)
        for (i = 0; i < 14u; i++) {
            P_al = c01(P_night * (0.55f + 0.35f * fm_sinf(w.t * 1.7f + (float)i * 2.1f)));
            el(PX[i], PY[i], 1.2f, 1.2f, 0, 0xFFF4CF);
        }
    if (P_night > 0.6f && w.meteor < 0.8f) {      /* a shooting star */
        float u = w.meteor / 0.8f, x = 20 + 120 * u, y = 22 + 38 * u;
        for (i = 0; i < 6u; i++) { P_al = (1.0f - u) * (1.0f - (float)i / 6.0f); el(x - 5 * (float)i, y - 1.6f * (float)i, 2.4f - 0.3f * (float)i, 2.4f - 0.3f * (float)i, 0, 0xFFF6DA); }
    }
    P_al = 1.0f;
    {   /* the sun goes down behind the hills as the moon comes up */
        float x0 = 190.0f + 30.0f * fm_sinf(a), y0 = 116.0f - 72.0f * fm_cosf(a), x1 = 190.0f - 30.0f * fm_sinf(a), y1 = 116.0f + 72.0f * fm_cosf(a);
        if (y0 < 170.0f) {
            P_al = 0.30f * (1.0f - 0.8f * P_rain); el(x0, y0, 27 + 1.5f * fm_sinf(w.t * 1.4f), 27 + 1.5f * fm_sinf(w.t * 1.4f), 0, 0xFFE59A); P_al = 1.0f - 0.65f * P_rain;
            { uint32_t c = dusk > 0.4f ? 0xF7853B : 0xFBB03B; float pu = 1.0f + 0.07f * w.beat;
              if (!w.lod) for (i = 0; i < 10u; i++) { at(x0, y0, pu, pu, w.t * 0.22f + (float)i * (PI2 / 10.0f)); tri(-4.2f, -21, 0, -29 - 2.4f * fm_sinf(w.t * 2.6f + (float)(i & 1u) * 3.14f), 4.2f, -21, c); }
              at(x0, y0, pu, pu, 0.06f * fm_sinf(w.t * 0.9f));
              el(0, 0, 19, 19, 0, c); P_al *= 0.5f; el(-4, -5, 11, 10, 0, 0xFFD27A); P_al = 1.0f - 0.65f * P_rain;
              { float bl = cyc(w.t, 4.3f) < 0.14f ? 0.15f : 1.0f; el(-6, -2, 2.1f, 2.7f * bl, 0, 0x8A4A1C); el(6, -2, 2.1f, 2.7f * bl, 0, 0x8A4A1C); }
              el(-10.5f, 4, 3, 2, 0, 0xF7803F); el(10.5f, 4, 3, 2, 0, 0xF7803F); smile(0, 4, 5.5f, 4.2f, 1.7f, 0x8A4A1C); at0(); }
            P_al = 1.0f;
        }
        if (y1 < 170.0f) {
            P_al = 0.18f; el(x1, y1, 26, 26, 0, 0xFFF4CF); P_al = 1.0f;
            el(x1, y1, 18, 18, 0, 0xFBF0CE);
            el(x1 - 9, y1 - 9, 3, 3, 0, 0xE6D8B0); el(x1 + 9, y1 + 9, 3.6f, 3.6f, 0, 0xE6D8B0); el(x1 + 8, y1 - 11, 2, 2, 0, 0xE6D8B0);
            smile(x1 - 6, y1 - 2, 3, 1.8f, 1.5f, 0x8C7A5E); smile(x1 + 6, y1 - 2, 3, 1.8f, 1.5f, 0x8C7A5E); smile(x1, y1 + 5, 4, 2.6f, 1.5f, 0x8C7A5E); el(x1 - 10, y1 + 4, 2.6f, 1.7f, 0, 0xF2C3A8); el(x1 + 10, y1 + 3, 2.6f, 1.7f, 0, 0xF2C3A8);
        }
    }
    for (i = 0; i < 11u; i++) {           /* the black keys' stars */
        float s = w.star[i], q;
        uint32_t j;
        if (s <= 0.0f) continue;
        q = s > 0.88f ? (1.0f - s) / 0.12f : 1.0f;
        P_al = c01(s * 2.2f);
        el(SX[i], SY[i], 20 * (1.0f - s) + 6, 20 * (1.0f - s) + 6, 0, 0xFFF1B8);
        P_al = c01(s * 3.0f);
        for (j = 0; j < 5u; j++) {
            at(SX[i], SY[i], q, q, (float)j * (PI2 / 5.0f) + (1.0f - s) * 1.5f);
            { float p[8] = {0, -13, 4.2f, -4, 0, 1.5f, -4.2f, -4}; poly(p, 4, 0xFFD23F); }
        }
        at0();
        el(SX[i], SY[i], 5.4f * q, 5.4f * q, 0, 0xFFD23F);
    }
    P_al = 1.0f;
    P_raw = 0;
}
static void cloud(float x, float y, float s, uint32_t c)
{
    at(x, y, s, s, 0);
    el(-15, 3, 12, 8, 0, c); el(15, 3, 13, 8, 0, c); el(-4, -3, 13, 11, 0, c); el(9, -1, 11, 9, 0, c);
    box(-26, 2, 53, 9, 4.4f, c);
}
static void clouds(void)
{
    float r = w.rain, d = w.t * 3.0f;
    uint32_t c = r > 0.55f ? 0x9AA9B8 : r > 0.25f ? 0xC9D3DA : 0xFFFCF2;
    cloud(-40.0f + cyc(d + 100.0f, 320.0f), 32, 0.95f, c);
    if (r > 0.03f) {
        float k = 60.0f * (1.0f - smooth(r * 1.6f));
        cloud(38, 20 - k, 1.35f, c); cloud(112, 14 - k, 1.5f, c); cloud(196, 22 - k, 1.45f, c); cloud(154, 34 - k * 1.4f, 1.0f, c); cloud(74, 36 - k * 1.4f, 1.0f, c);
    }
}
static void ground(void)
{
    uint32_t i;
    at0();
    {   /* the pond: a rock pool by the sea, ice in the snow */
        uint32_t rim = w.place == BEACH ? 0xB59A78 : w.place == SNOW ? 0xC9D9EA : 0x6B9A3F;
        uint32_t wat = w.place == SNOW ? 0x8CC7DE : 0x2E93A0, hi = w.place == SNOW ? 0xC4E6F1 : 0x4DB3BC;
        el(197, 169, 63, 20, 0, rim);
        el(197, 168, 60, 17.5f, 0, wat);
        P_al = 0.5f;
        el(186, 164, 40, 9, 0, hi);
        P_al = 1.0f;
        for (i = 0; i < 3u; i++)
            limb(174 + 26 * (float)i + 3 * fm_sinf(w.t + (float)i), 176 + 3 * (float)(i & 1u), 182 + 26 * (float)i + 3 * fm_sinf(w.t + (float)i), 176 + 3 * (float)(i & 1u), 1.4f, 0xB5E6E6);
    }
    if (w.place == FARM) {
        limb(140, 173, 138, 151, 2.4f, 0x4C8A3F); limb(144, 174, 145, 156, 2.4f, 0x4C8A3F);
        limb(138, 154, 138, 147, 4.4f, 0x8A5A32); limb(145, 158, 145, 152, 4.0f, 0x8A5A32);
    }
    if (w.place == FARM) {
        float all = 0.0f;
        for (i = 0; i < 10u; i++) {       /* they grow with rain, or the elephant's help, and stay grown */
            static const uint32_t PET[5] = {0xF29BA3, 0xF7F0E0, 0xB58BE0, 0xF7C93A, 0xEE6C4D};
            float g = w.flower[i], x = FLX[i], y = FLY_[i], h = 3.0f + 15.0f * g, sw = fm_sinf(w.t * 1.5f + (float)i) * (0.5f + 1.5f * g);
            uint32_t q;
            all += g;
            limb(x, y, x + sw, y - h, 1.2f + g, 0x3F7F38);
            el(x + 2.2f + sw * 0.4f, y - h * 0.4f, 2.6f * (0.4f + g), 1.3f, -0.5f, 0x57A857);
            if (g > 0.35f) {
                float b = smooth((g - 0.35f) * 1.6f) * 4.4f;
                for (q = 0; q < 5u; q++) el(x + sw + b * 0.72f * fm_cosf((float)q * 1.257f), y - h + b * 0.72f * fm_sinf((float)q * 1.257f), b * 0.56f, b * 0.56f, 0, PET[i % 5u]);
                el(x + sw, y - h, b * 0.42f, b * 0.42f, 0, i % 5u == 3u ? 0xC9702A : 0xFFE08A);
            } else el(x + sw, y - h, 1.7f, 2.0f, 0, 0x7FBF4F);
        }
        if (all > 6.0f && P_night < 0.5f && w.lod < 2u)    /* a garden brings butterflies */
            for (i = 0; i < 3u; i++) {
                float a = w.t * (0.5f + 0.13f * (float)i) + 2.0f * (float)i, x = 70 + 55 * fm_sinf(a), y = 150 + 13 * fm_sinf(a * 2.3f), fl = 0.35f + 0.65f * fm_fabsf(fm_sinf(w.t * 11.0f + (float)i));
                uint32_t c = i == 1u ? 0xFBE3B0 : i ? 0xF29BA3 : 0xF2B632;
                el(x - 2.4f * fl, y, 2.8f * fl, 3.6f, -0.3f, c); el(x + 2.4f * fl, y, 2.8f * fl, 3.6f, 0.3f, c); limb(x, y - 2.4f, x, y + 2.4f, 1.2f, INK);
            }
        for (i = 0; i < 3u; i++)             /* fallen pumpkins */
            if (w.pump[i].on) {
                float t = w.pump[i].t, y = 187.0f, z = w.pump[i].on == 1u ? fm_maxf(0.0f, 90.0f * t - 190.0f * t * t) : 0.0f, x = w.pump[i].x;
                if (t > 0.47f && t < 0.75f && w.pump[i].on == 1u) z = 3.0f;
                el(x, y - 6 - z, 7.5f, 6.5f, 0, 0xE8792B); el(x, y - 6 - z, 3.2f, 6.5f, 0, 0xF39A3F); limb(x, y - 12 - z, x + 1.5f, y - 15 - z, 2.4f, 0x5E7F3A);
            }
    } else if (w.place == BEACH) {           /* a sandcastle, a little with each press */
        float g = w.build[BEACH];
        static const float TX[4] = {0, -13, 13, 0}, TH[4] = {17, 13, 13, 27};
        el(186, 156, 46, 11, 0, 0xE3C48C);
        el(186, 158, 46, 11, 0, 0xF0D7A2);
        at(184, 150, 0.95f, 0.95f, 0);
        for (i = 4u; i-- > 0u;) {
            float q = c01(g * 5.0f - (float)(i == 3u ? 3u : i)), h = TH[i] * q, wd = i == 3u ? 5.0f : 6.5f;
            if (q <= 0.0f) continue;
            box(TX[i] - wd, -h, wd * 2, h + 1, 1.2f, i == 3u ? 0xDDB873 : 0xE8C885);
            if (q > 0.95f) { box(TX[i] - wd, -h - 3, 3, 4, 0.6f, 0xE8C885); box(TX[i] + wd - 3, -h - 3, 3, 4, 0.6f, 0xE8C885); }
        }
        if (g > 0.55f) box(-3, -8, 6, 8.5f, 2.8f, 0x9A7048);
        if (g > 0.95f) { limb(0, -28, 0, -41, 1.4f, 0x7A5238); { float v = fm_sinf(w.t * 7.0f); tri(0.5f, -41, 12, -37 + v, 0.5f, -33, 0xD8432F); } }
        at0();
        for (i = 0; i < 4u; i++) { static const uint8_t X_[4] = {12, 52, 142, 100}, Y_[4] = {183, 176, 186, 172}; el(X_[i], Y_[i], 4, 3, 0, i & 1u ? 0xF6C3B4 : 0xFFF4E4); limb(X_[i], Y_[i] + 2, X_[i], Y_[i] - 2, 1, 0xD99C8C); }
    } else {                                 /* a snowman, a little with each press */
        float g = w.build[SNOW], a = c01(g * 3.5f), b = c01(g * 3.5f - 1.0f), c = c01(g * 3.5f - 2.0f);
        at(186, 148, 0.82f, 0.82f, 0);
        if (a > 0.0f) { P_al = 0.2f; el(0, 0, 15 * a, 3, 0, 0x2B2140); P_al = 1.0f; el(0, -11 * a, 13 * a, 12 * a, 0, 0xFFFFFF); el(3, -8 * a, 9 * a, 8 * a, 0, 0xEAF1F8); }
        if (b > 0.0f) { el(0, -28, 9.6f * b, 9 * b, 0, 0xFFFFFF); if (b > 0.9f) { limb(-8, -29, -19, -36, 1.8f, 0x6B4A3C); limb(8, -29, 19, -37 + 2 * fm_sinf(w.t * 3), 1.8f, 0x6B4A3C); el(0, -30, 1.2f, 1.2f, 0, INK); el(0, -26, 1.2f, 1.2f, 0, INK); } }
        if (c > 0.0f) { el(0, -42, 7.8f * c, 7.4f * c, 0, 0xFFFFFF); if (c > 0.9f) { el(-2.6f, -43.5f, 1.2f, 1.2f, 0, INK); el(2.8f, -43.5f, 1.2f, 1.2f, 0, INK); tri(0, -42.5f, 9, -40.5f, 0, -39.5f, 0xF0822E); limb(-6, -36, 6, -36, 3.4f, 0xD8432F); limb(5, -36, 8, -28, 3, 0xD8432F); } }
        if (g > 0.95f) { box(-9, -50, 18, 3, 1.2f, 0x3A2A3C); box(-6, -60, 12, 11, 1.6f, 0x3A2A3C); box(-6, -53, 12, 3, 0.4f, 0xD8432F); }
        at0();
    }
    if (w.place != SNOW && w.fish < 1.0f && w.sleep < 0.4f) {     /* a fish jumps */
        float u = w.fish, x = 180 + 42 * u, y = 176 - 118 * u * (1.0f - u), a = 1.1f * (u - 0.5f) * 2.0f;
        at(x, y, 1, 1, a);
        tri(-5, 0, -11, -4, -11, 4, 0xE8743A); el(0, 0, 6.6f, 3.6f, 0, 0xF7954A); el(1, 1, 4, 1.8f, 0, 0xFCD3A0); el(3.6f, -1, 0.9f, 0.9f, 0, INK);
        at0();
    }
    {   /* the light on the water */
        float lx = P_night > 0.5f ? 190.0f : 196.0f;
        P_raw = 1;
        for (i = 0; i < 4u; i++) {
            float o = 4.0f * fm_sinf(w.t * 1.8f + 1.7f * (float)i), wd = 11.0f - 2.0f * (float)i;
            P_al = 0.34f * (1.0f - P_rain * 0.8f);
            limb(lx - wd + o, 157 + 5 * (float)i, lx + wd + o, 157 + 5 * (float)i, 1.8f, P_night > 0.5f ? 0xFBF0CE : 0xFFE9A8);
        }
        P_raw = 0; P_al = 1.0f;
    }
    if (w.visit < 7.5f && w.sleep < 0.4f && w.lod < 2u) {  /* somebody passing: a hen and chicks, a crab, a penguin */
        float u = w.visit / 7.5f, st = w.t * 14.0f, x;
        if (w.place == FARM) {
            uint32_t q;
            x = -20 + 300 * u;
            at(x, 189, 0.8f, 0.8f, 0.08f * fm_sinf(st));
            tri(-7, -11, -15, -18, -12, -6, 0xE9DCCB); el(0, -9, 9, 7.6f, 0, 0xFFF8EC); el(7, -16, 4.6f, 5, 0, 0xFFF8EC); el(6.5f, -21.5f, 2.6f, 2.2f, 0, 0xD8432F); tri(11, -17, 16, -15, 11, -13.6f, 0xF7B733); el(8.4f, -17, 1, 1, 0, INK); el(-2, -9, 5, 3.6f, 0.2f, 0xE9DCCB);
            limb(-1, -2, -1 + 3 * fm_sinf(st), 1, 1.3f, 0xE0962A); limb(3, -2, 3 - 3 * fm_sinf(st), 1, 1.3f, 0xE0962A);
            for (q = 0; q < 3u; q++) { at(x - 18 - 11 * (float)q, 189 - 2 * fm_fabsf(fm_sinf(st + (float)q)), 0.8f, 0.8f, 0); el(0, -5, 4.6f, 4.2f, 0, 0xFBCB3C); el(3, -9.4f, 3.2f, 3.2f, 0, 0xFBCB3C); tri(5.6f, -10.4f, 9, -9, 5.6f, -8, 0xF0822E); el(3.8f, -10, 0.8f, 0.8f, 0, INK); }
        } else if (w.place == BEACH) {
            x = 262 - 290 * u;
            at(x, 189 - fm_fabsf(fm_sinf(st)), 0.9f, 0.9f, 0);
            for (i = 0; i < 3u; i++) { float o = 2.5f * fm_sinf(st + (float)i * 2.0f); limb(-7, -5, -13 + o, 1 - 2 * (float)(i & 1u), 1.8f, 0xC9432F); limb(7, -5, 13 + o, 1 - 2 * (float)(i & 1u), 1.8f, 0xC9432F); }
            el(0, -7, 10, 6.4f, 0, 0xEE5F42); limb(-3, -12, -4, -17, 1.4f, 0xEE5F42); limb(3, -12, 4, -17, 1.4f, 0xEE5F42); el(-4, -18, 2.3f, 2.3f, 0, 0xFFFDF0); el(4, -18, 2.3f, 2.3f, 0, 0xFFFDF0); el(-4.4f, -18, 1, 1, 0, INK); el(3.6f, -18, 1, 1, 0, INK);
            { float o = 2.0f * fm_sinf(st * 0.6f); el(-13, -13 - o, 4, 4.4f, 0, 0xEE5F42); el(13, -13 + o, 4, 4.4f, 0, 0xEE5F42); }
            smile(0, -6, 3, 1.6f, 1.1f, 0x8E2A1E);
        } else {
            x = 262 - 300 * u;                  /* on its belly, across the ice */
            at(x, 184, -0.95f, 0.95f, 0.05f * fm_sinf(st * 0.5f));
            tri(-12, -7, -20, -9, -12, -2, 0x33415E); el(0, -7, 14, 7, 0, 0x33415E); el(2, -4.6f, 11, 4.4f, 0, 0xFFFFFF); el(12, -11, 6.4f, 6.2f, 0, 0x33415E); el(14.4f, -10, 3.8f, 3.8f, 0, 0xFFFFFF); tri(17.5f, -11.4f, 23, -9.4f, 17.5f, -8, 0xF7A23B); el(14.6f, -11.6f, 1, 1, 0, INK); el(-3, -9, 7, 2.6f, -0.3f + 0.3f * fm_sinf(st), 0x26324A);
        }
        at0();
    }
}
static void road(void)
{
    uint32_t i;
    at0();
    { float p[8] = {-20, 190, 260, 190, 260, 262, -20, 262}; poly(p, 4, 0x5B5068); }
    { float p[8] = {-20, 188, 260, 188, 260, 191.5f, -20, 191.5f}; poly(p, 4, w.place == SNOW ? 0xFFFFFF : 0xDCC79A); }
    for (i = 0; i < 6u; i++)
        box(-14 + 48 * (float)i, 215.5f, 25, 3.4f, 1.6f, 0xF3E3C2);
    if (w.rain > 0.2f && w.place != SNOW) {
        P_al = 0.6f * c01((w.rain - 0.2f) * 2.0f);
        el(84, 201, 22, 4, 0, 0x86B9C8); el(196, 228, 26, 5, 0, 0x86B9C8); el(30, 230, 18, 3.6f, 0, 0x86B9C8);
        for (i = 0; i < 3u; i++) { static const uint8_t RX[3] = {84, 196, 30}, RY[3] = {201, 228, 230}; float u = cyc(w.t * 1.3f + 0.33f * (float)i, 1.0f); P_al = 0.6f * (1.0f - u) * w.rain; el(RX[i], RY[i], 3 + 12 * u, 0.8f + 2.2f * u, 0, 0xD6EEF4); }
        P_al = 1.0f;
    }
}
static void digits(float x, float y, uint32_t v, uint32_t c)
{
    static const uint8_t SEG[10] = {0x77, 0x24, 0x5D, 0x6D, 0x2E, 0x6B, 0x7B, 0x25, 0x7F, 0x6F};
    uint32_t i, d = v > 99u ? 99u : v;
    box(x - 4, y - 4, 48, 34, 6, 0x241B2E);
    for (i = 0; i < 2u; i++) {
        uint32_t s = SEG[i ? d % 10u : d / 10u];
        float a = x + 20.0f * (float)i;
        if (s & 1u) box(a + 2, y, 12, 3.4f, 1, c);
        if (s & 2u) box(a, y + 2, 3.4f, 11, 1, c);
        if (s & 4u) box(a + 12.6f, y + 2, 3.4f, 11, 1, c);
        if (s & 8u) box(a + 2, y + 11.5f, 12, 3.4f, 1, c);
        if (s & 16u) box(a, y + 13, 3.4f, 11, 1, c);
        if (s & 32u) box(a + 12.6f, y + 13, 3.4f, 11, 1, c);
        if (s & 64u) box(a + 2, y + 23, 12, 3.4f, 1, c);
    }
}
static void front(void)
{
    uint32_t i;
    at0();
    for (i = 0; i < NB_; i++) {
        const bit_t *b = &bits[i];
        float u;
        if (b->life <= 0.0f || b->t >= b->life) continue;
        u = b->t / b->life;
        if (b->k == 2u) {
            P_al = 0.7f * (1.0f - u);
            limb(b->x - b->r * (0.4f + u), b->y + 2, b->x - b->r * (0.1f + u), b->y + 4, 1.6f, b->c);
            limb(b->x + b->r * (0.4f + u), b->y + 2, b->x + b->r * (0.1f + u), b->y + 4, 1.6f, b->c);
        } else if (b->k == 1u) {
            P_raw = 1;                   /* a spark, and the streak behind it */
            P_al = c01(1.2f - 1.2f * u) * 0.5f;
            limb(b->x, b->y, b->x - b->vx * 0.10f, b->y - b->vy * 0.10f, b->r * (1.1f - 0.6f * u), b->c);
            P_al = c01(2.0f - 2.0f * u);
            el(b->x, b->y, b->r * (1.2f - 0.6f * u), b->r * (1.2f - 0.6f * u), 0, b->c);
            P_raw = 0;
        } else if (b->k == 3u) {         /* a note */
            float x = b->x + 5.0f * fm_sinf(b->t * 5.0f), g = 0.6f + 0.6f * c01(b->t * 6.0f);
            P_raw = 1; P_al = c01(2.4f - 2.4f * u);
            at(x, b->y, g, g, 0.15f * fm_sinf(b->t * 5.0f));
            limb(3.2f, 0, 3.2f, -12, 1.7f, 0xFFFFFF); limb(3.2f, -12, 8, -8.5f, 2.2f, 0xFFFFFF); el(0, 0, 5.2f, 4.2f, -0.4f, 0xFFFFFF);
            limb(3.2f, 0, 3.2f, -12, 0.9f, b->c); limb(3.2f, -12, 8, -8.5f, 1.3f, b->c); el(0, 0, 4.0f, 3.1f, -0.4f, b->c);
            at0(); P_raw = 0;
        } else if (b->k == 4u) {         /* a leaf on the wind */
            P_al = c01(3.0f - 3.0f * u);
            el(b->x, b->y + 7.0f * fm_sinf(b->t * 3.0f), b->r, b->r * (0.25f + 0.55f * fm_fabsf(fm_sinf(b->t * 5.0f))), b->t * 2.0f, b->c);
        } else {
            P_al = c01(1.4f - 1.4f * u);
            el(b->x, b->y, b->r * (b->g == 0.0f ? 0.7f + u : 1.0f), b->r * (b->g == 0.0f ? 0.7f + u : 1.0f), 0, b->c);
        }
    }
    P_al = 1.0f;
    if (w.rain > 0.12f) {
        uint32_t n = (uint32_t)(46.0f * w.rain);
        P_al = 0.7f;
        for (i = 0; i < n; i++) {
            float x = cyc((float)(i * 67u % 251u) - w.drops * 0.10f, 250.0f), y = cyc((float)(i * 97u % 263u) + w.drops, 262.0f) - 10.0f;
            if (w.place == SNOW) { x = cyc((float)(i * 67u % 251u) + 9.0f * fm_sinf(w.t + (float)i), 250.0f); y = cyc((float)(i * 97u % 263u) + w.drops * 0.13f * (1.0f + 0.1f * (float)(i % 4u)), 262.0f) - 10.0f; el(x, y, 1.6f + 0.5f * (float)(i % 3u), 1.6f + 0.5f * (float)(i % 3u), 0, 0xFFFFFF); continue; }
            float p[8] = {x + 1.0f, y, x + 2.4f, y, x + 0.6f, y + 9.0f, x - 0.8f, y + 9.0f};
            poly(p, 4, 0xE3F4F6);
        }
        P_al = 1.0f;
    }
    if (P_night > 0.5f && w.place != SNOW && !w.lod) {     /* fireflies */
        P_raw = 1;
        for (i = 0; i < 9u; i++) {
            float fi = (float)i, x = 24 * fi + 14 + 13 * fm_sinf(w.t * (0.5f + 0.07f * fi) + fi), y = 142 + 24 * fm_sinf(w.t * 0.43f + fi * 1.9f), g = c01(fm_sinf(w.t * 1.6f + fi * 2.3f) + 0.35f) * P_night;
            P_al = 0.28f * g; el(x, y, 5, 5, 0, 0xE9F58A); P_al = g; el(x, y, 1.6f, 1.6f, 0, 0xFBFFC4);
        }
        P_raw = 0; P_al = 1.0f;
    }
    if (w.sleep > 0.4f)                  /* breath, going up */
        for (i = 0; i < 3u; i++) {
            float u = cyc(w.t * 0.22f + (float)i / 3.0f, 1.0f);
            P_al = 0.6f * (1.0f - u);
            el(130 + 6 * fm_sinf(u * 7.0f), 140 - 36 * u, 1.6f + 3.0f * u, 1.6f + 3.0f * u, 0, 0xEAF2FF);
            P_al = 1.0f;
        }
    if (w.cap_on) {                      /* the grown-ups' eight steps */
        layer(0.0f); at0();
        P_raw = 1;
        box(26, 98, 188, 40, 14, 0x241B2E);
        for (i = 0; i < 8u; i++)
            box(40 + 20.5f * (float)i, 126 - 2.4f * (float)(i + 1u), 14, 2.4f * (float)(i + 1u) + 2, 2, i < set.cap ? 0xFBB03B : 0x574B62);
        digits(26, 146, (uint32_t)(1000.0f / fm_maxf(w.ms, 1.0f) + 0.5f), 0xFBB03B);     /* pictures a second */
        digits(86, 146, (uint32_t)(w.draw + 0.5f), 0x8CD6E0);                             /* ms to draw one */
        digits(146, 146, w.lod, 0xFF7AD0);                                                /* how much is left out, 0 to 2 */
        P_raw = 0;
    }
}
static void friends(float n);
static void branch(void);
static void land(void)                   /* one place, far to near */
{
    layer(0.55f); hills();
    layer(0.80f); tree();
    layer(1.0f);  ground();
}
static void scene(void)
{
    C_s = 0.0f;
    layer(0.10f); sky();
    layer(0.35f); balloon();
    layer(0.25f); clouds();
    if (w.trav > 0.0f) {                 /* two places side by side, sliding by; a great rock where they meet */
        float u = smooth(w.trav), sx;
        uint32_t was = w.place;
        layer(1.0f);
        sx = fm_clampf(L_z * 240.0f * (1.0f - u) + L_x, 0.0f, 240.0f);
        C_s = -240.0f * u; P_cl = 0.0f; P_cr = sx; land(); layer(1.0f); road();
        w.place = w.place_to;
        C_s = 240.0f * (1.0f - u); P_cl = sx; P_cr = 240.0f; land(); layer(1.0f); road();
        w.place = was;
        P_cl = 0.0f; P_cr = 240.0f; C_s = 240.0f * (1.0f - u);
        layer(1.0f); at0();
        el(-22, 196, 40, 62, 0, 0x6E7F8C); el(22, 198, 44, 84, 0, 0x7C8E9A); el(8, 190, 26, 60, 0, 0x8C9DA8); el(40, 200, 26, 44, 0, 0x6E7F8C);
        el(18, 122, 18, 9, 0, w.place_to == SNOW || w.place == SNOW ? 0xFFFFFF : 0x5B9C46); el(-24, 140, 14, 7, 0, w.place == SNOW ? 0xFFFFFF : 0x4C8A3F);
        { float p[8] = {-70, 188, 80, 188, 80, 262, -70, 262}; poly(p, 4, 0x5B5068); }
        { float p[8] = {-70, 187, 80, 187, 80, 191.5f, -70, 191.5f}; poly(p, 4, 0xDCC79A); }
        box(-14, 215.5f, 25, 3.4f, 1.6f, 0xF3E3C2); box(34, 215.5f, 25, 3.4f, 1.6f, 0xF3E3C2); box(-62, 215.5f, 25, 3.4f, 1.6f, 0xF3E3C2);
        C_s = 0.0f;
    } else {
        land();
        layer(1.0f); road();
    }
    branch();
    {   /* the friends keep more light than the land at night: they stay easy to see */
        float n = P_night;
        P_night = n * 0.5f;
        input();
        friends(n);
        P_night = n;
    }
    front();
    if (!w.lod && w.trav <= 0.0f) {      /* blades close to the camera */
        uint32_t i;
        layer(1.8f); at0();
        for (i = 0; i < 12u; i++) {
            float x = i < 6u ? -10 + 6.0f * (float)i : 208 + 6.5f * (float)(i - 6u), b = 5.0f * w.wind * (0.4f + fm_sinf(w.t * 1.7f - x * 0.03f)), h = 13.0f + 7.0f * (float)(i * 5u % 4u) * 0.5f;
            tri(x - 3, 252, x + b, 246 - h, x + 3, 252, w.place == SNOW ? (i & 1u ? 0xDDE8F3 : 0xC9D8E8) : w.place == BEACH ? (i & 1u ? 0xC9A56A : 0xB8935A) : (i & 1u ? 0x4C7F34 : 0x3F6F2C));
        }
    }
    layer(1.0f);
}
static void branch(void)
{
    C_s = 90.0f * fr[BIRD].run; layer(1.0f); at0();
    /* the bird's branch */
    limb(244, 100, 206, 106, 5, 0x7A5238); limb(222, 104, 212, 96, 2.6f, 0x7A5238);
    el(234, 95, 9, 5, -0.3f, w.place == SNOW ? 0xFFFFFF : 0x5B9C46); el(210, 95, 5, 3, 0.5f, w.place == SNOW ? 0xFFFFFF : 0x4C8A3F); el(226, 108, 7, 4, 0.2f, w.place == SNOW ? 0xE8F0F8 : 0x4C8A3F);
    C_s = 0.0f; layer(1.0f);
}
static void friends(float n)
{
    (void)n;
    draw_bird();
    draw_ele();
    draw_cow();
    if (w.chase <= 0.0f) draw_dog();
    if (w.ride <= 0.0f) draw_frog();
    draw_duck();
    if (w.chase > 0.0f) draw_dog();
    draw_truck();
    draw_car();
}

/* ---------------------------------------------------------------- the contract --- */
void app_say(const char *a, const char *b) { (void)a; (void)b; }
void app_init(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC || set.cap < 1u || set.cap > 8u) {
        set.magic = SET_MAGIC;
        set.cap = 6;
    }
    snd_init();
}
void app_ui_init(void)
{
    uint32_t i;
    for (i = 0; i < NF; i++)
        fr[i] = (friend_t){.x = HOME_X[i], .y = HOME_Y[i], .dir = i == DUCK || i == BIRD ? -1.0f : 1.0f, .pop = -0.14f * (float)i, .blink = 2.0f + (float)i * 0.7f, .vel = 1.0f};
    w.tod = 18.5f;                       /* the sun comes up */
    fresh();
    new_day();
    touch_on(1);
    w.tod = -5.5f;
    w.size = 0.4f;
    w.tempo = 0.5f;
    w.bal = w.bal_to = 0.35f;
    w.cz = 1.6f; w.cy = 20.0f;               /* it opens close, and draws back */
    w.focus = DOG; w.visit = 9.0f; w.fish = 3.0f; w.idle_t = 4.0f;
}
static void lights(void)
{
    uint32_t i, on = 0, keys = w.keys, mid = 0;
    for (i = 0; i < 16u; i++) {
        const friend_t *f = &fr[OWNER[i]];
        if (f->act > 0.0f || f->held || (w.dance > 0.0f && w.beat > 0.45f))
            on |= 1u << WK[i];
        if (w.look > 0.4f && ((uint32_t)(w.t * 1.4f) % NF) == OWNER[i])   /* "come and play": one friend's keys at a time */
            mid |= 1u << WK[i];
    }
    for (i = 0; i < 11u; i++)
        if (w.star[i] > 0.45f)
            on |= 1u << BK[i];
    plat_lights(w.btn, on | keys, (1u << NB) - 1u, 0x7FFFFFFu, w.sleep > 0.5f ? 0 : 1);
    plat_lights_mid(0, mid);
}
void app_input_only(void) { input(); }
void app_frame(void)
{
    static uint32_t last;
    uint32_t now = plat_ms();
    float dt = last ? (float)(now - last) * 0.001f : 0.016f;
    last = now;
    input();
    w.ms += (dt * 1000.0f - w.ms) * 0.03f;       /* a slow screen: the small things stay home, the friends keep moving */
    w.lod = w.ms > (w.lod == 2u ? 52.0f : 66.0f) ? 2u : w.ms > (w.lod ? 34.0f : 45.0f) ? 1u : 0u;
    if (dt > 0.1f)
        dt = 0.1f;
    while (dt > 0.0f) {
        float s = fm_minf(dt, 0.012f);
        step(s);
        dt -= s;
    }
    lights();
    {
        uint32_t t0 = plat_ms();
        scene();
        w.draw += ((float)(plat_ms() - t0) - w.draw) * 0.05f;
    }
    scr_send(px_);
    px_ = px_ == pb[0] ? pb[1] : pb[0];
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "chord")) *got = (int)snd_chord;
    else if (!strcmp(what, "chase")) *got = w.chase > 0.0f;
    else if (!strcmp(what, "ride")) *got = w.ride > 0.0f;
    else if (!strcmp(what, "asleep")) *got = w.sleep > 0.5f;
    else if (!strcmp(what, "looking")) *got = w.look > 0.5f;
    else if (!strcmp(what, "night")) *got = P_night > 0.6f;
    else if (!strcmp(what, "raining")) *got = w.rain > 0.5f;
    else if (!strcmp(what, "cap")) *got = set.cap;
    else if (!strcmp(what, "capmode")) *got = w.cap_on != 0;
    else if (!strcmp(what, "band")) *got = (int)(band_now * 100.0f);
    else if (!strcmp(what, "voices")) { uint32_t i; *got = 0; for (i = 0; i < NV; i++) *got += vo[i].on && vo[i].kind <= V_BIRD; }
    else if (!strcmp(what, "travelling")) *got = w.trav > 0.0f;
    else if (!strcmp(what, "music")) *got = band_now > 0.3f;
    else if (!strcmp(what, "place")) *got = (int)w.place;
    else if (!strcmp(what, "load")) *got = (int)(w.load + 0.05f);
    else if (!strcmp(what, "apples")) { uint32_t i; *got = 0; for (i = 0; i < 5u; i++) *got += w.apple[i] >= 0.0f; }
    else if (!strcmp(what, "garden")) { uint32_t i; float a = 0; for (i = 0; i < 10u; i++) a += w.flower[i]; *got = (int)(a * 10.0f); }
    else if (!strcmp(what, "built")) *got = (int)(w.build[w.place] * 100.0f);
    else if (!strcmp(what, "song")) *got = (int)snd_song;
    else if (!strcmp(what, "peak")) { *got = (int)(pk_max * 1000.0f); pk_max = 0.0f; }
    else if (!strcmp(what, "truckx")) *got = (int)fr[TRUCK].x;
    else return 0;
    return 1;
}
#endif
