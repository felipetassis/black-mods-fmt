"""Ativa as armas prateadas até o Difícil no save do BLACK (feche o jogo antes).

Marca a última fase do Difícil como concluída e refaz as verificações do save.
O original fica em Perfil.original, ao lado deste arquivo.
"""
import hashlib, hmac, os, shutil, struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
SAVE = HERE.parent.parent / "hdd/E/UDATA/45410083/12D617B01AB2/Perfil"
BACKUP = HERE / "Perfil.original"
STATUS, CHECKSUM, BODY = 0x404, 0x770, 0x17EC
KEY = bytes(16)


def checksum(data):
    return sum(struct.unpack_from("<%dI" % (CHECKSUM // 4), data)) & 0xFFFFFFFF


def signature(data):
    inner = hmac.new(KEY, bytes(data[:BODY]), hashlib.sha1).digest()
    return hmac.new(KEY, inner, hashlib.sha1).digest()


def valid(data):
    return (len(data) == 0x1800
            and struct.unpack_from("<I", data, CHECKSUM)[0] == checksum(data)
            and bytes(data[BODY:]) == signature(data))


data = bytearray(SAVE.read_bytes())
if not valid(data):
    raise SystemExit("Save em formato inesperado. Nada foi alterado.")
if struct.unpack_from("<i", data, STATUS)[0] >= 2:
    raise SystemExit("As armas prateadas já estão ativas até o Difícil. Nada foi alterado.")
if BACKUP.exists():
    raise SystemExit("Já existe Perfil.original. Guarde-o em outro lugar e rode de novo.")

shutil.copy2(SAVE, BACKUP)
struct.pack_into("<i", data, STATUS, 2)
struct.pack_into("<I", data, CHECKSUM, checksum(data))
data[BODY:] = signature(data)
if not valid(data):
    raise SystemExit("A conferência falhou. Nada foi alterado.")
temp = SAVE.with_name("Perfil.novo")
temp.write_bytes(data)
os.replace(temp, SAVE)
print("Pronto: armas prateadas ativas no Fácil, Normal e Difícil.")
