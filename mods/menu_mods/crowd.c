/* MAIS INIMIGOS: acha um lugar livre para cada inimigo extra, em volta do original.
   Um lugar serve quando não há parede no caminho nem encostada no corpo, há chão na mesma altura, dá para ficar em pé
   e não há ninguém ali. Se nenhum serve, o extra não nasce. */
#include "guest.h"

typedef struct { V feet; float one; V used[2]; int n; } Plan;          /* o original, e onde os extras dele já nasceram */

static float apart(V a, V b) { V d = add(a, b, -1); d.y = 0; return size(d); }

/* há parede entre os dois pontos? olha dos dois lados, porque uma parede vista por trás não aparece */
static int wall(Guest *c, u8 *m, u8 *b, V from, V to) { V p, n; return ray(c, m, b, from, to, &p, &n) || ray(c, m, b, to, from, &p, &n); }

/* a lista de vivos tem lugares vazios no meio */
static int crowded(u8 *m, V at)
{
    u32 all = I(0x2D1980), list = all + 0x79B0; int i;
    if (!all || I(list+4) > 64 || !I(list+12)) return 0;
    for (i = 0; i < (int)I(list+4); i++) {
        u32 p = I(I(list+12) + 4*i); float up;
        if (!p) continue;
        up = P(p+0xA0).y - at.y;
        if (up < 1.6f && up > -1.6f && apart(P(p+0xA0), at) < .55f) return 1;
    }
    return 0;
}

static int fits(Guest *c, u8 *m, u8 *b, V feet, V d, float far, int ground, float level, V *spot)
{
    static const float tall[3] = {.50f, 1.0f, 1.55f};
    V at = add(feet, d, far), side = vec(-d.z, 0, d.x), hit, n; int i;
    for (i = 0; i < 3; i++) {
        V up = vec(0, tall[i], 0);
        if (wall(c, m, b, add(feet, up, 1), add(add(at, up, 1), d, .45f))) return 0;
    }
    if (ground) {
        if (!ray(c, m, b, add(at, vec(0, .9f, 0), 1), add(at, vec(0, -.7f, 0), 1), &hit, &n) || n.y < .6f || hit.y - level > .5f || level - hit.y > .5f) return 0;
        at.y = feet.y + hit.y - level;
    }
    for (i = 0; i < 8; i++) {                                  /* quatro linhas cruzando o corpo, em duas alturas */
        V up = vec(0, i & 1 ? 1.5f : .6f, 0), w = i < 2 ? side : i < 4 ? d : unit(add(side, d, i < 6 ? 1.f : -1.f));
        if (wall(c, m, b, add(add(at, up, 1), w, -.45f), add(add(at, up, 1), w, .45f))) return 0;
    }
    if (wall(c, m, b, add(at, vec(0, .5f, 0), 1), add(at, vec(0, 1.8f, 0), 1))) return 0;
    *spot = at;
    return 1;
}

/* muda a posição pedida em esi+10h; devolve 0 se não há lugar */
int place(Guest *c, u8 *m, u8 *b, Plan *q)
{
    static const float far[5] = {1.2f, .9f, 1.6f, .7f, 2.2f};
    static const float way[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {.7071f, .7071f}, {-.7071f, -.7071f}, {.7071f, -.7071f}, {-.7071f, .7071f}};
    V hit, n, at; float level = 0; int i, j, k, ground;
    if (!I(0x2D45D4)) return 0;
    ground = ray(c, m, b, add(q->feet, vec(0, .9f, 0), 1), add(q->feet, vec(0, -1.2f, 0), 1), &hit, &n); if (ground) level = hit.y;
    for (i = 0; i < 5; i++) for (j = 0; j < 8; j++) {
        V d = vec(way[j][0], 0, way[j][1]);
        at = add(q->feet, d, far[i]);
        for (k = 0; k < q->n && k < 2; k++) if (apart(q->used[k], at) < .65f) break;
        if (k < q->n && k < 2) continue;
        if (crowded(m, at) || !fits(c, m, b, q->feet, d, far[i], ground, level, &at)) continue;
        if (q->n < 2) q->used[q->n] = at;
        P(c->esi+0x10) = at;
        return 1;
    }
    if (q->n < 2) q->used[q->n] = q->feet;
    return 0;
}
