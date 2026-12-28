/* SPIDER: gancho, balanço e desenho da teia.
   build_web.py compila este arquivo em web.bin, e menu_mods.py põe o resultado dentro do BLACK.exe.
   A memória do Xbox é "m"; as pessoas, o controle e o corpo ficam em endereços dela. */
typedef unsigned char u8; typedef unsigned int u32;
typedef struct { float x, y, z; } V;
typedef struct { u32 eax, ecx, edx, ebx, esp, ebp, esi, edi; } Guest;   /* registradores do Xbox */
typedef void (*Fn)(Guest *, u8 *);

enum { OFF, PULL, SWING };
enum { NONE, SHOOTING, ATTACHED, FALLING };
typedef struct {
    int mode;           /* spider, no black.toml */
    int flight;         /* 1 no ar depois de soltar: o embalo continua. menu_mods.py lê este campo */
    int key, space;     /* teclas apertadas no quadro anterior */
    int state, person, held, idle;
    V anchor, normal, hand;
    float dist, rope, goal, t, clock, air;
} Web;

#define WEB 0xDF3C70
#define STEP 0x80EA70
#define RAY 0x7C3CD0
#define TEXTURE 0x3F8B90
#define SHADER 0x0DBAB0
#define DRAW 0x1613C0
#define KEYS 0xD60CF8
#define F(a) (*(float *)(m + (u32)(a)))
#define I(a) (*(u32 *)(m + (u32)(a)))
#define C(a) (*(u8 *)(m + (u32)(a)))
#define P(a) (*(V *)(m + (u32)(a)))

int _fltused;
double sqrt(double);
#pragma intrinsic(sqrt)

static float root(float a) { return (float)sqrt(a); }
static float least(float a, float b) { return a < b ? a : b; }
static float most(float a, float b) { return a > b ? a : b; }
static V vec(float x, float y, float z) { V r; r.x = x; r.y = y; r.z = z; return r; }
static V add(V a, V b, float k) { return vec(a.x + b.x*k, a.y + b.y*k, a.z + b.z*k); }   /* a + b*k */
static V mul(V a, float k) { return vec(a.x*k, a.y*k, a.z*k); }
static float dot(V a, V b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static float size(V a) { return root(dot(a, a)); }
static V unit(V a) { float s = size(a); return s > 1e-5f ? mul(a, 1/s) : vec(0, 0, 0); }
static V cross(V a, V b) { return vec(a.y*b.z - a.z*b.y, a.z*b.x - a.x*b.z, a.x*b.y - a.y*b.x); }
static V flat(V a) { a.y = 0; return unit(a); }
static float wave(float a) {                                   /* seno */
    float k = a * 0.15915494f; int n = (int)k; float s;
    if (k < n) n--;
    k -= n; s = 1;
    if (k > .5f) { k -= .5f; s = -1; }
    k = k * (.5f - k) * 16;
    return s * k * (.775f + .225f*k);
}
static float turn(float a) { return wave(a + 1.5707963f); }    /* cosseno */

static void keep(void *to, const void *from) { int i; for (i = 0; i < 0x2A; i++) ((volatile unsigned long long *)to)[i] = ((const unsigned long long *)from)[i]; }

/* o mesmo raio que o jogo usa para achar o chão: devolve o ponto e a direção da parede */
static int ray(Guest *c, u8 *m, u8 *b, V from, V to, V *hit, V *normal)
{
    unsigned long long save[0x2A]; u32 s = (c->esp - 0x200) & ~15u, r; int ok;
    keep(save, c);
    P(s) = from; F(s+12) = 1; P(s+16) = to; F(s+28) = 1;
    r = s - 0x18;
    I(r) = 0x1DF6DF; I(r+4) = I(0x2D45D4); I(r+8) = 0xA1; I(r+12) = 0; I(r+16) = 0; I(r+20) = s + 0x20;
    c->eax = s; c->ecx = s + 16; c->esp = r;
    ((Fn)(b + RAY))(c, m);
    ok = c->eax & 0xFF;
    if (ok) { *hit = P(s+0x20); *normal = unit(P(s+0x30)); }
    keep(c, save);
    return ok;
}

static void drop(Web *w, u8 *m)
{
    if (w->held && I(w->person + 0xC4) == 2) C(w->person + 0x3A3) = 1;
    w->held = 0; w->state = NONE; w->flight = 0;
}

/* o passo do jogo com a velocidade pedida; a colisão continua sendo a dele */
static void go(Guest *c, u8 *m, u8 *b, u32 ctl, V v, float dt)
{
    float s = size(v), top = least(23, .39f/dt), speed = F(ctl+0x20); V old = P(ctl+0x60);
    P(ctl+0x60) = unit(v); F(ctl+0x20) = least(s, top);
    ((Fn)(b + STEP))(c, m);
    P(ctl+0x60) = old; F(ctl+0x20) = speed;
}

void step(Guest *c, u8 *m, u8 *b)
{
    Web *w = (Web *)(b + WEB); short (*down)(int) = *(short (**)(int))(b + KEYS);
    u32 p = c->ecx, ctl = I(p+0x324); float dt = F(c->esp+4), L; V eye, look, ahead, wish, v, d; int z, sp, press, leap;

    if (I(p+0xC4) != 2) { ((Fn)(b + STEP))(c, m); return; }
    w->idle = 0;
    if (w->person != (int)p) { w->held = 0; drop(w, m); w->person = p; }
    if ((w->mode != PULL && w->mode != SWING) || I(p+0x384) || ctl != p + 0x4F0 || C(p+0x3A7) || !I(p+0xB4) || !(dt > 1e-4f) || dt > .2f) {
        if (w->state || w->flight || w->held) drop(w, m);
        ((Fn)(b + STEP))(c, m); return;
    }
    z = down('Z') < 0; press = z && !w->key; w->key = z;
    sp = down(' ') < 0; leap = sp && !w->space; w->space = sp;
    eye = P(p+0x100); look = P(p+0xF0); ahead = flat(look);
    wish = add(mul(ahead, F(ctl+0xF8)), flat(P(p+0xD0)), -F(ctl+0xF0));
    L = size(wish); if (L > 1) wish = mul(wish, 1/L);
    v = P(p+0x1B0); L = size(v); if (!(L < 60)) v = vec(0, 0, 0);
    w->clock += dt;

    if (press) {
        V hit, n;
        if (ray(c, m, b, eye, add(eye, look, 40), &hit, &n) && (L = size(add(hit, eye, -1))) > 1.5f) {
            if (w->held) { C(p+0x3A3) = 1; w->held = 0; w->flight = 1; w->air = 0; F(p+0x2E4) = most(-9, least(9, v.y)); }
            w->anchor = hit; w->normal = n; w->dist = L; w->state = SHOOTING; w->t = 0;
        }
    }
    if (w->state == SHOOTING) {
        w->t += dt * 110 / w->dist;
        if (!z) { w->state = FALLING; w->t = 0; }
        else if (w->t >= 1) {                                  /* grudou */
            V hit, n; float low = w->anchor.y - eye.y;
            w->state = ATTACHED; w->t = 0; w->held = 1; w->flight = 0;
            w->rope = w->dist = size(add(w->anchor, eye, -1));
            /* a corda encurta até o ponto mais baixo do balanço passar rente ao chão */
            if (ray(c, m, b, eye, vec(eye.x, eye.y - 60, eye.z), &hit, &n)) low = w->anchor.y - hit.y - 1.9f;
            w->goal = most(3, least(w->dist * .9f, low));
            if (w->mode == SWING) { L = dot(v, ahead); if (L < 5) v = add(v, ahead, 5 - L); }
        }
    } else if (w->state == FALLING) {
        w->t += dt * 1.8f; if (w->t >= 1) w->state = NONE;
    }

    if (w->state == ATTACHED) {
        d = add(add(w->anchor, w->normal, .7f), eye, -1); L = size(d);
        w->t = least(1, w->t + dt * 5);
        if (!z || leap) {                                      /* soltou: segue com o embalo */
            if (leap) {
                if (w->mode == SWING || L > 2) v.y += 5;
                else if (F(ctl+0xF8) > .5f || dot(ahead, w->normal) > 0) v = add(vec(0, 7.5f, 0), ahead, 3);   /* sobe na beirada */
                else v = add(vec(0, 6, 0), w->normal, 4);                                                     /* salta para longe */
            }
            w->state = FALLING; w->t = 0; w->held = 0; w->flight = 1; w->air = 0;
            C(p+0x3A3) = 1; F(p+0x2E4) = most(-9, least(9, v.y));
        } else {
            if (w->mode == PULL) {
                V want = mul(unit(d), least(20, L * 8)), more = add(want, v, -1); float s = size(more);
                v = L < .3f ? vec(0, 0, 0) : add(v, more, least(1, 70*dt / most(s, 1e-3f)));
            } else {
                V to; float s;
                v.y -= 12 * dt; v = add(v, wish, 9 * dt);
                if (w->rope > w->goal) w->rope = most(w->goal, w->rope - 9*dt);
                to = add(add(eye, v, dt), w->anchor, -1); s = size(to);
                if (s > w->rope) {
                    w->rope = most(w->rope, s - 12*dt);
                    v = mul(add(add(w->anchor, to, w->rope / s), eye, -1), 1/dt);
                }
                s = size(v); if (s > 22) v = mul(v, 22/s);
            }
            C(p+0x3A3) = 0; C(p+0x3A0) = 0; F(p+0x2E4) = 0;
            go(c, m, b, ctl, v, dt);
            return;
        }
    }
    if (w->flight) {
        w->air += dt;
        if (C(p+0x3A0) && w->air > .1f) w->flight = 0;
        else {
            v.y = 0;
            if (dot(v, wish) < 8) v = add(v, wish, 10 * dt);
            go(c, m, b, ctl, v, dt);
            return;
        }
    }
    ((Fn)(b + STEP))(c, m);
}

/* ---- desenho ---- */
typedef struct { V p; u32 pad; float u, v; u32 color, more; } Dot;      /* o ponto que o rastro das balas usa */
typedef struct { Guest *c; u8 *m, *b; u32 at, sp; int n; V eye; } Pen;

static void flush(Pen *q)
{
    Guest *c = q->c; u8 *m = q->m; u32 s = q->sp - 0x100;
    if (!q->n) return;
    c->ecx = 0x70; c->edx = 0x565290; c->esp = s; I(s) = 0x16B1BB;
    ((Fn)(q->b + SHADER))(c, m);
    s -= 0x20; I(s) = 0x16B1CC; I(s+4) = 8; I(s+8) = q->n; I(s+12) = q->at; I(s+16) = 0x20; c->esp = s;
    ((Fn)(q->b + DRAW))(c, m);
    q->n = 0;
}

static u32 paint(float a) { return ((u32)(255 * most(0, least(1, a))) << 24) | 0xE6EAF0; }

/* um fio: duas tiras viradas para a câmera, fortes no meio e apagadas na beira */
static void thread(Pen *q, V a, V b, float wide, float ka, float kb)
{
    V side = unit(cross(add(b, a, -1), add(a, q->eye, -1)));
    float wa = most(wide, size(add(a, q->eye, -1)) * .0016f), wb = most(wide, size(add(b, q->eye, -1)) * .0016f); int i;
    for (i = 0; i < 2; i++) {
        Dot *o = (Dot *)(q->m + q->at) + q->n; float s = i ? -1.f : 1.f;
        o[0].p = a; o[0].color = paint(ka);
        o[1].p = add(a, side, wa*s); o[1].color = paint(0);
        o[2].p = add(b, side, wb*s); o[2].color = paint(0);
        o[3].p = b; o[3].color = paint(kb);
        q->n += 4; if (q->n >= 128) flush(q);
    }
}

void draw(Guest *c, u8 *m, u8 *b)
{
    Web *w = (Web *)(b + WEB); unsigned long long save[0x2A]; Pen q; u32 p = w->person; int i, k;
    V from, to, along, one, two, last[3]; float reach, sag, loose, fade, dist, swirl;

    if (w->state == NONE || w->mode == OFF || w->idle > 30 || I(p+0xC4) != 2) return;
    w->idle++;
    keep(save, c);
    q.c = c; q.m = m; q.b = b; q.n = 0; q.sp = c->esp; q.at = c->esi + 0x13F0; q.eye = P(p+0x100);
    /* sem textura e com transparência comum: os fios são claros em qualquer fundo */
    c->eax = 0; c->esp = q.sp - 0x100; I(c->esp) = 0x16B1A5; ((Fn)(b + TEXTURE))(c, m);
    I(0x56E95C) = 0x303;
    if (!I(0x56F03C)) { u32 n = I(0x56EF20); I(0x56F1E0 + 4*n) = 0x3F; I(0x56EF20) = n + 1; I(0x56F03C) = 1; }

    from = add(add(add(q.eye, P(p+0xF0), .5f), P(p+0xD0), .24f), P(p+0xE0), -.24f);
    if (w->state == FALLING) from = w->hand; else w->hand = from;
    to = w->anchor; reach = w->state == SHOOTING ? w->t : 1; fade = w->state == FALLING ? 1 - w->t : 1;
    if (w->state == FALLING) from.y -= 5 * w->t * w->t;
    along = add(to, from, -1); dist = size(along);
    one = unit(cross(along, vec(0, 1, 0))); if (size(one) < .5f) one = vec(1, 0, 0);
    two = unit(cross(one, along));
    sag = w->state == FALLING ? .02f*dist + 2.5f*w->t*w->t : w->state == SHOOTING ? .03f*dist : .02f*dist*(1 - w->t);
    loose = w->state == SHOOTING ? .16f*(1 - w->t) : w->state == FALLING ? .10f*w->t : .05f*(1 - w->t);
    swirl = least(dist * 2.2f, 17);
    for (i = 0; i <= 28; i++) {
        float s = i / 28.f; s = s * root(s) * reach;
        for (k = 0; k < 3; k++) {
            float a = s*swirl + k*2.0943951f, r = .016f * least(1, .15f + s*dist*.4f) * least(1, .3f + (1 - s)*8);
            float shake = loose * least(1, s*6) * (w->state == ATTACHED ? least(1, (1 - s)*6) : 1);
            V at = add(from, along, s);
            at = add(at, one, turn(a)*r + shake * wave(s*22 - w->clock*34));
            at = add(at, two, wave(a)*r + shake * turn(s*17 - w->clock*29));
            at.y -= sag * 4 * s * (1 - s);
            if (i) thread(&q, last[k], at, .0045f, fade*.95f, fade*.95f);
            last[k] = at;
        }
    }
    if (w->state != SHOOTING) {                                /* a marca grudada na parede */
        V n = w->normal, mid = add(to, n, .03f), rim[8]; float grow = w->state == ATTACHED ? least(1, .3f + w->t) : 1;
        one = unit(cross(n, n.y > .7f || n.y < -.7f ? vec(1, 0, 0) : vec(0, 1, 0))); two = cross(one, n);
        for (k = 0; k < 8; k++) {
            float a = k*.7853982f + .3f*wave(k*2.3f), r = grow * (.34f + .10f*wave(k*4.1f + 1));
            rim[k] = add(mul(one, turn(a)*r), two, wave(a)*r);
            thread(&q, mid, add(mid, rim[k], 1), .006f, fade*.95f, fade*.7f);
        }
        for (i = 0; i < 3; i++) for (k = 0; k < 8; k++) {
            float r = .3f + .27f*i; V x = add(mid, rim[k], r), y = add(mid, rim[(k+1) & 7], r), z = add(mid, add(rim[k], rim[(k+1) & 7], 1), r*.42f);
            thread(&q, x, z, .004f, fade*.8f, fade*.8f); thread(&q, z, y, .004f, fade*.8f, fade*.8f);
        }
    }
    flush(&q);
    keep(c, save);
}
