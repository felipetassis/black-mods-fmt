"""Pinta as skins das armas do BLACK sobre a textura prateada (DXT5).

Cada skin recebe o brilho original e a máscara de metal de cada ponto, então
riscos, relevos e sombras da arma continuam aparecendo.
"""
import math, random, struct

DXT5 = 0x0F
# Ordem do menu. A letra é o fim da extensão do arquivo: bg1_ak5.dg é a dourada.
SKINS = [("PRATA", "b"), ("OURO", "g"), ("LAVA", "l"), ("GELO", "i"),
         ("NEON", "n"), ("CAMUFLADA", "c"), ("CROMO PRETO", "k")]
SIZE = 256  # os desenhos se repetem a cada 256 pontos


def to_rgb(c):
    return (c >> 11) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31


def to_565(c):
    r, g, b = (min(255, max(0, v)) for v in c)
    return round(r * 31 / 255) << 11 | round(g * 63 / 255) << 5 | round(b * 31 / 255)


def mix(a, b, t):
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)


def clamp(v):
    return 0 if v < 0 else 1 if v > 1 else v


def ramp(stops, v):
    v = clamp(v)
    for (start, low), (end, high) in zip(stops, stops[1:]):
        if v <= end:
            return mix(low, high, (v - start) / (end - start))


def noise(seed, cells, octaves=3):
    """Manchas suaves de 0 a 1, sem emenda nas bordas."""
    rng, out, total = random.Random(seed), [0.0] * SIZE * SIZE, 0
    for octave in range(octaves):
        n, weight = cells << octave, .5 ** octave
        grid = [[rng.random() for _ in range(n)] for _ in range(n)]
        total += weight
        axis = []
        for i in range(SIZE):
            p = i * n / SIZE
            t = p - int(p)
            axis.append((int(p), (int(p) + 1) % n, t * t * (3 - 2 * t)))
        for y, (y0, y1, ty) in enumerate(axis):
            a, b, row = grid[y0], grid[y1], y * SIZE
            for x, (x0, x1, tx) in enumerate(axis):
                top = a[x0] + (a[x1] - a[x0]) * tx
                low = b[x0] + (b[x1] - b[x0]) * tx
                out[row + x] += (top + (low - top) * ty) * weight
    return [v / total for v in out]


def cracks(seed, cells, bend):
    """Distância até a rachadura mais próxima: 0 em cima dela."""
    rng, step = random.Random(seed), SIZE / cells
    dots = [[((x + rng.random()) * step, (y + rng.random()) * step) for x in range(cells)] for y in range(cells)]
    wx, wy, out = noise(seed + 1, 8), noise(seed + 2, 8), []
    for y in range(SIZE):
        for x in range(SIZE):
            i = y * SIZE + x
            px, py = x + (wx[i] - .5) * bend, y + (wy[i] - .5) * bend
            cx, cy, best, second = math.floor(px / step), math.floor(py / step), 1e9, 1e9
            for gy in (cy - 1, cy, cy + 1):
                for gx in (cx - 1, cx, cx + 1):
                    dx, dy = dots[gy % cells][gx % cells]
                    d = math.hypot(dx + gx // cells * SIZE - px, dy + gy // cells * SIZE - py)
                    if d < best:
                        best, second = d, best
                    elif d < second:
                        second = d
            out.append(second - best)
    return out


GOLD = [(0, (0, 0, 0)), (.25, (92, 58, 8)), (.5, (188, 132, 24)), (.75, (246, 196, 64)), (1, (255, 240, 170))]
MAGMA = [(0, (70, 6, 0)), (.35, (200, 34, 0)), (.65, (255, 120, 8)), (1, (255, 232, 120))]
FROST = [(0, (4, 16, 34)), (.3, (34, 92, 142)), (.6, (118, 190, 228)), (1, (240, 252, 255))]
CHROME = [(0, (0, 0, 2)), (.3, (12, 13, 18)), (.5, (34, 37, 46)), (.68, (84, 90, 106)), (.85, (168, 175, 192)), (1, (240, 244, 252))]
CAMO = [(66, 88, 42), (112, 92, 58), (30, 34, 26), (158, 148, 104)]


def gold(i, light, edge, art):
    return ramp(GOLD, light)


def lava(i, light, edge, art):
    crack, heat = art["cracks"][i], art["heat"][i]
    glow = clamp(1 - crack / (3 + 9 * heat)) ** 1.3 * clamp(.35 + heat * 1.3)
    rock = (18 + 70 * light, 14 + 50 * light, 13 + 44 * light)
    return mix(rock, ramp(MAGMA, glow * 1.05), clamp(glow * 2.2))


def ice(i, light, edge, art):
    base = ramp(FROST, light * .75 + art["heat"][i] * .45 - .05)
    return mix(base, (250, 254, 255), clamp(1 - art["cracks"][i] / 2.2) * .75)


def neon(i, light, edge, art):
    color = mix((0, 240, 255), (255, 20, 190), clamp((art["wide"][i] - .38) * 4.2))
    body = (8 + 26 * light, 8 + 22 * light, 14 + 36 * light)
    return mix(body, mix(color, (255, 255, 255), clamp(edge - .75)), clamp(edge * 1.25))


def camo(i, light, edge, art):
    a, b = art["wide"][i], art["heat"][i]
    color = CAMO[2] if b > .6 else CAMO[1] if a > .54 else CAMO[3] if a < .39 else CAMO[0]
    shade = .2 + light * 1.7
    return color[0] * shade, color[1] * shade, color[2] * shade


def chrome(i, light, edge, art):
    return ramp(CHROME, light)


# pintura, quanto do reflexo do jogo sobra, e quanto pinta fora do metal
PAINT = {"OURO": (gold, 1, 0), "LAVA": (lava, .35, .25), "GELO": (ice, .8, .2), "NEON": (neon, .3, .35),
         "CAMUFLADA": (camo, .25, .85), "CROMO PRETO": (chrome, 1, 0)}


def make_art():
    return {"cracks": cracks(7, 9, 26), "heat": noise(11, 7), "wide": noise(23, 5, 2)}


def decode(data, width, height):
    colors, alphas = [None] * (width * height), [0] * (width * height)
    for p in range(0, width * height, 16):
        bx, by = p // 16 % (width // 4) * 4, p // 16 // (width // 4) * 4
        a, b = data[p], data[p + 1]
        levels = [a, b] + ([((7 - k) * a + k * b) // 7 for k in range(1, 7)] if a > b
                           else [((5 - k) * a + k * b) // 5 for k in range(1, 5)] + [0, 255])
        abits = int.from_bytes(data[p + 2:p + 8], "little")
        c0, c1, bits = struct.unpack_from("<HHI", data, p + 8)
        x, y = to_rgb(c0), to_rgb(c1)
        table = [x, y, mix(x, y, 1 / 3), mix(x, y, 2 / 3)]
        for k in range(16):
            i = (by + k // 4) * width + bx + k % 4
            colors[i], alphas[i] = table[bits >> 2 * k & 3], levels[abits >> 3 * k & 7]
    return colors, alphas


def encode_colors(block):
    """Duas cores extremas e o índice de cada ponto, no eixo de maior variação."""
    mean = [sum(c[n] for c in block) / 16 for n in range(3)]
    far = max(block, key=lambda c: sum((c[n] - mean[n]) ** 2 for n in range(3)))
    axis = [far[n] - mean[n] for n in range(3)]
    if sum(abs(v) for v in axis) < 2:
        c = to_565(mean)
        return struct.pack("<HHI", c, c, 0)
    spots = [sum((c[n] - mean[n]) * axis[n] for n in range(3)) for c in block]
    a, b = to_565(block[spots.index(max(spots))]), to_565(block[spots.index(min(spots))])
    x, y, bits = to_rgb(a), to_rgb(b), 0
    d = [y[n] - x[n] for n in range(3)]
    size = sum(v * v for v in d) or 1
    for k, c in enumerate(block):
        t = round(clamp(sum((c[n] - x[n]) * d[n] for n in range(3)) / size) * 3)
        bits |= (0, 2, 3, 1)[t] << 2 * k
    return struct.pack("<HHI", a, b, bits)


def paint(data, width, height, skin, art, decoded=None):
    function, reflect, outside = PAINT[skin]
    colors, alphas = decoded or decode(data, width, height)
    lights = [(.299 * r + .587 * g + .114 * b) / 255 for r, g, b in colors]
    done = []
    for i, color in enumerate(colors):
        x, y = i % width, i // width
        edge = 0
        if skin == "NEON":
            right, down = lights[i + 1 if x < width - 1 else i], lights[i + width if y < height - 1 else i]
            edge = clamp((abs(lights[i] - right) + abs(lights[i] - down)) * 3.6 - .3)
        amount = clamp((alphas[i] - 45) / 60)
        if outside and max(color) - min(color) < 60:  # cartuchos e marcas coloridas ficam como são
            amount = max(amount, outside)
        done.append(mix(color, function(y % SIZE * SIZE + x % SIZE, lights[i], edge, art), amount))
    out = bytearray(data)
    for p in range(0, width * height, 16):
        bx, by = p // 16 % (width // 4) * 4, p // 16 // (width // 4) * 4
        out[p + 8:p + 16] = encode_colors([done[(by + k // 4) * width + bx + k % 4] for k in range(16)])
        a, b = round(data[p] * reflect), round(data[p + 1] * reflect)
        if data[p] > data[p + 1] and a <= b:
            a, b = b + 1, b
        out[p], out[p + 1] = a, b
    return bytes(out)


def textures(data):
    """Posição e tamanho de cada textura de arma dentro do arquivo."""
    for i in range(0x180, len(data) - 0x80, 0x10):
        if data[i:i + 4] == b"\1\0\4\0" and data[i + 0x44:i + 0x48] == b"bg1_":
            kind, width, height = struct.unpack_from("<III", data, i + 0x34)
            if kind == DXT5:
                yield i + 0x80, width, height


def make_skins(data):
    """Um arquivo completo da arma para cada skin, menos a prateada original."""
    art, found = make_art(), list(textures(data))
    decoded = [decode(data[p:p + w * h], w, h) for p, w, h in found]
    result = {}
    for skin in PAINT:
        out = bytearray(data)
        for (p, w, h), pixels in zip(found, decoded):
            out[p:p + w * h] = paint(data[p:p + w * h], w, h, skin, art, pixels)
        result[skin] = bytes(out)
    return result if found else {}
