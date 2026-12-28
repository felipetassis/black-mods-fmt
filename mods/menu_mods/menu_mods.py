"""Cria o menu MODS no BLACK.exe.

Usado por instalar.py. Põe tudo numa seção nova do programa, a .skin:
- MODS vira uma entrada do menu Options, uma página do menu de pausa e uma aba do F10;
- as opções são guardadas no black.toml;
- PINTURA DA ARMA escolhe o arquivo da arma: bg1_xxx.db vira bg1_xxx.dg, .dl e assim por
  diante, conforme a lista SKINS de skins.py;
- MATAR COM 1 TIRO: em LIGADO, o tiro do jogador que causa dano mata. Em EXPLOSIVO, também explode
  no ponto do acerto, arremessa o corpo e não fere o jogador;
- CHUVA DE GRANADAS: granadas infinitas para o jogador, com o dobro do raio e do dano e mais quatro
  explosões em volta. A granada dele não o fere;
- MAIS INIMIGOS: em X2, cada inimigo criado ganha uma cópia por perto; em X3, duas. crowd.c procura um
  lugar livre, longe de paredes e com chão; se não há, a cópia não nasce. O jogo só aceita 16 personagens vivos por vez; as cópias param em 12, para sobrar vaga aos inimigos da missão;
- BALA INFINITA: em LIGADO, a reserva do jogador nunca acaba, mas ele recarrega. Em SEM RECARGA, o
  pente também fica cheio. As granadas são da CHUVA DE GRANADAS;
- SEM RECUO: a câmera do jogador não sobe e cada bala vai no centro da mira. A escopeta continua
  espalhando os chumbos;
- PULO: em LIGADO, o Espaço faz o jogador pular 1 metro. O jogo já tem velocidade vertical e
  gravidade para as quedas; o pulo só dá o impulso para cima. Em DUPLO, um segundo toque no ar
  pula de novo, uma vez até pousar;
- CORRIDA: segurar Shift indo para a frente deixa o jogador mais rápido. X1 é 60% acima do normal, X2 é o dobro disso e X3 o triplo. Agachar, mirar
  ou atirar interrompe a corrida;
- TIRO VELOZ: as armas do jogador atiram 2 ou 3 vezes mais rápido;
- TODAS AS ARMAS: as teclas de trocar de arma passam por todas as armas do jogo, com o pente cheio. O
  pedido é o mesmo de pegar uma arma do chão. O instalar.py põe em cada fase as armas que faltam;
- VIDA: em INFINITA, o jogador não leva dano. Em POR MORTE, cada inimigo morto por ele devolve 20
  pontos, até o máximo da fase;
- RAIO X: os inimigos vivos aparecem através das paredes. Eles são desenhados na faixa de
  profundidade mais próxima da câmera; só o jogador e a arma dele ficam na frente;
- VOAR: em LIGADO, o jogador voa para onde mira e atravessa tudo, sem gravidade. Shift acelera, Espaço
  sobe e B para ou retoma o voo. Usa o modo sem colisão que o jogo já tem para as cenas prontas;
- HOMEM ARANHA: segurar Ctrl lança uma teia até a parede da mira. Em PUXAR, ela puxa o jogador; em CORDA, vira uma
  corda e ele balança. Soltar Ctrl mantém o embalo e o Espaço salta. As contas e o desenho ficam em web.c;
- SANGUE E CORTES: em SANGUE, os inimigos atingidos soltam jatos de sangue, que marca paredes e chão. Em COMPLETO, o tiro
  que mata também arranca a parte atingida (cabeça, braço ou perna), e a explosão arranca várias. O jogo
  desenha o corpo sem os ossos do pedaço e mais uma vez só com eles, onde o pedaço está. Fica em gore.c.
  As balas do jogo ignoram quem já parou no chão; o mod compara cada bala com esses corpos, que também sangram
  e perdem membros. As explosões também passam por eles.
  Quem pisa numa poça deixa pegadas. Matar de perto respinga na tela e pinta de sangue as texturas da arma e da
  manga, direto na memória do jogo; em 40 segundos sem respingo, elas voltam ao original;
- CORPOS NO MAPA: em FICAM, os mortos ficam no mapa até o fim da fase, até 100 deles. Quando o jogo solta o corpo para
  reaproveitar a vaga, gore.c guarda uma cópia e a põe na fila de desenho do próprio jogo;
- FOGO AMIGO: em LIGADO, tiro, explosão e coronhada do jogador ferem e matam os companheiros de equipe. Só morre
  quem o jogo repõe sozinho; quem está numa cena ou foi criado só para a missão continua protegido. Fica em gore.c;
- KAMEHAMEHA: segurar G carrega a bola de energia e soltar lança o raio. Com ele ligado, a granada não sai. As mãos,
  o desenho e o som ficam em kame.c.
Também corrige uma queda do jogo ao tocar um som que ainda não tinha sido lido do disco.
Os endereços valem só para esta versão do jogo.
"""
import struct
from pathlib import Path

B = 0x140000000
PAGE = 0x140DDC5A8       # página aberta no menu do jogo: 0 Options, 1 e 2 do Recomp, 3 MODS
TAB = 0x140DEAC58        # aba aberta no F10: 0, 1 e 2 (MODS)
MEMORY = 0x140DE8E68     # começo da memória do Xbox
FLAG = 0x140DEAADC       # weapon_skin
SHOT = 0x140DF3C00       # one_shot_kill: sobra zerada e gravável no fim da seção .data
BOOM = SHOT + 4          # 1 enquanto a explosão é do tiro do jogador
LAST = SHOT + 8          # relógio do Windows na última explosão, para não repetir no mesmo disparo
RAIN = SHOT + 12         # grenade_rain
ENEMIES = SHOT + 16      # enemy_count
AMMO = SHOT + 20         # infinite_ammo
RECOIL = SHOT + 24       # no_recoil
JUMP = SHOT + 28         # jump
HELD = SHOT + 32         # 1 enquanto o Espaço está apertado: um pulo por toque
AIR = SHOT + 36          # 1 depois do segundo pulo, até pousar
SPRINT = SHOT + 40       # sprint
PACE = SHOT + 44         # quanto a corrida soma agora à velocidade: 0,6 em X1, 2,2 em X2 e 3,8 em X3
RATE = SHOT + 48         # fire_rate
ARMS = SHOT + 52         # all_weapons
SWAP = SHOT + 56         # 1 enquanto a troca pedida é do TODAS AS ARMAS: a arma antiga não cai no chão
HEALTH = SHOT + 60       # health
SAFE = SHOT + 64         # 1 enquanto o INFINITA deixa ligada a proteção do próprio jogo
RAY = SHOT + 68          # x_ray
OWNER = SHOT + 72        # de quem é o modelo que o jogo está desenhando: 1 inimigo vivo, 2 jogador, 0 o resto
DRAWN = SHOT + 76        # o mesmo, na fila que a placa de vídeo está recebendo
CLIP = SHOT + 80         # no_clip
LANDED = SHOT + 84       # 1 enquanto o voo está parado pela tecla B
KEY_B = SHOT + 88        # 1 enquanto a tecla B está apertada: uma troca por toque
FLYING = SHOT + 92       # 1 enquanto o jogador voa
BODY = SHOT + 96         # distância entre o jogador e o corpo físico dele (16 bytes)
WEB = SHOT + 112         # spider; o resto do estado da teia vem em seguida, como em web.c
FLIGHT = WEB + 4         # 1 no ar depois de soltar a teia
GORE = SHOT + 208        # gore; em +8 fica o endereço da memória que gore.c pede ao Windows
LET = GORE + 20          # 1 enquanto um golpe do jogador vale contra a equipe
KAME = SHOT + 256        # kamehameha; o resto do estado vem em seguida, como em kame.c
# opção, nome no menu, nome no black.toml, onde fica, valores
OPTIONS = (
    (0x19, b'MATAR COM 1 TIRO', b'one_shot_kill', SHOT, (b'DESLIGADO', b'LIGADO', b'EXPLOSIVO')),
    (0x1A, b'CHUVA DE GRANADAS', b'grenade_rain', RAIN, (b'DESLIGADO', b'LIGADO')),
    (0x1B, b'MAIS INIMIGOS', b'enemy_count', ENEMIES, (b'DESLIGADO', b'X2', b'X3')),
    (0x1C, b'BALA INFINITA', b'infinite_ammo', AMMO, (b'DESLIGADO', b'LIGADO', b'SEM RECARGA')),
    (0x1D, b'SEM RECUO', b'no_recoil', RECOIL, (b'DESLIGADO', b'LIGADO')),
    (0x1E, b'PULO', b'jump', JUMP, (b'DESLIGADO', b'LIGADO', b'DUPLO')),
    (0x1F, b'CORRIDA', b'sprint', SPRINT, (b'DESLIGADO', b'X1', b'X2', b'X3')),
    (0x20, b'TIRO VELOZ', b'fire_rate', RATE, (b'DESLIGADO', b'X2', b'X3')),
    (0x21, b'TODAS AS ARMAS', b'all_weapons', ARMS, (b'DESLIGADO', b'LIGADO')),
    (0x22, b'VIDA', b'health', HEALTH, (b'DESLIGADO', b'INFINITA', b'POR MORTE')),
    (0x23, b'RAIO X', b'x_ray', RAY, (b'DESLIGADO', b'LIGADO')),
    (0x24, b'VOAR', b'no_clip', CLIP, (b'DESLIGADO', b'LIGADO')),
    (0x25, b'HOMEM ARANHA', b'spider', WEB, (b'DESLIGADO', b'PUXAR', b'CORDA')),
    (0x26, b'SANGUE E CORTES', b'gore', GORE, (b'DESLIGADO', b'SANGUE', b'COMPLETO')),
    (0x27, b'CORPOS NO MAPA', b'bodies', GORE + 4, (b'DESLIGADO', b'FICAM')),
    (0x28, b'FOGO AMIGO', b'friendly_fire', GORE + 16, (b'DESLIGADO', b'LIGADO')),
    (0x29, b'KAMEHAMEHA', b'kamehameha', KAME, (b'DESLIGADO', b'LIGADO')),
)


def r32(end, target):
    return struct.pack('<i', target - end)


class Code:
    """Montador mínimo: x = bytes, r = instrução com endereço, j = salto curto, jn = longo."""
    def __init__(s, sec, start):
        s.sec = sec; s.a = start + len(sec); s.b = bytearray(); s.w = []

    def x(s, h):
        s.b += bytes.fromhex(h); return s

    def r(s, h, target, tail=''):
        s.x(h); n = len(bytes.fromhex(tail)); s.b += r32(s.a + len(s.b) + 4 + n, target); return s.x(tail)

    def j(s, op, name):
        s.x(op + '00'); s.w.append((len(s.b), name, 1)); return s

    def jn(s, op, name):
        s.x(op + '00000000'); s.w.append((len(s.b), name, 4)); return s

    def at(s, name):
        for p, n, size in s.w:
            if n == name:
                s.b[p-size:p] = (len(s.b) - p).to_bytes(size, 'little', signed=True)
        return s

    def done(s):
        s.end = s.a + len(s.b); s.sec.extend(s.b); s.sec.extend(b'\xcc' * (-len(s.sec) % 16)); return s.a


def add_menu(data, skins):
    e = bytearray(data)
    pe = struct.unpack_from('<I', e, 0x3c)[0]; ns = struct.unpack_from('<H', e, pe+6)[0]
    so = pe + 24 + struct.unpack_from('<H', e, pe+20)[0]
    secs = [(so+40*i,) + struct.unpack_from('<4I', e, so+40*i+8) for i in range(ns)]

    def off(a):
        for h, vs, v, rs, ro in secs:
            if v <= a-B < v+rs: return ro+a-B-v
        raise SystemExit('endereco')

    def put(a, old, new):
        old = bytes.fromhex(old) if isinstance(old, str) else old
        new = bytes.fromhex(new) if isinstance(new, str) else new
        o = off(a); assert e[o:o+len(old)] == old, (hex(a), e[o:o+len(old)].hex()); assert len(new) <= len(old)
        e[o:o+len(old)] = new.ljust(len(old), b'\x90')

    def jump(a, old, target):
        put(a, old, b'\xe9' + r32(a+5, target))

    last = max(secs, key=lambda s: s[2]); NV = (last[2]+0xb000+0xfff) & ~0xfff; N = B+NV
    assert last[4]+last[3] == len(e) and len(e) % 0x200 == 0
    assert any(B+v+vs == SHOT and v+vs+256+256 <= (v+vs+0xfff) & ~0xfff for _, vs, v, _, _ in secs)

    # textos e tabelas
    sec = bytearray(b''.join(n.encode().ljust(16, b'\0') for n, _ in skins))
    count = '%02X' % len(skins); top = '%02X' % (len(skins)-1)

    def add(raw):
        a = N+len(sec); sec.extend(raw); return a
    letters = add(''.join(c for _, c in skins).encode() + b'\0')
    skin_label = add(b'PINTURA DA ARMA\0'); skin_key = add(b'weapon_skin\0')
    labels = [add(o[1] + b'\0') for o in OPTIONS]; keys = [add(o[2] + b'\0') for o in OPTIONS]; mods = add(b'MODS\0')
    sec += b'\0' * (-len(sec) % 16)
    names = [add(b''.join(t.ljust(16, b'\0') for t in o[4])) for o in OPTIONS]
    around = add(struct.pack('<16f', 3.5, .3, 0, 0, -3.5, .3, 0, 0, 0, .3, 3.5, 0, 0, .3, -3.5, 0))
    one, gain, stride = (add(struct.pack('<f', v)) for v in (1, 20, .39))
    most, rate = (add(struct.pack('<3f', *(w*(1.6*n-1) for n in (1, 2, 3)))) for w in (1, 4))
    cruise, rush, climb = (add(struct.pack('<f', v)) for v in (2, 5, 6))
    deep, near = add(struct.pack('<ff', .02, .07)), add(struct.pack('<ff', 0, .02))
    sec += b'\0' * (-len(sec) % 16)
    rows = add(struct.pack('<iiQ', 1, 0x0B, skin_label) + b''.join(struct.pack('<iiQ', 1, o[0], a) for o, a in zip(OPTIONS, labels)))
    pages = add(e[off(0x140C334B0):off(0x140C334B0)+16] + struct.pack('<QQ', mods, 0))
    assert e[off(0x140C334B0):off(0x140C334B0)+16] == e[off(0x140BEE8F0):off(0x140BEE8F0)+16]
    rel = [rows-N+8+16*i for i in range(len(OPTIONS)+1)] + [pages-N, pages-N+8, pages-N+16]
    code = lambda: Code(sec, N)

    # valor de PINTURA DA ARMA: rcx = configurações, r14d = passo
    skin_value = code().x('8B4874 4585F6 7414 4401F1 7905 B9'+top+'000000 83F9'+count+' 7202 31C9 894874 83F9'+count+' 7205 B901000000 C1E104')
    skin_value = skin_value.r('4C8D0D', N).x('4901C9').r('E9', 0x1400A145E).done()
    # valor das outras opções: edi = opção, r14d = passo; opção do jogo segue o caminho original
    values = 0x1400A15E9
    for (n, _, _, var, texts), text in zip(OPTIONS, names):
        size = '%02X' % len(texts)
        k = code().x('83FF%02X' % n).j('74', 'ours').r('E9', values).at('ours').r('8B0D', var).x('4585F6').j('74', 'show')
        k = k.x('4401F1').j('79', 'up').x('B9%02X000000' % (len(texts)-1)).at('up').x('83F9'+size).j('72', 'set').x('31C9').at('set').r('890D', var)
        k = k.at('show').x('83F9'+size).j('72', 'ok').x('31C9').at('ok').x('C1E104').r('4C8D0D', text).x('4901C9').r('E9', 0x1400A145E)
        values = k.done()
    # registro das opções no black.toml: nome, tipo inteiro e onde fica
    k = code()
    for i, (key, var) in enumerate([(skin_key, FLAG)] + [(a, o[3]) for a, o in zip(keys, OPTIONS)]):
        o = [struct.pack('<I', 0x180+24*i+8*j).hex() for j in range(3)]
        k.r('488D15', key).x('488990'+o[0]+' 48C780'+o[1]+'00000000').r('488D15', var).x('488990'+o[2])
    register = k.r('48890D', 0x140DEAB78).r('E9', 0x14009E10E).done()
    vector = struct.pack('<I', 0x180+24*(len(OPTIONS)+1)).hex()
    defaults = code().x('C6412000 C6412100 C7417401000000').r('E9', 0x14009E9B0).done()
    # RESTORE DEFAULTS na página MODS: OURO e o resto em DESLIGADO, e grava
    k = code().x('83F902').j('74', 'ours').r('E9', 0x1400A2F50).at('ours').r('C705', FLAG, '01000000')
    for o in OPTIONS: k.r('C705', o[3], '00000000')
    restore = k.r('E9', 0x140008FF0).done()
    # linhas da página 2, que é MODS: rsi = onde pôr a quantidade
    k = code().x('83F901').j('74', 'keys').x('83F902').j('74', 'ours').r('E9', 0x1400A0FBF).at('keys').r('E9', 0x1400A0F45)
    listing = k.at('ours').x('48C706%02X000000' % (len(OPTIONS)+1)+'').r('488D05', rows).r('E9', 0x1400A0FE6).done()
    # F10: LB e RB passam por três abas
    k = code().r('033D', TAB).x('85FF').j('79', 'up').x('BF02000000').at('up').x('83FF03').j('72', 'ok').x('31FF').at('ok')
    cycle = k.r('E9', 0x1400A3CC4).done()
    # Options: MODS fica embaixo das duas entradas do Recomp
    k = code().r('833D', PAGE, '00').j('74', 'root').x('31C9').r('488D15', 0x140DDC5A0).r('E9', 0x1401039ED).at('root')
    k = k.r('8B0D', 0x140DDC5C0).x('85C9').j('74', 'end').x('F30F10403C F30F58C0 F30F584020').r('4C8B05', MEMORY).r('448B0D', 0x140DDC5B4)
    k = k.x('418D511C F3410F100C10 8D511C F3410F110C10 418D5120 F3410F580410 8D5120 F3410F110410')
    place = k.x('418D5124 410F100410 410F104C1010 8D5124 410F110410 410F114C1010').at('end').x('C3').done()

    # arquivo da skin
    swap = bytes.fromhex('488D0D00000000 428A0C09 884A09')
    tail = bytes.fromhex('8B0A 81C920202020 81F96267317F 75%02X 8B4A06 81C920202020 81F9352E6462 7411 8B4A04 81C920202020 81F9626E732E 75%02X' % (34+len(swap), len(swap)))
    rest = bytes.fromhex('4C89E2 49837C241810 7204 498B1424 4A8D5402F6') + tail + swap
    b2 = bytes.fromhex('4D8B442410 4983F814 72%02X' % len(rest)) + rest
    k = code().r('448B0D', FLAG).x('4183F9'+count+' 7206 41B901000000 4585C9 74%02X' % len(b2))
    p = len(k.b)+len(b2)-len(swap)+3; k.b += b2; k.b[p:p+4] = r32(k.a+p+4, letters)
    skin_file = k.x('807D1801').r('E9', 0x1400616A5).done()

    # explosão no ponto do acerto: rsi = registradores do Xbox, rdi = memória do Xbox
    saved = [('48894424', 0x20, '488B4424'), ('48894C24', 0x28, '488B4C24'), ('48895424', 0x30, '488B5424'), ('4C894424', 0x38, '4C8B4424'),
             ('4C894C24', 0x40, '4C8B4C24'), ('4C895424', 0x48, '4C8B5424'), ('4C895C24', 0x50, '4C8B5C24')]
    guest = range(0, 0x150, 0x10)
    d32 = lambda v: struct.pack('<I', v).hex()
    k = code().x('53 4881EC10020000')
    for s, o, _ in saved: k.x(s + '%02X' % o)
    for i in range(6): k.x('0F11%02X24' % (0x84+8*i) + d32(0x60+16*i))
    for i, g in enumerate(guest): k.x('0F1086'+d32(g)).x('0F118424'+d32(0xC0+16*i))
    # quem atirou é o jogador? já passou 0,07 s desde a última?
    k.x('8B4E14 448B4C0F1C 4585C9').jn('0F84', 'out').x('4283BC0FC400000002').jn('0F85', 'out')
    k.x('8B04250800FE7F 89C2').r('2B15', LAST).x('81FA60AE0A00').jn('0F82', 'out').r('8905', LAST).x('8B87D4452D00')
    # chamada: mundo, ponto, direção, dano, efeito (2), dono do efeito, fere, poupa inimigos; dono 3 = jogador
    k.x('448B440F08 8B5610 83EA28 895610')
    k.x('C7041706791E00 89441704 4489441708')
    for o, v in ((0x0C, 0x2AF550), (0x10, 0x43DD0000), (0x14, 0xD0643000), (0x18, 0x6855DD9A), (0x1C, 0), (0x20, 1), (0x24, 0)):
        k.x('C74417%02X' % o + d32(v))
    k.x('C70602000000 C7460803000000 C786F000000000008040').r('C605', BOOM, '01').x('4889F1 4889FA').r('E8', 0x1407D32D0).r('C605', BOOM, '00').at('out')
    for i, g in enumerate(guest): k.x('0F108424'+d32(0xC0+16*i)).x('0F1186'+d32(g))
    for i in range(6): k.x('0F10%02X24' % (0x84+8*i) + d32(0x60+16*i))
    for _, o, l in saved: k.x(l + '%02X' % o)
    boom = k.x('4881C410020000 5B C3'); boom.done()

    # tiro: opção ligada, dano > 0 e atirador do tipo 2 (jogador) -> vida restante = 0
    k = code().x('8D5020 8B1417').r('448B05', SHOT).x('41FFC8 4183F801').j('77', 'out').x('85D2').j('7E', 'out').x('448D81C4000000 42833C0702').j('75', 'out')
    hit = k.x('448D401C 42C7040700000000').r('833D', SHOT, '02').j('75', 'out').r('E8', boom.a).at('out').r('E9', 0x1407EAE91); hit.done()
    # tiro que pega no escudo: não mata, mas explode
    shield = code().r('833D', SHOT, '02').j('75', 'out').r('E8', boom.a).at('out').x('468B043F 44894608').r('E9', 0x1407EA5E9); shield.done()
    # a explosão do tiro não fere o jogador: r8d = quem foi atingido
    k = code().x('4585C0').j('74', 'skip').r('803D', BOOM, '00').j('74', 'hurt').x('458D88C4000000 42833C0A02').j('74', 'skip')
    spare = k.at('hurt').r('E9', 0x1407906A2).at('skip').r('E9', 0x1407906D9).done()
    # morte causada pelo jogador: em POR MORTE, devolve vida a ele, até o máximo (+3D0h)
    k = code().r('833D', HEALTH, '02').j('75', 'blast').r('833D', LET, '00').j('75', 'blast').x('8D8BE8000000 8B0C0F 85C9').j('74', 'blast')
    k = k.x('83BC0FC400000002').j('75', 'blast').x('83BC0F8403000000').j('75', 'blast').x('4883EC10 0F110424 F30F10840FF0020000')
    k = k.r('F30F5805', gain).x('F30F5D840FD0030000 F30F11840FF0020000 0F100424 4883C410').at('blast')
    # e, em EXPLOSIVO, morte 2 (explosão) primeiro na fila, com força 160
    k = k.r('833D', SHOT, '02').j('75', 'out').x('8D8BE8000000 8B0C0F 85C9').j('74', 'out').x('81C1C4000000 833C0F02').j('75', 'out')
    k = k.x('8D8B7C050000 8B140F 8D949358050000 C7041702000000 FF040F 8D8BD0000000 C7040F00002043').at('out')
    throw = k.x('418D5618 8B461C').r('E9', 0x140858EDC).done()

    # a cada quadro, granadas em 9 e a reserva das outras armas no limite de cada munição
    k = code().x('8B8AD4452D00')
    # vida infinita: jogador vivo com a vida no máximo e a proteção do jogo (+8F2h) ligada
    k = k.r('833D', HEALTH, '01').j('75', 'mortal').x('83BC0AB403000000').j('75', 'rain').x('8B840A00040000 85C0').j('74', 'rain')
    k = k.x('89840A20030000 C6840A2209000001').r('C705', SAFE, '01000000').j('EB', 'rain').at('mortal')
    k = k.r('833D', SAFE, '00').j('74', 'rain').x('C6840A2209000000').r('C705', SAFE, '00000000').at('rain')
    k = k.r('833D', RAIN, '01').j('75', 'ammo').x('66C7840AB60200000900').at('ammo')
    k = k.r('833D', AMMO, '00').jn('0F84', 'out').x('48B8' + struct.pack('<4H', 100, 120, 500, 500).hex() + '4889840AA8020000')
    k = k.x('C7840AB0020000' + struct.pack('<2H', 50, 12).hex() + '66C7840AB40200003C00 C7840AB8020000' + struct.pack('<2H', 600, 60).hex())
    # as duas armas do jogador deixam de contar como vazias
    k = k.x('8B840AC8020000 85C0').jn('0F84', 'out')
    # e, em SEM RECARGA, ficam com o pente cheio
    for slot, end in (('448B0402', 'second'), ('448B440204', 'out')):
        k = k.x(slot + '4585C0').jn('0F84', end).x('42C684020B01000000').r('833D', AMMO, '02').jn('0F85', end)
        k = k.x('468B8C02F4000000 4585C9').jn('0F84', end).x('468B540A08 4585D2').jn('0F84', end)
        k = k.x('468B541260 664689540A18').at(end)
    refill = k.r('E9', 0x14057A152).done()
    # bala gasta: em SEM RECARGA, o pente do jogador volta ao tamanho cheio. O jogo gasta em dois
    # pontos iguais, um com a memória em rdi e outro em r12
    def spend(who, side, info, size, fill, dec, tail, back):
        k = code().r('833D', AMMO, '02').j('75', 'out').x(who + side).j('75', 'out')
        k = k.x(info + size + fill).j('EB', 'end').at('out').x(dec).at('end')
        return k.x(tail).r('E9', back).done()
    spend_rdi = spend('448B8407F0000000', '4283BC07C400000002', '448B440FF0', '468B440760', '664489040F', '66FF0C0F', '8B0C17', 0x14080D5DD)
    spend_r12 = spend('458B8404F0000000', '4383BC04C400000002', '458B440CF0', '478B440460', '664589040C', '6641FF0C0C', '418B0C14', 0x14080D1F8)
    # direção da bala: sem abertura e sem ímã da mira, o jogo mira no centro
    k = code().x('56 57 53 4883EC30 4889D7 8B4118 8B5C020C 8B740204')
    k = k.x('8B441F08 89442420 C7441F0800000000 8B441F28 89442424 C7441F2800000000 0FB644373C 89442428 C644373C00')
    k = k.r('E8', 0x140795B60).x('8B442420 89441F08 8B442424 89441F28 8A442428 8844373C')
    straight = k.x('4883C430 5B 5F 5E C3'); straight.done()
    k = code().r('833D', RECOIL, '01').j('75', 'out').x('80790800').j('74', 'out').x('8B4118 8B44020C 833C0201').j('7F', 'out')
    aim = k.r('E9', straight.a).at('out').r('E9', 0x140795B60).done()
    # tranco da câmera
    k = code().r('833D', RECOIL, '01').j('75', 'out').x('8B4104 C78402C404000000000000').at('out')
    kick = k.r('E9', 0x1407E5E80).done()
    # pulo: antes de o jogo procurar o chão, um toque no Espaço (20h) com o jogador vivo e no chão
    # põe a velocidade vertical em 4,9 m/s. Com gravidade 12, sobe 1 metro. Em DUPLO, vale mais um
    # toque no ar, desde que a gravidade esteja agindo
    k = code().x('56 57 4883EC28 4889CE 4889D7 8B4E18 80BC0FA003000001').j('75', 'key').r('C705', AIR, '00000000').at('key')
    k = k.x('B920000000').r('FF15', 0x140D60CF8).x('0FB7C0 C1E80F').r('8705', HELD).r('3B05', HELD).j('73', 'out')
    k = k.x('8B4E18 83BC0F8403000000').j('75', 'out').x('80BC0FA003000001').j('74', 'up')
    k = k.r('833D', JUMP, '02').j('75', 'out').x('80BC0FA703000000').j('75', 'out').r('833D', AIR, '00').j('75', 'out').r('C705', AIR, '01000000')
    k = k.at('up').x('C7840FE4020000CDCC9C40').at('out').x('4889F1 4889FA 4883C428 5F 5E')
    leap = k.r('E9', 0x1407CFB50); leap.done()
    k = code().r('833D', JUMP, '00').j('74', 'out').x('8B4118 83BC02C400000002').j('75', 'out').r('E9', leap.a)
    ground = k.at('out').r('E9', 0x1407CFB50).done()
    # subindo a mais de 0,1 m/s, o apoio dos pés no chão não conta, senão o jogo cancela o pulo
    k = code().r('833D', JUMP, '00').j('75', 'on').r('833D', FLIGHT, '00').j('74', 'out').at('on').x('8B01 81BC02E4020000CDCCCC3D').j('7E', 'out').x('C60100 83411004 C3')
    support = k.at('out').r('E9', 0x1407A1780).done()
    # corrida: o jogo calcula a velocidade pelo controle e ela é multiplicada em seguida. Vale com o
    # Shift (10h) apertado, o controle mais de 60% para a frente, de pé, sem atirar nem mirar. O
    # ganho sobe e desce aos poucos, em 0,25 s
    k = code().x('56 57 4883EC28 4889CE 4889D7 8B4610 8B440704 89442420').r('E8', 0x14078C5A0).x('0F57DB')
    k = k.r('8B05', SPRINT).x('FFC8 89442424 83F803').j('72', 'on').r('F30F111D', PACE).jn('E9', 'end').at('on')
    k = k.x('817C24209A99193F').j('7E', 'slow').x('8B4E18 807C0F4000').j('75', 'slow').x('807C0F4100').j('75', 'slow')
    k = k.x('8B940F8C000000 8B84179C020000 80BC070601000000').j('75', 'slow').x('B910000000').r('FF15', 0x140D60CF8).x('6685C0').j('79', 'slow')
    k = k.x('8B442424').r('488D0D', most).x('F30F101481').j('EB', 'step').at('slow').x('0F57D2').at('step')
    k = k.x('8B87D4452D00 F30F104C071C 8B442424').r('488D0D', rate).x('F30F590C81').r('F30F1005', PACE).x('0F2EC2').j('77', 'down')
    k = k.x('F30F58C1 F30F5DC2').j('EB', 'keep').at('down').x('F30F5CC1 F30F5FC2').at('keep').r('F30F1105', PACE)
    # em poucos quadros por segundo o passo fica em 39 cm, para ninguém atravessar parede
    k = k.r('F30F5805', one).x('8B4E18 F30F104C0F20 F30F59C1 8B87D4452D00').r('F30F1015', stride).x('F30F5E54071C F30F5DC2 F30F5FC1 F30F11440F20')
    dash = k.at('end').x('4883C428 5F 5E C3'); dash.done()
    # cadência: no intervalo entre tiros (estados 1 a 3), o relógio da arma do jogador anda mais
    k = code().x('F30F5CC8').r('833D', RATE, '00').j('74', 'out').x('50 418D43FF 83F802').j('77', 'pop')
    k = k.x('8B840FF0000000 83BC07C400000002').j('75', 'pop').x('F30F5CC8').r('833D', RATE, '01').j('74', 'pop').x('F30F5CC8')
    fast = k.at('pop').x('58').at('out').x('F30F118EE0000000').r('E9', 0x14080D97A).done()
    # troca de arma: rbx = armas do jogador. A tabela do jogo diz quantas armas existem e a ação 0Eh
    # diz o lado. Depois, o mesmo pedido de quem pega uma arma do chão: nome, tipo, pente e espera
    k = code().x('53 56 57 4883EC30 4889CE 4889D7 8B1E 837C1F3800').jn('0F85', 'done').x('8B441F24 85C0').jn('0F84', 'done')
    k = k.x('8B461C 89442420 C7461C0E000000 8B4610 83E804 894610 C7040736CC1E00 4889F1 4889FA').r('E8', 0x140804190)
    k = k.x('8B442420 89461C 8B8ED0000000 31C0 85C9 0F9FC0 8D4C00FF 8B87D0122D00 8B0407 440FB6440701 448B4C0704')
    k = k.x('8B541F24 0FBE0417 01C8').j('79', 'up').x('418D40FF').at('up').x('4439C0').j('72', 'ok').x('31C0').at('ok')
    k = k.x('88441F44 C1E005 4401C8 8B0C07 894C1F30 8B4C0704 894C1F34 8B4C0708 C78417D80000000B000000')
    # pente cheio e pelo menos mais um na reserva
    k = k.x('0FB7440F60 6689441F40 8B4C0F64 8D0C4B 6639040F').j('73', 'full').x('6689040F').at('full')
    k = k.x('C7441F3C0000003F C7441F3801000000 C6441F4501 8B4C1F20 833C0F00').j('74', 'done').x('837C0F0400').j('74', 'done')
    cycle_all = k.r('C705', SWAP, '01000000').at('done').x('83461004 4883C430 5F 5E 5B C3'); cycle_all.done()
    k = code().r('833D', ARMS, '01').j('75', 'out').r('E9', cycle_all.a).at('out').x('8B01 448D4038').r('E9', 0x140734EC6)
    arms = k.done()
    k = code().r('833D', SWAP, '00').j('74', 'out').r('C705', SWAP, '00000000').x('83411018 C3').at('out')
    drop = k.r('E9', 0x1407D42A0).done()
    # explosão da granada do jogador (dono 3): raio 13, dano 728 e quatro explosões só de efeito em volta
    k = code().x('53 4154 4883EC28 8B4610 8B5C0708 C744071000003644 C786F000000000005041').r('C605', BOOM, '01').r('E8', 0x1407D32D0)
    k = k.x('8B4610 89442420 4531E4')
    loop = len(k.b)
    k.x('8B442420 83E820 83E0F0 0F10041F').r('488D0D', around).x('4A0F100C21').x('0F58C1 0F110407 8D50D8 895610')
    k.x('C7041706791E00 8B8FD4452D00 894C1704 89441708')
    for o, v in ((0x0C, 0x2AF550), (0x10, 0), (0x14, 0x5E980000), (0x18, 0x6855DD90), (0x1C, 0), (0x20, 0), (0x24, 0)):
        k.x('C74417%02X' % o + d32(v))
    k.x('C7060D000000 C7460803000000 C786F00000000000E040 4889F1 4889FA').r('E8', 0x1407D32D0).x('4983C410 4983FC40 0F82')
    k.b += struct.pack('<i', loop - len(k.b) - 4)
    rain = k.x('8B442420 894610').r('C605', BOOM, '00').x('4883C428 415C 5B C3'); rain.done()
    k = code().r('833D', RAIN, '01').j('75', 'out').x('83790803').j('75', 'out').r('E9', rain.a).at('out')
    grenade = k.r('E9', 0x1407D32D0).done()
    # web.c, gore.c, kame.c e crowd.c já compilados, cada um com a tabela de desempilhamento dele
    rows = []
    def native(name, parts):
        blob = (Path(__file__).resolve().parent / name).read_bytes(); *start, funcs = struct.unpack_from('<%dI' % (parts+1), blob); p = 4*parts+4
        table = [struct.unpack_from('<3I', blob, p+12*i) for i in range(funcs)]; base = add(blob[p+12*funcs:]); sec.extend(b'\0' * (-len(sec) % 16))
        for u in {u for _, _, u in table if sec[base-N+u] & 0x20}:
            q = base-N+u+4+2*((sec[base-N+u+2]+1) & ~1); struct.pack_into('<3I', sec, q, *(x+base-B for x in struct.unpack_from('<3I', sec, q)))
        rows.extend(tuple(x+base-B for x in row) for row in table)
        return [base+x for x in start]
    step, sketch = native('web.bin', 2); tick, blood, hurt, blast, body, shot, burst, free, line, punch = native('gore.bin', 10)
    beam, hands, shine = native('kame.bin', 3)

    crowd, = native('crowd.bin', 1)
    # mais inimigos: guarda registradores e argumentos, cria o original e repete nos lugares livres que crowd.c acha em volta
    def move(k, load, store):
        k.x('31C9'); p = len(k.b); k.x(load + store + '83C110 81F950010000 72'); k.b.append((p - len(k.b) - 1) & 255)
    host = lambda o, w: ('0F11840C' if w else '0F10840C') + d32(o)
    k = code().x('53 56 57 4154 4881EC28030000 4889CE 4889D7')
    move(k, '0F10040E', host(0x20, 1)); k.x('8B5E10')
    for i in range(3): k.x('0F10441F%02X 0F118424' % (16*i) + d32(0x2C0+16*i))
    k.x('4889F1 4889FA').r('E8', 0x140709B00).x('833E00').jn('0F84', 'end')
    move(k, '0F10040E', host(0x170, 1)); k.x('C784241803000000000000'); again = len(k.b)
    k.x('8B8780192D00 83BC07B87900000C').jn('0F83', 'full')
    move(k, host(0x20, 0), '0F11040E')
    for i in range(3): k.x('0F108424' + d32(0x2C0+16*i) + '0F11441F%02X' % (16*i))
    k.x('448B642438 420F10442710 0F118424F0020000 4889F1 4889FA').r('4C8D05', B).x('4C8D8C24F0020000').r('E8', crowd).x('85C0').j('74', 'none')
    k.x('4889F1 4889FA').r('E8', 0x140709B00).x('0F108424F0020000 420F11442710').at('none')
    k.x('FF842418030000 8B842418030000').r('3B05', ENEMIES).x('0F82'); k.b += struct.pack('<i', again - len(k.b) - 4)
    k.at('full'); move(k, host(0x170, 0), '0F11040E')
    twin = k.at('end').x('4881C428030000 415C 5F 5E 5B C3'); twin.done()
    k = code().r('8B05', ENEMIES).x('FFC8 83F801').j('77', 'out').r('E9', twin.a).at('out')
    spawn = k.r('E9', 0x140709B00).done()

    # raio x: rcx = registradores do Xbox, rdx = memória do Xbox; o 5º argumento é um pedaço do dono do modelo
    model = code().x('56574883EC38').r('E9', 0x14063ca56).done()
    inner = code().r('4C8D05', B).r('4C8D0D', model).r('E9', body).done()
    k = code().x('4531C0').r('833D', RAY, '01').j('75', 'set').x('8B4110 8B440214 85C0').j('79', 'set')
    k = k.x('2DC8020000 448B0C02 4181E900C02800 4181F900100000').j('73', 'set')
    k = k.x('448B8C02C4000000 4183F902').j('74', 'player').x('4183F901').j('75', 'set').x('83BC029C03000001').j('75', 'set')
    k = k.x('83BC028403000000').j('75', 'set').x('41FFC0').j('EB', 'set').at('player').x('41B802000000').at('set')
    draw = k.r('448905', OWNER).x('4883EC28').r('4C8D05', B).r('4C8D0D', inner).r('E8', hands).r('C705', OWNER, '00000000').x('4883C428 C3'); draw.done()
    # a marca vai num campo da ficha do desenho que só a limpeza de tela usa
    ticket = code().x('0F11442468').r('8B05', OWNER).x('89442468').r('E9', 0x1400E1EA7).done()
    reader = code().x('418B4528').r('8905', DRAWN).x('41837D1000').r('E9', 0x1400E3396).done()
    k = code().r('F20F1005', 0x140BF4E20).r('833D', DRAWN, '01').j('72', 'out').r('F20F1005', deep).j('74', 'out')
    depth = k.r('F20F1005', near).at('out').r('E9', 0x1400CCF2F).done()

    # o desenho entra no fim dos rastros das balas, antes de o jogo desfazer os ajustes deles
    k = code().x('56 57 4883EC28 4889CE 4889D7').r('4C8D05', B).r('E8', blood).x('4889F1 4889FA').r('4C8D05', B).r('E8', sketch).x('4889F1 4889FA').r('4C8D05', B).r('E8', shine).x('4889F1 4889FA 4883C428 5F 5E')
    thread = k.r('E9', 0x1403F8C70); thread.done()
    wounds = [code().r('4C8D05', B).r('E9', x).done() for x in (hurt, blast, shot, burst, free, line, punch)]

    # sem colisão, só com o controle normal do jogador, que fica em +4F0h (os outros são de cenas e armas fixas)
    # rsi = registradores do Xbox, rdi = memória, ebx = pessoa, ebp = controle dela
    k = code().x('53 55 56 57 4883EC48 4889CE 4889D7').r('4C8D05', B).r('E8', tick).x('4889F1 4889FA').r('4C8D05', B).r('E8', beam).x('4889F1 4889FA 8B5E04 83BC1FC400000002').jn('0F85', 'orig')
    k = k.r('833D', CLIP, '01').j('74', 'on').r('C705', LANDED, '00000000').jn('E9', 'stop').at('on')
    k = k.x('B942000000').r('FF15', 0x140D60CF8).x('0FB7C0 C1E80F 89C1').r('8705', KEY_B).x('39C1').j('76', 'same').r('8335', LANDED, '01').at('same')
    k = k.r('833D', LANDED, '00').jn('0F85', 'stop').x('83BC1F8403000000').jn('0F85', 'stop')
    k = k.x('8BAC1F24030000 8D83F0040000 39E8').jn('0F85', 'stop')
    # corpo físico: posição em +10h, velocidade em +20h
    k = k.x('8B841FB4000000 85C0').jn('0F84', 'orig')
    for o in ('34', '0C', '58'): k.x('8B4407' + o + '85C0').jn('0F84', 'orig')
    k = k.x('488D1407 4889542420 80BC1FA703000000').j('75', 'busy')
    k = k.x('0F104210 0F108C1FA0000000 0F5CC1').r('0F1105', BODY).r('C705', FLYING, '01000000').x('C6841FA703000001').j('EB', 'go')
    k = k.at('busy').r('833D', FLYING, '00').jn('0F84', 'orig')
    # sem busca de chão nem queda; direção = frente da mira x controle - lado x controle
    k = k.at('go').x('C6841FA303000000 C7841FE402000000000000 F30F10842FF8000000 0FC6C000 0F108C1FF0000000 0F59C1')
    k = k.x('F30F108C2FF0000000 0FC6C900 0F10941FD0000000 0F59CA 0F5CC1 0F11442430')
    k = k.x('B910000000').r('FF15', 0x140D60CF8).x('6685C0').r('F30F100D', cruise).j('79', 'pace').r('F30F100D', rush).at('pace')
    k = k.x('0FC6C900 0F10442430 0F59C1 0F11442430 B920000000').r('FF15', 0x140D60CF8).x('6685C0').j('79', 'level')
    k = k.x('F30F10442434').r('F30F5805', climb).x('F30F11442434').at('level')
    k = k.x('8B4610 F30F104C0704 0FC6C900 0F10442430 0F59C1 0F108C1FA0000000 0F58C1')
    k = k.x('8B841FAC000000 0F11841FA0000000 89841FAC000000')
    k = k.x('488B542420').r('0F100D', BODY).x('0F58C1 8B421C 0F114210 89421C 31C0 48894220 894228')
    # o passo do jogo roda com velocidade zero, só para registrar a posição nova
    k = k.x('8B442F20 89442428 C7442F2000000000 4889F1 4889FA').r('E8', 0x14080ea70).x('8B442428 89442F20').j('EB', 'end')
    k = k.at('stop').r('833D', FLYING, '00').j('74', 'orig').r('C705', FLYING, '00000000')
    k = k.x('8B841F24030000 8D8BF0040000 39C8').j('75', 'orig').x('C6841FA703000000 C6841FA303000001')
    ghost = k.at('orig').x('4889F1 4889FA').r('4C8D05', B).r('E8', step).at('end').x('4883C448 5F 5E 5D 5B C3'); ghost.done()

    # som lido do disco: por um instante o canal pode estar sem áudio, e o jogo lia assim mesmo e travava.
    # Agora ele responde "ainda não está pronto", com a frequência comum de 16000
    ready = code().x('8B4104 83C018 833C0200').j('74', 'no').r('E9', 0x1401135D6).at('no').x('C70100000000 83411004 C3').done()
    pitch = code().x('41B9803E0000 4585C0').j('74', 'out').x('468B4C0210').at('out').r('E9', 0x1403BEAB2).done()
    k = code().x('8B4104 837C021800').j('74', 'no').r('E9', 0x1403BE800).at('no').x('C701007D0000 83411004 C3'); flow = k.done()

    # ligações no código original
    jump(0x14080f830, b'\xe9'+r32(0x14080f835, 0x14080ea70), ghost.a)
    put(0x140622DBC, b'\xe9'+r32(0x140622DC1, 0x1403F8C70), b'\xe9'+r32(0x140622DC1, thread.a))
    jump(0x14063ca50, '56574883EC38', draw.a)
    jump(0x1407EB390, b'\xe9'+r32(0x1407EB395, 0x1407EA340), wounds[0])
    jump(0x1407D01E0, b'\xe9'+r32(0x1407D01E5, 0x1407CFB60), wounds[1])
    put(0x1407C4DEF, b'\xe8'+r32(0x1407C4DF4, 0x1407C4390), b'\xe8'+r32(0x1407C4DF4, wounds[2]))
    jump(0x1407D32D0, b'\xe9'+r32(0x1407D32D5, 0x1407D2A90), wounds[3])
    jump(0x1407A2200, b'\xe9'+r32(0x1407A2205, 0x1407A1E90), wounds[4])
    jump(0x1405E86A0, b'\xe9'+r32(0x1405E86A5, 0x1405E8530), wounds[5])
    jump(0x1407D06C0, b'\xe9'+r32(0x1407D06C5, 0x1407D01F0), wounds[6])
    # onde o jogo ignora o dano na equipe (tiro e explosão) e em aliados (coronhada): LET libera
    k = code().x('83FD03').j('73', 'go').r('833D', LET, '00').j('75', 'go').r('E9', 0x1407EA4E0).at('go').r('E9', 0x1407EA8F3)
    jump(0x1407EA4D7, '83FD03'+(b'\x0f\x83'+r32(0x1407EA4E0, 0x1407EA8F3)).hex(), k.done())
    k = code().x('4183F903').j('73', 'go').r('833D', LET, '00').j('75', 'go').r('E9', 0x1407CFDA8).at('go').r('E9', 0x1407CFD77)
    jump(0x1407CFD71, '4183F9037231', k.done())
    k = code().x('4585D2').j('75', 'go').r('833D', LET, '00').j('75', 'go').r('E9', 0x1407D0614).at('go').r('E9', 0x1407D0252)
    jump(0x1407D0249, '4585D2'+(b'\x0f\x84'+r32(0x1407D0252, 0x1407D0614)).hex(), k.done())
    jump(0x1401135D0, '8B410483C018', ready)
    jump(0x1403BEAAA, '4183C010468B0C02', pitch)
    jump(0x1403BEA00, b'\xe9'+r32(0x1403BEA05, 0x1403BE800), flow)
    jump(0x1400E1EA2, '0F11442468', ticket)
    jump(0x1400E3391, '41837D1000', reader)
    jump(0x1400CCF27, b'\xf2\x0f\x10\x05'+r32(0x1400CCF2F, 0x140BF4E20), depth)
    jump(0x14057A14C, '8B8AD4452D00', refill)
    jump(0x14080D5D6, '66FF0C0F8B0C17', spend_rdi)
    jump(0x14080D1EF, '6641FF0C0C418B0C14', spend_r12)
    put(0x1407C6467, b'\xe8'+r32(0x1407C646C, 0x140795B60), b'\xe8'+r32(0x1407C646C, aim))
    jump(0x1407E6FC0, b'\xe9'+r32(0x1407E6FC5, 0x1407E5E80), kick)
    put(0x1407D1093, b'\xe8'+r32(0x1407D1098, 0x1407CFB50), b'\xe8'+r32(0x1407D1098, ground))
    put(0x1407D13BB, b'\xe8'+r32(0x1407D13C0, 0x1407A1780), b'\xe8'+r32(0x1407D13C0, support))
    jump(0x14080D96E, 'F30F5CC8F30F118EE0000000', fast)
    jump(0x140734EC0, '8B01448D4038', arms)
    put(0x1407DB3C7, b'\xe8'+r32(0x1407DB3CC, 0x1407D42A0), b'\xe8'+r32(0x1407DB3CC, drop))
    put(0x140803A89, b'\xe8'+r32(0x140803A8E, 0x14078C5A0), b'\xe8'+r32(0x140803A8E, dash.a))
    put(0x1407DD7ED, b'\xe8'+r32(0x1407DD7F2, 0x1407D32D0), b'\xe8'+r32(0x1407DD7F2, grenade))
    jump(0x140709E20, b'\xe9'+r32(0x140709E25, 0x140709B00), spawn)
    jump(0x1400616A0, '90807D1801', skin_file)
    jump(0x14009E107, b'\x48\x89\x0d'+r32(0x14009E10E, 0x140DEAB78), register)
    put(0x14009DEA5, 'B980010000', 'B9'+vector)
    put(0x14009DEBA, '4881C180010000', '4881C1'+vector)
    jump(0x14009E9A8, 'C6412000C6412100', defaults)
    J = 0x140BEE2F0; put(J+28, struct.pack('<i', 0x1400A15E9-J), struct.pack('<i', skin_value-J))
    put(0x1400A154D, b'\x0f\x87'+r32(0x1400A1553, 0x1400A15E9), b'\x0f\x87'+r32(0x1400A1553, values))
    jump(0x1400A2F40, b'\xe9'+r32(0x1400A2F45, 0x1400A2F50), restore)
    jump(0x1400A0F40, '83F901757A', listing)
    jump(0x1400A3CBB, b'\x03\x3d'+r32(0x1400A3CC1, TAB)+b'\x83\xe7\x01', cycle)
    put(0x1400A3D92, '4183FF02', '4183FF03')
    put(0x1400A3D68, b'\x4c\x8d\x35'+r32(0x1400A3D6F, 0x140BEE8F0), b'\x4c\x8d\x35'+r32(0x1400A3D6F, pages))
    for a, op in ((0x140102D03, b'\x48\x8d\x0d'), (0x14010322F, b'\x48\x8d\x35'), (0x140104087, b'\x48\x8d\x0d'), (0x14010573D, b'\x48\x8d\x0d')):
        put(a, op+r32(a+7, 0x140C334B0), op+r32(a+7, pages))
    put(0x140C33338, '02000000', '03000000')
    put(0x140102298, b'\x48\x8d\x3d'+r32(0x14010229F, 0x140DDC5C0), b'\x48\x8d\x3d'+r32(0x14010229F, 0x140DDC5C4))
    jump(0x1401039C7, b'\x31\xc9\x48\x8d\x15'+r32(0x1401039D0, 0x140DDC5A0), place)
    # pausa: PAGE vai de Recomp para MODS e depois para o teclado
    put(0x140103D75, b'\xb8\x03\0\0\0\x2b\x05'+r32(0x140103D80, PAGE)+b'\x89\x05'+r32(0x140103D86, PAGE),
        b'\xff\x0d'+r32(0x140103D7B, PAGE)+b'\x75\x07\xc6\x05'+r32(0x140103D84, PAGE)+b'\x03')
    jump(0x1407EAE8B, '8D50208B1417', hit.a)
    jump(0x1407EA5E1, '468B043F44894608', shield.a)
    jump(0x14079069D, '4585C07437', spare)
    jump(0x140858ED5, '418D56188B461C', throw)

    # tabela de desempilhamento, para o Windows saber atravessar o código que chama a explosão
    boom_info = add(bytes.fromhex('01080300 08014200 01300000')) - B
    rain_info = add(bytes.fromhex('01070300 074203C0 01300000')) - B; twin_info = add(bytes.fromhex('010C0600 0C016500 05C00370 02600130')) - B
    aim_info = add(bytes.fromhex('01070400 07520330 02700160')) - B
    leap_info = add(bytes.fromhex('01060300 06420270 01600000')) - B
    ghost_info = add(bytes.fromhex('01080500 08820470 03600250 01300000')) - B
    draw_info = add(bytes.fromhex('01040100 04420000')) - B
    arms_info = add(bytes.fromhex('01070400 07520370 02600130')) - B
    pv, pz = struct.unpack_from('<II', e, pe+24+112+24)
    h, vs, v, rs, ro = next(s for s in secs if s[2] == pv); assert vs == pz
    parent = next(e[o:o+12] for o in range(ro, ro+pz, 12) if struct.unpack_from('<I', e, o)[0] == 0x7EA340)
    chain = add(b'\x21\0\0\0' + parent) - B
    ent = b''.join(struct.pack('<3I', c.a-B, c.end-B, u) for c, u in ((boom, boom_info), (hit, chain), (shield, chain), (rain, rain_info), (twin, twin_info), (straight, aim_info), (leap, leap_info), (dash, leap_info), (cycle_all, arms_info), (draw, draw_info), (ghost, ghost_info), (thread, leap_info)))
    ent += b''.join(struct.pack('<3I', *row) for row in rows)
    ent = b''.join(sorted((ent[i:i+12] for i in range(0, len(ent), 12)), key=lambda x: struct.unpack_from('<I', x)[0]))
    # a tabela original não tem sobra para tantas linhas: a cópia completa fica na .skin
    struct.pack_into('<II', e, pe+24+112+24, add(bytes(e[ro:ro+pz])+ent)-B, pz+len(ent))

    # realocações das tabelas novas
    h, vs, v, rs, ro = last; dd = pe+24+112+40; rv, rz = struct.unpack_from('<II', e, dd); assert rv == v
    ent = [0xA000 | x for x in rel]; ent += [0] * (len(ent) % 2)
    blk = struct.pack('<II', NV, 8+2*len(ent)) + struct.pack('<%dH' % len(ent), *ent)
    p = ro+rz; assert rz+len(blk) <= rs and not any(e[p:p+len(blk)]); e[p:p+len(blk)] = blk
    struct.pack_into('<I', e, dd+4, rz+len(blk)); struct.pack_into('<I', e, h+8, max(vs, rz+len(blk)))
    # nova seção
    ROOM = 0x70000; hd = so+40*ns; assert not any(e[hd:hd+40]) and hd+40 <= 0x400 and len(sec) <= ROOM
    size = len(sec); sec += b'\0' * (-len(sec) % 0x200)
    struct.pack_into('<8sIIIIIIHHI', e, hd, b'.skin', size, NV, len(sec), len(e), 0, 0, 0, 0, 0x60000020)
    struct.pack_into('<H', e, pe+6, ns+1); struct.pack_into('<I', e, pe+24+56, NV+ROOM); struct.pack_into('<I', e, pe+24+64, 0)
    return bytes(e+sec)
