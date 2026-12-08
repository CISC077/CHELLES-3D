# -*- coding: utf-8 -*-
# CHELLES 3D - Vitres cassables : cree dans /Game/Chelles/Vitres les sons de verre brise, la fissure en etoile,
# le materiau "vitre partie" (invisible) et les petits maillages des eclats. Lance par INSTALLER_VITRES_CASSABLES.bat.
import os, datetime, traceback
import unreal

DOSSIER = "/Game/Chelles/Vitres"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
outils = unreal.AssetToolsHelpers.get_asset_tools()
PROJET = unreal.SystemLibrary.get_project_directory()
ICI = os.path.join(PROJET, "Tools", "VitresCassables")
SOURCES = os.path.join(ICI, "Sources")
JOURNAL = os.path.join(ICI, "vitres.log")
open(JOURNAL, "w", encoding="utf-8").write("")


def log(m):
    unreal.log("[Vitres] " + m)
    with open(JOURNAL, "a", encoding="utf-8") as f:
        f.write(m + "\n")


def importer(fichier, nom):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", fichier)
    t.set_editor_property("destination_path", DOSSIER)
    t.set_editor_property("destination_name", nom)
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", False)
    outils.import_asset_tasks([t])
    a = eal.load_asset("%s/%s" % (DOSSIER, nom))
    if a is not None:
        eal.save_loaded_asset(a)
    return a


def nouveau_materiau(nom):
    chemin = "%s/%s" % (DOSSIER, nom)
    if eal.does_asset_exist(chemin):
        m = eal.load_asset(chemin)
        mel.delete_all_material_expressions(m)
    else:
        m = outils.create_asset(nom, DOSSIER, unreal.Material, unreal.MaterialFactoryNew())
    # utilisable sur les voitures (squelettes), les objets instancies, etc.
    for usage in ("used_with_skeletal_mesh", "used_with_instanced_static_meshes", "used_with_spline_meshes",
                  "used_with_morph_targets", "used_with_clothing", "used_with_static_lighting"):
        try:
            m.set_editor_property(usage, True)
        except Exception:
            pass
    return m


def executer():
    log("Vitres cassables - %s" % datetime.datetime.now().strftime("%d/%m/%Y %H:%M"))
    if not eal.does_directory_exist(DOSSIER):
        eal.make_directory(DOSSIER)

    # 1. sons (faits maison) : 3 vitres qui cassent + 1 fissure
    nb = 0
    for nom in ("S_Vitre_Brisee_1", "S_Vitre_Brisee_2", "S_Vitre_Brisee_3", "S_Vitre_Fissure"):
        if importer(os.path.join(SOURCES, nom + ".wav"), nom) is not None:
            nb += 1
        else:
            log("  son %s NON importe" % nom)
    log("1/5 sons importes : %d / 4" % nb)

    # 2. texture de la fissure en etoile
    tex = importer(os.path.join(SOURCES, "T_Vitre_Fissure.png"), "T_Vitre_Fissure")
    if tex is None:
        log("ABANDON : texture T_Vitre_Fissure non importee")
        return False
    log("2/5 texture T_Vitre_Fissure")

    # 3. materiau "vitre partie" : invisible (il ne reste que le cadre de la fenetre)
    m = nouveau_materiau("M_Vitre_Cassee")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    zero = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 0)
    zero.set_editor_property("r", 0.0)
    mel.connect_material_property(zero, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(m)
    eal.save_loaded_asset(m)
    log("3/5 materiau M_Vitre_Cassee (invisible)")

    # 4. materiau de la fissure : blanc brillant, decoupe par la texture
    f = nouveau_materiau("M_Vitre_Fissure")
    f.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    f.set_editor_property("two_sided", True)
    e = mel.create_material_expression(f, unreal.MaterialExpressionTextureSample, -500, 0)
    e.set_editor_property("texture", tex)
    mel.connect_material_property(e, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(e, "A", unreal.MaterialProperty.MP_OPACITY_MASK)
    rug = mel.create_material_expression(f, unreal.MaterialExpressionConstant, -300, 250)
    rug.set_editor_property("r", 0.15)
    mel.connect_material_property(rug, "", unreal.MaterialProperty.MP_ROUGHNESS)
    lueur = mel.create_material_expression(f, unreal.MaterialExpressionMultiply, -250, 400)
    lueur.set_editor_property("const_b", 0.08)
    mel.connect_material_expressions(e, "RGB", lueur, "A")
    mel.connect_material_property(lueur, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(f)
    eal.save_loaded_asset(f)
    log("4/5 materiau M_Vitre_Fissure")

    # 5. petits maillages : eclat (cube) et support de fissure (plan), copies du moteur
    for src, nom in (("/Engine/BasicShapes/Cube", "SM_Vitre_Eclat"), ("/Engine/BasicShapes/Plane", "SM_Vitre_Plan")):
        dst = "%s/%s" % (DOSSIER, nom)
        if not eal.does_asset_exist(dst):
            eal.duplicate_asset(src, dst)
        log("5/5 %s %s" % (nom, "OK" if eal.does_asset_exist(dst) else "ABSENT (le jeu prendra celui du moteur)"))
        if eal.does_asset_exist(dst):
            eal.save_asset(dst)

    # Toujours emporter /Game/Chelles/Vitres dans le jeu (charge par le plugin, aucune map ne le reference)
    ini = os.path.join(PROJET, "Config", "DefaultGame.ini")
    try:
        t = open(ini, encoding="utf-8", errors="replace").read()
        ligne = '+DirectoriesToAlwaysCook=(Path="/Game/Chelles/Vitres")'
        if ligne not in t and "[/Script/UnrealEd.ProjectPackagingSettings]" in t:
            t = t.replace("[/Script/UnrealEd.ProjectPackagingSettings]", "[/Script/UnrealEd.ProjectPackagingSettings]\n" + ligne, 1)
            open(ini, "w", encoding="utf-8").write(t)
            log("DefaultGame.ini : /Game/Chelles/Vitres ajoute aux dossiers toujours emportes")
    except Exception as ex:
        log("(DefaultGame.ini non modifie : %s)" % ex)

    # Info : les materiaux de verre du projet (ceux-la casseront en jeu)
    try:
        reg = unreal.AssetRegistryHelpers.get_asset_registry()
        mots = ("glass", "verre", "vitre", "vitrage", "windshield", "windscreen", "parbrise", "pare_brise")
        trouves = []
        for classe in ("Material", "MaterialInstanceConstant"):
            for a in reg.get_assets_by_class(classe, False):
                n = str(a.asset_name)
                if any(k in n.lower() for k in mots) and not str(a.package_path).startswith(DOSSIER):
                    trouves.append("%s/%s" % (a.package_path, n))
        log("Materiaux de verre reconnus par leur nom : %d (+ tous les materiaux transparents)" % len(trouves))
        for t in sorted(trouves)[:60]:
            log("   " + t)
    except Exception as ex:
        log("(liste des materiaux de verre impossible : %s)" % ex)
    log("TERMINE")
    return True


try:
    executer()
except Exception:
    log("ERREUR :\n" + traceback.format_exc())
