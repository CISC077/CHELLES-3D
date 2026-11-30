r"""VERIFIER LE SOL (30/11/2026, agent Terrain) - carte Rachid, Unreal 4.27. LECTURE SEULE : rien n'est modifie.
Lance par Tools\Sol\VERIFIER_SOL.bat (Unreal ferme). Journal : Tools\Sol\verifier_sol.log
Dit : quel materiau porte le Landscape, quelles couches (Layer Info) existent dans le projet,
et si HERBE, TERRE et GRAVIER ont chacune leur Layer Info.
"""
import datetime, os, traceback
import unreal

CARTE = "/Game/Maps/Rachid"
COUCHES = {"HERBE": ("herbe", "grass"), "TERRE": ("terre", "dirt", "soil", "earth"), "GRAVIER": ("gravier", "gravel")}
PROJ = unreal.SystemLibrary.get_project_directory()
ICI = os.path.join(PROJ, "Tools", "Sol")
JOURNAL = os.path.join(ICI, "verifier_sol.log")


def log(t):
    unreal.log("[Sol] " + str(t))
    with open(JOURNAL, "a", encoding="utf-8") as f:
        f.write(str(t) + "\n")


def nom_de(o):
    return o.get_path_name() if o else "(aucun)"


def main():
    os.makedirs(ICI, exist_ok=True)
    open(JOURNAL, "w", encoding="utf-8").write("")
    ell = unreal.EditorLevelLibrary
    w = ell.get_editor_world()
    if w is None or w.get_name() != "Rachid":
        ell.load_level(CARTE)
        w = ell.get_editor_world()
    log("Carte : %s   (%s)   LECTURE SEULE" % (w.get_path_name(), datetime.datetime.now().strftime("%d/%m/%Y %H:%M")))

    # ---- le Landscape et son materiau
    lands = [a for a in ell.get_all_level_actors() if isinstance(a, unreal.LandscapeProxy)]
    mats = set()
    for a in lands:
        try:
            m = a.get_editor_property("landscape_material")
        except Exception:
            m = None
        mats.add(nom_de(m))
        log("Landscape : %s (%s) -> materiau %s" % (a.get_actor_label(), a.get_class().get_name(), nom_de(m)))
    if not lands:
        log("AUCUN Landscape dans Rachid !")
    for chemin in sorted(mats):
        if not chemin.startswith("/"):
            continue
        m = unreal.load_asset(chemin)
        mel = unreal.MaterialEditingLibrary
        try:
            tex = [str(n) for n in mel.get_texture_parameter_names(m)]
            log("   parametres texture du materiau : %s" % (", ".join(tex) or "aucun"))
        except Exception:
            pass
        try:
            parent = m.get_editor_property("parent")
            log("   materiau parent : %s" % nom_de(parent))
        except Exception:
            pass

    # ---- les Layer Info du projet
    ar = unreal.AssetRegistryHelpers.get_asset_registry()
    infos = []
    for d in ar.get_assets(unreal.ARFilter(class_names=["LandscapeLayerInfoObject"], package_paths=["/Game"], recursive_paths=True)):
        o = unreal.load_asset(str(d.object_path))
        try:
            couche = str(o.get_editor_property("layer_name"))
        except Exception:
            couche = "?"
        infos.append((couche, str(d.object_path)))
    log("%d Layer Info dans le projet :" % len(infos))
    for couche, chemin in sorted(infos):
        log("   couche %-12s  %s" % (couche, chemin))

    # ---- bilan HERBE / TERRE / GRAVIER
    log("BILAN :")
    manque = []
    for nom, mots in COUCHES.items():
        trouves = [c for c in infos if any(m in (c[0] + " " + c[1]).lower() for m in mots)]
        if trouves:
            log("   %-8s OK  (%s)" % (nom, ", ".join(t[1].split("/")[-1].split(".")[0] for t in trouves)))
        else:
            log("   %-8s MANQUANTE : pas de Layer Info" % nom)
            manque.append(nom)
    log("RESULTAT : %s" % ("les 3 couches ont leur Layer Info." if not manque else "a refaire : " + ", ".join(manque)))


try:
    main()
except Exception:
    try:
        log("ERREUR :\n" + traceback.format_exc())
    except Exception:
        unreal.log_error(traceback.format_exc())
if os.environ.get("CHELLES_QUITTER") == "1":
    try:
        unreal.SystemLibrary.quit_editor()
    except Exception:
        pass
