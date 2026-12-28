/* KAMEHAMEHA: segurar G, a tecla da granada, junta as mãos e carrega a bola; soltar lança o raio.
   build_web.py compila este arquivo em kame.bin, e menu_mods.py põe o resultado dentro do BLACK.exe. */
#include "guest.h"

void *memcpy(void *, const void *, unsigned long long);
#pragma function(memcpy)
void *memcpy(void *to, const void *from, unsigned long long n) { unsigned long long i; for (i = 0; i < n; i++) ((volatile u8 *)to)[i] = ((const u8 *)from)[i]; return to; }
void *memset(void *, int, unsigned long long);
#pragma function(memset)
void *memset(void *to, int v, unsigned long long n) { unsigned long long i; for (i = 0; i < n; i++) ((volatile u8 *)to)[i] = (u8)v; return to; }

enum { IDLE, CHARGE, FIRE, FADE };
enum { RATE = 22050, LONGEST = 6*RATE, HUM = RATE };
typedef struct { V x, y, z, p; } B;                            /* eixos e posição de um osso, no espaço da câmera: esquerda, cima, frente */
typedef struct { float old[64][16]; B now[64]; short wind[22 + LONGEST], hum[22 + HUM], roar[22 + LONGEST]; } Room;
typedef struct {
    int mode;           /* kamehameha, no black.toml */
    int key, phase, person;
    Room *room;
    float power, t, clock, blend, thrust, last, pulse, kill, len, lasts;
    int solid, sound, shots;
    V from, dir, hit, normal;
} Kame;

#define KAME 0xDF3D00
#define GAME 0x2D45D4
#define PEOPLE 0x2D1980
#define ALLOC 0xD60B48
#define MODULE 0xD608B0
#define SYMBOL 0xD608D8
#define SPARED 0xDF3C04       /* 1 enquanto a explosão poupa o jogador */
#define FRIENDLY 0xDF3CE0
#define BOOM 0x7D32D0

static float noise(int n) { float a = 43758.547f * wave((n & 0xFFFF) * 12.9898f); a -= (int)a; return a < 0 ? a + 1 : a; }
static float part(float a) { a -= (int)a; return a < 0 ? a + 1 : a; }
static float soft(float a) { a = most(0, least(1, a)); return a*a*(3 - 2*a); }
static V mix(V a, V b, float k) { return add(mul(a, 1 - k), b, k); }
static V left(u8 *m) { return P(I(GAME)+0x100); }
static V above(u8 *m) { return P(I(GAME)+0x110); }
static V ahead(u8 *m) { return P(I(GAME)+0x120); }
static V world(u8 *m, V v) { return add(add(add(P(I(GAME)+0x130), left(m), v.x), above(m), v.y), ahead(m), v.z); }
static V ball(Kame *k) { return mix(vec(-.115f, -.165f, .43f), vec(-.17f, -.185f, .60f), k->thrust); }

/* ---- som: feito aqui mesmo, por conta ---- */
static void header(short *w, int n)
{
    static const u32 h[11] = {0x46464952, 0, 0x45564157, 0x20746D66, 16, 0x00010001, RATE, RATE*2, 0x00100002, 0x61746164, 0};
    int i; for (i = 0; i < 11; i++) ((u32 *)w)[i] = h[i];
    ((u32 *)w)[1] = 36 + n*2; ((u32 *)w)[10] = n*2;
}
static float hiss(u32 *seed) { *seed = *seed * 1664525 + 1013904223; return (*seed >> 8) * (2/16777216.f) - 1; }

static void compose(Room *r)
{
    int i; u32 seed = 7; float a = 0, low = 0;
    header(r->wind, LONGEST); header(r->hum, HUM);
    for (i = 0; i < LONGEST; i++) {                            /* carga: o tom sobe junto com a força e depois se sustenta */
        float t = i / (float)RATE, up = least(1, t/2.4f), beat = .72f + .28f*wave(t*(30 + 44*up));
        a += (62 + 178*up*up) / RATE; if (a > 1) a -= 1;
        low += (hiss(&seed) - low) * (.05f + .22f*up);
        r->wind[22+i] = (short)(9000 * least(1, t*5) * least(1, (LONGEST - i) * .0006f) * (.35f + .65f*up) * beat * (.50f*wave(6.2831853f*a) + .26f*wave(12.566371f*a) + .16f*wave(31.415927f*a) + .55f*low));
    }
    for (i = 0; i < HUM; i++) {                                /* um segundo que emenda nele mesmo */
        float t = i / (float)RATE;
        r->hum[22+i] = (short)(8000 * (.72f + .28f*wave(6.2831853f*12*t)) * (.50f*wave(6.2831853f*240*t) + .26f*wave(6.2831853f*480*t) + .16f*wave(6.2831853f*1200*t)));
    }
}
static void thunder(Room *r, float power, float lasts)         /* o raio: estalo, chiado grosso e grave */
{
    int i, n = (int)(least(5.9f, lasts + .7f) * RATE); u32 seed = 99; float low = 0, mid = 0, a = 0, d = 0;
    header(r->roar, n);
    for (i = 0; i < n; i++) {
        float t = i / (float)RATE, w = hiss(&seed), out = least(1, (n - i) / (.7f*RATE)), s;
        low += (w - low) * .045f; mid += (w - mid) * (.16f + .5f/(1 + t*9));
        a += (58 + 340/(1 + t*7) + 5*wave(t*37)) / RATE; if (a > 1) a -= 1;
        d += (430 + 90*wave(t*21)) / RATE; if (d > 1) d -= 1;
        s = 1.9f*low + (.42f + .9f/(1 + t*8))*mid + .42f*wave(6.2831853f*a) + .13f*wave(6.2831853f*d)*(.6f + .4f*wave(t*61));
        s *= least(1, t*120) * out * out * (.62f + .38f*power);
        r->roar[22+i] = (short)(17000 * s / (1 + (s < 0 ? -s : s)));
    }
}
static void play(Kame *k, u8 *b, int which)
{
    typedef void *(*Module)(const char *); typedef void *(*Symbol)(void *, const char *); typedef int (*Play)(const void *, void *, u32);
    void *w = (*(Module *)(b + MODULE))("winmm.dll"); Play f = w ? (Play)(*(Symbol *)(b + SYMBOL))(w, "PlaySoundA") : 0; Room *r = k->room;
    k->sound = which;
    if (!f || !r) return;
    f(0, 0, 0);
    if (which == 3) thunder(r, k->power, k->lasts);
    if (which) f(which == 1 ? r->wind : which == 2 ? r->hum : r->roar, 0, which == 2 ? 15 : 7);      /* da memória, sem esperar; 8 = repete */
}

/* ---- golpe ---- */
/* a explosão do próprio jogo, com o jogador como dono */
static void explode(Guest *c, u8 *m, u8 *b, V at, float damage, float wide)
{
    unsigned long long save[0x2A]; u32 s;
    keep(save, c);
    s = (c->esp - 0x200) & ~15u; P(s+0x100) = at; F(s+0x10C) = 1;
    c->esp = s; I(s) = 0x1E7906; I(s+4) = I(GAME); I(s+8) = s + 0x100; I(s+0xC) = 0x2AF550; F(s+0x10) = damage;
    I(s+0x14) = 0xD0643000; I(s+0x18) = 0x6855DD9A; I(s+0x1C) = 0; I(s+0x20) = 1; I(s+0x24) = 0;
    c->eax = 2; c->edx = 3; ((float *)c)[0xF0/4] = wide;
    b[SPARED] = 1; ((Fn)(b + BOOM))(c, m); b[SPARED] = 0;
    keep(c, save);
}

/* quem está vivo dentro do raio */
static void sweep(Kame *k, Guest *c, u8 *m, u8 *b)
{
    u32 all = I(PEOPLE), at = all + 0x79B0; int i, n = 0; float wide = .65f + .55f*k->power;
    if (!all || I(at+4) > 64 || !I(at+12)) return;
    for (i = 0; i < (int)I(at+4) && n < 3; i++) {
        u32 p = I(I(at+12) + 4*i); V mid, d; float far;
        if (!p || I(p+0xC4) != 1 || I(p+0x384) || !(F(p+0x2F0) > 0) || (I(p+0x39C) != 1 && *(int *)(b + FRIENDLY) != 1)) continue;
        mid = P(p+0xA0); d = add(mid, k->from, -1); far = dot(d, k->dir);
        if (far < .3f || far > k->len + .5f) continue;
        d = add(k->from, k->dir, far);
        mid.y = most(mid.y + .3f, least(mid.y + 1.6f, d.y));
        if (size(add(d, mid, -1)) > wide) continue;
        explode(c, m, b, add(mid, k->dir, -.35f), 442 + 900*k->power, 2.2f); n++;
    }
}

void beam(Guest *c, u8 *m, u8 *b)
{
    Kame *k = (Kame *)(b + KAME); short (*down)(int) = *(short (**)(int))(b + KEYS);
    u32 p = c->ecx, ctl; float now, dt, far; int key, can; V hit, n, to;

    if (I(p+0xC4) != 2 || !I(GAME)) return;
    now = F(I(GAME)+0x20); dt = now - k->clock;
    if (dt == 0) return;
    k->clock = now;
    ctl = I(p+0x324);
    can = k->mode == 1 && !I(p+0x384) && ctl == p + 0x4F0 && I(p+0xB4) && !C(p+0x3B0) && dt > 0 && dt < .5f;
    key = down('G') < 0;
    if (!can || k->person != (int)p) {
        if (k->phase == CHARGE || k->phase == FIRE) play(k, b, 0);
        k->phase = IDLE; k->blend = k->thrust = k->power = 0; k->person = p; k->key = key;
        return;
    }
    if (!k->room) {
        k->room = (*(Room *(**)(void *, unsigned long long, u32, u32))(b + ALLOC))(0, sizeof(Room), 0x3000, 4);
        if (!k->room) return;
        compose(k->room);
    }
    dt = least(dt, .1f); k->t += dt;
    if (k->phase == IDLE && key && !k->key) { k->phase = CHARGE; k->t = k->power = 0; play(k, b, 1); }
    k->key = key;
    k->from = P(p+0x100);
    if (k->phase == CHARGE) {
        k->power = least(1, k->t / 2.4f);
        if (k->sound == 1 && k->t > 5.6f) play(k, b, 2);
        if (!key) {
            if (k->t < .25f) { k->phase = IDLE; play(k, b, 0); }                       /* toque curto: desiste */
            else { k->phase = FIRE; k->t = k->len = 0; k->dir = unit(P(p+0xF0)); k->lasts = .8f + 2.0f*k->power; k->pulse = k->kill = 0; k->solid = 0; k->shots++; play(k, b, 3); }
        }
    }
    if (k->phase == FIRE) {
        k->dir = unit(mix(k->dir, unit(P(p+0xF0)), least(1, dt*9)));                    /* o raio é pesado: segue a mira com atraso */
        to = add(k->from, k->dir, 150); far = 150; k->solid = 0;
        if (ray(c, m, b, k->from, to, &hit, &n)) { far = size(add(hit, k->from, -1)); k->hit = hit; k->normal = dot(n, k->dir) > 0 ? mul(n, -1) : n; k->solid = 1; }
        k->len += 130*dt; if (k->len >= far) k->len = far; else k->solid = 0;
        k->kill -= dt; k->pulse -= dt;
        if (k->kill <= 0) { k->kill = .08f; sweep(k, c, m, b); }
        if (k->solid && k->pulse <= 0) { k->pulse = .32f; explode(c, m, b, add(k->hit, k->normal, .25f), 400 + 600*k->power, 2.5f + 3*k->power); }
        if (k->t > k->lasts) { k->phase = FADE; k->t = 0; }
    } else if (k->phase == FADE && k->t > .4f) { k->phase = IDLE; k->t = 0; }
    k->blend = k->phase == IDLE ? most(0, k->blend - dt*5) : least(1, k->blend + dt*6);
    k->thrust = k->phase == FIRE || k->phase == FADE ? least(1, k->thrust + dt*11) : k->phase == CHARGE ? most(0, k->thrust - dt*8) : k->thrust;
    C(ctl+0x42) = C(ctl+0x43) = 0;                             /* a tecla é do golpe: a granada não sai */
    if (k->phase != IDLE) C(ctl+0x41) = 0;                     /* as mãos estão ocupadas: a arma não atira */
}

/* ---- mãos ---- */
static B frame(V x, V y, V p) { B r; r.x = unit(x); r.y = unit(add(y, r.x, -dot(y, r.x))); r.z = cross(r.x, r.y); r.p = p; return r; }

/* Monta um braço a partir do punho: d é para onde a mão aponta e o é para onde a palma olha. No esqueleto do jogo o
   braço esquerdo cresce para -x e o direito para +x; os números são as medidas dele, iguais em todas as armas. */
static void arm(B *to, int right, V wrist, V d, V o, V elbow, float curl, float open)
{
    static const float base[2][5][3] = {{{.082f, .032f, -.002f}, {.085f, .011f, -.002f}, {.083f, -.008f, .002f}, {.080f, -.026f, .008f}, {.013f, .025f, .009f}},
                                        {{.082f, .032f, -.005f}, {.085f, .010f, -.005f}, {.083f, -.009f, -.001f}, {.080f, -.027f, .005f}, {.014f, .025f, .008f}}};
    static const float one[5] = {.033f, .033f, .031f, .023f, .045f}, two[5] = {.022f, .022f, .021f, .016f, .033f}, side[5] = {.10f, .02f, -.07f, -.17f, 0};
    float s = right ? 1.f : -1.f; int i, j, hand = right ? 24 : 6, first = right ? 25 : 7; V in, f, e;
    d = unit(d); o = unit(add(o, d, -dot(o, d))); in = right ? cross(d, o) : cross(o, d);
    if (right) { to[hand].x = o; to[hand].y = in; to[hand].z = d; } else { to[hand].x = mul(d, -1); to[hand].y = mul(in, -1); to[hand].z = o; }
    to[hand].p = wrist;
    for (i = 0; i < 5; i++) {
        V at = add(add(add(wrist, d, base[right][i][0]), in, base[right][i][1]), o, base[right][i][2]); float turned = 0;
        for (j = 0; j < 3; j++) {
            int bone = i < 4 ? first + 3*i + j : right ? 36 + j : first + 12 + j; V way, over;
            turned += curl * (j ? .8f : 1);
            if (i < 4) {
                way = add(mul(d, turn(side[i]*open)), in, wave(side[i]*open)); over = add(mul(in, turn(side[i]*open)), d, -wave(side[i]*open));
                way = add(mul(way, turn(turned)), o, wave(turned));
            } else {
                way = add(add(mul(d, .52f), in, .80f), o, .30f + .3f*curl); over = add(add(mul(d, -.90f), in, .30f), o, .3f);
            }
            /* falta um osso no mindinho direito */
            if (!(right && i == 3 && j == 2)) to[bone] = frame(mul(way, s), mul(over, s), at);
            at = add(at, unit(way), j ? two[i] : one[i]);
        }
    }
    f = unit(add(wrist, elbow, -1));
    if (right) {
        to[23] = frame(f, to[24].y, add(wrist, f, -.251f));
        e = unit(add(f, vec(-.25f, .55f, .1f), 1)); to[22] = frame(e, to[23].y, add(to[23].p, e, -.254f));
    } else {
        to[4] = frame(mul(f, -1), to[6].y, add(wrist, f, -.252f));
        to[5].x = mul(to[4].z, -1); to[5].y = mul(to[4].y, -1); to[5].z = mul(to[4].x, -1); to[5].p = add(to[4].p, f, .110f);
        e = unit(add(f, vec(.25f, .55f, .1f), 1)); to[3] = frame(mul(e, -1), to[4].y, add(to[4].p, e, -.255f));
    }
}

static void pose(Kame *k, B *to)
{
    V at = ball(k); float f = k->thrust, shake = k->phase == CHARGE ? .0022f*k->power : k->phase == FIRE ? .0035f : 0, t = k->clock; int i;
    for (i = 0; i < 2; i++) {
        float s = i ? -1.f : 1.f; V d, o, wrist, jolt = vec(shake*wave(t*83 + i*2), shake*wave(t*97 + i), shake*wave(t*71));
        d = unit(mix(vec(.10f*s, .30f, .95f), vec(.42f*s, .90f, .10f), f));
        o = unit(mix(vec(-s, .12f, .10f), vec(-.12f*s, -.05f, 1), f));
        wrist = mix(add(add(vec(at.x, at.y, at.z), o, -.080f), d, -.085f), vec(at.x + .038f*s, at.y - .085f, at.z - .125f), f);
        arm(to, i, add(wrist, jolt, 1), d, o, mix(vec(at.x + .20f*s, -.42f, .16f), vec(at.x + .19f*s, -.42f, .20f), f), .36f - .22f*f, 1 + 1.4f*f);
    }
}

/* Os ossos da arma ficam misturados com os da mão direita, em ordem diferente em cada arma. A base de cada dedo é achada
   pela posição dela no punho, que nunca muda. "is" recebe, para cada osso, o número dele em "arm", ou 0 se for da arma.
   Algumas armas deixam lugares vazios na lista, e outras juntam os três últimos dedos numa peça só, no lugar do médio */
static int sort(u8 *m, u32 at, u32 map, int n, u8 *is)
{
    static const float base[5][3] = {{-.005f, .032f, .082f}, {-.005f, .010f, .085f}, {-.001f, -.009f, .083f}, {.005f, -.027f, .080f}, {.008f, .025f, .014f}};
    static const u8 first[5] = {25, 28, 31, 34, 36}, many[5] = {3, 3, 3, 2, 3};
    float *w; int i, j, k, on, where[5];
    for (i = 0; i < 25; i++) if (I(map+4*i) >= (u32)n) return 0;
    w = (float *)(m + at + 64*I(map + 4*24));
    for (i = 0; i < n; i++) is[i] = (u8)(i < 25 ? i : 0);
    for (k = 0; k < 5; k++) {
        float best = .005f*.005f; on = 0;
        for (i = 25; i < n; i++) {
            V d, e;
            if (I(map+4*i) >= (u32)n) continue;
            d = add(*(V *)(m + at + 64*I(map+4*i) + 48), *(V *)(w+12), -1);
            e = vec(dot(d, *(V *)w) - base[k][0], dot(d, *(V *)(w+4)) - base[k][1], dot(d, *(V *)(w+8)) - base[k][2]);
            if (dot(e, e) < best) { best = dot(e, e); on = i; }
        }
        where[k] = on;
    }
    if (!where[0] || !where[1] || !where[4] || !where[2] != !where[3]) return 0;
    for (k = 0; k < 5; k++) for (j = 0; where[k] && j < many[k] - (k == 1 && !where[2]); j++) if (where[k] + j < n) is[where[k]+j] = (u8)(first[k] + j);
    return 1;
}

/* os modelos da arma e das mãos usam o mesmo esqueleto: a arma encolhe até sumir e os braços vão para o golpe */
void hands(Guest *c, u8 *m, u8 *b, Fn original)
{
    Kame *k = (Kame *)(b + KAME); Room *r = k->room; u32 sp = c->esp, own = I(sp+0x14), mat = I(sp+0xC), at, map; int i, j, n, known; float s = soft(k->blend), gun = most(0, 1 - 2.2f*k->blend); u8 is[64];
    if (!r || k->blend <= 0 || own != (u32)k->person + 0x2C8 || !mat || C(mat) < 5 || C(mat) > 7 || (n = C(mat+0x18)) < 38 || n > 64 || !I(mat+8) || !I(mat+0xC)) { original(c, m); return; }
    at = I(mat+8); map = I(mat+0xC);
    for (i = 0; i < n; i++) for (j = 0; j < 16; j++) r->old[i][j] = F(at + 64*i + 4*j);
    known = sort(m, at, map, n, is);
    if (known) pose(k, r->now);
    for (i = 3; i < n; i++) {
        float *to; B *q = &r->now[is[i]]; V x, y;
        if (I(map+4*i) >= (u32)n) continue;
        to = (float *)(m + at + 64*I(map+4*i));
        if (!known || !is[i]) { for (j = 0; j < 11; j++) to[j] *= gun; *(V *)(to+12) = mix(vec(-.1f, -.6f, .1f), *(V *)(to+12), gun); continue; }
        x = unit(mix(*(V *)to, q->x, s)); y = mix(*(V *)(to+4), q->y, s); y = unit(add(y, x, -dot(x, y)));
        if (size(x) < .5f || size(y) < .5f) { x = q->x; y = q->y; }
        *(V *)to = x; *(V *)(to+4) = y; *(V *)(to+8) = cross(x, y); *(V *)(to+12) = mix(*(V *)(to+12), q->p, s);
    }
    original(c, m);
    for (i = 0; i < n; i++) for (j = 0; j < 16; j++) F(at + 64*i + 4*j) = r->old[i][j];
}

/* ---- luz ---- */
/* a cor é transparência, azul, verde e vermelho; aqui ela é somada à tela, e onde soma muito fica branca */
static u32 light(float a, float r, float g, float l)
{
    a = most(0, least(1, a));
    return (u32)(255*a) << 24 | (u32)(255*most(0, least(1, l))) << 16 | (u32)(255*most(0, least(1, g))) << 8 | (u32)(255*most(0, least(1, r)));
}
#define WHITE(a) light(a, .34f, .40f, .44f)
#define CYAN(a) light(a, .03f, .22f, .40f)
#define BLUE(a) light(a, .005f, .055f, .30f)
#define DEEP(a) light(a, 0, .02f, .20f)

static void quad(Pen *q, V a, V b, V c, V d, u32 ca, u32 cb, u32 cc, u32 cd)
{
    Dot *o = (Dot *)(q->m + q->at) + q->n;
    o[0].p = a; o[0].color = ca; o[1].p = b; o[1].color = cb; o[2].p = c; o[2].color = cc; o[3].p = d; o[3].color = cd;
    q->n += 4; if (q->n >= 128) flush(q);
}
static void facing(Pen *q, V at, V *x, V *y)                   /* plano virado para quem olha */
{
    V d = unit(add(at, q->eye, -1));
    *x = unit(cross(d, vec(0, 1, 0))); if (size(*x) < .5f) *x = vec(1, 0, 0);
    *y = cross(*x, d);
}
/* brilho redondo: branco no meio, azul em volta, sumindo na beira */
static void glow(Pen *q, V at, float r, float a, float core)
{
    V x, y, old[4], now[4]; float ring[4]; int i, k; u32 in = WHITE(a), one = CYAN(a*.85f), two = BLUE(a*.55f), out = DEEP(0);
    ring[0] = core; ring[1] = core + (1 - core)*.22f; ring[2] = core + (1 - core)*.5f; ring[3] = 1;
    facing(q, at, &x, &y);
    for (i = 0; i <= 28; i++) {
        V d = add(mul(x, turn(i*.22439948f)), y, wave(i*.22439948f));
        for (k = 0; k < 4; k++) now[k] = add(at, d, r*ring[k]);
        if (i) {
            if (!(i & 1)) { V half = add(add(at, x, turn((i-1)*.22439948f)*r*core), y, wave((i-1)*.22439948f)*r*core), first = add(add(at, x, turn((i-2)*.22439948f)*r*core), y, wave((i-2)*.22439948f)*r*core); quad(q, at, first, half, now[0], in, in, in, in); }
            quad(q, old[0], old[1], now[1], now[0], in, one, one, in); quad(q, old[1], old[2], now[2], now[1], one, two, two, one); quad(q, old[2], old[3], now[3], now[2], two, out, out, two);
        }
        for (k = 0; k < 4; k++) old[k] = now[k];
    }
}
/* fita de luz virada para a câmera, forte no meio */
static void streak(Pen *q, V a, V b, float wa, float wb, u32 ka, u32 kb)
{
    V side = unit(cross(add(b, a, -1), add(a, q->eye, -1))); int i;
    for (i = -1; i < 2; i += 2) quad(q, a, add(a, side, wa*i), add(b, side, wb*i), b, ka, ka & 0xFFFFFF, kb & 0xFFFFFF, kb);
}
/* raio elétrico quebrado, que muda 24 vezes por segundo */
static void bolt(Pen *q, V a, V b, float rough, float wide, int seed, float fade)
{
    V last = a, d = add(b, a, -1), x, y; int i;
    x = unit(cross(d, vec(.31f, .8f, .5f))); y = unit(cross(x, d));
    for (i = 1; i <= 7; i++) {
        float s = i/7.f, off = rough * (i == 7 ? 0 : 1);
        V at = add(add(add(a, d, s), x, off*(noise(seed + i*13) - .5f)), y, off*(noise(seed + i*29) - .5f));
        streak(q, last, at, wide, wide, WHITE(fade), WHITE(fade)); streak(q, last, at, wide*4, wide*4, BLUE(fade*.6f), BLUE(fade*.6f));
        last = at;
    }
}
/* pontas de luz girando */
static void rays(Pen *q, V at, float r, float t, float a, int n, int seed)
{
    V x, y; int i; facing(q, at, &x, &y);
    for (i = 0; i < n; i++) {
        float w = i*6.2831853f/n + t*(noise(seed + i) - .5f)*1.6f + noise(seed + i*7), len = r*(.45f + .55f*noise(seed + i*3 + (int)(t*22)*5)), wide = .035f + .05f*noise(seed + i*11);
        V d = add(mul(x, turn(w)), y, wave(w)), e = add(mul(x, turn(w + wide)), y, wave(w + wide)), g = add(mul(x, turn(w - wide)), y, wave(w - wide));
        quad(q, at, add(at, e, len*.35f), add(at, d, len), add(at, g, len*.35f), CYAN(a), BLUE(a*.7f), DEEP(0), BLUE(a*.7f));
    }
}
/* anel de luz num plano qualquer */
static void hoop(Pen *q, V at, V x, V y, float r, float wide, u32 k)
{
    V a[3], b[3]; int i, j; u32 none = k & 0xFFFFFF;
    for (i = 0; i <= 32; i++) {
        V d = add(mul(x, turn(i*.19634954f)), y, wave(i*.19634954f));
        for (j = 0; j < 3; j++) b[j] = add(at, d, r + wide*(j - 1));
        if (i) { quad(q, a[0], a[1], b[1], b[0], none, k, k, none); quad(q, a[1], a[2], b[2], b[1], k, none, none, k); }
        for (j = 0; j < 3; j++) a[j] = b[j];
    }
}

static void charge(Pen *q, Kame *k, V at, float t)
{
    float p = k->power, r = .012f + .046f*p, beat = 1 + .06f*wave(t*31) + .04f*wave(t*53), a = least(1, k->t*5), swell = soft((k->t - 2.4f)*4)*(.5f + .5f*wave(t*14)); int i;
    V x, y; facing(q, at, &x, &y);
    glow(q, at, r*(4.6f + 1.2f*swell)*beat, .50f*a, .05f);
    rays(q, at, r*(4.2f + 2*p), t, .55f*a*p, 14, 40);
    for (i = 0; i < 46; i++) {                                 /* energia do ar entrando na bola em espiral */
        float z = part(t*(.75f + .6f*p) + noise(i*17)), g = 1 - z, w = noise(i*5)*6.2831853f + z*3.4f, e = (noise(i*9) - .5f)*2.6f, far = r + (.10f + .30f*p)*g*g, next = r + (.10f + .30f*p)*(g+.07f)*(g+.07f);
        V u = add(add(mul(x, turn(w)*turn(e)), y, wave(w)*turn(e)), cross(x, y), wave(e)*.5f), v = add(add(mul(x, turn(w-.24f)*turn(e)), y, wave(w-.24f)*turn(e)), cross(x, y), wave(e)*.5f);
        float shine = a * least(1, z*4) * (.35f + .65f*p);
        streak(q, add(at, u, far), add(at, v, next), .0016f, .0004f, WHITE(shine), CYAN(0));
    }
    for (i = 0; i < 3; i++) {                                  /* anéis em volta, em planos que giram */
        float w = t*(5 + i) + i*2.1f; V u = unit(add(add(mul(x, turn(w)), y, wave(w)), cross(x, y), .8f*wave(t*3 + i))), v = unit(cross(u, add(y, x, .4f*wave(t*2.3f + i))));
        hoop(q, at, u, v, r*(1.25f + .22f*i), r*.16f, CYAN(.45f*a*p));
    }
    for (i = 0; i < (int)(1 + 5*p); i++) {                     /* faíscas elétricas pela superfície */
        int s = (int)(t*24)*31 + i*101; float w = noise(s)*6.2831853f, e = noise(s+3)*6.2831853f, l = r*(1.6f + 2.2f*noise(s+5));
        bolt(q, add(add(at, x, turn(w)*r), y, wave(w)*r), add(add(at, x, turn(w + .8f*wave(e))*l), y, wave(w + .8f*wave(e))*l), r*.9f, r*.022f, s, .8f*a);
    }
    glow(q, at, r*1.55f*beat, .95f*a, .50f);                   /* a bola */
}

static void torrent(Pen *q, Kame *k, V at, float t)
{
    float gone = k->phase == FADE ? least(1, k->t/.4f) : 0, open = k->phase == FADE ? 1 : soft(k->t*9), a = 1 - gone*gone, R = (.34f + .46f*k->power) * (1 - soft(gone)*.92f) * (.25f + .75f*open), len = k->len, d; int i, j;
    V aim = add(k->from, k->dir, len), dir, x, y, last[7], now[7], side, core; u32 ink[7], was[7];
    static const float off[7] = {-1.9f, -1, -.52f, 0, .52f, 1, 1.9f};
    if (k->solid) aim = k->hit;
    dir = add(aim, at, -1); len = size(dir); dir = unit(dir); if (len < .3f) return;
    x = unit(cross(dir, vec(0, 1, 0))); if (size(x) < .5f) x = vec(1, 0, 0); y = cross(x, dir);
    for (i = 0; i <= 44; i++) {                                /* o tubo de luz: fino na mão, grosso logo adiante, com ondas correndo */
        float s = i/44.f, r, w, far; d = len*s*s; r = R * (.20f + .80f*soft(d/6.5f)); w = 1 + .10f*wave(d*1.9f - t*46) + .06f*wave(d*4.3f - t*71); r *= w;
        core = add(at, dir, d); side = unit(cross(dir, add(core, q->eye, -1))); far = most(r, size(add(core, q->eye, -1))*.004f);
        for (j = 0; j < 7; j++) now[j] = add(core, side, off[j]*far);
        ink[0] = ink[6] = DEEP(0); ink[1] = ink[5] = BLUE(.62f*a); ink[2] = ink[4] = CYAN(.95f*a); ink[3] = WHITE(a);
        if (i) for (j = 0; j < 6; j++) quad(q, last[j], last[j+1], now[j+1], now[j], was[j], was[j+1], ink[j+1], ink[j]);
        for (j = 0; j < 7; j++) { last[j] = now[j]; was[j] = ink[j]; }
    }
    for (j = 0; j < 3; j++) {                                  /* três correntes enroladas nele */
        V old = at;
        for (i = 0; i <= 56; i++) {
            float s = i/56.f, w, r; V p; d = least(len, 42)*s*s; w = d*1.5f - t*24 + j*2.0943951f; r = R*1.22f*(.20f + .80f*soft(d/6.5f));
            p = add(add(add(at, dir, d), x, turn(w)*r), y, wave(w)*r);
            if (i) streak(q, old, p, r*.13f, r*.13f, CYAN(.75f*a*(1 - s*s)), CYAN(.75f*a*(1 - s*s)));
            old = p;
        }
    }
    for (i = 0; i < 5; i++) {                                  /* anéis de choque correndo por ele */
        float z = part(t*1.7f + i*.2f), r; d = 34*z*z + .5f; if (d > len) continue;
        r = R*(.20f + .80f*soft(d/6.5f))*(1.5f + 1.7f*z); hoop(q, add(at, dir, d), x, y, r, r*.16f, CYAN(.55f*a*(1 - z)));
    }
    for (i = 0; i < 6; i++) {                                  /* descargas ao longo dele */
        int s = (int)(t*24)*37 + i*53; float w = noise(s)*6.2831853f, r; V p, z; d = least(len, 1.5f + 16*noise(s+7)); r = R*(.20f + .80f*soft(d/6.5f));
        p = add(add(add(at, dir, d), x, turn(w)*r), y, wave(w)*r); w += 1.3f*(noise(s+9) - .5f); z = add(add(add(at, dir, least(len, d + 1 + 2*noise(s+4))), x, turn(w)*r*1.8f), y, wave(w)*r*1.8f);
        bolt(q, p, z, r*1.1f, r*.035f, s, .9f*a);
    }
    d = R*(1 + .12f*wave(t*39));                               /* na mão */
    glow(q, at, .16f + .20f*d, .50f*a, .14f); rays(q, at, .30f + .25f*d, t, .45f*a, 16, 300);
    if (k->phase == FIRE) for (i = 0; i < 2; i++) {            /* o estouro da saída */
        float z = (k->t - .07f*i)*3.2f; if (z > 0 && z < 1) hoop(q, add(at, dir, .15f + z*1.2f), x, y, .1f + 1.5f*root(z), .14f, CYAN(.8f*(1 - z)));
    }
    core = add(at, dir, len);
    if (!k->solid) { glow(q, core, R*3.4f, .8f*a, .30f); return; }
    /* onde bate: clarão, ondas na parede e faíscas */
    glow(q, add(k->hit, k->normal, .12f), R*(6.5f + wave(t*33)), .75f*a, .16f); rays(q, add(k->hit, k->normal, .15f), R*9, t, .55f*a, 18, 700);
    x = unit(cross(k->normal, k->normal.y > .7f || k->normal.y < -.7f ? vec(1, 0, 0) : vec(0, 1, 0))); y = cross(x, k->normal);
    for (i = 0; i < 3; i++) { float z = part(t*1.5f + i/3.f); hoop(q, add(k->hit, k->normal, .05f), x, y, R*(1 + 8*z), R*(.25f + .5f*z), BLUE(.8f*a*(1 - z))); }
    for (i = 0; i < 42; i++) {
        float z = part(t*(1.1f + .8f*noise(i*3)) + noise(i*7)), w = noise(i*11 + (int)(t*.9f))*6.2831853f, v = 3 + 8*noise(i*13), h = z*.85f, g = h - .05f; V u = unit(add(add(mul(x, turn(w)), y, wave(w)), k->normal, .4f + 1.3f*noise(i*19))), p = add(k->hit, u, v*h), o = add(k->hit, u, v*g);
        p.y -= 4.9f*h*h; o.y -= 4.9f*g*g; streak(q, p, o, .022f, .004f, WHITE(a*(1 - z)), BLUE(0));
    }
}

void shine(Guest *c, u8 *m, u8 *b)
{
    Kame *k = (Kame *)(b + KAME); unsigned long long save[0x2A]; Pen q; V at, x, y, z; float t = k->clock, wash;
    if (k->mode != 1 || k->phase == IDLE || !k->room || !I(GAME) || F(I(GAME)+0x20) - k->clock > .3f) return;
    keep(save, c);
    q.c = c; q.m = m; q.b = b; q.n = 0; q.sp = c->esp; q.at = c->esi + 0x13F0; q.eye = P(I(GAME)+0x130);
    c->eax = 0; c->esp = q.sp - 0x100; I(c->esp) = 0x16B1A5; ((Fn)(b + TEXTURE))(c, m);
    I(0x56E95C) = 1;                                           /* soma a luz em vez de cobrir */
    if (!I(0x56F03C)) { u32 n = I(0x56EF20); I(0x56F1E0 + 4*n) = 0x3F; I(0x56EF20) = n + 1; I(0x56F03C) = 1; }
    at = world(m, ball(k));
    if (k->phase == CHARGE) charge(&q, k, at, t); else torrent(&q, k, at, t);
    /* a luz azul toma a tela toda, com um clarão na saída */
    wash = k->phase == CHARGE ? .035f*k->power : k->phase == FIRE ? .045f + .60f*most(0, 1 - k->t*5) : .045f*most(0, 1 - k->t*2.5f);
    x = mul(left(m), .9f); y = mul(above(m), .6f); z = add(q.eye, ahead(m), .3f);
    { u32 i = BLUE(wash); quad(&q, add(add(z, x, 1), y, 1), add(add(z, x, -1), y, 1), add(add(z, x, -1), y, -1), add(add(z, x, 1), y, -1), i, i, i, i); }
    flush(&q);
    keep(c, save);
}
