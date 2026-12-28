"""Instala no BLACK o menu MODS e as skins das armas.

Feche o jogo antes.
Instalar: python instalar.py
Desfazer: python instalar.py desfazer
Cada fase recebe também as armas que só existem em outras, para a opção ALL WEAPONS. A lista do que
foi acrescentado fica em "originais/armas_ligadas.txt", e o desfazer apaga só o que está nela.
Os originais ficam em "originais" e em "BLACK.exe.original", ao lado deste arquivo.
"""
import hashlib, os, shutil, sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from menu_mods import add_menu
from skins import SKINS, make_skins

HERE = Path(__file__).resolve().parent
GAME_DIR = HERE.parent.parent
LEVELS = GAME_DIR / "assets/levels"
ORIGINALS = HERE / "originais"
GAME = GAME_DIR / "BLACK.exe"
GAME_ORIGINAL = HERE / "BLACK.exe.original"
LINKED = ORIGINALS / "armas_ligadas.txt"
GAME_MD5 = "6e48c14632899222d09afb04525da9ff"
WEAPONS = "ak5 as5 hv5 gk5 ps5 sh5 sm5 sn5 mg5 mc5 rm5 p95 m45 mp5 bns".split()


def original(weapon):
    return (ORIGINALS / f"bg1_{weapon}.db").read_bytes()


def paint_weapon(weapon):
    return make_skins(original(weapon))


def replace(path, data):
    """Grava num arquivo novo e troca de uma vez, para nunca deixar pela metade."""
    temp = path.with_name(path.name + ".novo")
    temp.write_bytes(data)
    os.replace(temp, path)


def share(source, path):
    """As fases usam a mesma arma: um só conteúdo no disco para todas."""
    temp = path.with_name(path.name + ".novo")
    temp.unlink(missing_ok=True)
    os.link(source, temp)
    path.unlink(missing_ok=True)
    os.replace(temp, path)


def complete_levels():
    """Dá a todas as fases todas as armas, sem gastar disco. Os arquivos são iguais entre as fases."""
    source = {p.name.lower(): p for p in sorted(LEVELS.glob("*/fpguns/*")) if p.suffix.lower() in (".db", ".wdd")}
    missing = [folder / name for folder in sorted(LEVELS.glob("*/fpguns")) for name in source if not (folder / name).exists()]
    known = LINKED.read_text("utf-8").split() if LINKED.exists() else []
    added = [p.relative_to(LEVELS).as_posix() for p in missing]
    LINKED.write_text("\n".join(sorted({*known, *added})) + "\n", "utf-8")
    for path in missing:
        share(source[path.name], path)


def main():
    undo = sys.argv[1:] == ["desfazer"]
    if not GAME_ORIGINAL.exists():
        if undo:
            raise SystemExit("Nada para desfazer.")
        if hashlib.md5(GAME.read_bytes()).hexdigest() != GAME_MD5:
            raise SystemExit("BLACK.exe é de outra versão. Nada foi alterado.")
        shutil.copy2(GAME, GAME_ORIGINAL)
    program = GAME_ORIGINAL.read_bytes()
    if hashlib.md5(program).hexdigest() != GAME_MD5:
        raise SystemExit("BLACK.exe.original não confere. Nada foi alterado.")

    if not undo:
        complete_levels()
    places = {w: [p for p in LEVELS.glob("*/fpguns/*") if p.name.lower() == f"bg1_{w}.db"] for w in WEAPONS}
    if not all(places.values()):
        raise SystemExit("Faltam arquivos de armas. Nada foi alterado.")

    # O programa muda por último ao instalar e primeiro ao desfazer: só ele procura as skins
    if undo:
        replace(GAME, program)
        for weapon, paths in places.items():
            for path in paths:
                replace(path, original(weapon))
                for _, letter in SKINS[1:]:
                    path.with_suffix(".d" + letter).unlink(missing_ok=True)
        for name in LINKED.read_text("utf-8").split() if LINKED.exists() else []:
            (LEVELS / name).unlink(missing_ok=True)
        LINKED.unlink(missing_ok=True)
        print("Desfeito: jogo original.")
        return

    print("Pintando as armas...")
    with ProcessPoolExecutor(6) as pool:
        painted = dict(zip(WEAPONS, pool.map(paint_weapon, WEAPONS)))
    if not all(painted.values()):
        raise SystemExit("Textura não encontrada. Nada foi alterado.")
    for weapon, paths in places.items():
        for path in paths:
            replace(path, original(weapon))
        for name, letter in SKINS[1:]:
            first, *others = [p.with_suffix(".d" + letter) for p in paths]
            replace(first, painted[weapon][name])
            for path in others:
                share(first, path)
    replace(GAME, add_menu(program, SKINS))
    print(f"Instalado: {len(SKINS)} skins em {len(WEAPONS)} armas e menu MODS.")


if __name__ == "__main__":
    main()
