#!/usr/bin/env python3
"""Tocador do VITube para Linux: o YouTube Music oficial no Chrome (ou Chromium, Brave, Edge) da pessoa.

O jogo roda no Proton e o tocador do Windows depende do WebView2, que nao e confiavel ali. Entao o mod, ao
perceber que esta no Linux, fala com este programa por uma porta que so existe dentro do computador.

Uso normal, uma vez:   python3 vitube.py
Isso prepara tudo e abre uma janela comum do navegador para entrar na conta. Depois o jogo chama sozinho.

So usa o Python que ja vem no sistema. Nao le senha nem cookies, nao mexe em anuncios e nao baixa nada.
"""
import argparse
import base64
import hmac
import ipaddress
import json
import os
import platform
import queue
import re
import secrets
import select
import shutil
import signal
import socket
import string
import struct
import subprocess
import sys
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlsplit

VERSAO = "0.0.3"
AQUI = Path(__file__).resolve().parent
PORTA = 47820                       # do mod; so 127.0.0.1
PORTA_REMOTO, PORTAS_REMOTO = 47810, 5
SAUDACAO = b"VITUBE1\n"
MUSICA = "https://music.youtube.com/"
APP = "https://vitube.invalid/"     # nao existe na internet: quem responde e este programa

# iguais aos de src/ponte.h
(PROXIMA, ANTERIOR, MOSTRAR, MAIS, MENOS, CIMA, BAIXO, ESQUERDA, DIREITA, ENTRAR, VOLTAR,
 PAUSAR, BUSCAR, INICIO, BIBLIOTECA) = range(1, 16)
LETRA = 0x10000
ABRINDO, ERRO, PAUSADO, TOCANDO, SEM_MUSICA, SEM_NAVEGADOR = range(6)
TELA_L, TELA_A, CSS_L, CSS_A = 512, 960, 360, 675

CALMO, RADIO, RAPIDO = 0.25, 0.08, 0.03
ENTRE_IMAGENS = 0.1
PRESA = 45.0                        # sem noticia da pagina depois de abrir: comeca de novo
SOZINHO = 15.0                      # sem o jogo nem janela aberta: fecha

TOCAR = "p&&p.playVideo?p.playVideo():v.play()"
PARAR = "p&&p.pauseVideo?p.pauseVideo():v.pause()"


# ---- pastas e registro ----

def pasta_dados():
    p = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "vitube"
    p.mkdir(parents=True, exist_ok=True, mode=0o700)
    return p


class Registro:
    """Sem nome de musica, de conta ou de pasta da pessoa: este arquivo pode ser enviado num pedido de ajuda."""

    def __init__(self, arquivo=None):
        self.arquivo = arquivo
        self.trava = threading.Lock()
        if arquivo:
            arquivo.write_text("", encoding="utf-8")

    def __call__(self, texto):
        linha = time.strftime("%H:%M:%S ") + sem_casa(str(texto))
        with self.trava:
            if self.arquivo:
                with self.arquivo.open("a", encoding="utf-8") as f:
                    f.write(linha + "\n")
            else:
                print(linha, flush=True)


def sem_casa(texto):
    return texto.replace(str(Path.home()), "~")


class Ajustes:
    def __init__(self, arquivo):
        self.arquivo = arquivo
        self.dados = {}
        try:
            lido = json.loads(arquivo.read_text(encoding="utf-8"))
            if isinstance(lido, dict):
                self.dados = lido
        except (OSError, ValueError):
            pass

    def ler(self, nome, padrao=None):
        return self.dados.get(nome, padrao)

    def gravar(self, **novos):
        self.dados.update(novos)
        novo = self.arquivo.with_suffix(".novo")
        fd = os.open(novo, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            json.dump(self.dados, f)
        os.replace(novo, self.arquivo)


def sortear(n):
    letras = string.ascii_letters + string.digits
    return "".join(secrets.choice(letras) for _ in range(n))


# ---- as partes escritas uma vez so, para os dois sistemas ----

def parte(nome):
    for pasta in (AQUI, AQUI.parent / "src"):
        if (pasta / nome).is_file():
            return (pasta / nome).read_text(encoding="utf-8")
    raise SystemExit(f"Falta o arquivo {nome}. Extraia o zip inteiro de novo.")


def javascript(nome):
    achado = re.findall(r'LR"JS\((.*?)\)JS"', parte(nome), re.S)
    if not achado:
        raise SystemExit(f"O arquivo {nome} esta incompleto. Extraia o zip inteiro de novo.")
    return "".join(achado)


def scripts_da_pagina():
    relato = javascript("relato.h")
    antes = "window.chrome.webview.postMessage(r)"
    if relato.count(antes) != 1:
        raise SystemExit("O arquivo relato.h nao e desta versao.")
    # Com a estacao desligada nada pode soar, nem por um instante.
    calar = """(() => {
      if (window !== window.top || location.hostname !== 'music.youtube.com') return;
      window.__vtCalar = true;
      for (const e of ['play', 'playing']) document.addEventListener(e, () => {
        if (!window.__vtCalar) return;
        const p = document.getElementById('movie_player'), v = document.querySelector('video');
        try { %s } catch (e) {}
      }, true);
    })();""" % PARAR
    return [calar, javascript("leitor.h"), javascript("efeito.h"), relato.replace(antes, "window.__vitube(r)")]


# Na nossa propria pagina (site.html): o recado do teclado, e um jeito de ela saber que o celular do jogo fechou.
PONTE_DO_APP = """window.chrome=window.chrome||{};window.chrome.webview={postMessage:m=>window.__vitube(String(m))};
let oculto=false;Object.defineProperty(document,'hidden',{get:()=>oculto});
window.__ocultar=v=>{oculto=v;document.dispatchEvent(new Event('visibilitychange'))};"""


def gerar_qr(texto):
    """O mesmo codigo de src/qr.h: versao 4, correcao L, mascara 0. Devolve 33x33 bytes ou None."""
    n, dados, corr = 33, 80, 20
    b = texto.encode()
    if len(b) > 78:
        return None
    bits = "0100" + f"{len(b):08b}" + "".join(f"{x:08b}" for x in b) + "0000"
    c = [int(bits[i:i + 8], 2) for i in range(0, len(bits), 8)]
    c += [0x11 if k % 2 else 0xEC for k in range(dados - len(c))]

    def vezes(x, y):
        r = 0
        for i in range(7, -1, -1):
            r = (r << 1) ^ ((r >> 7) * 0x11D) ^ ((y >> i & 1) * x)
        return r & 0xFF

    gerador, raiz = [0] * (corr - 1) + [1], 1
    for _ in range(corr):
        gerador = [vezes(gerador[j], raiz) ^ (gerador[j + 1] if j + 1 < corr else 0) for j in range(corr)]
        raiz = vezes(raiz, 2)
    resto = [0] * corr
    for x in c:
        f = x ^ resto[0]
        resto = [a ^ vezes(g, f) for a, g in zip(resto[1:] + [0], gerador)]
    c += resto

    fixo, preto = {}, {}

    def marcar(lin, col, p):
        if 0 <= lin < n and 0 <= col < n:
            fixo[lin, col] = True
            preto[lin, col] = bool(p)

    for i in range(n):
        marcar(6, i, i % 2 == 0)
        marcar(i, 6, i % 2 == 0)
    for lin, col in ((3, 3), (3, n - 4), (n - 4, 3)):
        for x in range(-4, 5):
            for y in range(-4, 5):
                marcar(lin + x, col + y, max(abs(x), abs(y)) not in (2, 4))
    for x in range(-2, 3):
        for y in range(-2, 3):
            marcar(26 + x, 26 + y, max(abs(x), abs(y)) != 1)

    def bit(i):
        return 0x77C4 >> i & 1

    for i in range(6):
        marcar(i, 8, bit(i))
    marcar(7, 8, bit(6)), marcar(8, 8, bit(7)), marcar(8, 7, bit(8))
    for i in range(9, 15):
        marcar(8, 14 - i, bit(i))
    for i in range(8):
        marcar(8, n - 1 - i, bit(i))
    for i in range(8, 15):
        marcar(n - 15 + i, 8, bit(i))
    marcar(n - 8, 8, True)

    k, direita = 0, n - 1
    while direita >= 1:
        if direita == 6:
            direita = 5
        for v in range(n):
            for j in range(2):
                col, lin = direita - j, v if (direita + 1) & 2 else n - 1 - v
                if (lin, col) in fixo:
                    continue
                p = k < len(c) * 8 and bool(c[k // 8] >> (7 - k % 8) & 1)
                k += 1
                preto[lin, col] = p != ((lin + col) % 2 == 0)
        direita -= 2
    return bytes(preto[lin, col] for lin in range(n) for col in range(n))


# ---- o navegador da pessoa ----

NATIVOS = ("google-chrome-stable", "google-chrome", "chromium", "chromium-browser", "brave-browser", "brave",
           "microsoft-edge-stable", "microsoft-edge")
FLATPAKS = ("com.google.Chrome", "org.chromium.Chromium", "com.brave.Browser", "com.microsoft.Edge")


def perguntar(*comando):
    try:
        r = subprocess.run(comando, capture_output=True, text=True, timeout=15, stdin=subprocess.DEVNULL)
        return r.stdout.strip() if r.returncode == 0 else ""
    except (OSError, subprocess.SubprocessError):
        return ""


class Navegador:
    """Onde esta o navegador e em que pasta ele pode guardar o perfil do VITube."""

    def __init__(self, nome, comando, pasta):
        self.nome, self.comando, self.pasta = nome, comando, pasta

    def perfil(self, qual):
        p = self.pasta / qual
        p.mkdir(parents=True, exist_ok=True, mode=0o700)
        os.chmod(self.pasta, 0o700)
        return p

    def montar(self, args, canos=None):
        """A linha de comando. CANOS: (entrada, saida), que o navegador ve como os arquivos 3 e 4."""
        if not canos:
            return self.comando + args
        frase = 'e="$1"; s="$2"; shift 2; exec "$@" 3<"$e" 4>"$s"'
        if self.comando[:2] == ["flatpak", "run"]:
            # o flatpak nao repassa arquivos abertos: a troca e feita la dentro
            app = self.comando[2]
            dentro = programa_do_flatpak(app)
            return ["flatpak", "run", "--command=sh", app, "-c", frase, "sh", *canos, dentro, *args]
        return ["sh", "-c", frase, "sh", *canos, *self.comando, *args]


def programa_do_flatpak(app):
    m = re.search(r"^command=(.+)$", perguntar("flatpak", "info", "--show-metadata", app), re.M)
    return m.group(1).strip() if m else "chrome"


def achar_navegador(escolhido=None):
    comum = pasta_dados() / "navegador"
    nativos, flatpaks = (NATIVOS, FLATPAKS) if not escolhido else ((escolhido,), (escolhido,))
    for nome in nativos:
        onde = shutil.which(nome)
        if not onde:
            continue
        snap = Path("/snap/bin/chromium")
        if onde.startswith("/snap/") or (nome.startswith("chromium") and snap.exists()):
            # o Chromium do Ubuntu so enxerga a propria pasta
            qual = Path(onde).name if onde.startswith("/snap/") else "chromium"
            return Navegador(f"{qual} (snap)", [f"/snap/bin/{qual}"], Path.home() / "snap" / qual / "common" / "vitube")
        return Navegador(nome, [onde], comum)
    if shutil.which("flatpak"):
        for app in flatpaks:
            if perguntar("flatpak", "info", "--show-ref", app):
                return Navegador(f"{app} (flatpak)", ["flatpak", "run", app], Path.home() / ".var/app" / app / "data" / "vitube")
    return None


BASICO = ["--no-first-run", "--no-default-browser-check", "--password-store=basic", "--disable-background-mode"]


class Canal:
    """Dois canos com nome, numa pasta so da pessoa. Diferente de uma porta, nenhum outro usuario ou site alcanca."""

    def __init__(self, navegador, args, pasta):
        self.pronto = False
        self.canos = [str(pasta / f"cano-{sortear(8)}-{lado}") for lado in "es"]
        for c in self.canos:
            os.mkfifo(c, 0o600)
        # leitura e escrita juntas: abrir nao trava se o navegador nao chegar a iniciar
        self.para, self.de = (os.open(c, os.O_RDWR | os.O_NONBLOCK) for c in self.canos)
        self.processo = subprocess.Popen(navegador.montar(args, self.canos), stdin=subprocess.DEVNULL,
                                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=str(pasta))

    def escrever(self, dados):
        fim = time.monotonic() + 5
        while dados:
            if not select.select([], [self.para], [], 0.5)[1]:
                if time.monotonic() > fim or self.processo.poll() is not None:
                    raise OSError("o navegador parou de ler")
                continue
            dados = dados[os.write(self.para, dados):]

    def ler(self):
        """Bytes, ou b'' quando o navegador fechou."""
        while True:
            if select.select([self.de], [], [], 0.5)[0]:
                if not self.pronto:
                    self._soltar()
                return os.read(self.de, 1 << 16)
            if self.processo.poll() is not None:
                return b""

    def _soltar(self):
        """O navegador ja abriu os dois lados. Agora ele percebe, e fecha, se este programa sumir."""
        self.pronto = True
        so_escrita = os.open(self.canos[0], os.O_WRONLY | os.O_NONBLOCK)
        os.dup2(so_escrita, self.para, inheritable=False)
        os.close(so_escrita)
        self._apagar()

    def fechar(self):
        for fd in (self.para, self.de):
            os.close(fd)
        self._apagar()

    def _apagar(self):
        for c in self.canos:
            try:
                os.unlink(c)
            except OSError:
                pass


class Conversa:
    """O protocolo de depuracao do navegador: comandos em JSON, separados por um zero. Tudo e atendido na fila do tocador."""

    def __init__(self, canal, fila):
        self.canal, self.fila = canal, fila
        self.numero = 0
        self.esperando = {}
        self.viva = True
        self.leitora = threading.Thread(target=self._ler, daemon=True)
        self.leitora.start()

    def _ler(self):
        resto = bytearray()
        while True:
            try:
                d = self.canal.ler()
            except OSError:
                d = b""
            if not d:
                break
            resto += d
            *prontas, resto = resto.split(b"\0")
            for m in prontas:
                try:
                    self.fila.put(("navegador", self, json.loads(m)))
                except ValueError:
                    pass
        self.fila.put(("navegador", self, None))

    def pedir(self, metodo, sessao=None, feito=None, **parametros):
        if not self.viva:
            return
        self.numero += 1
        m = {"id": self.numero, "method": metodo, "params": parametros}
        if sessao:
            m["sessionId"] = sessao
        if feito:
            self.esperando[self.numero] = feito
        try:
            self.canal.escrever(json.dumps(m).encode() + b"\0")
        except OSError:
            self.viva = False

    def responder(self, m):
        feito = self.esperando.pop(m["id"], None)
        if feito:
            feito(m.get("result"), m.get("error"))

    def encerrar(self, espera=8):
        """Pede para o navegador fechar, para ele gravar o perfil, e so insiste se ele nao obedecer."""
        self.pedir("Browser.close")
        self.viva = False
        p = self.canal.processo
        for aviso in (None, p.terminate, p.kill):
            if aviso:
                aviso()
            try:
                p.wait(espera)
                break
            except subprocess.TimeoutExpired:
                continue
        self.leitora.join(3)
        self.canal.fechar()


# ---- o controle pelo celular real ----

def rede_local(ip):
    try:
        e = ipaddress.ip_address(ip)
    except ValueError:
        return False
    return e.version == 4 and any(e in r for r in REDES)


REDES = [ipaddress.ip_network(r) for r in ("127.0.0.0/8", "10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "169.254.0.0/16")]


class Site:
    """As respostas do app, para o celular do jogo e para o celular real."""

    CSP = ("default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; "
           "img-src https://*.googleusercontent.com https://*.ytimg.com https://*.ggpht.com; "
           "connect-src 'self'; base-uri 'none'; form-action 'none'")

    def __init__(self, acao):
        self.html = parte("site.html")
        self.acao = acao
        self.trava = threading.Lock()
        self.estado = {}
        self.textos = {"pagina": "null", "fila": "null"}
        self.series = {"pagina": 0, "fila": 0}
        self.agora = "null"
        self.olhou = 0.0

    def publicar(self, qual, texto):
        with self.trava:
            if self.textos[qual] != texto:
                self.textos[qual] = texto
                self.series[qual] += 1

    def olhando(self):
        return self.olhou and time.monotonic() - self.olhou < 6

    def responder(self, metodo, rota, corpo):
        """(codigo, tipo, corpo, cabecalhos a mais)"""
        if (metodo, rota) == ("GET", "/"):
            return 200, "text/html; charset=utf-8", self.html, {"Content-Security-Policy": self.CSP}
        if (metodo, rota) == ("POST", "/acao"):
            self.acao(corpo[:4096])
            return 200, "text/plain", "ok", {}
        with self.trava:
            if (metodo, rota) == ("GET", "/estado"):
                self.olhou = time.monotonic()
                e = json.dumps({**self.estado, **self.series}, ensure_ascii=False)
                return 200, "application/json; charset=utf-8", e[:-1] + ', "agora": ' + self.agora + "}", {}
            if metodo == "GET" and rota[1:] in self.textos:
                return 200, "application/json; charset=utf-8", self.textos[rota[1:]], {}
        return 404, "text/plain", "nada aqui", {}


class Remoto:
    def __init__(self, site, chave, local=False):
        self.chave, self.local = chave, local
        self.servidor = None
        limite = threading.BoundedSemaphore(12)
        dono = self

        class Atende(BaseHTTPRequestHandler):
            timeout = 3
            server_version, sys_version = "VITube", ""

            def do_GET(self):
                self.atender("GET")

            def do_POST(self):
                self.atender("POST")

            def atender(self, metodo):
                try:
                    tamanho = int(self.headers.get("Content-Length") or 0)
                except ValueError:
                    tamanho = -1
                if not 0 <= tamanho <= 8192:
                    self.close_connection = True
                    return
                corpo = self.rfile.read(tamanho).decode("utf-8", "replace")
                chave = (self.headers.get("X-Chave") or "").encode("utf-8", "replace")
                if (metodo, self.path) == ("GET", "/") or hmac.compare_digest(chave, dono.chave.encode()):
                    codigo, tipo, texto, mais = site.responder(metodo, self.path, corpo)
                else:
                    codigo, tipo, texto, mais = 403, "text/plain", "chave errada", {}
                dados = texto.encode("utf-8", "replace")
                self.send_response(codigo)
                for nome, valor in {"Content-Type": tipo, "Content-Length": str(len(dados)), "Cache-Control": "no-store",
                                    "X-Content-Type-Options": "nosniff", "Referrer-Policy": "no-referrer",
                                    "X-Frame-Options": "DENY", "Connection": "close", **mais}.items():
                    self.send_header(nome, valor)
                self.end_headers()
                self.wfile.write(dados)
                self.close_connection = True

            def log_message(self, *a):
                pass

        class Servidor(ThreadingHTTPServer):
            daemon_threads = True
            allow_reuse_address = os.name != "nt"

            def verify_request(self, pedido, quem):
                return rede_local(quem[0])

            def process_request(self, pedido, quem):
                if limite.acquire(blocking=False):
                    super().process_request(pedido, quem)
                else:
                    self.shutdown_request(pedido)

            def process_request_thread(self, pedido, quem):
                try:
                    super().process_request_thread(pedido, quem)
                finally:
                    limite.release()

            def handle_error(self, pedido, quem):
                pass

        for i in range(PORTAS_REMOTO):
            try:
                self.servidor = Servidor(("127.0.0.1" if local else "0.0.0.0", PORTA_REMOTO + i), Atende)
                break
            except OSError:
                continue
        if self.servidor:
            threading.Thread(target=self.servidor.serve_forever, daemon=True).start()

    def endereco(self):
        ip = "127.0.0.1"
        if not self.local:
            # o endereco que o computador usaria para sair. Nada e enviado: 192.0.2.1 e reservado para exemplos
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                try:
                    s.connect(("192.0.2.1", 53))
                    ip = s.getsockname()[0]
                except OSError:
                    return ""
            if not rede_local(ip):
                return ""
        return f"http://{ip}:{self.servidor.server_address[1]}/#{self.chave}"

    def fechar(self):
        self.servidor.shutdown()
        self.servidor.server_close()


# ---- a conversa com o mod ----

def receber_exato(s, n):
    b = bytearray()
    while len(b) < n:
        d = s.recv(n - len(b))
        if not d:
            raise OSError("fechou")
        b += d
    return bytes(b)


class Jogo:
    """Uma conexao vinda do mod. Mensagens: tipo (1 letra), tamanho (4 bytes) e conteudo.

    Do mod: J (estado do jogo), P (pedido). Para o mod: E (estado), T (titulo e artista), Q (QR code), I (imagem da tela).
    """

    def __init__(self, s, fila):
        self.s, self.fila = s, fila
        self.trava = threading.Lock()
        self.viva = True

    def ler(self):
        try:
            self.s.settimeout(None)
            while True:
                tipo, n = struct.unpack("<cI", receber_exato(self.s, 5))
                if n > 4096:
                    raise OSError("mensagem grande demais")
                self.fila.put(("jogo", self, tipo, receber_exato(self.s, n)))
        except OSError:
            pass
        self.fila.put(("jogo", self, None, b""))

    def mandar(self, tipo, dados):
        try:
            with self.trava:
                self.s.sendall(struct.pack("<cI", tipo, len(dados)) + dados)
        except OSError:
            self.fechar()

    def fechar(self):
        self.viva = False
        try:
            self.s.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass


class Porta:
    """Atende so quem mostra a chave gravada ao lado do mod: um site aberto no navegador nao consegue se passar pelo jogo."""

    def __init__(self, escuta, chave, fila):
        self.escuta, self.chave, self.fila = escuta, chave, fila
        threading.Thread(target=self._aceitar, daemon=True).start()

    def _aceitar(self):
        while True:
            try:
                s, _ = self.escuta.accept()
            except OSError:
                return
            threading.Thread(target=self._receber, args=(s,), daemon=True).start()

    def _receber(self, s):
        with s:
            try:
                s.settimeout(5)
                s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                oi = receber_exato(s, len(SAUDACAO))
                if oi != SAUDACAO or not hmac.compare_digest(receber_exato(s, 32), self.chave.encode()):
                    return
                s.sendall(SAUDACAO)
            except OSError:
                return
            j = Jogo(s, self.fila)
            j.ler()


def arquivo_chave():
    return AQUI / "chave.txt"


def ler_chave():
    try:
        c = arquivo_chave().read_text(encoding="ascii").strip()
    except (OSError, ValueError):
        return ""
    return c if re.fullmatch(r"[A-Za-z0-9]{32}", c) else ""


def criar_chave():
    c = ler_chave()
    if c:
        return c
    c = sortear(32)
    fd = os.open(arquivo_chave(), os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w", encoding="ascii") as f:
        f.write(c)
    return c


# ---- o tocador ----

def endereco_permitido(e):
    """So YouTube e o login do Google abrem aqui."""
    if e == "about:blank":
        return True
    try:
        u = urlsplit(e)
        site = (u.hostname or "").lower()
        if u.scheme != "https" or "@" in u.netloc or "\\" in e or u.port not in (None, 443):
            return False
    except ValueError:
        return False
    return any(site == d or site.endswith("." + d) for d in ("youtube.com", "google.com", "google.com.br"))


def id_valido(t):
    return bool(re.fullmatch(r"[A-Za-z0-9_-]{1,79}", t or ""))


class Tocador:
    def __init__(self, registro, dados, navegador, escuta, chave, mudo=False, local=False, canal=Canal):
        self.anotar, self.dados, self.navegador = registro, dados, navegador
        self.mudo, self.local, self.criar_canal = mudo, local, canal
        self.ajustes = Ajustes(dados / "ajustes.json")
        self.fila = queue.Queue()
        self.escuta = escuta
        self.porta = Porta(escuta, chave, self.fila)
        self.scripts = scripts_da_pagina()
        self.site = Site(lambda a: self.fila.put(("acao", a)))
        self.remoto = None
        self.remoto_falhou = False
        self.endereco, self.qr, self.endereco_em = "", b"", 0.0

        self.jogo = None                # a conexao com o mod
        self.tocar = self.app = self.congelado = False
        self.som = (0, 0, 0)            # ganho mais 1, lado e distancia do radio do cenario, em milesimos
        self.som_antes, self.som_em = (0, 0, 0), 0.0
        self.alvo = False               # o jogo quer musica
        self.pendente = True            # a pagina ainda nao esta como o jogo quer
        self.ordem_em = 0.0
        self.parado_desde = time.monotonic()

        self.musica = None              # a Conversa do navegador da musica
        self.sessao = self.alvo_id = None
        self.url = ""
        self.erro_em = 0.0
        self.tentar_em = 0.0
        self.aberta_em = 0.0
        self.quedas = 0
        self.janela = None              # o navegador comum, aberto para entrar na conta

        self.espelho = None             # a Conversa do navegador sem janela, com o app do celular do jogo
        self.app_sessao = None
        self.app_pronto = self.espelhando = self.app_antes = False
        self.imagem, self.imagem_em = None, 0.0
        self.meia_letra = 0

        self.estado, self.volume = ABRINDO, 0
        self.titulo = self.artista = ""
        self.editando = 0
        self.sair = self.login = self.voltas = 0
        self.mandado = {}
        self.mandado_em = 0.0

        self.video = self.lista = ""
        self.posicao = 0
        self.gravada_em = 0.0
        self.retomar = None             # (video, posicao) da vez anterior
        self.ler_em = self.proxima = self.proxima_pagina = 0.0

    # -- o navegador da musica --

    def endereco_inicial(self):
        u = self.ajustes.ler("ultima")
        u = u if isinstance(u, dict) else {}
        video, lista = str(u.get("video", "")), str(u.get("lista", ""))
        if not id_valido(video):
            return MUSICA
        try:
            self.retomar = (video, int(u.get("posicao", 0)))
        except (TypeError, ValueError):
            self.retomar = (video, 0)
        return f"{MUSICA}watch?v={video}" + (f"&list={lista}" if id_valido(lista) else "")

    def gravar_ultima(self):
        if id_valido(self.video):
            self.ajustes.gravar(ultima={"video": self.video, "lista": self.lista if id_valido(self.lista) else "",
                                        "posicao": self.posicao})
            self.gravada_em = time.monotonic()

    def abrir_musica(self):
        """O navegador abre ja sem janela; a pagina entra numa janela minimizada, para nao tirar o foco do jogo."""
        agora = time.monotonic()
        if self.musica or self.janela or agora < self.tentar_em:
            return
        if not self.navegador:
            self.estado = SEM_NAVEGADOR
            return
        self.tentar_em = agora + min(60, 5 * 2 ** self.quedas)
        self.estado = ABRINDO
        args = [*BASICO, "--remote-debugging-pipe", f"--user-data-dir={self.navegador.perfil('perfil')}",
                "--no-startup-window", "--autoplay-policy=no-user-gesture-required", "--deny-permission-prompts",
                "--disable-renderer-backgrounding", "--disable-backgrounding-occluded-windows",
                "--disable-background-timer-throttling", "--window-size=1000,720"]
        if os.environ.get("DISPLAY"):
            args.append("--ozone-platform=x11")  # no Wayland uma janela minimizada pode parar de vez
        if self.mudo:
            args.append("--mute-audio")
        try:
            canal = self.criar_canal(self.navegador, args, self.navegador.pasta)
        except OSError as e:
            self.anotar(f"o navegador nao abriu: {type(e).__name__} {e.errno}")
            self.estado = ERRO
            return
        self.anotar(f"navegador aberto: {self.navegador.nome}")
        c = self.musica = Conversa(canal, self.fila)
        self.aberta_em = agora
        c.pedir("Browser.getVersion", feito=lambda r, e: self.anotar(f"versao {(r or {}).get('product', '?')}"))
        c.pedir("Browser.setDownloadBehavior", behavior="deny")
        c.pedir("Target.setDiscoverTargets", discover=True)

        def criada(r, e):
            if not r:
                self.anotar(f"a pagina nao foi criada: {(e or {}).get('message', '')[:120]}")
                self.fechar_musica()
                return
            self.alvo_id = r["targetId"]
            c.pedir("Target.attachToTarget", feito=ligada, targetId=self.alvo_id, flatten=True)

        def ligada(r, e):
            if not r:
                self.fechar_musica()
                return
            s = self.sessao = r["sessionId"]
            c.pedir("Page.enable", s)
            c.pedir("Runtime.enable", s)
            c.pedir("Runtime.addBinding", s, name="__vitube")
            # sem isto o navegador nao carrega o som de uma pagina que nunca apareceu
            c.pedir("Emulation.setFocusEmulationEnabled", s, enabled=True)
            c.pedir("Fetch.enable", s, patterns=[{"urlPattern": "*", "resourceType": "Document"}])
            for js in self.scripts:
                c.pedir("Page.addScriptToEvaluateOnNewDocument", s, source=js)
            self.ir_para(self.endereco_inicial())

        c.pedir("Target.createTarget", feito=criada, url="about:blank", newWindow=True, windowState="minimized")

    def ir_para(self, url):
        def foi(r, e):
            erro = (r or {}).get("errorText") or (e or {}).get("message")
            if erro and "ERR_ABORTED" not in erro:
                self.anotar(f"a pagina nao abriu: {erro[:80]}")
                self.erro_em = time.monotonic()
                self.estado = ERRO
        if self.sessao:
            self.musica.pedir("Page.navigate", self.sessao, feito=foi, url=url)

    def fechar_musica(self):
        c, self.musica = self.musica, None
        self.sessao = self.alvo_id = None
        self.url = ""
        if c:
            self.gravar_ultima()
            c.encerrar()

    def no_youtube_music(self):
        return self.url.startswith(MUSICA)

    def rodar(self, corpo):
        if self.sessao:
            js = ("(()=>{const p=document.getElementById('movie_player'),v=document.querySelector('video');try{"
                  + corpo + "}catch(e){}})()")
            self.musica.pedir("Runtime.evaluate", self.sessao, expression=js)

    def rodar_leitor(self, corpo):
        if self.sessao:
            self.musica.pedir("Runtime.evaluate", self.sessao, expression="window.__rd&&__rd." + corpo)

    def ajustar_mudo(self):
        self.rodar(f"window.__vtCalar={json.dumps(not self.alvo)}")

    # -- a janela comum, para entrar na conta --

    def abrir_janela(self):
        """Sem depuracao: para o Google, e a pessoa entrando na conta no navegador dela. E e mesmo."""
        if self.janela:
            return True
        if not self.navegador:
            self.estado = SEM_NAVEGADOR
            self.anotar("nenhum navegador compativel")
            return False
        self.fechar_musica()  # o perfil e o mesmo, e so cabe um por vez
        args = [*BASICO, f"--user-data-dir={self.navegador.perfil('perfil')}", MUSICA]
        try:
            self.janela = subprocess.Popen(self.navegador.montar(args), stdin=subprocess.DEVNULL,
                                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except OSError as e:
            self.anotar(f"a janela nao abriu: {type(e).__name__}")
            return False
        self.anotar("janela aberta para entrar na conta")
        self.estado = SEM_MUSICA
        return True

    def acompanhar_janela(self):
        if self.janela and self.janela.poll() is not None:
            self.anotar("janela fechada")
            self.janela = None
            self.estado = ABRINDO
            self.tentar_em = 0.0
            self.parado_desde = time.monotonic()

    # -- o app do celular do jogo --

    def abrir_app(self):
        """Num navegador sem janela, para nada aparecer por cima do jogo."""
        if self.espelho or not self.navegador:
            return
        args = [*BASICO, "--headless=new", "--mute-audio", "--remote-debugging-pipe", "--no-startup-window",
                f"--user-data-dir={self.navegador.perfil('app')}", f"--window-size={CSS_L},{CSS_A}"]
        try:
            canal = self.criar_canal(self.navegador, args, self.navegador.pasta)
        except OSError:
            self.anotar("o app do celular nao abriu")
            return
        c = self.espelho = Conversa(canal, self.fila)

        def criada(r, e):
            if r:
                c.pedir("Target.attachToTarget", feito=ligada, targetId=r["targetId"], flatten=True)
            else:
                self.anotar("o app do celular nao abriu")

        def ligada(r, e):
            if not r:
                return
            s = self.app_sessao = r["sessionId"]
            c.pedir("Page.enable", s)
            c.pedir("Runtime.enable", s)
            c.pedir("Runtime.addBinding", s, name="__vitube")
            c.pedir("Page.addScriptToEvaluateOnNewDocument", s, source=PONTE_DO_APP)
            c.pedir("Fetch.enable", s, patterns=[{"urlPattern": APP + "*"}])
            c.pedir("Emulation.setDeviceMetricsOverride", s, width=CSS_L, height=CSS_A,
                    deviceScaleFactor=TELA_L / CSS_L, mobile=False)
            c.pedir("Emulation.setScrollbarsHidden", s, hidden=True)
            c.pedir("Emulation.setFocusEmulationEnabled", s, enabled=True)
            c.pedir("Page.navigate", s, url=APP + "#jogo")

        c.pedir("Target.createTarget", feito=criada, url="about:blank")

    def fechar_app(self):
        c, self.espelho = self.espelho, None
        self.app_sessao = None
        self.app_pronto = self.espelhando = False
        self.imagem = None
        self.editando = 0
        if c:
            c.encerrar(4)

    def rodar_app(self, corpo, feito=None):
        if self.app_sessao:
            self.espelho.pedir("Runtime.evaluate", self.app_sessao, returnByValue=True,
                               expression=f"window.__ry?{corpo}:null",
                               feito=feito and (lambda r, e: feito(((r or {}).get("result") or {}).get("value"))))
        elif feito:
            feito(None)

    def espelhar(self, sim):
        self.espelhando = sim
        self.imagem = None
        c, s = self.espelho, self.app_sessao
        if not c or not s:
            return
        if sim:
            c.pedir("Runtime.evaluate", s, expression="__ocultar(false)")
            c.pedir("Page.startScreencast", s, format="jpeg", quality=75, maxWidth=TELA_L, maxHeight=TELA_A)
        else:
            c.pedir("Page.stopScreencast", s)
            c.pedir("Runtime.evaluate", s, expression="__ocultar(true)")  # fechado, ele nao fica perguntando
        self.anotar("espelho ligado" if sim else "espelho desligado")

    def tecla(self, nome, codigo):
        for tipo in ("keyDown", "keyUp"):
            mais = {"text": "\r"} if nome == "Enter" and tipo == "keyDown" else {}
            self.espelho.pedir("Input.dispatchKeyEvent", self.app_sessao, type=tipo, key=nome, code=nome,
                               windowsVirtualKeyCode=codigo, **mais)

    def digitar(self, letra):
        if letra == 8:
            return self.tecla("Backspace", 8)
        if letra == 13:
            return self.tecla("Enter", 13)
        if letra < 32:
            return None
        if 0xD800 <= letra < 0xDC00:  # um simbolo do UTF-16 em duas partes
            self.meia_letra = letra
            return None
        if 0xDC00 <= letra < 0xE000:
            if not self.meia_letra:
                return None
            letra = 0x10000 + ((self.meia_letra - 0xD800) << 10) + letra - 0xDC00
        self.meia_letra = 0
        self.espelho.pedir("Input.insertText", self.app_sessao, text=chr(letra))
        return None

    def acompanhar_tela(self):
        app = bool(self.jogo and self.app)
        if app:
            self.abrir_app()
        if app != self.app_antes:
            self.app_antes = app
            if not app:
                self.rodar_app("__ry.sairCampo()")
        quer = app and self.app_pronto
        if quer != self.espelhando:
            self.espelhar(quer)
            if quer:
                self.rodar_app("__ry.limpar()")
        agora = time.monotonic()
        if self.imagem and self.jogo and agora - self.imagem_em >= ENTRE_IMAGENS:
            self.imagem_em = agora
            dados, self.imagem = self.imagem, None
            try:
                self.jogo.mandar(b"I", base64.b64decode(dados))
            except ValueError:
                pass

    # -- o que os navegadores contam --

    def do_navegador(self, c, m):
        if c not in (self.musica, self.espelho):
            return
        if m is None:
            da_musica = c is self.musica
            self.anotar("o navegador fechou" if da_musica else "o app do celular fechou")
            c.viva = False
            if da_musica:
                self.quedas += 1
                self.fechar_musica()
                self.estado = ABRINDO
                self.pendente = True
            else:
                self.fechar_app()
            return
        if "id" in m:
            return c.responder(m)
        metodo, p, sessao = m.get("method"), m.get("params") or {}, m.get("sessionId")
        if c is self.espelho:
            return self.do_app(metodo, p, sessao)
        if metodo == "Target.targetCreated":
            t = p["targetInfo"]
            if t.get("type") == "page" and t.get("openerId"):  # uma janela nova: abre na mesma, se puder
                c.pedir("Target.closeTarget", targetId=t["targetId"])
                if t.get("url", "").startswith(MUSICA):
                    self.ir_para(t["url"])
            return None
        if metodo == "Target.detachedFromTarget" and p.get("sessionId") == self.sessao:
            self.anotar("a janela da musica foi fechada")
            self.fechar_musica()
            self.estado = ABRINDO
            self.pendente = True
            return None
        if not sessao or sessao != self.sessao:
            return None
        if metodo == "Runtime.bindingCalled" and p.get("name") == "__vitube":
            if self.no_youtube_music():
                self.receber(str(p.get("payload", ""))[:4096])
        elif metodo == "Fetch.requestPaused":
            url = p["request"]["url"]
            if p.get("frameId") == self.alvo_id and not endereco_permitido(url):
                self.anotar("endereco fora do YouTube recusado")
                c.pedir("Fetch.failRequest", sessao, requestId=p["requestId"], errorReason="Aborted")
            else:
                c.pedir("Fetch.continueRequest", sessao, requestId=p["requestId"])
        elif metodo == "Page.frameNavigated" and not p["frame"].get("parentId"):
            f = p["frame"]
            self.url = f.get("url", "")
            self.pendente = True
            if f.get("unreachableUrl"):
                self.erro_em = time.monotonic()
                self.estado = ERRO
                self.url = ""
                return None
            self.erro_em = 0.0
            self.anotar("pagina aberta" if self.no_youtube_music() else "pagina fora do YouTube Music")
            if self.no_youtube_music():
                self.ajustar_mudo()
            elif self.url != "about:blank":
                self.estado = SEM_MUSICA
                if self.url.startswith("https://accounts.google.com/"):  # a conta foi pedida: so na janela do PC
                    self.login += 1
                    self.ir_para(MUSICA)
        elif metodo == "Page.navigatedWithinDocument" and p.get("frameId") == self.alvo_id:
            self.url = p.get("url", self.url)
        elif metodo == "Inspector.targetCrashed":
            self.anotar("a pagina falhou")
            c.pedir("Page.reload", sessao)
        return None

    def do_app(self, metodo, p, sessao):
        c = self.espelho
        if metodo == "Page.screencastFrame":
            c.pedir("Page.screencastFrameAck", sessao, sessionId=p["sessionId"])
            if self.espelhando:
                self.imagem = p["data"]
        elif metodo == "Runtime.bindingCalled":
            self.editando = int(p.get("payload") == "campo\n1")
        elif metodo == "Fetch.requestPaused":
            q = p["request"]
            rota = "/" + q["url"][len(APP):].split("#")[0]
            corpo = q.get("postData", "")
            codigo, tipo, texto, mais = self.site.responder(q["method"], rota, corpo)
            cab = {"Content-Type": tipo, "Cache-Control": "no-store", **mais}
            c.pedir("Fetch.fulfillRequest", sessao, requestId=p["requestId"], responseCode=codigo,
                    responseHeaders=[{"name": k, "value": v} for k, v in cab.items()],
                    body=base64.b64encode(texto.encode("utf-8", "replace")).decode())
        elif metodo == "Page.loadEventFired":
            self.app_pronto = True
            self.anotar("app do celular pronto")
        elif metodo == "Inspector.targetCrashed":
            self.editando = 0
            c.pedir("Page.reload", sessao)

    def receber(self, relato):
        p = relato.split("\n")
        if len(p) != 7:
            return
        try:
            volume, posicao = max(-1, min(100, int(p[6]))), int(p[5])
        except ValueError:
            return
        self.volume = volume + 1
        estado = {"tocando": TOCANDO, "pausado": PAUSADO}.get(p[0], SEM_MUSICA)
        if estado != self.estado:
            self.anotar(f"estado {p[0] if estado != SEM_MUSICA else 'vazio'}")
        self.estado, self.titulo, self.artista = estado, p[1], p[2]
        if estado == SEM_MUSICA:
            return
        self.quedas = 0
        trocou = p[3] != self.video
        self.video, self.lista = p[3], p[4]
        if posicao < 0:  # anuncio (conta sem Premium): toca normalmente e nao conta como posicao da musica
            return
        self.posicao = posicao
        if self.retomar:
            video, onde = self.retomar
            if video == self.video:
                if estado != TOCANDO or posicao < 1:
                    self.posicao = onde
                    return  # cedo demais para pular
                if onde > 5:
                    self.rodar(f"p.seekTo({onde},true)")
                    self.posicao = onde
            self.retomar = None
            return
        if trocou or time.monotonic() - self.gravada_em > 10:
            self.gravar_ultima()

    # -- os pedidos --

    def pausar_ou_tocar(self):
        if self.estado == TOCANDO:
            self.rodar(PARAR)
        elif not self.jogo or self.alvo:
            self.rodar(TOCAR)

    def voltar(self):
        def feito(r):
            self.voltas += 1
            if r not in (1, True):
                self.sair += 1
        self.rodar_app("__ry.voltar()", feito)

    def atender(self, pedido):
        if pedido >= LETRA:
            if pedido == LETRA + 27:
                self.rodar_app("__ry.sairCampo()")
            elif self.espelhando:
                self.digitar(pedido - LETRA)
            return
        app = {CIMA: "mover(0,-1)", BAIXO: "mover(0,1)", ESQUERDA: "mover(-1,0)", DIREITA: "mover(1,0)", ENTRAR: "entrar()",
               BUSCAR: "campoBusca()", INICIO: "ir('inicio')", BIBLIOTECA: "ir('biblioteca')"}
        botao = "const b=document.querySelector('ytmusic-player-bar .%s-button');b?b.click():p.%sVideo()"
        if pedido in app:
            self.rodar_app("__ry." + app[pedido])
        elif pedido == VOLTAR:
            self.voltar()
        elif pedido == PROXIMA:
            self.rodar(botao % ("next", "next"))
        elif pedido == ANTERIOR:
            self.rodar(botao % ("previous", "previous"))
        elif pedido == MAIS:
            self.rodar("p.setVolume(Math.min(100,p.getVolume()+10))")
        elif pedido == MENOS:
            self.rodar("p.setVolume(Math.max(0,p.getVolume()-10))")
        elif pedido == MOSTRAR:
            self.abrir_janela()
        elif pedido == PAUSAR:
            self.pausar_ou_tocar()

    def agir(self, a):
        """O que o app pediu. O texto pode vir da rede: so estes comandos existem, e os numeros sao limitados."""
        self.ler_em = time.monotonic() + 0.25
        m = re.fullmatch(r"(volume|posicao|escolher|ouvir) (\d{1,10})", a, re.A)
        if m:
            nome, n = m.group(1), int(m.group(2))
            if n > {"volume": 100, "posicao": 86400}.get(nome, 1 << 30):
                return None
            if nome == "volume":
                return self.rodar(f"p.setVolume({n})")
            if nome == "posicao":
                return self.rodar(f"if(!p.classList.contains('ad-showing'))p.seekTo({n},true)")
            if self.no_youtube_music():
                self.rodar_leitor(f"escolher({n},{'true' if nome == 'ouvir' else 'false'})")
            return None
        if a == "proxima":
            return self.atender(PROXIMA)
        if a == "anterior":
            return self.atender(ANTERIOR)
        if a == "tocar":
            return self.pausar_ou_tocar()
        if not self.no_youtube_music():
            if a in ("voltar", "inicio"):
                self.ir_para(MUSICA)
            return None
        fixos = {"tudo": "tudo(false)", "misturado": "tudo(true)", "continuar": "continuar()", "voltar": "voltar()",
                 "gostei": "apertar('gostei')", "repetir": "apertar('repetir')", "misturar": "apertar('misturar')",
                 "inicio": "ir('inicio')", "biblioteca": "ir('biblioteca')"}
        if a in fixos:
            self.rodar_leitor(fixos[a])
        elif a.startswith("buscar ") and len(a) < 300:
            self.rodar_leitor(f"ir('buscar',{json.dumps(a[7:])})")
        return None

    def ler_pagina(self):
        """O app recebe dados, nao imagens. A pagina so e lida enquanto alguem esta com ele aberto."""
        agora = time.monotonic()
        if not self.sessao or not self.site.olhando():
            return
        if self.ler_em and agora >= self.ler_em:
            self.ler_em = self.proxima = self.proxima_pagina = 0.0
        if agora < self.proxima:
            return
        self.proxima = agora + 0.45
        if not self.no_youtube_music():
            self.site.agora = "null"
            self.site.publicar("pagina", "null")
            return

        def ler(o, feito):
            def chegou(r, e):
                if r and "exceptionDetails" not in r:
                    feito(json.dumps((r.get("result") or {}).get("value"), ensure_ascii=False))
            self.musica.pedir("Runtime.evaluate", self.sessao, feito=chegou, returnByValue=True,
                              expression=f"window.__rd?__rd.{o}():null")

        ler("agora", lambda t: setattr(self.site, "agora", t))
        if agora >= self.proxima_pagina:
            self.proxima_pagina = agora + 1
            ler("pagina", lambda t: self.site.publicar("pagina", t))
            ler("fila", lambda t: self.site.publicar("fila", t))

    # -- a rede de casa --

    def ligar_remoto(self):
        """So abre na rede depois que a pessoa pede o QR code uma vez."""
        if self.remoto or self.remoto_falhou:
            return
        chave = self.ajustes.ler("chave")
        if not isinstance(chave, str) or not re.fullmatch(r"[A-Za-z0-9]{22}", chave):
            chave = sortear(22)
        r = Remoto(self.site, chave, self.local)
        if not r.servidor:
            self.remoto_falhou = True
            self.anotar("o controle pelo celular nao abriu")
            return
        self.remoto = r
        self.ajustes.gravar(chave=chave, remoto=True)
        self.anotar("controle pelo celular ligado")
        self.endereco_em = 0.0

    def atualizar_endereco(self):
        agora = time.monotonic()
        if not self.remoto or agora < self.endereco_em:
            return
        self.endereco_em = agora + 10
        e = self.remoto.endereco()
        if e != self.endereco:
            self.endereco = e
            self.qr = (gerar_qr(e) or b"") if e else b""

    # -- o jogo --

    def do_jogo(self, j, tipo, dados):
        if tipo == b"J" and j is not self.jogo:
            if self.jogo:
                self.jogo.fechar()
            self.jogo = j
            self.mandado = {}
            self.pendente = True
            self.tentar_em, self.quedas = 0.0, 0
            self.anotar("ligado ao mod")
        if j is not self.jogo:
            if tipo == b"P" and dados == struct.pack("<i", MOSTRAR):  # a preparacao, no terminal
                j.mandar(b"P", struct.pack("<i", int(self.abrir_janela())))
            return
        if tipo is None:
            self.anotar("o mod desligou")
            self.jogo = None
            self.tocar = self.app = False
            self.som = (0, 0, 0)
            self.parado_desde = time.monotonic()
        elif tipo == b"J" and len(dados) == 28:
            tocar, app, congelado, qr, *som = struct.unpack("<7i", dados)
            self.tocar, self.app, self.congelado, self.som = bool(tocar), bool(app), bool(congelado), tuple(som)
            if qr:
                self.ligar_remoto()
        elif tipo == b"P" and len(dados) == 4:
            self.atender(struct.unpack("<i", dados)[0])

    def contar_ao_jogo(self):
        j, agora = self.jogo, time.monotonic()
        if not j:
            return

        def texto(t):
            return t.replace("\0", "").encode("utf-8", "replace")[:255].decode("utf-8", "ignore").encode()

        novo = {b"T": texto(self.titulo) + b"\0" + texto(self.artista) + b"\0",
                b"Q": self.endereco.encode()[:95] + b"\0" + self.qr if self.qr else b"",
                b"E": struct.pack("<8i", self.estado, self.editando, self.sair, self.login, self.voltas, self.volume,
                                  int(self.espelhando), 0)}
        for tipo, dados in novo.items():
            if self.mandado.get(tipo) != dados or (tipo == b"E" and agora - self.mandado_em > 0.5):
                j.mandar(tipo, dados)
                self.mandado[tipo] = dados
                if tipo == b"E":
                    self.mandado_em = agora

    def acompanhar_radio(self):
        """Manda para a pagina como o radio do cenario soa. De tempo em tempo repete: a pagina pode ter recarregado."""
        agora = time.monotonic()
        ganho, lado, longe = self.som if self.jogo and not self.congelado else (0, *self.som[1:])
        a = self.som_antes
        ligou = bool(ganho) != bool(a[0])
        if not ganho and not ligou:
            return
        if not ligou and agora - self.som_em < 1 and abs(ganho - a[0]) < 8 and abs(lado - a[1]) < 15 and abs(longe - a[2]) < 8:
            return
        if ligou:
            self.anotar("som de radio do cenario" if ganho else "som normal")
        self.som_antes, self.som_em = (ganho, lado, longe), agora
        if self.sessao:
            g = (ganho - 1) / 1000 if ganho else -1
            self.musica.pedir("Runtime.evaluate", self.sessao,
                              expression=f"window.__vt&&__vt.radio({g:.3f},{lado / 1000:.3f},{longe / 1000:.3f})")

    def tique(self):
        agora = time.monotonic()
        self.acompanhar_janela()
        self.atualizar_endereco()
        self.acompanhar_tela()
        self.acompanhar_radio()
        self.ler_pagina()
        with self.site.trava:
            self.site.estado = {"titulo": self.titulo, "artista": self.artista, "estado": min(self.estado, SEM_MUSICA),
                                "jogo": bool(self.jogo), "estacao": self.alvo, "janela": bool(self.janela)}
        if self.musica and self.estado == ABRINDO and agora - self.aberta_em > PRESA:
            self.anotar("a pagina nao respondeu: abrindo de novo")
            self.quedas += 1
            self.fechar_musica()
        if self.jogo:
            self.abrir_musica()
        self.contar_ao_jogo()

        alvo = bool(self.jogo and self.tocar and not self.congelado)
        if alvo != self.alvo:
            self.alvo = alvo
            self.pendente = True
            self.ordem_em = 0.0
            self.anotar("o jogo ligou a estacao" if alvo else "o jogo desligou a estacao")
            if not alvo:
                self.gravar_ultima()
            self.ajustar_mudo()
        if self.erro_em and agora - self.erro_em > 15:
            self.erro_em = agora
            self.ir_para(self.endereco_inicial())
        if not self.alvo and self.estado == TOCANDO:
            self.pendente = True  # escolhida pelo celular: espera o carro
        if not self.pendente or agora - self.ordem_em < 0.7 or self.estado not in (TOCANDO, PAUSADO):
            return
        if (self.estado == TOCANDO) == self.alvo:
            self.pendente = False
            return
        self.ordem_em = agora
        self.rodar(f"window.__vtCalar={json.dumps(not self.alvo)};" + (TOCAR if self.alvo else PARAR))

    def passo(self):
        espera = RAPIDO if self.espelhando else RADIO if self.jogo and self.som[0] else CALMO
        try:
            evento = self.fila.get(timeout=espera)
            while True:
                quem, *resto = evento
                try:
                    {"navegador": self.do_navegador, "jogo": self.do_jogo, "acao": self.agir}[quem](*resto)
                except (KeyError, TypeError, ValueError) as e:  # resposta inesperada do navegador: perde so esta
                    self.anotar(f"evento ignorado: {type(e).__name__} {e}")
                evento = self.fila.get_nowait()
        except queue.Empty:
            pass
        self.tique()

    def livre(self):
        return not self.jogo and not self.janela and time.monotonic() - self.parado_desde > SOZINHO

    def rodar_ate_o_fim(self, para_sempre=False):
        if self.ajustes.ler("remoto"):
            self.ligar_remoto()
        signal.signal(signal.SIGTERM, lambda *a: (_ for _ in ()).throw(KeyboardInterrupt()))
        try:
            while para_sempre or not self.livre():
                self.passo()
                if self.livre():
                    self.fechar_musica()
                    self.fechar_app()
        except KeyboardInterrupt:
            pass
        finally:
            self.anotar("fechando")
            self.escuta.close()
            if self.jogo:
                self.jogo.fechar()
            if self.remoto:
                self.remoto.fechar()
            self.fechar_app()
            self.fechar_musica()


# ---- preparar o sistema ----

def escutar():
    """A porta que o systemd ja abriu, ou uma nova."""
    if os.environ.get("LISTEN_PID") == str(os.getpid()) and int(os.environ.get("LISTEN_FDS", "0")) >= 1:
        for v in ("LISTEN_PID", "LISTEN_FDS", "LISTEN_FDNAMES"):
            os.environ.pop(v, None)
        os.set_inheritable(3, False)
        return socket.socket(fileno=3)
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    if os.name != "nt":
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind(("127.0.0.1", PORTA))
    s.listen(4)
    return s


def pasta_systemd():
    return Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "systemd/user"


def aspas_systemd(t):
    return '"' + str(t).replace("\\", "\\\\").replace('"', '\\"').replace("%", "%%").replace("$", "$$") + '"'


def unidades():
    return {
        "vitube.socket": "[Unit]\nDescription=VITube: espera o jogo chamar o tocador\n\n"
                         f"[Socket]\nListenStream=127.0.0.1:{PORTA}\n\n[Install]\nWantedBy=sockets.target\n",
        "vitube.service": "[Unit]\nDescription=VITube: tocador do YouTube Music\n\n[Service]\n"
                          f"ExecStart={aspas_systemd(sys.executable)} {aspas_systemd(Path(__file__).resolve())} --servico\n"
                          "TimeoutStopSec=30\n",
    }


def systemctl(*args):
    try:
        return subprocess.run(["systemctl", "--user", *args], capture_output=True, text=True, timeout=30,
                              stdin=subprocess.DEVNULL).returncode == 0
    except (OSError, subprocess.SubprocessError):
        return False


def ligar_no_sistema():
    pasta = pasta_systemd()
    pasta.mkdir(parents=True, exist_ok=True)
    for nome, texto in unidades().items():
        (pasta / nome).write_text(texto, encoding="utf-8")
    systemctl("daemon-reload")
    systemctl("stop", "vitube.service")
    return systemctl("enable", "vitube.socket") and systemctl("restart", "vitube.socket")


def pedir_ao_servico(pedido):
    """Fala com o servico do mesmo jeito que o mod. Verdadeiro se ele aceitou."""
    try:
        with socket.create_connection(("127.0.0.1", PORTA), 5) as s:
            s.settimeout(15)
            s.sendall(SAUDACAO + ler_chave().encode())
            if receber_exato(s, len(SAUDACAO)) != SAUDACAO:
                return False
            s.sendall(struct.pack("<cIi", b"P", 4, pedido))
            return receber_exato(s, 9) == struct.pack("<cIi", b"P", 4, 1)
    except (OSError, struct.error):
        pass
    return False


def diagnostico():
    try:
        sistema = platform.freedesktop_os_release().get("PRETTY_NAME", "?")
    except (OSError, AttributeError):
        sistema = platform.system()
    n = achar_navegador(Ajustes(pasta_dados() / "ajustes.json").ler("navegador"))
    print(f"VITube {VERSAO}")
    print(f"Sistema: {sistema}, {platform.machine()}, Python {platform.python_version()}")
    print(f"Tela: {os.environ.get('XDG_SESSION_TYPE', '?')}, {os.environ.get('XDG_CURRENT_DESKTOP', '?')}")
    print(f"Navegador: {n.nome if n else 'nenhum'} {perguntar(*n.comando, '--version') if n else ''}")
    print(f"Chave ao lado do mod: {'sim' if ler_chave() else 'nao'}")
    print(f"Chamado pelo systemd: {'sim' if systemctl('is-active', 'vitube.socket') else 'nao'}")
    r = pasta_dados() / "tocador.log"
    if r.is_file():
        print("Registro:")
        print("\n".join("  " + x for x in r.read_text(encoding="utf-8", errors="replace").splitlines()[-60:]))


def remover(apagar_login):
    systemctl("disable", "--now", "vitube.socket")
    systemctl("stop", "vitube.service")
    for nome in unidades():
        try:
            (pasta_systemd() / nome).unlink()
        except OSError:
            pass
    systemctl("daemon-reload")
    try:
        arquivo_chave().unlink()
    except OSError:
        pass
    print("O VITube nao abre mais sozinho.")
    n = achar_navegador(Ajustes(pasta_dados() / "ajustes.json").ler("navegador"))
    pastas = [p for p in {pasta_dados(), n.pasta if n else pasta_dados()} if p.exists()]
    if apagar_login:
        for p in pastas:
            shutil.rmtree(p, ignore_errors=True)
        print("O login e os ajustes do VITube foram apagados.")
    else:
        print("O login continua guardado. Para apagar tambem: python3 vitube.py --remover --apagar-login")


def main():
    a = argparse.ArgumentParser(description="Tocador do VITube para Linux. Sem opcoes: prepara tudo e abre a janela do login.")
    a.add_argument("--servico", action="store_true", help="usado pelo systemd quando o jogo chama")
    a.add_argument("--manual", action="store_true", help="fica aberto neste terminal, para sistemas sem systemd")
    a.add_argument("--navegador", metavar="NOME", help="usa este navegador, por exemplo chromium ou com.google.Chrome")
    a.add_argument("--diagnostico", action="store_true", help="mostra dados do sistema para um pedido de ajuda")
    a.add_argument("--remover", action="store_true", help="desfaz o que a preparacao fez")
    a.add_argument("--apagar-login", action="store_true", help="com --remover, apaga tambem o login")
    o = a.parse_args()
    if not sys.platform.startswith("linux"):
        raise SystemExit("Este programa e so para Linux. No Windows, use o VITube.exe.")
    if os.geteuid() == 0:
        raise SystemExit("Rode sem sudo, com o mesmo usuario que joga.")
    if o.diagnostico:
        return diagnostico()
    if o.remover:
        return remover(o.apagar_login)

    dados = pasta_dados()
    ajustes = Ajustes(dados / "ajustes.json")
    if o.navegador:
        ajustes.gravar(navegador=o.navegador)
    navegador = achar_navegador(ajustes.ler("navegador"))
    if o.servico:
        chave = ler_chave()
        if not chave:
            raise SystemExit("Falta preparar: python3 vitube.py")
        t = Tocador(Registro(dados / "tocador.log"), dados, navegador, escutar(), chave)
        return t.rodar_ate_o_fim()

    if not navegador:
        raise SystemExit("Nao achei Chrome, Chromium, Brave ou Edge. Instale um deles pela loja do seu sistema e rode de novo.")
    print(f"Navegador: {navegador.nome}")
    try:
        criar_chave()
    except OSError:
        raise SystemExit("Nao consegui gravar nesta pasta. Ela precisa ser a pasta mods/VITube/linux do jogo, com permissao de escrita.")
    if not o.manual and ligar_no_sistema():
        if not pedir_ao_servico(MOSTRAR):
            raise SystemExit("Preparado, mas a janela nao abriu. Rode: python3 vitube.py --diagnostico")
        print("Pronto. Entre na sua conta na janela que abriu e depois feche a janela.")
        print("Da proxima vez, e so abrir o jogo.")
        return None
    if not o.manual:
        print("Este sistema nao deixou o VITube abrir sozinho. Vou ficar aberto aqui.")
    try:
        escuta = escutar()
    except OSError:
        raise SystemExit("O VITube ja esta aberto em outro terminal.")
    t = Tocador(Registro(), dados, navegador, escuta, ler_chave())
    t.abrir_janela()
    print("Entre na conta, feche a janela do navegador e abra o jogo. Deixe este terminal aberto; Ctrl+C encerra.")
    return t.rodar_ate_o_fim(para_sempre=True)


if __name__ == "__main__":
    main()
