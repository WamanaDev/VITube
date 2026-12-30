"""O VITube.exe do Windows com um jogo de mentira: perfil vazio, sem som, sem login. Uso: python testes/linux/no_windows.py PASTA_RELEASE"""
import subprocess, sys, tempfile, time
from pathlib import Path
rel = Path(sys.argv[1]).resolve()
lista = subprocess.run(["tasklist"], capture_output=True, text=True, errors="replace").stdout
if "larp.exe" in lista or "VITube.exe" in lista: raise SystemExit("O jogo ou o VITube esta aberto: teste nao iniciado.")
falhas = []
def conferir(nome, ok, extra=""):
    print(("ok     " if ok else "FALHOU ") + nome, extra, flush=True); ok or falhas.append(nome)
with tempfile.TemporaryDirectory(prefix="vitube-teste-", ignore_cleanup_errors=True) as tmp:
    (Path(tmp) / "ultima.ini").write_text("[ultima]\nvideo=dQw4w9WgXcQ\nlista=\nposicao=40\n")
    mod = subprocess.Popen([str(rel / "ponte_teste.exe"), "windows"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
    pid = mod.stdout.readline().strip()
    exe = subprocess.Popen([str(rel / "VITube.exe"), "--jogo", pid, "--perfil", tmp, "--mudo", "--local"])
    N = "estado volume editando sair login voltas tela qr vivo falta endereco titulo artista".split()
    def cmd(c="nada"):
        mod.stdin.write(c + "\n"); mod.stdin.flush(); return dict(zip(N, mod.stdout.readline().rstrip("\n").split("|")))
    def ate(f, s):
        fim = time.time() + s
        while time.time() < fim:
            d = cmd()
            if f(d): return d
            time.sleep(.05)
        return cmd()
    try:
        d = ate(lambda d: d["estado"] == "2", 40); conferir("abre pausado", d["estado"] == "2" and d["vivo"] == "1", d["titulo"])
        cmd("tocar 1"); d = ate(lambda d: d["estado"] == "3", 10); conferir("toca", d["estado"] == "3")
        v = int(d["volume"]); cmd("pedido 5"); d = ate(lambda d: int(d["volume"]) == v - 10, 5); conferir("volume", int(d["volume"]) == v - 10)
        cmd("app 1"); d = ate(lambda d: int(d["tela"]) >= 4, 25); conferir("tela no celular do jogo", int(d["tela"]) >= 4, d["tela"])
        cmd("pedido 13"); d = ate(lambda d: d["editando"] == "1", 6); conferir("busca pede o teclado", d["editando"] == "1")
        cmd("querqr"); d = ate(lambda d: d["qr"] == "1", 6); conferir("QR code", d["qr"] == "1")
        cmd("app 0"); cmd("tocar 0"); d = ate(lambda d: d["estado"] == "2", 6); conferir("pausa", d["estado"] == "2")
        mod.stdin.write("sair\n"); mod.stdin.flush(); mod.wait(5)
        try: exe.wait(15); fechou = True
        except subprocess.TimeoutExpired: fechou = False
        conferir("fecha com o jogo", fechou)
    finally:
        for p in (mod, exe):
            if p.poll() is None: p.kill()
    time.sleep(1)
print("FALHAS:", falhas or "nenhuma"); sys.exit(bool(falhas))
