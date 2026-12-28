"""Compila web.c, gore.c, kame.c e crowd.c, cada um num .bin. Só é preciso rodar de novo se eles mudarem; pede o Visual C++.

Cada .bin tem: onde começa cada função de PARTS, quantas linhas há na tabela de desempilhamento, a tabela e o código.
"""
import struct, subprocess, tempfile
from pathlib import Path

PARTS = {"web": ("step", "draw"), "gore": ("tick", "paint", "hurt", "blast", "model", "shot", "boom", "release", "enqueue", "punch"), "kame": ("beam", "hands", "shine"), "crowd": ("place",)}
HERE = Path(__file__).resolve().parent
VC = sorted(Path("C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC").glob("*"))[-1] / "bin/Hostx64/x64"


def build(name, exports):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([VC / "cl.exe", "/nologo", "/c", "/O2", "/Ob1", "/GS-", "/fp:fast", "/utf-8", "/W3", "/WX", f"/Fo{t}/{name}.obj", HERE / f"{name}.c"], check=True)
        subprocess.run([VC / "link.exe", "/nologo", "/DLL", "/NOENTRY", "/NODEFAULTLIB", "/MERGE:.rdata=.text", *("/EXPORT:" + x for x in exports), f"/OUT:{t}/{name}.dll", f"{t}/{name}.obj"], check=True)
        d = Path(t, f"{name}.dll").read_bytes()
    pe = struct.unpack_from("<I", d, 60)[0]; n = struct.unpack_from("<H", d, pe+6)[0]; o = pe+24+struct.unpack_from("<H", d, pe+20)[0]
    secs = {d[o+40*i:o+40*i+8].rstrip(b"\0"): struct.unpack_from("<4I", d, o+40*i+8) for i in range(n)}
    assert set(secs) <= {b".text", b".pdata", b".data"} and secs.get(b".data", (0,))[0] <= 16, secs
    size, base, _, raw = secs[b".text"]; code = bytearray(d[raw:raw+size])
    ex = struct.unpack_from("<I", d, pe+24+112)[0] - base
    names, funcs, texts, order = struct.unpack_from("<I", code, ex+24)[0], *struct.unpack_from("<3I", code, ex+28)
    where = {}
    for i in range(names):
        a = struct.unpack_from("<I", code, texts-base+4*i)[0]-base; k = struct.unpack_from("<H", code, order-base+2*i)[0]
        where[bytes(code[a:code.index(0, a)])] = struct.unpack_from("<I", code, funcs-base+4*k)[0]-base
    size, _, _, raw = secs[b".pdata"]; table = [struct.unpack_from("<3I", d, raw+i) for i in range(0, size, 12)]
    for u in {u-base for _, _, u in table if code[u-base] & 0x20}:      # pedaço de outra função: traz a linha dela junto
        k = u + 4 + 2*((code[u+2]+1) & ~1); struct.pack_into("<3I", code, k, *(x-base for x in struct.unpack_from("<3I", code, k)))
    (HERE / f"{name}.bin").write_bytes(b"".join(struct.pack("<I", where[x.encode()]) for x in exports) + struct.pack("<I", len(table))
                                   + b"".join(struct.pack("<3I", *(x-base for x in row)) for row in table) + code)
    print(f"{name}.bin:", len(code), "bytes,", len(table), "funções")


if __name__ == "__main__":
    for part in PARTS.items():
        build(*part)
