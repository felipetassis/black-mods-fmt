/* GORE: sangue nos inimigos atingidos e, em FULL, membros arrancados.
   build_web.py compila este arquivo em gore.bin, e menu_mods.py põe o resultado dentro do BLACK.exe.
   Arrancar um membro é só desenho: os ossos dele são encolhidos até a junta quando o corpo é desenhado, e o
   corpo é desenhado outra vez, na posição do pedaço que voa, com todos os outros ossos encolhidos. */
#pragma optimize("s", on)                                   /* código menor, sem repetir laços */
#include "guest.h"

void *memcpy(void *, const void *, unsigned long long);        /* o compilador chama para copiar matrizes */
#pragma function(memcpy)
void *memcpy(void *to, const void *from, unsigned long long n) { unsigned long long i; for (i = 0; i < n; i++) ((volatile u8 *)to)[i] = ((const u8 *)from)[i]; return to; }

void *memset(void *, int, unsigned long long);                 /* e esta para limpar */
#pragma function(memset)
void *memset(void *to, int v, unsigned long long n) { unsigned long long i; for (i = 0; i < n; i++) ((volatile u8 *)to)[i] = (u8)v; return to; }

enum { OFF, BLOOD, FULL };
enum { BONES = 25, JOINTS = 9, GHOSTS = 100, BODIES = 64 + GHOSTS, PIECES = 80, DROPS = 1100, SMALL = 128, STAINS = 224, PUFFS = 40, PRINTS = 120, SPOTS = 28, PAINTED = 6, TEXELS = 512*512 };
typedef struct { float a[16]; } M;                             /* linhas: três eixos e a posição */
typedef struct { V p, v; float r, life, floor; } Drop;
typedef struct { V p, n, way; float r, wait, age, slow, more; int seed; } Stain;
typedef struct { V p, v; float r, age; } Puff;
typedef struct {
    u32 person; int cut, seen, wet;
    float left[JOINTS];                                        /* por quanto tempo cada corte ainda esguicha */
    V joint[JOINTS], out[JOINTS], bone[BONES];
    float dead;                                                /* tempo desde a morte; negativo depois da poça */
    int shots, trunk;                                          /* tiros levados já caído no chão, e quantos no tronco */
    int pools, hit; float shake; V push;                       /* cortes que já têm poça; osso que balança com o tiro, quanto falta e para onde */
    V foot[2]; float soak[2]; int down, trod;                  /* pés de quem está vivo: onde estavam, sangue na sola, quais estão no chão */
} Body;
typedef struct {
    u32 person; int joint, bones, ready, rest, pool;
    M pose[BONES], world, turn; V mid, pos, vel, axis, along; float spin, trail;
} Piece;
typedef struct { V p, n, way; float wet, age; int seed; } Print;                /* pegada */
typedef struct { float x, y, r, age, life; int seed; } Spot;                    /* pingo na tela, medido a partir do centro dela */
typedef struct {                                               /* textura da arma ou da manga, pintada na memória do jogo */
    u32 at, id[3]; int w, h, on, next; float level;
    u8 clean[TEXELS], now[TEXELS], blood[TEXELS], used[TEXELS/16];              /* original, a que está no jogo, sangue por ponto e blocos com sangue */
} Skin;
typedef struct {
    float clock, dt; int frame, drops, stains, puffs, pieces; u32 seed;
    Body body[BODIES]; Piece piece[PIECES]; Drop drop[DROPS]; Stain stain[STAINS]; Puff puff[PUFFS]; M old[BONES]; int big;
    Print print[PRINTS]; Spot spot[SPOTS]; int prints, spots, side; V was; float odo, soak;         /* passos do jogador */
    float splash, since; u32 look; struct { u32 at, sum; } ghost[GHOSTS]; int queued[3], busy; float shown; Skin skin[PAINTED];         /* respingo pedido neste quadro; tempo desde o último; onde está a busca de texturas */
} State;
typedef struct { int mode, stay; State *s; int friendly, let; float lost[3]; int used; } Gore;       /* opções GORE, BODIES e FRIENDLY FIRE; let = este golpe vale contra a equipe */

#define GORE 0xDF3CD0
#define ALLOC 0xD60B48
#define HURT 0x7EA340
#define BLAST 0x7CFB60
#define PUNCH 0x7D01F0
#define SQUAD 0x2D1988
#define PEOPLE 0x2D1980
#define BOOM 0x7D2A90
#define GAME 0x2D45D4
#define RELEASE 0x7A1E90
#define ENQUEUE 0x5E8530
#define PERSON 0x777BF0
#define QUEUE 0x2D67F4
#define NEAR .30f                                              /* a que distância dos olhos fica o sangue da tela */

/* o osso de que cada osso depende, igual em todas as pessoas do jogo, e os ossos onde se corta */
static const signed char parent[BONES] = {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 6, 11, 12, 13, 6, 15, 2, 17, 18, 19, 2, 21, 22, 23};
static const u8 name[JOINTS] = {0x0C, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34};   /* pescoço, ombro, cotovelo, ombro, cotovelo, coxa, joelho, coxa, joelho */
static const float wide[JOINTS] = {.062f, .068f, .046f, .068f, .046f, .088f, .060f, .088f, .060f};

static float chance(State *s) { s->seed = s->seed * 1664525 + 1013904223; return (s->seed >> 8) * (1/16777216.f); }
static float swing(State *s) { return chance(s) * 2 - 1; }
static V any(State *s) { float x = swing(s), y = swing(s), z = swing(s); return vec(x, y, z); }
static V row(const float *a) { return vec(a[0], a[1], a[2]); }
static void set(float *a, V v) { a[0] = v.x; a[1] = v.y; a[2] = v.z; }
static V rotate(const M *w, V v) { return add(add(mul(row(w->a), v.x), row(w->a+4), v.y), row(w->a+8), v.z); }
static V place(const M *w, V v) { return add(rotate(w, v), row(w->a+12), 1); }
/* quem sangra e perde membros: os inimigos e, com FRIENDLY FIRE, também os aliados */
static int enemy(u8 *b, u8 *m, u32 p) { return I(p+0xC4) == 1 && (I(p+0x39C) == 1 || (!I(p+0x39C) && ((Gore *)(b + GORE))->friendly == 1)); }
static int living(u8 *m, u32 p) { return !I(p+0x384) && F(p+0x2F0) > 0; }

static State *state(u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE);
    if (!g->s) {
        g->s = (*(State *(**)(void *, unsigned long long, u32, u32))(b + ALLOC))(0, sizeof(State), 0x3000, 4);
        if (g->s) { g->s->seed = 0x5EED; g->s->shown = -1; g->s->clock = F(I(GAME)+0x20); }
    }
    return g->s;
}

static void forget(State *s, u32 p) { int i; for (i = 0; i < PIECES; i++) if (s->piece[i].person == p) s->piece[i].person = 0; }

/* ---- BODIES: os corpos que ficam ----
   Quando o jogo solta um morto para reaproveitar a vaga, o mod copia antes tudo o que o desenho dele usa: a ficha,
   a roupa, a pose e as peças presas (capacete, óculos). A cópia fica numa faixa de endereços do Xbox que o jogo não
   usa, e a própria rotina do jogo a desenha. Para o resto de gore.c ela é um morto como outro qualquer. */
enum { GHOST = 0xA0000000, ROOM = 0x3000, SKELETON = 0x400, RIG = 0x500, SHAPE = 0x580, MAP = 0x600, CLOTH = 0x800, TINT = 0xC00, PARTS = 0x1000, PLACES = 0x1200, POSE = 0x1800, SKINS = 256 };
#define WAITING 0xA0200000u       /* a fila das peles, maior */

static int inside(u32 a) { return a - 0x80000000 < 0x3FFF000 && !(a & 3); }
static void copy(u8 *m, u32 to, u32 from, int bytes) { int i; for (i = 0; i < bytes; i += 4) I(to+i) = I(from+i); }

/* soma do modelo da pessoa: se mudar, o jogo trocou de fase e o corpo não pode mais ser desenhado */
static u32 model_sum(u8 *m, u32 ids)
{
    u32 mesh, sum = 1, list; int i, n;
    if (!inside(ids) || !inside(mesh = I(ids))) return 0;
    for (i = 0; i < 0x70; i += 4) sum = sum*31 + I(mesh+i);
    n = (int)I(mesh+0x24); list = I(mesh+0x1C);
    if (n < 1 || n > 16 || !inside(list) || !inside(I(mesh+0x20)) || !inside(I(mesh+0x54)) || C(mesh+0x5C) < BONES || C(mesh+0x5C) > 60) return 0;
    for (i = 0; i < n*0x1C; i += 4) sum = sum*31 + I(list+i);
    return sum ? sum : 1;
}

static void vanish(State *s, int k)
{
    int i; u32 at = s->ghost[k].at;
    if (!at) return;
    s->ghost[k].at = 0; forget(s, at);
    for (i = 0; i < BODIES; i++) if (s->body[i].person == at) s->body[i].person = 0;
}

static void embalm(State *s, u8 *m, u8 *b, u32 p)
{
    u32 ids = I(p+0x320), sk = I(p+0x328), rig, shape, pose, map, mesh, list, g, sum; int i, k = -1, n, most_ = 0; float far = -1; V eye = P(I(GAME)+0x130);
    if (!(sum = model_sum(m, ids)) || !inside(sk) || !inside(rig = I(sk+0x54)) || !inside(shape = I(sk+0x50)) || !inside(pose = I(rig+0x50)) || !inside(map = I(shape+0x34)) || !inside(I(p+0x34C)) || !inside(I(p+0x350))) return;
    mesh = I(ids); n = C(mesh+0x5C); list = I(mesh+0x20);
    for (i = 0; i < n; i++) { int j = (int)I(map+4*i); if (j > 95 || j < -1) return; if (j > most_) most_ = j; }
    for (i = 0; i < (int)I(mesh+0x24); i++) if (*(short *)&C(list+6*i) < 0 || *(short *)&C(list+6*i) > 0x3C0 || *(short *)&C(list+6*i+2) < 0 || *(short *)&C(list+6*i+2) > 0x3A0) return;
    /* sem vaga, sai o corpo mais longe do jogador */
    for (i = 0; i < GHOSTS && (k < 0 || s->ghost[k].at); i++) {
        float d = s->ghost[i].at ? size(add(P(s->ghost[i].at+0xA0), eye, -1)) : 1e9f;
        if (d > far) { far = d; k = i; }
    }
    vanish(s, k); g = GHOST + k*ROOM;
    if (!(*(void *(**)(void *, unsigned long long, u32, u32))(b + ALLOC))(m + g, ROOM, 0x1000, 4)) return;
    copy(m, g, p, 0x3C0); copy(m, g+MAP, map, 4*n); copy(m, g+CLOTH, I(p+0x34C), 0x400); copy(m, g+TINT, I(p+0x350), 0x400); copy(m, g+POSE, pose, 64*(most_+1));
    I(g+SKELETON+0x50) = g+SHAPE; I(g+SKELETON+0x54) = g+RIG; I(g+RIG+0x50) = g+POSE; I(g+SHAPE+0x34) = g+MAP;
    I(g+8) = I(g+0xC) = I(g+0x29C) = I(g+0x324) = I(g+0x340) = I(g+0x348) = 0;
    I(g+0x328) = g+SKELETON; I(g+0x34C) = g+CLOTH; I(g+0x350) = g+TINT;
    for (i = 0; i < 8; i++) {
        u32 part = I(p+0x258+4*i), at;
        I(g+0x258+4*i) = 0;
        if (!inside(part) || !inside(at = I(part+8)) || C(part+0x19) > 3) continue;
        copy(m, g+PARTS+0x40*i, part, 0x20); copy(m, g+PLACES+0x80*i, at, 0x80);
        I(g+PARTS+0x40*i) = g; I(g+PARTS+0x40*i+4) = 0; I(g+PARTS+0x40*i+8) = g+PLACES+0x80*i; I(g+0x258+4*i) = g+PARTS+0x40*i;
    }
    s->ghost[k].at = g; s->ghost[k].sum = sum;
    /* os cortes, o sangue e os pedaços passam a ser da cópia */
    for (i = 0; i < BODIES; i++) if (s->body[i].person == p) s->body[i].person = g;
    for (i = 0; i < PIECES; i++) if (s->piece[i].person == p) s->piece[i].person = g;
}

/* o jogo vai soltar esta pessoa */
void release(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); u32 p = c->ecx; State *s;
    if (g->stay == 1 && inside(p) && I(p) - 0x28C000 < 0x1000 && enemy(b, m, p) && I(p+0x384) == 2 && I(GAME) && (s = state(m, b))) embalm(s, m, b, p);
    ((Fn)(b + RELEASE))(c, m);
}

/* A fila das peles só comporta 32 pessoas. Como o port já faz com outras filas, ela passa para um lugar maior. */
static int roomy(u8 *m, u8 *b, u32 q)
{
    int n = (int)I(q+8);
    if (I(q) == WAITING) return 1;
    if (!I(q) || !I(q+4) || n < 0 || n > (int)I(q+0xC) || I(q+0xC) >= SKINS) return 0;
    if (!(*(void *(**)(void *, unsigned long long, u32, u32))(b + ALLOC))(m + WAITING, 0x2000, 0x1000, 4)) return 0;
    copy(m, WAITING, I(q), 20*n); copy(m, WAITING + 20*SKINS, I(q+4), 8*n);
    I(q) = WAITING; I(q+4) = WAITING + 20*SKINS; I(q+0xC) = SKINS;
    return 1;
}

/* O jogo põe na fila cada peça que vai desenhar. Quando a fila recomeça, os corpos guardados entram nela. */
void enqueue(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); State *s = g->s; u32 q = I(QUEUE) + 0xCA6C; int i, fresh = 0;
    if (s && g->stay == 1 && !s->busy && I(QUEUE) && I(GAME)) {
        for (i = 0; i < 3; i++) { if ((int)I(q+0x18*i+8) < s->queued[i]) fresh = 1; }
        if (s->shown != F(I(GAME)+0x20)) fresh = 1;
        if (fresh && roomy(m, b, q+0x18)) {
            unsigned long long save[0x2A]; V eye = P(I(GAME)+0x130), look = P(I(GAME)+0x120);
            keep(save, c); s->busy = 1; s->shown = F(I(GAME)+0x20);
            for (i = 0; i < GHOSTS; i++) if (s->ghost[i].at) {
                u32 at = s->ghost[i].at; V d = add(P(at+0xA0), eye, -1); float far = size(d);
                if (far > 150 || (far > 4 && dot(d, look) < .25f*far) || (int)I(q+0x18+8) + 48 > SKINS) continue;
                if (model_sum(m, I(at+0x320)) != s->ghost[i].sum) { vanish(s, i); continue; }
                c->ecx = at; c->esp = (((u32 *)save)[4] - 0x400) & ~15u; I(c->esp) = 0x1C6180; I(c->esp+4) = 1;
                ((Fn)(b + PERSON))(c, m);
                keep(c, save);
            }
            s->busy = 0;
        }
        for (i = 0; i < 3; i++) s->queued[i] = (int)I(q+0x18*i+8);
    }
    ((Fn)(b + ENQUEUE))(c, m);
}

/* a ficha da pessoa; sem vaga, sai quem está há mais tempo sem aparecer */
static Body *find(State *s, u32 p)
{
    Body *o = 0; int i;
    for (i = 0; i < BODIES; i++) if (s->body[i].person == p) return &s->body[i];
    for (i = 0; i < BODIES && !(o && !o->person); i++) if (!o || !s->body[i].person || s->body[i].seen < o->seen) o = &s->body[i];
    if (o->person) forget(s, o->person);
    for (i = 0; i < (int)(sizeof(Body)/4); i++) ((volatile int *)o)[i] = 0;
    o->person = p;
    return o;
}

/* cotovelo ou joelho de um membro que já saiu inteiro */
static int gone(Body *o, int k) { return k && !(k & 1) && (o->cut >> (k-1) & 1); }

static void spill(State *s, V p, V v, float r, float floor)
{
    Drop *d = &s->drop[s->drops++ % DROPS];
    d->p = p; d->v = v; d->r = r; d->life = 1.6f; d->floor = floor;
}

static void stain(State *s, V p, V n, V way, float r, float wait, float slow)
{
    Stain *t; int i;
    if (r >= .045f && slow <= 1) for (i = SMALL; i < STAINS; i++) {            /* marca quase em cima de outra: a primeira cresce */
        t = &s->stain[i];
        if (t->r > 0 && t->slow <= 1 && dot(t->n, n) > .9f && size(add(t->p, p, -1)) < .5f*t->r + .04f) { t->more = most(t->more, least(.24f - t->r, r*.25f)); return; }
    }
    t = &s->stain[r < .045f ? s->stains % SMALL : SMALL + s->big++ % (STAINS - SMALL)];      /* os pingos não apagam as manchas grandes */
    s->stains++; t->more = 0;
    t->p = add(p, n, .012f + .012f*chance(s)); t->n = n; t->way = way; t->r = r; t->wait = wait; t->age = 0; t->slow = slow; t->seed = s->seed >> 8;
}

/* poça no chão embaixo de p; perto de outra, faz aquela crescer */
static void puddle(State *s, Guest *c, u8 *m, u8 *b, V p, float r, float slow)
{
    V hit, n; int i;
    if (!ray(c, m, b, vec(p.x, p.y + .3f, p.z), vec(p.x, p.y - 2.5f, p.z), &hit, &n) || n.y < .6f) return;
    for (i = SMALL; i < STAINS; i++) {
        Stain *t = &s->stain[i];
        if (t->r > 0 && t->slow > 1 && size(add(t->p, hit, -1)) < .35f) { t->more = least(.95f - t->r, t->more + r*.22f); return; }
    }
    stain(s, hit, n, vec(0, 0, 0), r, 0, slow);
}

/* sangue saindo de um ponto: jato para onde a bala ia, respingo de volta, névoa e marcas na parede e no chão */
static void burst(State *s, Guest *c, u8 *m, u8 *b, V p, V dir, float force)
{
    V hit, n; float low = p.y - 3; int i, k = (int)(46*force);
    if (ray(c, m, b, add(p, dir, -.15f), vec(p.x, p.y - 4, p.z), &hit, &n)) low = hit.y;
    for (i = 0; i < k; i++) {
        float back = i % 4 ? 1.f : -.45f, fast = 1.5f + 6*chance(s)*chance(s);
        V v = add(mul(dir, back*fast), any(s), .28f*fast + .5f); v.y += .4f + 1.4f*chance(s);
        spill(s, add(p, any(s), .03f), v, .0045f + .010f*chance(s)*chance(s), low);
    }
    for (i = 0; i < 2; i++) {
        Puff *f = &s->puff[s->puffs++ % PUFFS];
        f->p = p; f->v = add(mul(dir, i ? 1.9f : -.6f), any(s), .25f); f->r = (.10f + .07f*chance(s)) * least(1.3f, .6f + .4f*force); f->age = 0;
    }
    k = force > .9f ? 5 : 1;
    for (i = 0; i < k; i++) {
        V to = unit(add(dir, any(s), .30f)); to.y -= .12f*i;
        if (ray(c, m, b, p, add(p, to, 5), &hit, &n)) {
            float far = size(add(hit, p, -1));
            stain(s, hit, n, to, (.055f + .12f*chance(s)) * (1.25f - far*.12f), far / 11, .08f);
        }
    }
}

static int under(int bone, int joint) { while (bone >= 0 && bone != joint) bone = parent[bone]; return bone == joint; }

/* sangue que um pé pegaria pisando em p, de 0 a 1: muito na poça fresca, pouco na mancha ou no que já secou */
static float puddled(State *s, V p)
{
    float best = 0; int i;
    for (i = SMALL; i < STAINS; i++) {
        Stain *t = &s->stain[i]; V d = add(p, t->p, -1); float r, k;
        if (t->r < .08f || t->wait > 0 || t->n.y < .6f || d.y > .35f || d.y < -.35f) continue;
        r = t->r * root(least(1, .08f + t->age / t->slow)) * (t->slow > 1 ? .9f : .6f); k = (t->slow > 1 ? 1 : .5f) * (1 - .75f*least(1, t->age * .012f));
        if (d.x*d.x + d.z*d.z < r*r && k > best) best = k;
    }
    return best;
}

static void footprint(State *s, Guest *c, u8 *m, u8 *b, V p, V way, float wet)
{
    V hit, n; Print *q;
    if (!ray(c, m, b, vec(p.x, p.y + .4f, p.z), vec(p.x, p.y - .35f, p.z), &hit, &n) || n.y < .6f) return;      /* no ar não marca */
    q = &s->print[s->prints++ % PRINTS];
    q->p = add(hit, n, .013f + .006f*chance(s)); q->n = n; q->way = unit(add(way, n, -dot(way, n))); q->wet = wet; q->age = 0; q->seed = s->seed >> 8;
}

/* um pé do inimigo pisou quando para de andar; levanta quando volta a correr */
static void walk(State *s, Guest *c, u8 *m, u8 *b, Body *o, float dt)
{
    int f;
    if (o->seen < s->frame - 1) { o->trod = 0; return; }       /* não foi desenhado: os ossos são velhos */
    for (f = 0; f < 2; f++) {
        V ankle = o->bone[19 + 4*f], toe = o->bone[20 + 4*f], at = add(mul(ankle, .5f), toe, .5f), d = add(at, o->foot[f], -1); float fast, k;
        o->foot[f] = at; if (!o->trod) continue;
        d.y = 0; fast = size(d) / dt;
        if (o->down >> f & 1) {
            if (fast > 1) { o->down &= ~(1 << f); o->soak[f] = most(o->soak[f], puddled(s, at)); }
        } else if (fast < .5f) {
            o->down |= 1 << f; k = puddled(s, at);
            if (k > 0) o->soak[f] = most(o->soak[f], k);
            else if (o->soak[f] > .12f) { footprint(s, c, m, b, at, flat(add(toe, ankle, -1)), o->soak[f]); o->soak[f] *= .80f; }
        }
    }
    o->trod = 1;
}

/* o jogador não tem pernas: um passo a cada 72 cm andados */
static void stride(State *s, Guest *c, u8 *m, u8 *b)
{
    V p = P(I(GAME)+0xD0), d = add(p, s->was, -1); float far, k;
    d.y = 0; far = size(d); s->was = p;
    if (!(far < 1.5f)) { s->odo = s->soak = 0; return; }       /* mudou de lugar de uma vez */
    k = puddled(s, p); s->soak = most(s->soak, k); s->odo += far;
    if (s->odo < .72f || far < 1e-4f) return;
    s->odo = 0; s->side ^= 1; d = unit(d);
    if (k > 0 || s->soak < .12f) return;
    footprint(s, c, m, b, add(p, vec(-d.z, 0, d.x), s->side ? .11f : -.11f), d, s->soak); s->soak *= .84f;
}

/* sangue que saiu em "at" respinga no jogador, se for perto e na frente dele */
static void splash(State *s, u8 *m, V at, float force)
{
    V d = add(at, P(I(GAME)+0x130), -1); float far = size(d);
    if (far < 3.2f && dot(d, P(I(GAME)+0x120)) > -.2f*far) s->splash = most(s->splash, force * least(1, 1.35f - far*.36f));
}

static float lobe(float a, int seed);

/* A textura guarda blocos de 4x4 pontos: 8 bytes de brilho do metal, duas cores e a mistura delas em cada ponto.
   Refaz o bloco com o sangue por cima; com "level" menor, as manchas encolhem até sumir. */
static void bleed(Skin *q, u8 *m, int block)
{
    int at = block*16, bx = block % (q->w/4) * 4, by = block / (q->w/4) * 4, i, k, best = 0; const u8 *from = q->clean + at; u8 out[16], *to = m + q->at + 0x80 + at;
    float p[4][3], v[16][3], mean[3], axis[3], far = -1, low = 1e9f, high = -1e9f, sum = 0; int a = 0, z = 0; u32 bits = 0, pair[2];
    for (i = 0; i < 16; i++) out[i] = from[i];
    for (k = 0; k < 2; k++) { u32 e = from[8+2*k] | from[9+2*k] << 8; p[k][0] = (e >> 11) * 8.226f; p[k][1] = (e >> 5 & 63) * 4.048f; p[k][2] = (e & 31) * 8.226f; }
    for (k = 0; k < 3; k++) { p[2][k] = (2*p[0][k] + p[1][k]) / 3; p[3][k] = (p[0][k] + 2*p[1][k]) / 3; mean[k] = 0; }
    for (i = 0; i < 16; i++) {
        const float *old = p[from[12 + i/4] >> 2*(i & 3) & 3]; float w = most(0, least(.94f, (q->blood[(by + i/4)*q->w + bx + (i & 3)] * (1/255.f) - 1 + q->level) * 3)), shade = .55f + (old[0] + 2*old[1] + old[2]) * .0009f;
        v[i][0] = old[0] + (112*shade - old[0])*w; v[i][1] = old[1] + (5*shade - old[1])*w; v[i][2] = old[2] + (6*shade - old[2])*w; sum += w;
        for (k = 0; k < 3; k++) mean[k] += v[i][k] / 16;
    }
    if (sum > .01f) {
        for (i = 0; i < 16; i++) { float d = 0; for (k = 0; k < 3; k++) d += (v[i][k] - mean[k]) * (v[i][k] - mean[k]); if (d > far) { far = d; best = i; } }
        for (k = 0; k < 3; k++) axis[k] = v[best][k] - mean[k];
        for (i = 0; i < 16; i++) { float d = v[i][0]*axis[0] + v[i][1]*axis[1] + v[i][2]*axis[2]; if (d > high) { high = d; a = i; } if (d < low) { low = d; z = i; } }
        for (k = 0; k < 2; k++) { float *e = v[k ? z : a]; pair[k] = (u32)least(31, e[0]/8.226f + .5f) << 11 | (u32)least(63, e[1]/4.048f + .5f) << 5 | (u32)least(31, e[2]/8.226f + .5f); out[8+2*k] = (u8)pair[k]; out[9+2*k] = (u8)(pair[k] >> 8); }
        for (i = 0; i < 16; i++) { float d = v[i][0]*axis[0] + v[i][1]*axis[1] + v[i][2]*axis[2]; int n = high - low > 1e-3f ? (int)((high - d) / (high - low) * 3 + .5f) : 0; bits |= (u32)(n == 0 ? 0 : n == 1 ? 2 : n == 2 ? 3 : 1) << 2*i; }
        for (k = 0; k < 4; k++) out[12+k] = (u8)(bits >> 8*k);
        sum = 1 - .035f*sum;                                   /* sangue brilha menos do que o metal */
        out[0] = (u8)(from[0]*sum); out[1] = (u8)(from[1]*sum);
        if (from[0] > from[1] && out[0] <= out[1]) { if (out[1] == 255) out[1] = 254; out[0] = out[1] + 1; }
    }
    for (i = 0; i < 16; i++) to[i] = q->now[at+i] = out[i];
}

/* é a mesma textura, e o bloco ainda é o que foi escrito nele? se o jogo carregou outra coisa ali, não se mexe mais */
static int ours(Skin *q, u8 *m, int block)
{
    int i; u8 *to = m + q->at + 0x80 + block*16;
    if (I(q->at) != 0x40001 || I(q->at+0x34) != 0xF || I(q->at+0x44) != q->id[0] || I(q->at+0x48) != q->id[1] || I(q->at+0x4C) != q->id[2]) return 0;
    for (i = 0; i < 16; i++) if (to[i] != q->now[block*16+i]) return 0;
    return 1;
}

/* passa por "count" blocos com sangue; no fim da limpeza, volta tudo ao original */
static void renew(Skin *q, u8 *m, int count)
{
    int n = q->w * q->h / 16, i, left = 0;
    for (i = 0; i < n && count > 0; i++) {
        int k = q->next = (q->next + 1) % n;
        if (!q->used[k]) continue;
        if (!ours(q, m, k)) { q->on = 0; q->at = 0; return; }
        bleed(q, m, k); count--;
        if (q->level <= 0) q->used[k] = 0;
    }
    if (q->level > 0) return;
    for (i = 0; i < n; i++) left |= q->used[i];
    if (!left) q->on = 0;
}

static void smear(State *s, Skin *q, u8 *m, float force)
{
    int n = q->w * q->h, i, x, y, drops = (int)((9 + 34*force) * n / 65536) + 3; float unit_ = (q->w + q->h) / 512.f;
    if (!q->on) {
        for (i = 0; i < n; i++) { q->clean[i] = q->now[i] = m[q->at + 0x80 + i]; q->blood[i] = 0; }
        for (i = 0; i < n/16; i++) q->used[i] = 0;
        q->on = 1;
    } else for (i = 0; i < n; i++) q->blood[i] = (u8)most(0, q->blood[i] - 255*(1 - q->level));              /* o que já tinha encolhido fica como está */
    q->level = 1;
    for (i = y = 0; i < n; i++) y += q->blood[i] > 0;
    drops = (int)(drops * most(0, 1 - 3.3f*y/n));      /* arma já suja recebe menos: nunca fica toda vermelha */
    for (i = 0; i < drops; i++) {
        float u = chance(s), r = (1.1f + (i < 2 + 3*force ? 6 + 9*u : 5.5f*u*u*u)) * unit_, cx = chance(s)*q->w, cy = chance(s)*q->h, longer = 1 + .9f*chance(s), lean = 6.2831853f*chance(s), kx = turn(lean), ky = wave(lean); int reach_ = (int)(r*longer*1.6f) + 2, seed = s->seed >> 8;
        for (y = -reach_; y <= reach_; y++) for (x = -reach_; x <= reach_; x++) {
            float e = (x*kx + y*ky) / longer, f = y*kx - x*ky, d = root(e*e + f*f) / r, k; int px = ((int)cx + x) & (q->w - 1), py = ((int)cy + y) & (q->h - 1); u8 *to = &q->blood[py*q->w + px];
            if (d > 1.6f) continue;
            if (r > 4 && d > .3f) d /= 1 + .45f*lobe(d * 1.7f + (e > 0 ? 1.5707963f : 4.712389f) + f / (root(e*e + f*f) + .01f), seed);
            k = 255 * most(0, least(1, (1.15f - d) * 1.6f));
            if (k > *to) *to = (u8)k;
            if (k > 0) q->used[py/4*(q->w/4) + px/4] = 1;
        }
    }
    renew(q, m, n);
}

/* Procura aos poucos, na memória do jogo, as texturas da arma e da manga: uma volta por segundo. As cópias de
   longe, que os inimigos usam, têm outro formato e ficam de fora. */
static void search(State *s, u8 *m)
{
    int i, k, size_;
    for (i = 0; i < 8192; i++) {
        u32 at = 0x80000000 + s->look; Skin *q = 0;
        s->look = (s->look + 0x80) & 0x3FFFFFF;
        if (I(at) != 0x40001 || at > 0x83FFFE00 || I(at+0x34) != 0xF || I(at+0x44) != 0x5F316762 || I(at+4) != (at & 0x7FFFFFFF) + 0x80) continue;       /* "bg1_" */
        size_ = (int)(I(at+0x38) * I(at+0x3C));
        if (I(at+0x38) - 64 > 448 || I(at+0x3C) - 64 > 448 || I(at+0x38) & (I(at+0x38)-1) || I(at+0x3C) & (I(at+0x3C)-1) || at + 0x80 + size_ > 0x84000000) continue;
        for (k = 0; k < PAINTED; k++) if (s->skin[k].at == at && I(at+0x48) == s->skin[k].id[1] && I(at+0x4C) == s->skin[k].id[2]) break;
        if (k < PAINTED) continue;
        for (k = 0; k < PAINTED; k++) { Skin *z = &s->skin[k]; if (z->at == at || !z->at || (!z->on && I(z->at+0x44) != 0x5F316762)) { q = z; if (z->at == at) break; } }
        if (!q) for (k = 0; k < PAINTED && !q; k++) if (!s->skin[k].on) q = &s->skin[k];
        if (!q) continue;
        q->on = 0; q->next = 0; q->at = at; q->w = (int)I(at+0x38); q->h = (int)I(at+0x3C); for (k = 0; k < 3; k++) q->id[k] = I(at+0x44+4*k);
    }
}

/* respingo na tela, na arma e na manga; tudo vai limpando sozinho */
static void soil(State *s, u8 *m, float dt)
{
    int i, n;
    search(s, m); s->since += dt;
    for (i = 0; i < SPOTS; i++) if (s->spot[i].r > 0) {
        Spot *q = &s->spot[i]; q->age += dt;
        if (q->r > .028f && q->age > .35f) q->y -= dt * (q->r - .022f) * .9f * most(0, 1 - q->age*.22f);        /* as grandes escorrem devagar */
        if (q->age > q->life) q->r = 0;
    }
    if (s->splash > .08f) {
        float force = s->splash;
        s->since = 0;
        for (i = 0, n = 4 + (int)(14*force); i < n; i++) {     /* mais nas bordas, para não tampar a mira */
            Spot *q = &s->spot[s->spots++ % SPOTS]; float w = 6.2831853f*chance(s), out = .62f + .44f*root(chance(s)), u = chance(s);
            q->x = turn(w)*out*1.12f; q->y = wave(w)*out*.64f; q->r = (.006f + .050f*u*u*u*u) * (.7f + .5f*force); q->age = 0; q->life = 3 + 3.5f*chance(s); q->seed = s->seed >> 8;
        }
        for (i = 0; i < PAINTED; i++) { Skin *q = &s->skin[i]; if (q->at && (q->on ? ours(q, m, 0) : I(q->at) == 0x40001 && I(q->at+0x44) == q->id[0] && I(q->at+0x48) == q->id[1] && I(q->at+0x4C) == q->id[2])) smear(s, q, m, force); else { q->at = 0; q->on = 0; } }
    }
    s->splash = 0;
    for (i = 0; i < PAINTED; i++) if (s->skin[i].on) { s->skin[i].level = least(1, (38 - s->since) / 28); renew(&s->skin[i], m, 260); }
}

/* em qual das nove juntas cortar para arrancar a parte que começa no osso "at"; -1 é o tronco */
static int joint(u8 *m, Body *o, int at)
{
    u32 ids = I(o->person + 0x320); int k, cut = -1;
    for (k = 0; ids && k < JOINTS; k++) { int j = (int)I(ids + name[k]); if (j > 0 && j < BONES && under(at, j) && (cut < 0 || under(j, (int)I(ids + name[cut])))) cut = k; }
    return cut;
}

/* a junta da parte mais próxima do ponto */
static int nearest(u8 *m, Body *o, V p)
{
    float best = .32f; int i, at = -1;
    for (i = 1; i < BONES; i++) {
        V a = o->bone[parent[i]], d = add(o->bone[i], a, -1); float len = dot(d, d), t = len > 1e-6f ? dot(add(p, a, -1), d) / len : 0, far;
        t = most(0, least(i == 16 ? 2.2f : 1, t));             /* a cabeça passa do último osso */
        far = size(add(add(a, d, t), p, -1)); if (far < best) { best = far; at = parent[i]; }
    }
    return at < 0 ? -1 : joint(m, o, at);
}

static void sever(State *s, Guest *c, u8 *m, u8 *b, Body *o, int k, V dir, float force)
{
    u32 ids = I(o->person + 0x320); Piece *q; int i, j, bones = 0;
    if (k < 0 || !ids || (o->cut >> k & 1)) return;
    j = (int)I(ids + name[k]);
    if (j <= 0 || j >= BONES) return;
    for (i = 0; i < BONES; i++) if (under(i, j)) bones |= 1 << i;
    for (i = 0; i < JOINTS; i++) if (o->cut >> i & 1) {
        int n = (int)I(ids + name[i]);
        if (under(j, n)) return;                               /* a parte já saiu inteira */
        for (n = 0; n < BONES; n++) if (under(n, (int)I(ids + name[i]))) bones &= ~(1 << n);
    }
    o->cut |= 1 << k; o->left[k] = 5; if (k & 1) o->left[k+1] = 0;
    if (!o->wet) o->wet = 1;
    q = &s->piece[s->pieces++ % PIECES];
    q->person = o->person; q->joint = j; q->bones = bones; q->ready = 0; q->rest = 0; q->pool = 0; q->trail = 2.5f;
    q->vel = add(mul(dir, (2.2f + 1.8f*chance(s)) * force), any(s), .8f); q->vel.y += 1.8f + 1.6f*chance(s);
    q->axis = unit(any(s)); q->spin = 7 + 8*chance(s);
    burst(s, c, m, b, o->joint[k], unit(add(dir, o->out[k], .7f)), 1.4f);
}

/* ---- FRIENDLY FIRE ----
   O jogo ignora todo dano nos três companheiros de equipe (tipos 1Dh a 1Fh). Só pode morrer quem ele sabe repor: quem
   ocupa uma das três vagas da equipe, porque outro igual nasce quando a vaga é liberada (refill). Os que a missão cria fora das vagas e os que
   estão no meio de uma cena (+3B0h) são necessários para a história e continuam protegidos. */
static int mate(u8 *m, u32 p) { u32 ai = I(p+0x324); return I(p+0xC4) == 1 && !I(p+0x39C) && ai && I(ai+0x90) == 1 && I(ai+0xCA8) - 0x1D < 3; }
static int spare(u8 *m, u32 p)
{
    u32 q = I(SQUAD); int i, k;
    if (!q || C(p+0x3B0)) return 0;
    q += 0x22900; k = (signed char)C(q+0x54);
    if (k < 0 || k > 1) return 0;
    for (i = 0; i < 3; i++) if (I(q+0x74+4*i) == p) return C(q + (i + 4*k + 3)*48 + 0x24) == 1;
    return 0;
}
/* golpe do jogador: devolve 0 quando o jogo vai ignorá-lo. Os companheiros nascem com vida sem fim; aqui ela vira a de um soldado */
static int allow(Gore *g, u8 *m, u32 p, int mine)
{
    if (!mate(m, p)) return 1;
    if (g->friendly != 1 || !mine || I(p+0x384) || !spare(m, p)) return 0;
    if (F(p+0x2F0) > 100) F(p+0x2F0) = 100;
    g->let = g->used = 1;
    return 1;
}
/* O jogo tem duas listas de mortos, os que caem e os que já pararam, com 8 lugares cada. Cheia a lista, ele retira um,
   mas nunca um aliado: com 8 aliados mortos não acha ninguém e trava. Aliado morto passa a contar como inimigo morto */
static void bury(Gore *g, u8 *m)
{
    u32 all = I(PEOPLE), at; int i, k;
    if (!g->used || !all) return;
    for (k = 0; k < 2; k++) {
        at = all + 0x79C0 + 16*k;
        if (I(at+4) > 64 || !I(at+12)) continue;
        for (i = 0; i < (int)I(at+4); i++) { u32 p = I(I(at+12) + 4*i); if (p && I(p+0xC4) == 1 && I(p+0x384) && !I(p+0x39C)) I(p+0x39C) = 1; }
    }
}

/* O jogo não conta com a morte da equipe: a vaga continua no morto, que fica sem inteligência, e o jogo trava quando outro
   companheiro o consulta. Aqui a vaga é esvaziada na hora. O jogo cria um substituto em toda vaga vazia cujo registro
   tem 1 em +24h; o 2 o segura por 15 segundos, ou até 60 se o jogador estiver vendo o lugar onde ele nasce */
static void refill(Gore *g, u8 *m)
{
    u32 q = I(SQUAD), game = I(GAME); int i, k; float now;
    if (!q || !game) return;
    q += 0x22900; k = (signed char)C(q+0x54); now = F(game+0x20);
    if (k < 0 || k > 1) return;
    for (i = 0; i < 3; i++) {
        u32 at = q + 0x74 + 4*i, record = q + (i + 4*k + 3)*48, p = I(at);
        if (p && (I(p+0x384) || F(p+0x2F0) <= 0 || !mate(m, p))) {
            I(at) = 0;
            if (C(record+0x24) == 1) { C(record+0x24) = 2; g->lost[i] = now; }
        } else if (!p && C(record+0x24) == 2) {
            float ago = now - g->lost[i]; V to = add(P(record+0x10), P(game+0x130), -1);
            if (ago < 0 || ago >= 60 || (ago >= 15 && (dot(to, to) > 3600 || dot(to, P(game+0x120)) <= 0))) C(record+0x24) = 1;
        }
    }
}
static int player(u8 *m, u32 p) { return p && I(p+0xC4) == 2; }

/* coronhada: o jogo a ignora em qualquer aliado */
void punch(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); u32 p = c->ecx;
    if (mate(m, p)) allow(g, m, p, player(m, I(c->esp+0x10)));
    ((Fn)(b + PUNCH))(c, m);
    if (g->let) refill(g, m);
    g->let = 0;
}

/* tiro num personagem: o jogo faz o dano dele e o sangue vem depois */
void hurt(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); u32 p = c->ecx, at = I(c->esp+4), way = I(c->esp+8); State *s; Body *o; V hit, dir; int on;
    on = (g->mode == BLOOD || g->mode == FULL) && enemy(b, m, p) && at && way;
    if (!allow(g, m, p, player(m, I(c->esp+0x18)))) on = 0;
    if (on) { hit = P(at); dir = unit(P(way)); }
    ((Fn)(b + HURT))(c, m);
    if (g->let) refill(g, m);
    g->let = 0;
    if (!on || !(s = state(m, b))) return;
    o = find(s, p);
    /* chumbos do mesmo tiro dividem o sangue, para não encher a tela de uma vez */
    burst(s, c, m, b, hit, dir, o->wet == s->frame + 1 ? .3f : 1);
    o->wet = s->frame + 1; splash(s, m, hit, living(m, p) ? .30f : 1);
    if (g->mode == FULL && !living(m, p) && o->seen && size(add(o->bone[1], hit, -1)) < 4) sever(s, c, m, b, o, nearest(m, o, hit), dir, 1);
}

/* quanto do caminho a até b passa até chegar a menos de "wide" do osso c-d; 2 quando não chega.
   "at" é o ponto do osso e "miss" o erro da mira, de 0 a 1 */
static float reach(V a, V b, V c, V d, float wide, V *at, float *miss)
{
    V u = add(b, a, -1), v = add(d, c, -1), w = add(a, c, -1); float uu = dot(u, u), uv = dot(u, v), vv = dot(v, v), uw = dot(u, w), vw = dot(v, w), k = uu*vv - uv*uv, s, t;
    if (uu < 1e-8f) return 2;
    s = k > 1e-6f*uu ? (uv*vw - vv*uw) / k : 0; s = most(0, least(1, s));
    t = vv > 1e-8f ? most(0, least(1, (uv*s + vw) / vv)) : 0;
    s = most(0, least(1, (uv*t - uw) / uu));
    *at = add(c, v, t); w = add(add(a, u, s), *at, -1);
    if (dot(w, w) > wide*wide) return 2;
    *miss = size(w) / wide;
    return most(0, s - root((wide*wide - dot(w, w)) / uu));
}

/* O jogo deixa as balas atravessarem quem já parou no chão. Aqui cada bala do jogador é comparada com os ossos
   desses corpos: sai mais sangue a cada tiro, e o membro acertado é arrancado. */
static void corpse(Guest *c, u8 *m, u8 *b, V from, V to, u32 who)
{
    Gore *g = (Gore *)(b + GORE); State *s = g->s; V dir, hit = from, at; Body *o = 0; Piece *z = 0; float best = 1.5f, more, miss, k; int i, j, bone = 0, cut, again;
    if (!s || (g->mode != BLOOD && g->mode != FULL) || !who || I(who+0xC4) != 2) return;
    dir = unit(add(to, from, -1)); to = add(to, dir, .25f);    /* a bala entra um pouco no chão: o corpo está encostado nele */
    for (i = 0; i < BODIES; i++) {
        Body *q = &s->body[i]; float near_ = 1, first = 2, wide_; V p = from; int b_ = 0;
        if (!q->person || !q->seen || I(q->person+0x384) != 2 || !enemy(b, m, q->person) || size(add(q->bone[2], P(q->person+0xA0), -1)) > 4) continue;
        wide_ = .10f * least(1, size(add(q->bone[2], from, -1)) * .04f);       /* de longe o corpo é um alvo pequeno: folga maior */
        for (j = 2; j < BONES; j++) {
            V a = q->bone[parent[j]], e = q->bone[j];
            if (j == 16) e = add(e, unit(add(e, a, -1)), .14f);   /* a cabeça passa do último osso */
            k = reach(from, to, a, e, wide_ + (j < 7 ? .26f : j == 7 || j == 11 || j == 15 || j == 16 || j == 17 || j == 21 ? .21f : .18f), &at, &miss);
            if (k < 2 && miss < near_) { near_ = miss; first = k; p = at; b_ = j; }      /* vale o osso mais perto da mira */
        }
        if (first < best) { best = first; o = q; hit = p; bone = b_; }
    }
    for (i = 0; i < PIECES; i++) {                             /* pedaço no chão também leva tiro: pula e respinga */
        Piece *q = &s->piece[i];
        if (!q->person || !q->ready || q->rest < 1) continue;
        k = reach(from, to, add(q->pos, rotate(&q->turn, q->along), -.13f), add(q->pos, rotate(&q->turn, q->along), .13f), .16f, &at, &miss);
        if (k < best) { best = k; z = q; hit = at; }
    }
    if (z) {
        burst(s, c, m, b, hit, dir, .6f);
        z->vel = add(vec(dir.x*2.2f, 1.7f + chance(s), dir.z*2.2f), any(s), .5f); z->axis = unit(any(s)); z->spin = 9; z->rest = 0; z->trail = .5f;
        return;
    }
    if (!o) return;
    hit = add(hit, dir, -.07f); again = o->wet == s->frame + 1;
    o->wet = s->frame + 1; if (!again) o->shots++;
    more = least(2.4f, 1.4f + .12f*o->shots);
    burst(s, c, m, b, hit, dir, again ? .35f : more);
    if (again) return;
    splash(s, m, hit, .40f);
    burst(s, c, m, b, hit, unit(add(vec(0, 1, 0), dir, -.35f)), .7f);     /* esguicho para cima */
    puddle(s, c, m, b, hit, .24f + .08f*chance(s), 3);
    o->hit = parent[bone]; o->shake = 1; o->push = unit(vec(dir.x, .8f, dir.z));
    if (g->mode != FULL) return;
    cut = joint(m, o, parent[bone]);
    if (cut < 0 && ++o->trunk % 3 == 0) {                      /* três tiros no tronco soltam a parte inteira mais perto */
        float near_ = 9;
        for (i = 0; i < JOINTS; i++) { k = size(add(o->joint[i], hit, -1)); if (!(o->cut >> i & 1) && !gone(o, i) && k < near_) { near_ = k; cut = i; } }
    }
    sever(s, c, m, b, o, cut, dir, .8f);
}

/* O tiro do jogador é um projétil: ao nascer, e quando atravessa algo, ele procura a próxima parede. O argumento
   +14h é a ficha dele: o ponto da parede no começo e, em +70h, a bala, que aponta para a arma e ela para o dono. */
void shot(Guest *c, u8 *m, u8 *b)
{
    u32 out = I(c->esp+0x14), who = out ? I(out+0x70) : 0; V from = P(c->eax), to = P(c->ecx);
    if (who) who = I(who+4);
    if (who) who = I(who+0xF0);
    ((Fn)(b + RAY))(c, m);
    corpse(c, m, b, from, c->eax & 0xFF ? P(out) : to, who);
}

/* explosão: quem morre perto dela perde de dois a quatro pedaços */
void blast(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); u32 p = c->ecx, at = I(c->esp+0x10); State *s; Body *o; V from; int on, i, n;
    on = (g->mode == BLOOD || g->mode == FULL) && enemy(b, m, p) && living(m, p) && at;
    if (!allow(g, m, p, (I(c->esp+0x18) & ~1u) == 2)) on = 0;     /* 2 e 3: explosões causadas pelo jogador */
    if (on) from = P(at);
    ((Fn)(b + BLAST))(c, m);
    if (g->let) refill(g, m);
    g->let = 0;
    if (!on || living(m, p) || !(s = state(m, b))) return;
    o = find(s, p);
    {
        V mid = P(p+0xA0), dir = unit(add(add(mid, vec(0, .9f, 0), 1), from, -1));
        burst(s, c, m, b, vec(mid.x, mid.y + 1, mid.z), dir, 1.6f); splash(s, m, vec(mid.x, mid.y + 1, mid.z), 1);
        if (g->mode != FULL || !o->seen || size(add(o->bone[1], mid, -1)) > 4) return;
        n = 2 + (int)(3*chance(s));
        for (i = 0; i < 12 && n; i++) { int k = (int)(JOINTS*chance(s)), cut = o->cut; sever(s, c, m, b, o, k, dir, 1.6f); if (o->cut != cut) n--; }
    }
}

/* qualquer explosão: os corpos que já estavam no chão e os pedaços soltos também são atingidos */
void boom(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); State *s = g->s; u32 at = I(c->esp+8); float wide_ = least(5, ((float *)c)[0xF0/4] * .7f); V from; int i, n, tries;
    if (at) from = P(at);
    ((Fn)(b + BOOM))(c, m);
    if (!s || !at || (g->mode != BLOOD && g->mode != FULL) || !(wide_ > .3f)) return;
    for (i = 0; i < BODIES; i++) {
        Body *o = &s->body[i]; V mid, d, hit, w; float far;
        if (!o->person || !o->seen || I(o->person+0x384) != 2 || !enemy(b, m, o->person) || size(add(o->bone[2], P(o->person+0xA0), -1)) > 4) continue;
        mid = vec(o->bone[2].x, o->bone[2].y + .25f, o->bone[2].z); d = add(mid, from, -1); far = size(d);
        if (far > wide_ || (ray(c, m, b, vec(from.x, from.y + .35f, from.z), mid, &hit, &w) && size(add(hit, mid, -1)) > .5f)) continue;      /* longe ou atrás de uma parede */
        d = unit(add(d, vec(0, .6f, 0), 1));
        burst(s, c, m, b, mid, d, 1.6f); puddle(s, c, m, b, mid, .40f, 4); splash(s, m, mid, .8f);
        o->hit = 2; o->shake = 1; o->push = d;
        n = far < wide_*.5f ? 2 + (int)(2*chance(s)) : 1;
        for (tries = 0; g->mode == FULL && tries < 12 && n; tries++) { int cut = o->cut; sever(s, c, m, b, o, (int)(JOINTS*chance(s)), d, 1.6f); if (o->cut != cut) n--; }
    }
    for (i = 0; i < PIECES; i++) {
        Piece *q = &s->piece[i]; V d = add(q->pos, from, -1); float far = size(d);
        if (!q->person || !q->ready || q->rest < 1 || far > wide_) continue;
        q->vel = add(mul(unit(add(d, vec(0, .8f, 0), 1)), 6*(1 - .7f*far/wide_)), any(s), .8f); q->axis = unit(any(s)); q->spin = 12; q->rest = 0; q->trail = .8f;
    }
}

static void spinning(M *t, V axis, float a)                    /* gira t em volta do eixo */
{
    float k = turn(a), z = wave(a); int i;
    for (i = 0; i < 3; i++) {
        V v = row(t->a + 4*i);
        set(t->a + 4*i, add(add(mul(v, k), cross(axis, v), z), axis, dot(axis, v) * (1 - k)));
    }
    set(t->a, unit(row(t->a))); set(t->a+4, unit(row(t->a+4))); set(t->a+8, unit(row(t->a+8)));
}

static void fly(State *s, Guest *c, u8 *m, u8 *b, Piece *q, float dt)
{
    V hit, n, to; float fast;
    if (q->trail > 0) {
        q->trail -= dt;
        if (chance(s) < dt*45) spill(s, q->pos, add(mul(q->vel, .5f), any(s), .7f), .004f + .007f*chance(s), q->pos.y - 3);
    }
    if (q->rest > 40) { if (!q->pool) { q->pool = 1; puddle(s, c, m, b, q->pos, .10f + .08f*chance(s), 6); } return; }
    q->vel.y -= 9.8f*dt; to = add(q->pos, q->vel, dt); fast = size(q->vel);
    if (ray(c, m, b, q->pos, add(to, unit(q->vel), .07f), &hit, &n)) {
        float into = dot(q->vel, n);
        if (into > 0) { n = mul(n, -1); into = -into; }
        if (fast > 1.6f) stain(s, hit, n, q->vel, .05f + .06f*chance(s), 0, .1f);
        q->vel = mul(add(q->vel, n, -1.32f*into), .62f); q->spin *= .5f; to = add(hit, n, .075f);
        if (n.y > .6f) {
            V low = rotate(&q->turn, q->along); float tilt = low.y;
            if (fast < 1.4f) { q->vel = mul(q->vel, .5f); q->rest++; q->spin = 0; }
            /* deitar no chão em vez de parar em pé */
            if (tilt > .05f || tilt < -.05f) spinning(&q->turn, unit(cross(low, vec(0, 1, 0))), least(.25f, dt*7) * (tilt > 0 ? -1 : 1));
        }
    }
    q->pos = to;
    if (q->spin > .1f) spinning(&q->turn, q->axis, q->spin*dt);
}

/* um quadro de física; o jogo chama uma vez por pessoa, e só a primeira do quadro conta */
void tick(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); State *s = g->s; float now = F(I(GAME)+0x20), dt; int i, k;
    bury(g, m); refill(g, m);
    if (!s || now == s->clock) return;
    dt = now - s->clock; s->clock = now;
    if (dt < 0 || dt > 2 || g->stay != 1) for (i = 0; i < GHOSTS; i++) vanish(s, i);
    if (dt < 0 || dt > 2 || (g->mode != BLOOD && g->mode != FULL)) {       /* outra fase, ou desligado: tudo limpo */
        for (i = 0; i < BODIES; i++) s->body[i].person = 0;
        for (i = 0; i < PIECES; i++) s->piece[i].person = 0;
        for (i = 0; i < DROPS; i++) s->drop[i].life = 0;
        for (i = 0; i < STAINS; i++) s->stain[i].r = 0;
        for (i = 0; i < PUFFS; i++) s->puff[i].r = 0;
        for (i = 0; i < PRINTS; i++) s->print[i].wet = 0;
        for (i = 0; i < SPOTS; i++) s->spot[i].r = 0;
        for (i = 0; i < PAINTED; i++) if (s->skin[i].on) { s->skin[i].level = 0; renew(&s->skin[i], m, TEXELS); }
        s->splash = s->soak = s->odo = 0;
        return;
    }
    dt = least(dt, .05f); s->dt = dt; s->frame++;
    soil(s, m, dt); stride(s, c, m, b);
    for (i = 0; i < PRINTS; i++) if (s->print[i].wet > 0 && (s->print[i].age += dt) > 60) s->print[i].wet = 0;
    for (i = 0; i < DROPS; i++) {
        Drop *d = &s->drop[i];
        if (d->life <= 0) continue;
        d->life -= dt; d->v.y -= 9.8f*dt; d->p = add(d->p, d->v, dt);
        if (d->p.y < d->floor) {
            d->life = 0;
            if (chance(s) < .16f) stain(s, vec(d->p.x, d->floor, d->p.z), vec(0, 1, 0), d->v, .010f + d->r*2.2f, 0, .06f);
        }
    }
    for (i = 0; i < STAINS; i++) if (s->stain[i].r > 0) { if (s->stain[i].wait > 0) s->stain[i].wait -= dt; else { float up = least(s->stain[i].more, dt*.20f); s->stain[i].age += dt; s->stain[i].r += up; s->stain[i].more -= up; } }
    for (i = 0; i < PUFFS; i++) if (s->puff[i].r > 0) { Puff *f = &s->puff[i]; f->age += dt; f->v = mul(f->v, 1 - 3*dt); f->p = add(f->p, f->v, dt); if (f->age > .5f) f->r = 0; }
    for (i = 0; i < BODIES; i++) {
        Body *o = &s->body[i]; u32 p = o->person;
        if (!p) continue;
        if (!enemy(b, m, p)) { o->person = 0; forget(s, p); continue; }
        if (living(m, p)) {                                    /* o jogo reaproveita as fichas: gente nova nasce inteira */
            if (o->cut) forget(s, p);
            o->cut = 0; o->dead = 0; o->shots = o->trunk = o->pools = 0; o->shake = 0; walk(s, c, m, b, o, dt); continue;
        }
        if (o->wet && o->dead >= 0 && (o->dead += dt) > 1.5f) {     /* a poça embaixo do corpo */
            o->dead = -1;
            puddle(s, c, m, b, o->seen ? o->bone[2] : P(p+0xA0), .48f + .27f*chance(s), 9);
        }
        if (o->shake > 0) o->shake -= dt*3.6f;
        if (I(p+0x384) == 2 && o->seen) for (k = 0; k < JOINTS; k++) if ((o->cut & ~o->pools) >> k & 1) {      /* cada corte faz a sua poça */
            o->pools |= 1 << k; if (!gone(o, k)) puddle(s, c, m, b, o->joint[k], .20f + .14f*chance(s), 7);
        }
        for (k = 0; k < JOINTS; k++) if (o->left[k] > 0) {
            float beat = most(0, wave(o->left[k]*8.5f)), power = o->left[k] * .2f;
            o->left[k] -= dt;
            if (s->frame - o->seen < 4 && chance(s) < beat*dt*110)
                spill(s, o->joint[k], add(add(mul(o->out[k], 2.4f*power*beat + .4f), any(s), .35f), vec(0, 1, 0), 1.1f*power), .005f + .008f*chance(s), P(p+0xA0).y - .1f);
        }
    }
    for (i = 0; i < PIECES; i++) if (s->piece[i].person && s->piece[i].ready) fly(s, c, m, b, &s->piece[i], dt);
}

/* ---- desenho dos personagens ---- */

/* um osso encolhido leva os vértices dele todos para a junta */
static void shrink(float *a, V to) { set(a, vec(0, 0, 0)); set(a+4, vec(0, 0, 0)); set(a+8, vec(0, 0, 0)); set(a+12, to); }

static void capture(Piece *q, float **bone, const M *w)
{
    V sum = vec(0, 0, 0), end = sum; float far = 0; int i, n = 0; V top = row(bone[q->joint] + 12);
    for (i = 0; i < BONES; i++) {
        int k; for (k = 0; k < 16; k++) q->pose[i].a[k] = bone[i][k];
        if (q->bones >> i & 1) { V at = row(bone[i]+12); float d = size(add(at, top, -1)); sum = add(sum, at, 1); n++; if (d >= far) { far = d; end = at; } }
    }
    q->world = *w; q->mid = place(w, mul(sum, 1.f/n));
    if (far < .05f) { q->mid.y += .10f; q->along = unit(rotate(w, row(bone[q->joint]))); } else q->along = unit(rotate(w, add(end, top, -1)));
    q->pos = q->mid;
    for (i = 0; i < 16; i++) q->turn.a[i] = i % 5 ? 0.f : 1.f;
    q->ready = 1;
}

/* leva a matriz w, do momento do corte, para onde o pedaço está agora */
static void carry(const Piece *q, const M *w, float *to)
{
    int i;
    for (i = 0; i < 3; i++) set(to + 4*i, rotate(&q->turn, row(w->a + 4*i)));
    set(to+12, add(rotate(&q->turn, add(row(w->a+12), q->mid, -1)), q->pos, 1));
}

/* o tiro levanta a parte atingida, que cai de volta: gira os ossos dela em volta da junta */
static void flop(Body *o, float **bone, const M *w)
{
    int i, at = o->hit > 0 ? o->hit : 1, tip = at; V top = row(bone[at]+12), limb, axis, push = vec(dot(row(w->a), o->push), dot(row(w->a+4), o->push), dot(row(w->a+8), o->push)); float far = 0;
    for (i = 1; i < BONES; i++) if (under(i, at)) { float d = size(add(row(bone[i]+12), top, -1)); if (d > far) { far = d; tip = i; } }
    limb = add(row(bone[tip]+12), top, -1); axis = unit(cross(limb, push));
    if (dot(axis, axis) < .5f) return;
    far = wave(o->shake * 3.1415927f) * (at < 7 ? .10f : .38f);
    for (i = 1; i < BONES; i++) if (under(i, at)) {            /* o osso 0 usa a matriz do 1 */
        V d = add(row(bone[i]+12), top, -1); float k = turn(far), z = wave(far);
        spinning((M *)bone[i], axis, far);
        set(bone[i]+12, add(top, add(add(mul(d, k), cross(axis, d), z), axis, dot(axis, d) * (1 - k)), 1));
    }
}

void model(Guest *c, u8 *m, u8 *b, Fn original)
{
    Gore *g = (Gore *)(b + GORE); State *s = g->s; unsigned long long save[0x2A], after[0x2A]; u32 sp = c->esp, arg[6], own, p, mat, pose, map; int i, k, n, wrote, cuts, shook; M *old, w; float *bone[BONES]; Body *o; u32 ids;

    own = I(sp+0x14); mat = I(sp+0xC);
    if ((g->mode != BLOOD && g->mode != FULL) || own < 0x80000000 || !mat || C(mat) < 5 || C(mat) > 7) { original(c, m); return; }
    p = own - 0x2C8;
    if (I(p) - 0x28C000 >= 0x1000 || !enemy(b, m, p) || !(ids = I(p+0x320)) || !(s = state(m, b))) { original(c, m); return; }
    pose = I(mat+8); map = I(mat+0xC); n = C(mat+0x18);
    if (!pose || !map || n < BONES || n > 60) { original(c, m); return; }
    /* o osso 0 não tem matriz: na tabela do jogo ele vale -1, e aqui fica com a do osso 1 */
    for (i = 0; i < BONES; i++) { u32 at = I(map + 4*(i ? i : 1)); if (at > 200) { original(c, m); return; } bone[i] = (float *)(m + pose + 64*at); }
    for (i = 0; i < 16; i++) w.a[i] = F(I(sp+8) + 4*i);

    o = find(s, p); o->seen = s->frame; old = s->old;
    cuts = g->mode == FULL && o->cut && !living(m, p); shook = o->shake > 0 && I(p+0x384) == 2;
    if (cuts || shook) for (i = 0; i < BONES; i++) old[i] = *(M *)bone[i];
    if (shook) flop(o, bone, &w);
    for (i = 0; i < BONES; i++) o->bone[i] = place(&w, row(bone[i]+12));
    for (k = 0; k < JOINTS; k++) {
        int j = (int)I(ids + name[k]);
        if (j > 0 && j < BONES) { o->joint[k] = o->bone[j]; o->out[k] = unit(add(o->bone[j], o->bone[parent[j]], -1)); }
    }
    if (!cuts) {
        original(c, m);
        if (shook) for (i = 0; i < BONES; i++) *(M *)bone[i] = old[i];
        return;
    }

    for (i = 0; i < 6; i++) arg[i] = I(sp + 4*i);
    for (i = 0; i < PIECES; i++) if (s->piece[i].person == p && !s->piece[i].ready) capture(&s->piece[i], bone, &w);
    keep(save, c);
    for (k = 0; k < JOINTS; k++) if ((o->cut >> k & 1) && !gone(o, k)) {
        int j = (int)I(ids + name[k]); V top = row(bone[j] + 12);
        for (i = 0; i < BONES; i++) if (under(i, j)) shrink(bone[i], top);
    }
    original(c, m);
    keep(after, c);
    for (wrote = 0; wrote < PIECES; wrote++) {
        Piece *q = &s->piece[wrote];
        if (q->person != p || !q->ready) continue;
        for (i = 0; i < BONES; i++) if (q->bones >> i & 1) for (k = 0; k < 16; k++) bone[i][k] = q->pose[i].a[k]; else shrink(bone[i], row(q->pose[q->joint].a + 12));
        /* as partes que já tinham saído encolhem na junta delas, não na deste pedaço */
        for (i = 0; i < BONES; i++) if (!(q->bones >> i & 1) && under(i, q->joint)) { int j = i; while (!(q->bones >> parent[j] & 1)) j = parent[j]; shrink(bone[i], row(q->pose[j].a + 12)); }
        carry(q, &q->world, &F(arg[2]));
        keep(c, save); for (i = 0; i < 6; i++) I(sp + 4*i) = arg[i];
        original(c, m);
    }
    for (i = 0; i < BONES; i++) *(M *)bone[i] = old[i];
    for (i = 0; i < 16; i++) F(arg[2] + 4*i) = w.a[i];
    keep(c, after);
}

/* ---- desenho do sangue ---- */
/* O jogo guarda a cor como transparência, azul, verde e vermelho, e o efeito dos rastros a deixa umas três vezes
   mais clara: 15 aparece na tela como um vermelho escuro. */
static u32 red(float a, float light) { return ((u32)(255 * most(0, least(1, a))) << 24) | ((u32)(.7f*light) << 16) | ((u32)(.7f*light) << 8) | (u32)(15*light + .5f); }
enum { BONE = 0xFF212E37, MARROW = 0xFF10181F, FLESH = 0x90020214 };

static void quad(Pen *q, V a, V b, V c, V d, u32 ca, u32 cb, u32 cc, u32 cd)
{
    Dot *o = (Dot *)(q->m + q->at) + q->n;
    o[0].p = a; o[0].color = ca; o[1].p = b; o[1].color = cb; o[2].p = c; o[2].color = cc; o[3].p = d; o[3].color = cd;
    q->n += 4; if (q->n >= 128) flush(q);
}

/* contorno que se fecha sozinho: ondas largas e finas somadas */
static float lobe(float a, int seed)
{
    float s = (seed & 1023) * .61f;
    return .42f*wave(2*a + s) + .30f*wave(3*a + s*1.7f) + .20f*wave(5*a + s*2.3f) + .14f*wave(9*a + s*3.1f) + .08f*wave(14*a + s*.7f);
}

/* mancha no plano dos vetores x e y: miolo, faixa escura onde o sangue junta e borda fina que some; n é par */
static void blot(Pen *q, V p, V x, V y, float r, int n, float rough, int seed, float soft, u32 in, u32 mid, u32 out)
{
    V a[3], b[3], one = p, two = p; int i;
    for (i = 0; i <= n; i++) {
        float g = i * 6.2831853f / n, k = r * (1 + rough*lobe(i == n ? 0 : g, seed)); V d = add(mul(x, turn(g)), y, wave(g));
        b[0] = add(p, d, k*(1 - 2.2f*soft)); b[1] = add(p, d, k*(1 - soft)); b[2] = add(p, d, k);
        if (i) { quad(q, a[0], a[1], b[1], b[0], in, mid, mid, in); quad(q, a[1], a[2], b[2], b[1], mid, out, out, mid); }
        if (i && !(i & 1)) quad(q, p, two, one, b[0], in, in, in, in);
        two = one; one = b[0]; a[0] = b[0]; a[1] = b[1]; a[2] = b[2];
    }
}

/* pingo pequeno: seis lados, esticado em x */
static void dot6(Pen *q, V p, V x, V y, float r, float longer, u32 k)
{
    V e[7]; int i;
    for (i = 0; i < 7; i++) e[i] = add(add(p, x, turn(i*1.0471976f)*r*longer), y, wave(i*1.0471976f)*r);
    for (i = 0; i < 6; i += 2) quad(q, p, e[i], e[i+1], e[i+2], k, k, k, k);
}

static float noise(int n) { float a = 43758.547f * wave((n & 0xFFFF) * 12.9898f); return a - (int)a < 0 ? a - (int)a + 1 : a - (int)a; }

void paint(Guest *c, u8 *m, u8 *b)
{
    Gore *g = (Gore *)(b + GORE); State *s = g->s; unsigned long long save[0x2A]; Pen q; int i, k; V look, side, up;
    if (!s || (g->mode != BLOOD && g->mode != FULL)) return;
    keep(save, c);
    q.c = c; q.m = m; q.b = b; q.n = 0; q.sp = c->esp; q.at = c->esi + 0x13F0; q.eye = P(I(GAME)+0x130);
    look = P(I(GAME)+0x120);
    c->eax = 0; c->esp = q.sp - 0x100; I(c->esp) = 0x16B1A5; ((Fn)(b + TEXTURE))(c, m);
    I(0x56E95C) = 0x303;
    if (!I(0x56F03C)) { u32 n = I(0x56EF20); I(0x56F1E0 + 4*n) = 0x3F; I(0x56EF20) = n + 1; I(0x56F03C) = 1; }

    for (i = 0; i < STAINS; i++) {
        Stain *t = &s->stain[i]; V x, y, d = add(t->p, q.eye, -1); float r, a = .95f, far = size(d), slant; float dry = 1 - .42f*least(1, t->age * .025f); int fine, fresh, pool = t->slow > 1;
        if (t->r <= 0 || t->wait > 0 || far > 45 || (far > 3 && dot(d, look) < 0)) continue;
        /* x segue o caminho do sangue sobre a superfície: tiro de raspão deixa marca comprida */
        x = add(unit(t->way), t->n, -dot(unit(t->way), t->n)); slant = pool ? 0 : size(x);
        x = slant > .05f ? unit(x) : unit(cross(t->n, t->n.y > .7f || t->n.y < -.7f ? vec(1, 0, 0) : vec(0, 1, 0))); y = cross(x, t->n);
        r = t->r * root(least(1, .08f + t->age / t->slow)); fine = far < 12; fresh = i < SMALL || (s->big - 1 - (i - SMALL)) % (STAINS - SMALL) < 32;      /* respingos finos só nas marcas mais novas */
        if (t->r < .045f) { dot6(&q, t->p, x, y, r, 1 + .8f*slant, red(a, .8f*dry)); continue; }
        if (pool) {
            blot(&q, t->p, x, y, r, fine ? 36 : 16, .30f, t->seed, .06f, red(.97f, .62f*dry), red(.95f, .45f*dry), red(0, .4f*dry));
            if (fine) {                                        /* brilho de molhado, do lado de quem olha */
                V back = unit(add(mul(d, -1), t->n, dot(d, t->n)));
                blot(&q, add(add(t->p, back, r*.30f), t->n, .002f), cross(back, t->n), back, r*.26f, 16, .35f, t->seed + 5, .42f, red(.34f*(2.4f*dry - 1.4f), 1.6f*dry), red(.12f*(2.4f*dry - 1.4f), 1.3f*dry), red(0, dry));
            }
            continue;
        }
        blot(&q, t->p, mul(x, 1 + .8f*slant), y, r*.74f, !fine ? 8 : fresh ? 28 : 14, .52f, t->seed, .07f, red(a, .82f*dry), red(a, .66f*dry), red(0, .6f*dry));
        if (!fine || !fresh) continue;
        for (k = 0; k < 11; k++) {                             /* raios finos saindo do centro */
            float w = 6.2831853f*noise(t->seed + k*17), lean = turn(w), z = noise(t->seed + k*31), len = r * (.75f + .85f*z*z) * (1 + slant*(lean > 0 ? .9f*lean : .4f*lean));
            V o = add(mul(x, lean), y, wave(w)), e = mul(cross(o, t->n), r*(.10f + .10f*noise(t->seed + k*7))), tip = add(t->p, o, len);
            quad(&q, add(add(t->p, o, r*.42f), e, 1), add(add(t->p, o, r*.42f), e, -1), add(tip, e, -.10f), add(tip, e, .10f), red(a, .74f*dry), red(a, .74f*dry), red(.9f, .72f*dry), red(.9f, .72f*dry));
            if (k & 1) dot6(&q, add(t->p, o, len*(1.05f + .35f*z)), o, unit(e), r*(.022f + .034f*noise(t->seed + k*13)), 2.0f, red(a, .74f*dry));
        }
        for (k = 0; k < 20; k++) {                             /* respingos: muitos pequenos, poucos grandes, mais para a frente */
            float w = 6.2831853f*noise(t->seed + k*41), z = noise(t->seed + k*53), far_ = noise(t->seed + k*61), e = r * (.95f + 2.1f*far_*far_); V o = add(mul(x, turn(w)*(1 + slant) + slant*.8f), y, wave(w));
            dot6(&q, add(t->p, o, e), unit(o), cross(unit(o), t->n), r*(.014f + .060f*z*z*z), 1 + slant, red(a, .8f*dry));
        }
        if (t->n.y < .5f && t->n.y > -.5f && t->r > .07f) for (k = 0; k < 3; k++) {     /* na parede o sangue escorre, com uma gota na ponta */
            V down = unit(add(vec(0, -1, 0), t->n, t->n.y)), across = cross(down, t->n), top, end;
            float w = r * 1.1f * (noise(t->seed + k*71) - .5f), wide_ = .0022f + .0030f*noise(t->seed + k*73), len = r * (.7f + 2.6f*noise(t->seed + k*79)) * (1 - 1/(1 + t->age*(.25f + .3f*noise(t->seed + k*83))));
            top = add(t->p, across, w); end = add(top, down, r*.45f + len);
            quad(&q, add(top, across, wide_*1.7f), add(top, across, -wide_*1.7f), add(end, across, -wide_*.7f), add(end, across, wide_*.7f), red(a, .78f*dry), red(a, .78f*dry), red(.9f, .74f*dry), red(.9f, .74f*dry));
            dot6(&q, end, down, across, wide_*1.35f, 1.9f, red(a, .8f*dry));
        }
    }
    for (i = 0; i < DROPS; i++) {                              /* gotas esticadas no sentido em que voam */
        Drop *d = &s->drop[i]; V way, e, tail; float len, r;
        if (d->life <= 0) continue;
        r = most(d->r, size(add(d->p, q.eye, -1)) * .0008f); way = unit(d->v); len = most(r*1.5f, least(.16f, size(d->v)*.020f));
        e = mul(unit(cross(way, add(d->p, q.eye, -1))), r); tail = add(d->p, way, -len);
        quad(&q, add(d->p, way, r), add(d->p, e, 1), tail, add(d->p, e, -1), red(.95f, 1.2f), red(.92f, 1), red(.30f, .9f), red(.92f, 1));
    }
    for (i = 0; i < PRINTS; i++) {                             /* pegadas: as travas da sola, cinco na frente e três no salto */
        static const signed char at[8] = {125, 100, 75, 50, 25, -60, -85, -110}; static const u8 half[8] = {28, 40, 46, 46, 40, 32, 34, 28};
        Print *z = &s->print[i]; V x = z->way, y = cross(z->way, z->n), d = add(z->p, q.eye, -1); float a = z->wet * least(1, 3 - z->age*.05f), dry = 1 - .42f*least(1, z->age * .025f); int j;
        if (z->wet <= 0 || dot(d, d) > 400 || (dot(d, d) > 9 && dot(d, look) < 0)) continue;
        for (k = 0; k < 16; k++) {
            float wide_ = half[k/2] * (k & 1 ? -.001f : .001f); V o = add(z->p, x, at[k/2] * .001f), e = add(add(o, y, wide_), x, -.009f); u32 tint[4];
            for (j = 0; j < 4; j++) tint[j] = red(a * (.42f + .58f*noise(z->seed + k*37 + j*11)), .72f*dry);
            quad(&q, add(o, x, .0095f), add(e, x, .0085f), add(e, x, -.0085f), add(o, x, -.0095f), tint[0], tint[1], tint[2], tint[3]);
        }
    }
    side = unit(cross(look, vec(0, 1, 0))); up = cross(side, look);
    if (g->mode == FULL) for (i = 0; i < BODIES; i++) {        /* a carne nos cortes do corpo */
        Body *o = &s->body[i]; u32 p = o->person;
        if (!p || !o->cut || s->frame - o->seen > 2) continue;
        for (k = 0; k < JOINTS; k++) if (o->cut >> k & 1) {
            V x, y, at = add(o->joint[k], o->out[k], .012f);
            if (gone(o, k)) continue;
            x = unit(cross(o->out[k], add(look, up, .3f))); y = cross(x, o->out[k]);
            blot(&q, at, x, y, wide[k], 16, .16f, k*7 + i, .16f, red(1, 1.35f), red(1, .8f), red(.9f, .5f));
            blot(&q, add(at, o->out[k], .010f), x, y, wide[k]*.32f, 10, .12f, k + i, .22f, MARROW, BONE, FLESH);
        }
    }
    if (g->mode == FULL) for (i = 0; i < PIECES; i++) {        /* e no pedaço que voou */
        Piece *z = &s->piece[i]; V at, x, y, d; int n;
        if (!z->person || !z->ready) continue;
        at = add(place(&z->world, row(z->pose[z->joint].a + 12)), z->mid, -1); d = unit(rotate(&z->turn, mul(z->along, -1))); at = add(rotate(&z->turn, at), z->pos, 1);
        x = unit(cross(d, add(look, up, .3f))); y = cross(x, d);
        for (n = 0; n < JOINTS - 1 && (int)I(I(z->person+0x320) + name[n]) != z->joint; n++) ;
        blot(&q, add(at, d, .012f), x, y, wide[n], 16, .16f, i*5, .16f, red(1, 1.35f), red(1, .8f), red(.9f, .5f));
        blot(&q, add(at, d, .022f), x, y, wide[n]*.32f, 10, .12f, i, .22f, MARROW, BONE, FLESH);
    }
    for (i = 0; i < PUFFS; i++) {
        Puff *f = &s->puff[i]; float t = f->age * 2;
        if (f->r > 0) blot(&q, f->p, side, up, f->r * (.6f + 1.9f*root(t)), 16, .38f, i*13, .40f, red(.42f*(1 - t), 1.7f), red(.20f*(1 - t), 1.6f), red(0, 1.5f));
    }
    side = P(I(GAME)+0x100); up = P(I(GAME)+0x110);
    for (i = 0; i < SPOTS; i++) {                              /* sangue nos olhos: logo à frente da câmera, por cima de tudo */
        Spot *z = &s->spot[i]; float a = least(1, 2*(1 - z->age/z->life)), tall = z->r > .028f ? 1 + .5f*least(1, z->age*.4f) : 1; V at;
        if (z->r <= 0) continue;
        at = add(add(add(q.eye, look, NEAR), side, z->x*NEAR), up, z->y*NEAR);
        blot(&q, at, side, mul(up, tall), z->r*NEAR, z->r > .02f ? 26 : 12, .34f, z->seed, .24f, red(.46f*a, .95f), red(.74f*a, .62f), red(0, .55f));
        if (z->r > .02f) for (k = 0; k < 6; k++) {
            float w = 6.2831853f*noise(z->seed + k*19), e = z->r * NEAR * (1.15f + 1.3f*noise(z->seed + k*23)); V o = add(mul(side, turn(w)), up, wave(w));
            dot6(&q, add(at, o, e), o, cross(o, look), z->r*NEAR*(.05f + .10f*noise(z->seed + k*29)), 1.5f, red(.62f*a, .75f));
        }
    }
    flush(&q);
    keep(c, save);
}
