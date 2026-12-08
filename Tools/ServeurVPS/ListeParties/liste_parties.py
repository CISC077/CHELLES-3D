#!/usr/bin/env python3
# CHELLES 3D - VERSION 6 (03/12/2026) : liste des parties Internet.
# 08/12/2026 V8.1 : champ "officiel" (serveur du VPS en tete) et "spectateurs".
# Les joueurs qui hebergent une partie l'annoncent ici toutes les 30 secondes ;
# le bouton SEARCH du jeu lit la liste. Rien d'autre n'est garde (pas de mot de passe).
# Ecoute sur 127.0.0.1:8098, nginx renvoie http://51.178.54.208/parties/... ici.
#
# 04/12/2026 : JOUEURS EN LIGNE pour le ruban du site chelles3d.fr.
#   Chaque jeu lance (demo ou version complete) envoie toutes les 60 s POST /presence
#   {cle, version, mode, t, preuve}. Rien de personnel : une cle tiree au hasard a chaque lancement.
#   Le createur est reconnu par une preuve (HMAC-SHA1) calculee avec la cle secrete de son PC ;
#   le VPS ne garde que l'empreinte de cette cle dans /etc/chelles3d-parties/createur.cle.
#   GET /presence (lu par le site) ne donne que des nombres : jamais d'adresse IP.
import hashlib
import hmac
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs

DUREE_VIE = 75          # secondes sans nouvelle annonce -> la partie disparait
MAX_PARTIES = 500
MAX_PAR_IP = 4
# 08/12/2026 V8.1 : seul le serveur dedie du VPS lui-meme peut se dire "SERVEUR OFFICIEL"
IP_OFFICIELLES = ("51.178.54.208", "127.0.0.1", "::1")
TAILLE_MAX = 4096

parties = {}            # cle -> dict
verrou = threading.Lock()

PRESENCE_VIE = 150      # secondes sans nouvelle -> le joueur n'est plus compte
MAX_PRESENCES = 5000
MAX_PRESENCES_PAR_IP = 12
FICHIER_CREATEUR = "/etc/chelles3d-parties/createur.cle"
MODES = ("solo", "hote", "invite")
presences = {}          # cle -> dict


def nettoyer_presences():
    limite = time.time() - PRESENCE_VIE
    for cle in [c for c, p in presences.items() if p["vu"] < limite]:
        del presences[cle]


def cle_createur():
    try:
        with open(FICHIER_CREATEUR, "r", encoding="ascii") as f:
            return f.read().strip().upper()
    except OSError:
        return ""


def preuve_createur_valide(cle, t, preuve):
    secret = cle_createur()
    if len(secret) < 20 or not preuve:
        return False
    try:
        t = int(t)
    except (TypeError, ValueError):
        return False
    if abs(time.time() - t) > 300:
        return False
    attendu = hmac.new(secret.encode("ascii"), ("%s|%d" % (cle, t)).encode("utf-8"), hashlib.sha1).hexdigest()
    return hmac.compare_digest(attendu.upper(), str(preuve).strip().upper()[:64])


def resume_presences():
    nettoyer_presences()
    versions = {}
    createur = None
    joueurs = 0
    multi = 0
    for p in presences.values():
        if p["createur"]:
            if createur is None or p["mode"] != "solo":
                createur = p["mode"]
            continue
        joueurs += 1
        if p["mode"] != "solo":
            multi += 1
        versions[p["version"]] = versions.get(p["version"], 0) + 1
    return {
        "ok": True,
        "createur": createur is not None,
        "createur_mode": createur or "",
        "joueurs": joueurs,
        "multi": multi,
        "versions": versions,
    }


def nettoyer():
    limite = time.time() - DUREE_VIE
    for cle in [c for c, p in parties.items() if p["vu"] < limite]:
        del parties[cle]


def texte(valeur, longueur):
    return str(valeur if valeur is not None else "")[:longueur]


def entier(valeur, mini, maxi, defaut):
    try:
        return max(mini, min(maxi, int(valeur)))
    except (TypeError, ValueError):
        return defaut


class Gestion(BaseHTTPRequestHandler):
    server_version = "ChellesListe/1"

    def ip(self):
        return (self.headers.get("X-Real-IP") or self.client_address[0]).strip()

    def repondre(self, code, objet, public=False):
        corps = json.dumps(objet, ensure_ascii=False).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(corps)))
        self.send_header("Cache-Control", "no-store")
        if public:
            # le site chelles3d.fr lit ce resume depuis le navigateur des visiteurs
            self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(corps)

    def lire_json(self):
        taille = entier(self.headers.get("Content-Length"), 0, TAILLE_MAX + 1, 0)
        if taille <= 0 or taille > TAILLE_MAX:
            return None
        try:
            return json.loads(self.rfile.read(taille).decode("utf-8"))
        except Exception:
            return None

    def chemin(self):
        p = urlparse(self.path).path
        if p.startswith("/parties"):
            p = p[len("/parties"):]
        return p or "/"

    def do_GET(self):
        p = self.chemin()
        if p in ("/", "/liste"):
            version = parse_qs(urlparse(self.path).query).get("version", [""])[0]
            with verrou:
                nettoyer()
                liste = [
                    dict({k: v for k, v in partie.items() if k not in ("cle", "vu", "ip_publique")}, ip=partie.get("ip_publique", partie["ip"]))
                    for partie in parties.values()
                    if not version or partie["version"] == version
                ]
            liste.sort(key=lambda x: (not x.get("officiel"), x["prive"], -x["joueurs"], x["nom"].lower()))
            self.repondre(200, {"parties": liste, "total": len(liste)})
        elif p == "/etat":
            with verrou:
                nettoyer()
                self.repondre(200, {"ok": True, "parties": len(parties)})
        elif p == "/presence":
            with verrou:
                nettoyer()
                resume = resume_presences()
                resume["parties"] = len(parties)
            self.repondre(200, resume, public=True)
        else:
            self.repondre(404, {"erreur": "inconnu"})

    def do_POST(self):
        p = self.chemin()
        donnees = self.lire_json()
        if not isinstance(donnees, dict):
            self.repondre(400, {"erreur": "json"})
            return
        cle = texte(donnees.get("cle"), 64)
        if len(cle) < 16:
            self.repondre(400, {"erreur": "cle"})
            return
        ip = self.ip()
        if p == "/presence":
            mode = texte(donnees.get("mode"), 8)
            presence = {
                "version": texte(donnees.get("version"), 32) or "?",
                "mode": mode if mode in MODES else "solo",
                "createur": preuve_createur_valide(cle, donnees.get("t"), donnees.get("preuve")),
                "ip": ip,
                "vu": time.time(),
            }
            with verrou:
                nettoyer_presences()
                deja = presences.get(cle)
                if deja is None:
                    if len(presences) >= MAX_PRESENCES or sum(1 for x in presences.values() if x["ip"] == ip) >= MAX_PRESENCES_PAR_IP:
                        self.repondre(429, {"erreur": "trop"})
                        return
                elif deja["ip"] != ip:
                    self.repondre(403, {"erreur": "ip"})
                    return
                presences[cle] = presence
            self.repondre(200, {"ok": True, "createur": presence["createur"]})
            return
        if p == "/presence/fin":
            with verrou:
                presence = presences.get(cle)
                if presence and presence["ip"] == ip:
                    del presences[cle]
            self.repondre(200, {"ok": True})
            return
        if p == "/annoncer":
            partie = {
                "nom": texte(donnees.get("nom"), 24) or "Joueur",
                "ip": ip,
                "port": entier(donnees.get("port"), 1, 65535, 7777),
                "joueurs": entier(donnees.get("joueurs"), 0, 7, 1),
                "spectateurs": entier(donnees.get("spectateurs"), 0, 12, 0),
                "officiel": bool(donnees.get("officiel")) and ip in IP_OFFICIELLES,
                # le serveur officiel peut se voir en 127.0.0.1 : les joueurs doivent recevoir l'adresse publique
                "ip_publique": IP_OFFICIELLES[0] if (bool(donnees.get("officiel")) and ip in IP_OFFICIELLES) else ip,
                "max": entier(donnees.get("max"), 2, 6, 6),
                "prive": bool(donnees.get("prive")),
                "accord": bool(donnees.get("accord")),
                "pvp": bool(donnees.get("pvp", True)),
                "version": texte(donnees.get("version"), 32),
                "cle": cle,
                "vu": time.time(),
            }
            with verrou:
                nettoyer()
                deja = parties.get(cle)
                if deja is None:
                    if len(parties) >= MAX_PARTIES or sum(1 for x in parties.values() if x["ip"] == ip) >= MAX_PAR_IP:
                        self.repondre(429, {"erreur": "trop"})
                        return
                elif deja["ip"] != ip:
                    self.repondre(403, {"erreur": "ip"})
                    return
                parties[cle] = partie
            self.repondre(200, {"ok": True, "ip": ip})
        elif p == "/retirer":
            with verrou:
                partie = parties.get(cle)
                if partie and partie["ip"] == ip:
                    del parties[cle]
            self.repondre(200, {"ok": True})
        else:
            self.repondre(404, {"erreur": "inconnu"})

    def log_message(self, format, *args):
        pass


if __name__ == "__main__":
    serveur = ThreadingHTTPServer(("127.0.0.1", 8098), Gestion)
    serveur.daemon_threads = True
    print("Liste des parties CHELLES 3D sur 127.0.0.1:8098", flush=True)
    serveur.serve_forever()
