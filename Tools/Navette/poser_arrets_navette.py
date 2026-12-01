# -*- coding: utf-8 -*-
"""NAVETTE - pose les VRAIS arrets de bus de Chelles dans la carte /Game/Maps/Rachid.

Lance par INSTALLER_NAVETTE.bat (Unreal FERME : il l'ouvre, travaille, enregistre et referme),
ou dans l'editeur : File > Execute Python Script > Tools/Navette/poser_arrets_navette.py

1. lit Tools/Navette/arrets_osm.json (arrets de bus OpenStreetMap, telecharges par le .bat) ;
2. garde seulement les arrets qui sont DANS la zone de la carte (meme zone que la circulation) ;
3. enregistre Rachid et en fait une copie dans Tools/Navette/sauvegarde/ ;
4. enleve les arrets d'un passage precedent (etiquette NavetteOSM) ;
   les autres arrets BP_Arret_Bus poses a la main sont DESACTIVES (pas supprimes : etiquette NavetteDesactive) ;
5. pose un BP_Arret_Bus (panneau BUS + nom de l'arret) a la place de chaque vrai arret ;
6. enregistre Rachid.

En jeu, les arrets sont cales tout seuls sur le trottoir, face a la route (plugin ChellesBus).
Annuler : RETIRER_NAVETTE.bat (enleve ces arrets, reactive les anciens).
Journal : Tools/Navette/navette.log
"""
import json
import math
import os
import shutil
import time
import traceback
import unicodedata

import unreal

CARTE = "/Game/Maps/Rachid"
BP_ARRET = "/Game/Chelles/Bus/BP_Arret_Bus"
CLASSE_ARRET = "/Script/ChellesBus.ArretBusChelles"
TAG = "NavetteOSM"
TAG_DESACTIVE = "NavetteDesactive"
DOSSIER_OUTLINER = "Navette/Arrets"

# meme valeurs que le Circulation Spawner si on ne peut pas les lire
LAT0, LON0, LIMITE = 48.8795, 2.5912, 52000.0

ell = unreal.EditorLevelLibrary
eal = unreal.EditorAssetLibrary
PROJET = os.path.abspath(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
ICI = os.path.join(PROJET, "Tools", "Navette")
JOURNAL = os.path.join(ICI, "navette.log")
FICHIER_ARRETS = os.path.join(ICI, "arrets_osm.json")
RETIRER = os.environ.get("CHELLES_NAVETTE_RETIRER") == "1"


def log(msg):
    unreal.log("[Navette] " + str(msg))
    try:
        os.makedirs(ICI, exist_ok=True)
        with open(JOURNAL, "a", encoding="utf-8") as f:
            f.write(time.strftime("%H:%M:%S ") + str(msg) + "\n")
    except Exception:
        pass


def a_tag(acteur, tag):
    try:
        return any(str(t) == tag for t in acteur.get_editor_property("tags"))
    except Exception:
        return False


def mettre_tags(acteur, ajouter=(), enlever=()):
    tags = [t for t in acteur.get_editor_property("tags") if str(t) not in enlever]
    for tag in ajouter:
        if not any(str(t) == tag for t in tags):
            tags.append(unreal.Name(tag))
    acteur.set_editor_property("tags", tags)


def lire_actif(acteur):
    for nom in ("actif", "b_actif", "bActif"):
        try:
            return bool(acteur.get_editor_property(nom))
        except Exception:
            pass
    return True


def regler_actif(acteur, valeur):
    for nom in ("actif", "b_actif", "bActif"):
        try:
            acteur.set_editor_property(nom, valeur)
            return True
        except Exception:
            pass
    return False


def tracer_sol(monde, x, y):
    try:
        hit = unreal.SystemLibrary.line_trace_single(
            monde, unreal.Vector(x, y, 50000.0), unreal.Vector(x, y, -50000.0),
            unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
    except Exception:
        return None
    if hit is None or isinstance(hit, tuple):
        return None
    try:
        return hit.get_editor_property("impact_point").z
    except Exception:
        pass
    try:
        return hit.to_tuple()[5].z
    except Exception:
        return None


def lire_projection(acteurs):
    lat0, lon0, dx, dy, limite = LAT0, LON0, 0.0, 0.0, LIMITE
    for a in acteurs:
        if a.get_class().get_name() != "CirculationSpawner":
            continue
        try:
            lat0 = float(a.get_editor_property("latitude_centre"))
            lon0 = float(a.get_editor_property("longitude_centre"))
        except Exception as e:
            log("   (centre de la carte non lu, valeurs par defaut : %s)" % e)
        try:
            d = a.get_editor_property("decalage_de_la_carte")
            dx, dy = float(d.x), float(d.y)
        except Exception:
            pass
        try:
            limite = float(a.get_editor_property("limite_de_la_zone"))
        except Exception:
            pass
        log("Projection lue sur %s : centre %.5f, %.5f ; decalage %.0f, %.0f ; zone +/- %.0f m"
            % (a.get_actor_label(), lat0, lon0, dx, dy, limite / 100.0))
        break
    else:
        log("ATTENTION : pas de Circulation Spawner dans la carte, projection par defaut.")
    return lat0, lon0, dx, dy, limite


def vers_carte(lat, lon, proj):
    lat0, lon0, dx, dy, _ = proj
    mlat = 111320.0
    mlon = 111320.0 * math.cos(math.radians(lat0))
    return ((lon - lon0) * mlon * 100.0 + dx, -(lat - lat0) * mlat * 100.0 + dy)


def simplifier(nom):
    n = unicodedata.normalize("NFKD", nom).encode("ascii", "ignore").decode("ascii")
    return " ".join(n.lower().replace("-", " ").split())


def lire_arrets_osm():
    if not os.path.isfile(FICHIER_ARRETS):
        log("Fichier %s absent : essai de telechargement direct..." % FICHIER_ARRETS)
        try:
            import urllib.parse
            import urllib.request
            q = ('[out:json][timeout:60];(node["highway"="bus_stop"](48.872,2.580,48.887,2.603);'
                 'node["public_transport"="platform"]["bus"="yes"](48.872,2.580,48.887,2.603););out;')
            donnees = urllib.parse.urlencode({"data": q}).encode()
            requete = urllib.request.Request("https://overpass-api.de/api/interpreter", data=donnees,
                                             headers={"User-Agent": "CHELLES3D-Navette/1.1 (jeu Unreal)",
                                                      "Accept": "application/json,*/*"})
            with urllib.request.urlopen(requete, timeout=90) as r:
                texte = r.read().decode("utf-8")
            with open(FICHIER_ARRETS, "w", encoding="utf-8") as f:
                f.write(texte)
        except Exception as e:
            log("ECHEC du telechargement (%s). Verifiez Internet et relancez INSTALLER_NAVETTE.bat." % e)
            return None
    with open(FICHIER_ARRETS, encoding="utf-8") as f:
        return json.load(f).get("elements", [])


def choisir_arrets(elements, proj):
    limite = proj[4]
    arrets = []
    hors_zone = 0
    for e in elements:
        if e.get("type") != "node" or "lat" not in e:
            continue
        tags = e.get("tags", {})
        nom = (tags.get("name") or tags.get("official_name") or "").strip() or "Arret de bus"
        x, y = vers_carte(e["lat"], e["lon"], proj)
        if limite > 0 and (abs(x - proj[2]) > limite * 0.97 or abs(y - proj[3]) > limite * 0.97):
            hors_zone += 1
            continue
        arrets.append({"nom": nom, "x": x, "y": y, "id": e.get("id")})
    # doublons : meme nom a moins de 25 m (arret + quai du meme cote), ou n'importe quel arret a moins de 10 m
    garde = []
    for a in arrets:
        doublon = False
        for b in garde:
            d = math.hypot(a["x"] - b["x"], a["y"] - b["y"])
            if d < 1000.0 or (d < 2500.0 and simplifier(a["nom"]) == simplifier(b["nom"])):
                doublon = True
                break
        if not doublon:
            garde.append(a)
    log("%d arret(s) OpenStreetMap, %d hors de la carte, %d doublon(s) -> %d arret(s) poses."
        % (len(elements), hors_zone, len(arrets) - len(garde), len(garde)))
    return garde


def classe_arret():
    try:
        if eal.does_asset_exist(BP_ARRET):
            c = eal.load_blueprint_class(BP_ARRET)
            if c is not None:
                return c
    except Exception:
        pass
    return unreal.load_class(None, CLASSE_ARRET)


def sauvegarder_carte():
    ell.save_current_level()
    fichier = os.path.join(PROJET, "Content", "Maps", "Rachid.umap")
    dossier = os.path.join(ICI, "sauvegarde")
    os.makedirs(dossier, exist_ok=True)
    copie = os.path.join(dossier, "Rachid_%s.umap" % time.strftime("%Y-%m-%d_%H%M"))
    shutil.copy2(fichier, copie)
    log("Copie de securite de Rachid : %s" % copie)


def main():
    open(JOURNAL, "w").close()
    monde = ell.get_editor_world()
    if monde is None or monde.get_name() != "Rachid":
        log("chargement de %s ..." % CARTE)
        ell.load_level(CARTE)
        monde = ell.get_editor_world()
    log("Carte : %s" % monde.get_path_name())
    acteurs = ell.get_all_level_actors()
    classe_cpp = unreal.load_class(None, CLASSE_ARRET)
    if classe_cpp is None:
        log("ABANDON : le plugin ChellesBus n'est pas charge (compilation ratee ?).")
        return
    tous_arrets = [a for a in acteurs if isinstance(a, classe_cpp)]
    anciens = [a for a in tous_arrets if a_tag(a, TAG)]
    a_la_main = [a for a in tous_arrets if not a_tag(a, TAG)]

    if RETIRER:
        sauvegarder_carte()
        for a in anciens:
            ell.destroy_actor(a)
        remis = 0
        for a in a_la_main:
            if a_tag(a, TAG_DESACTIVE):
                regler_actif(a, True)
                mettre_tags(a, enlever=(TAG_DESACTIVE,))
                remis += 1
        log("%d arret(s) de la navette enleve(s), %d arret(s) pose(s) a la main reactive(s)." % (len(anciens), remis))
        log("Pour couper aussi les navettes : Navette=Non dans Plugins\\ChellesBus\\Bus.txt")
        log("Rachid enregistree." if ell.save_current_level() else "ATTENTION : Rachid non enregistree (File > Save Current).")
        return

    elements = lire_arrets_osm()
    if elements is None:
        return
    proj = lire_projection(acteurs)
    arrets = choisir_arrets(elements, proj)
    if len(arrets) < 2:
        log("ABANDON : moins de 2 arrets de bus dans la zone de la carte. Rien n'a ete modifie.")
        return
    classe = classe_arret()
    if classe is None:
        log("ABANDON : classe d'arret de bus introuvable.")
        return

    sauvegarder_carte()
    for a in anciens:
        ell.destroy_actor(a)
    log("%d arret(s) d'un passage precedent enleve(s)." % len(anciens))
    desactives = 0
    for a in a_la_main:
        try:
            if lire_actif(a) and regler_actif(a, False):
                mettre_tags(a, ajouter=(TAG_DESACTIVE,))
                desactives += 1
        except Exception as e:
            log("   arret %s non desactive : %s" % (a.get_actor_label(), e))
    if desactives:
        log("%d arret(s) pose(s) a la main desactive(s) (pas supprime(s)) : seuls les vrais arrets servent." % desactives)

    poses = 0
    for a in arrets:
        z = tracer_sol(monde, a["x"], a["y"])
        z = 0.0 if z is None else z
        acteur = ell.spawn_actor_from_class(classe, unreal.Vector(a["x"], a["y"], z), unreal.Rotator(0.0, 0.0, 0.0))
        if acteur is None:
            log("   ECHEC pour %s" % a["nom"])
            continue
        acteur.set_editor_property("nom_arret", a["nom"])
        regler_actif(acteur, True)
        mettre_tags(acteur, ajouter=(TAG,))
        try:
            acteur.set_actor_label("Arret_" + simplifier(a["nom"]).replace(" ", "_")[:40])
            acteur.set_folder_path(DOSSIER_OUTLINER)
        except Exception:
            pass
        acteur.set_actor_location(unreal.Vector(a["x"], a["y"], z + 1.0), False, False)  # relance l'affichage du nom
        poses += 1
        log("   %-35s X=%8.0f Y=%8.0f Z=%6.0f (OSM %s)" % (a["nom"], a["x"], a["y"], z, a["id"]))

    if ell.save_current_level():
        log("Rachid enregistree : %d vrai(s) arret(s) de bus poses (dossier Outliner %s)." % (poses, DOSSIER_OUTLINER))
    else:
        log("ATTENTION : Rachid n'a pas pu etre enregistree. Faites File > Save Current.")
    log("TERMINE. Lancez Play : 2 navettes roulent, une dans chaque sens (journal : lignes [Bus]).")


try:
    main()
except Exception:
    log("ERREUR :\n" + traceback.format_exc())

if os.environ.get("CHELLES_QUITTER") == "1":
    unreal.SystemLibrary.quit_editor()
