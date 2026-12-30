#!/usr/bin/env python3
"""Um navegador de mentira: fala o protocolo pelos arquivos 3 e 4, como o Chrome, para testar o vitube.py sem internet nem tela."""
import json, os, sys, time
if "--version" in sys.argv:
    print("Falso 1.0"); sys.exit()
diario = open(os.environ["FALSO_DIARIO"], "a")
def anotar(*a): print(*a, file=diario, flush=True)
if "--remote-debugging-pipe" not in sys.argv:
    anotar("JANELA", json.dumps(sys.argv[1:])); time.sleep(float(os.environ.get("FALSO_JANELA", "2"))); anotar("JANELA FECHOU"); sys.exit()
app = "--headless=new" in sys.argv
anotar("ABRIU", "app" if app else "musica", json.dumps(sys.argv[1:]))
def mandar(**m): os.write(4, json.dumps(m).encode() + b"\0")
resto, tocando = b"", False
while True:
    d = os.read(3, 65536)
    if not d: anotar("CANO FECHOU", "app" if app else "musica"); break
    *m, resto = (resto + d).split(b"\0")
    for x in map(json.loads, m):
        nome, p, s = x["method"], x["params"], x.get("sessionId")
        r = {"Target.createTarget": {"targetId": "T"}, "Target.attachToTarget": {"sessionId": "S"}, "Browser.getVersion": {"product": "Falso/1"}}.get(nome, {})
        if nome == "Runtime.evaluate":
            e = p["expression"]; r = {"result": {"value": 1}}
            if "playVideo" in e or "pauseVideo" in e:
                tocando = "playVideo" in e
                mandar(method="Runtime.bindingCalled", sessionId=s, params={"name": "__vitube", "payload": "\n".join(["tocando" if tocando else "pausado", "Música", "Artista", "abc", "", "5", "70"])})
        mandar(id=x["id"], result=r, **({"sessionId": s} if s else {}))
        if nome == "Page.navigate":
            anotar("FOI", p["url"])
            mandar(method="Page.frameNavigated", sessionId=s, params={"frame": {"id": "T", "url": p["url"]}})
            if app: mandar(method="Page.loadEventFired", sessionId=s, params={})
            else: mandar(method="Runtime.bindingCalled", sessionId=s, params={"name": "__vitube", "payload": "\n".join(["pausado", "Música", "Artista", "abc", "", "5", "70"])})
        elif nome == "Page.startScreencast":
            mandar(method="Page.screencastFrame", sessionId=s, params={"data": "aW1hZ2Vt", "sessionId": 1})
        elif nome == "Browser.close":
            anotar("FECHOU", "app" if app else "musica"); sys.exit()
