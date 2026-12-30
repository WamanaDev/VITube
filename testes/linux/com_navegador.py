"""Teste completo no Windows, sem o jogo: o lado do mod (ponte_teste.exe) + vitube.py + um Chrome ja instalado.

Perfil vazio, sem som e sem login. Precisa de internet: abre uma musica no YouTube Music.
Uso: python testes/linux/com_navegador.py build-vitube/Release/ponte_teste.exe
So a troca dos canos (que no Windows nao existem) e diferente do Linux; o resto e o mesmo programa.
"""
import json, msvcrt, os, secrets, subprocess, sys, tempfile, threading, time, urllib.request
from pathlib import Path
RAIZ = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(RAIZ / "linux"))
import vitube as v

CHROME = r"C:\Program Files\Google\Chrome\Application\chrome.exe"


class CanalWindows:
    def __init__(self, navegador, args, pasta):
        r1, self.para = os.pipe()
        self.de, w2 = os.pipe()
        alcas = [msvcrt.get_osfhandle(r1), msvcrt.get_osfhandle(w2)]
        for h in alcas:
            os.set_handle_inheritable(h, True)
        si = subprocess.STARTUPINFO(lpAttributeList={"handle_list": alcas})
        self.processo = subprocess.Popen([CHROME, *args, f"--remote-debugging-io-pipes={alcas[0]},{alcas[1]}"], startupinfo=si)
        os.close(r1), os.close(w2)

    def escrever(self, d):
        while d:
            d = d[os.write(self.para, d):]

    def ler(self):
        return os.read(self.de, 1 << 16)

    def fechar(self):
        os.close(self.para), os.close(self.de)


falhas = []


def jogo_aberto():
    return "larp.exe" in subprocess.run(["tasklist", "/fi", "imagename eq larp.exe"], capture_output=True, text=True, errors="replace").stdout


if jogo_aberto():  # os dois usam a placa de video
    raise SystemExit("O jogo esta aberto: teste nao iniciado.")


def conferir(nome, ok, extra=""):
    print(("ok     " if ok else "FALHOU ") + nome, extra, flush=True)
    if not ok:
        falhas.append(nome)


with tempfile.TemporaryDirectory(prefix="vitube-teste-", ignore_cleanup_errors=True) as tmp:
    tmp = Path(tmp)
    chave = v.sortear(32)
    (tmp / "chave.txt").write_text(chave)
    v.Ajustes(tmp / "ajustes.json").gravar(ultima={"video": "dQw4w9WgXcQ", "lista": "", "posicao": 40})
    nav = v.Navegador("chrome de teste", [CHROME], tmp / "nav")
    linhas = []
    t = v.Tocador(lambda x: (linhas.append(x), print("   #", x, flush=True)), tmp, nav, v.escutar(), chave,
                  mudo=True, local=True, canal=CanalWindows)
    parar = threading.Event()

    def laco():
        while not parar.is_set():
            t.passo()

    def vigiar():
        while not parar.wait(1):
            if jogo_aberto():
                print("O jogo abriu: teste interrompido.", flush=True)
                for c in (t.musica, t.espelho):
                    if c: c.canal.processo.kill()
                os._exit(3)
    threading.Thread(target=vigiar, daemon=True).start()
    th = threading.Thread(target=laco, daemon=True)
    th.start()
    mod = subprocess.Popen([str(Path(sys.argv[1]).resolve()), str(tmp) + "\\"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
    CAMPOS = "estado volume editando sair login voltas tela qr vivo falta endereco titulo artista".split()

    def cmd(c="nada"):
        mod.stdin.write(c + "\n"), mod.stdin.flush()
        d = dict(zip(CAMPOS, mod.stdout.readline().rstrip("\n").split("|")))
        return {k: int(x) if k not in ("endereco", "titulo", "artista") else x for k, x in d.items()}

    def ate(cond, seg):
        fim = time.time() + seg
        while time.time() < fim:
            d = cmd()
            if cond(d):
                return d
            time.sleep(0.05)
        return cmd()

    def pos():
        return t.posicao

    try:
        d = ate(lambda d: d["vivo"] and d["estado"] in (2, 3), 40)
        conferir("abriu e nao toca com a estacao desligada", d["estado"] == 2 and d["vivo"] == 1, d)
        time.sleep(1.5)
        conferir("continua pausado", cmd()["estado"] == 2)
        cmd("tocar 1")
        d = ate(lambda d: d["estado"] == 3, 10)
        conferir("a estacao liga a musica", d["estado"] == 3, d["titulo"] + " / " + d["artista"])
        fim = time.time() + 180  # sem Premium, um anuncio pode vir antes, e ele toca normalmente
        while time.time() < fim and (t.retomar or t.posicao < 41): time.sleep(.2)
        conferir("voltou de onde parou", t.posicao >= 40, t.posicao)
        a = t.posicao; time.sleep(3)
        conferir("a musica anda", t.posicao >= a + 2, (a, t.posicao))
        vol = cmd()["volume"]
        cmd("pedido 5"); d = ate(lambda d: d["volume"] == vol - 10, 5)
        conferir("volume pelo atalho", d["volume"] == vol - 10, (vol, d["volume"]))
        cmd("som 501 -300 400"); time.sleep(1)
        r = []
        _agir = t.agir
        t.agir = lambda a: a(None) if callable(a) else _agir(a)
        def perguntar(js):
            r.clear(); ev = threading.Event()
            t.fila.put(("acao", lambda _: t.musica.pedir("Runtime.evaluate", t.sessao, returnByValue=True, expression=js,
                       feito=lambda a, e: (r.append((a or {}).get("result", {}).get("value")), ev.set()))))
            return r[0] if ev.wait(8) else None
        s = perguntar("(()=>{const e=__vt.estado();return JSON.stringify([e.contexto,e.preso,e.no.saida.gain.value,e.no.lado.pan.value])})()")
        conferir("som ambiente", bool(s) and json.loads(s)[:2] == ["running", True] and abs(json.loads(s)[2] - 0.5) < 0.05, s)
        cmd("som 0 0 0"); time.sleep(1)
        a = t.posicao; time.sleep(2)
        conferir("a musica segue depois do som ambiente", t.posicao > a, (a, t.posicao))
        cmd("congelar 1"); d = ate(lambda d: d["estado"] == 2, 9)
        conferir("jogo parado pausa", d["estado"] == 2)
        cmd("congelar 0"); d = ate(lambda d: d["estado"] == 3, 5)
        conferir("jogo volta, musica volta", d["estado"] == 3)

        cmd("app 1"); d = ate(lambda d: d["tela"] >= 2, 25)
        conferir("a tela do app chega ao celular", d["tela"] >= 2, d["tela"])
        time.sleep(4)
        s1 = cmd()["tela"]; cmd("pedido 7"); time.sleep(1); s2 = cmd()["tela"]
        conferir("o direcional muda a tela", s2 > s1, (s1, s2))
        cmd("tela " + str(tmp / "a.bin")); 
        saida = os.environ.get("VITUBE_TELA")
        if saida: Path(saida + "-inicio.bin").write_bytes((tmp / "a.bin").read_bytes())
        cmd("pedido 13"); d = ate(lambda d: d["editando"], 6)
        conferir("a busca pede o teclado", d["editando"] == 1)
        for letra in "queen":
            cmd(f"pedido {0x10000 + ord(letra)}")
        time.sleep(.5); cmd(f"pedido {0x10000 + 13}"); 
        fim = time.time() + 12
        while time.time() < fim and "search" not in t.url: time.sleep(.2)
        conferir("busca digitada no jogo", "search" in t.url and "queen" in t.url, t.url[:60])
        def achou():
            p = json.loads(t.site.textos["pagina"]) or {}
            return "search" in p.get("rota", "") and len(p.get("secoes") or []) > 0
        fim = time.time() + 15
        while time.time() < fim and not achou(): time.sleep(.2)
        conferir("a busca trouxe resultados", achou(), round(time.time() - fim + 15, 1))
        time.sleep(1.5); cmd("tela " + str(tmp / "a.bin"))
        if saida: Path(saida + "-busca.bin").write_bytes((tmp / "a.bin").read_bytes())
        conferir("a busca nao cortou a musica", cmd()["estado"] == 3)
        v0 = cmd()["voltas"]; cmd("pedido 11"); d = ate(lambda d: d["voltas"] > v0, 5)
        conferir("voltar responde", d["voltas"] == v0 + 1, d)
        cmd("app 0"); time.sleep(1); t.site.olhou = 0; time.sleep(3)
        conferir("app fechado nao gasta: ninguem le a pagina", t.site.olhou == 0)
        conferir("a tela e solta", cmd()["tela"] == 0, cmd()["tela"])
        cmd("app 1"); d = ate(lambda d: d["tela"] >= 4, 10)
        conferir("app abre de novo", d["tela"] >= 4, d["tela"]); cmd("app 0")

        cmd("querqr"); d = ate(lambda d: d["qr"], 6)
        conferir("QR code pronto", d["qr"] == 1, d["endereco"].split("#")[0])
        base, segredo = d["endereco"].split("/#")
        def http(rota, chave=segredo, corpo=None):
            q = urllib.request.Request(base + rota, data=corpo, headers={"X-Chave": chave})
            try:
                with urllib.request.urlopen(q, timeout=5) as x: return x.status, x.read().decode()
            except urllib.error.HTTPError as e: return e.code, ""
        conferir("celular real: pagina", http("/")[1] == t.site.html)
        conferir("celular real: chave errada recusada", http("/estado", "x")[0] == 403)
        time.sleep(1.5); http("/estado"); time.sleep(2); e = json.loads(http("/estado")[1])
        conferir("celular real: estado", e["estado"] == 3 and e["agora"], str(e)[:90])
        http("/acao", corpo=b"volume 40"); d = ate(lambda d: d["volume"] == 41, 5)
        conferir("celular real: volume", d["volume"] == 41)
        antes = t.video; cmd("pedido 1"); fim = time.time() + 12
        while time.time() < fim and t.video == antes: time.sleep(.2)
        conferir("proxima musica", t.video != antes)
        d = ate(lambda d: d["estado"] == 3, 8); conferir("a proxima toca", d["estado"] == 3, d["titulo"])
        cmd("tocar 0"); d = ate(lambda d: d["estado"] == 2, 5); conferir("desligar pausa", d["estado"] == 2)

        # o navegador morre no meio
        t.musica.canal.processo.kill(); cmd("tocar 1"); time.sleep(1)
        d = ate(lambda d: d["estado"] == 3, 40); conferir("navegador caiu e voltou sozinho", d["estado"] == 3 and d["vivo"], d)
        conferir("nada de ignorado no registro", not [x for x in linhas if "ignorado" in x])
        conferir("registro sem nome de musica", not [x for x in linhas if d["titulo"] and d["titulo"] in x])
        mod.stdin.write("sair\n"); mod.stdin.flush(); mod.wait(5)
        fim = time.time() + 5
        while time.time() < fim and t.jogo: time.sleep(.1)
        conferir("o jogo fechou: percebe", t.jogo is None)
        fim = time.time() + 6
        while time.time() < fim and t.estado != 2: time.sleep(.1)
        conferir("e pausa", t.estado == 2, t.estado)
    finally:
        parar.set(); th.join(10)
        if mod.poll() is None: mod.kill()
        t.fechar_app(); t.fechar_musica(); t.escuta.close()
        if t.remoto: t.remoto.fechar()
print("FALHAS:", falhas or "nenhuma")
sys.exit(bool(falhas))
