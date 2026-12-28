/* O que web.c e gore.c usam juntos: a memória e os registradores do Xbox, contas com vetores,
   o raio que acha paredes e o desenho de triângulos coloridos. */
/* a memória do Xbox é "m"; o programa começa em "b" */
typedef unsigned char u8; typedef unsigned int u32;
typedef struct { float x, y, z; } V;
typedef struct { u32 eax, ecx, edx, ebx, esp, ebp, esi, edi; } Guest;   /* registradores do Xbox */
typedef void (*Fn)(Guest *, u8 *);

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
