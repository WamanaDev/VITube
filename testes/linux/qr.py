"""O QR code do Python tem de ser identico ao do C++ (src/qr.h). Uso: python testes/linux/qr.py ponte_teste.exe"""
import subprocess, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent.parent / "linux"))
import vitube as v
exe = str(Path(sys.argv[1]).resolve())
for t in ("http://192.168.0.10:47810/#AbCdEfGhIjKlMnOpQrStUv", "http://10.0.0.1:47814/#0123456789abcdefghijkl", "a", "x" * 78):
    assert subprocess.run([exe, "qr", t], capture_output=True, text=True).stdout == "".join(map(str, v.gerar_qr(t))), t
assert v.gerar_qr("x" * 79) is None
sim = ("https://music.youtube.com/watch?v=a", "https://accounts.google.com/x", "https://www.google.com.br/", "about:blank")
nao = ("http://music.youtube.com/", "https://youtube.com.mau.com/", "https://mau.com/?youtube.com", "https://a@mau.com/", "https://music.youtube.com@mau.com/",
       "https://mau.com\\.youtube.com/", "https://falsoyoutube.com/", "javascript:alert(1)", "file:///etc/passwd", "https://youtube.com:99999/")
assert all(map(v.endereco_permitido, sim)) and not any(map(v.endereco_permitido, nao))
assert v.rede_local("192.168.0.2") and v.rede_local("172.31.0.1") and not v.rede_local("8.8.8.8") and not v.rede_local("172.32.0.1")
print("ok     QR code, enderecos e rede")
