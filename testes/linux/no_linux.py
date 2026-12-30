"""A parte que so existe no Linux: canos, navegador, systemd e a chamada do jogo. Nao instala nada: usa uma pasta temporaria.

Uso, no Linux: python3 testes/linux/no_linux.py
"""
import json, os, shutil, signal, socket, stat, struct, subprocess, sys, tempfile, time
from pathlib import Path
RAIZ = Path(__file__).resolve().parent.parent.parent
falhas = []
def conferir(nome, ok, extra=""):
    print(("ok     " if ok else "FALHOU ") + nome, extra if not ok else "", flush=True)
    if not ok: falhas.append(nome)

tmp = Path(tempfile.mkdtemp(prefix="vitube teste "))   # com espaco, de proposito
prog = tmp / "mods de jogo" / "VITube" / "linux"
prog.mkdir(parents=True)
for f in ("linux/vitube.py", "src/leitor.h", "src/efeito.h", "src/relato.h", "src/site.html"):
    shutil.copy(RAIZ / f, prog)
bins = tmp / "bin"; bins.mkdir()
diario = tmp / "diario.txt"; diario.write_text("")
def programa(nome, texto):
    (bins / nome).write_text(texto); (bins / nome).chmod(0o755)
shutil.copy(RAIZ / "testes/linux/navegador_falso.py", tmp / "falso.py")
programa("chromium", f'#!/bin/sh\nexec "{sys.executable}" "{tmp}/falso.py" "$@"\n')
env = {"HOME": str(tmp / "casa"), "PATH": f"{bins}:/usr/bin:/bin", "FALSO_DIARIO": str(diario), "LANG": "C.UTF-8", "DISPLAY": ":9", "PYTHONDONTWRITEBYTECODE": "1"}
(tmp / "casa").mkdir()
os.environ.update(env); sys.path.insert(0, str(prog))
import vitube as v

def esperar(cond, seg=8):
    fim = time.time() + seg
    while time.time() < fim:
        if cond(): return True
        time.sleep(0.05)
    return bool(cond())
def disse(t): return t in diario.read_text()

try:
    # a preparacao
    chave = v.criar_chave()
    conferir("chave so da pessoa", stat.S_IMODE((prog / "chave.txt").stat().st_mode) == 0o600)
    conferir("a chave nao muda", v.criar_chave() == chave and v.ler_chave() == chave)
    n = v.achar_navegador()
    conferir("acha o navegador", n and n.nome == "chromium", n and n.nome)
    conferir("sem navegador", v.achar_navegador("nao-existe") is None)
    # flatpak
    programa("flatpak", '#!/bin/sh\ncase "$*" in *--show-ref*com.google.Chrome*) echo app/x;; *--show-metadata*) printf "[Application]\\nname=x\\ncommand=chrome-x\\n";; *) exit 1;; esac\n')
    f = v.achar_navegador("com.google.Chrome")
    l = f.montar(["--a"], ["e", "s"])
    conferir("flatpak: perfil e canos dentro da pasta dele", ".var/app/com.google.Chrome" in str(f.pasta) and l[:4] == ["flatpak", "run", "--command=sh", "com.google.Chrome"] and l[-2:] == ["chrome-x", "--a"], l)
    (bins / "flatpak").unlink()
    # as unidades do systemd
    u = tmp / "unidades"; u.mkdir()
    for nome, texto in v.unidades().items(): (u / nome).write_text(texto)
    r = subprocess.run(["systemd-analyze", "--user", "verify", str(u / "vitube.socket"), str(u / "vitube.service")], capture_output=True, text=True)
    ruins = [x for x in (r.stdout + r.stderr).splitlines() if "vitube" in x.lower()]
    conferir("systemd aceita as unidades", not ruins, ruins or r.stderr[-300:])

    # o jogo chama: o systemd abre o servico
    ativador = subprocess.Popen(["systemd-socket-activate", "-l", f"127.0.0.1:{v.PORTA}", *[f"--setenv={k}" for k in env], sys.executable, str(prog / "vitube.py"), "--servico"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    time.sleep(0.7)
    conferir("nada aberto antes do jogo", diario.read_text() == "")
    s = socket.create_connection(("127.0.0.1", v.PORTA)); s.settimeout(10)
    s.sendall(v.SAUDACAO + chave.encode())
    conferir("responde ao jogo", v.receber_exato(s, 8) == v.SAUDACAO)
    recebido = {}
    def mandar(tocar=0, app=0, qr=0, *som): s.sendall(struct.pack("<cI7i", b"J", 28, tocar, app, 0, qr, *(som or (0, 0, 0))))
    def ate(cond, seg=8, **estado):
        fim = time.time() + seg
        while time.time() < fim:
            mandar(**estado)
            tipo, k = struct.unpack("<cI", v.receber_exato(s, 5)); recebido[tipo] = v.receber_exato(s, k)
            if cond(): return True
        return False
    estado = lambda: struct.unpack("<8i", recebido.get(b"E", bytes(32)))
    conferir("abre pausado", ate(lambda: estado()[0] == v.PAUSADO))
    conferir("titulo", ate(lambda: recebido.get(b"T") == "Música\0Artista\0".encode()), recebido.get(b"T"))
    conferir("toca", ate(lambda: estado()[0] == v.TOCANDO, tocar=1))
    conferir("a tela chega", ate(lambda: recebido.get(b"I") == b"imagem", tocar=1, app=1))
    conferir("pausa", ate(lambda: estado()[0] == v.PAUSADO))
    txt = diario.read_text()
    conferir("sem porta de depuracao", "remote-debugging-port" not in txt and "user-agent" not in txt and "no-sandbox" not in txt)
    perfil = tmp / "casa/.local/share/vitube/navegador"
    conferir("perfil fechado para os outros", stat.S_IMODE(perfil.stat().st_mode) == 0o700)
    conferir("canos somem depois de abrir", not list(perfil.glob("cano-*")), list(perfil.glob("cano-*")))
    # chave errada e site curioso
    for lixo in (v.SAUDACAO + b"x" * 32, b"POST / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n" + b"x" * 40):
        with socket.create_connection(("127.0.0.1", v.PORTA)) as x:
            x.settimeout(6); x.sendall(lixo)
            try: r = x.recv(10)
            except ConnectionError: r = b""
            conferir("quem nao tem a chave e recusado", r == b"")
    # entrar na conta com o jogo aberto: uma janela comum, depois volta
    s.sendall(struct.pack("<cIi", b"P", 4, v.MOSTRAR))
    conferir("janela comum do login", ate(lambda: disse("JANELA FECHOU"), 12))
    j = next(x for x in diario.read_text().splitlines() if x.startswith("JANELA ["))
    conferir("sem depuracao no login", "debugging" not in j and "music.youtube.com" in j, j)
    conferir("mesmo perfil", str(perfil / "perfil") in j)
    conferir("volta a tocar depois", ate(lambda: estado()[0] == v.TOCANDO, 12, tocar=1))
    pid = int(subprocess.run(["pgrep", "-f", "vitube.py --servico"], capture_output=True, text=True).stdout.split()[0])
    reg = (tmp / "casa/.local/share/vitube/tocador.log").read_text()
    conferir("registro sem dados pessoais", "Música" not in reg and str(tmp / "casa") not in reg and "ignorado" not in reg, reg)
    # desligar
    antes = diario.read_text().count("FECHOU musica")
    os.kill(pid, signal.SIGTERM)
    conferir("encerra e fecha os navegadores", esperar(lambda: diario.read_text().count("FECHOU musica") > antes and disse("FECHOU app")), diario.read_text()[-500:])
    conferir("guardou onde parou", json.loads((tmp / "casa/.local/share/vitube/ajustes.json").read_text())["ultima"]["video"] == "abc")
    conferir("ajustes so da pessoa", stat.S_IMODE((tmp / "casa/.local/share/vitube/ajustes.json").stat().st_mode) == 0o600)
    s.close(); ativador.kill(); ativador.wait()
    esperar(lambda: subprocess.run(["pgrep", "-f", "vitube.py --servico"], capture_output=True).returncode == 1)

    # morte repentina: o navegador nao pode ficar para tras
    p = subprocess.Popen([sys.executable, str(prog / "vitube.py"), "--servico"], env=env)
    esperar(lambda: socket.socket().connect_ex(("127.0.0.1", v.PORTA)) == 0)
    s = socket.create_connection(("127.0.0.1", v.PORTA)); s.settimeout(10); s.sendall(v.SAUDACAO + chave.encode()); v.receber_exato(s, 8)
    ate(lambda: estado()[0] == v.PAUSADO); time.sleep(.5)
    p.kill(); p.wait()
    conferir("morte repentina: o navegador fecha sozinho", esperar(lambda: disse("CANO FECHOU musica")), diario.read_text()[-300:])
    s.close()

    # a pessoa roda o programa sem systemd (o systemctl daqui falha de proposito)
    programa("systemctl", "#!/bin/sh\nexit 1\n")
    p = subprocess.Popen([sys.executable, str(prog / "vitube.py")], env=env, stdout=subprocess.PIPE, text=True)
    antes = diario.read_text().count("JANELA [")
    conferir("sem systemd: abre a janela e fica", esperar(lambda: diario.read_text().count("JANELA [") > antes) and p.poll() is None)
    conferir("o terminal chama o mesmo programa", v.pedir_ao_servico(v.MOSTRAR))
    p.send_signal(signal.SIGINT); conferir("Ctrl+C encerra", p.wait(12) == 0)
    # diagnostico
    r = subprocess.run([sys.executable, str(prog / "vitube.py"), "--diagnostico"], env=env, capture_output=True, text=True)
    conferir("diagnostico", "Navegador: chromium" in r.stdout and chave not in r.stdout and str(tmp / "casa") not in r.stdout, r.stdout + r.stderr)
    r = subprocess.run([sys.executable, str(prog / "vitube.py"), "--remover", "--apagar-login"], env=env, capture_output=True, text=True)
    conferir("remover limpa tudo", r.returncode == 0 and not (tmp / "casa/.local/share/vitube").exists() and not (prog / "chave.txt").exists(), r.stdout + r.stderr)
finally:
    shutil.rmtree(tmp, ignore_errors=True)
print("FALHAS:", falhas or "nenhuma"); sys.exit(bool(falhas))
