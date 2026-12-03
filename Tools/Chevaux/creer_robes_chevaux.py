# -*- coding: utf-8 -*-
# CHELLES 3D - Chevaux en liberte (30/11/2026)
# Lance par INSTALLER_CHEVAUX.bat (Unreal ferme). Ne touche PAS a la carte.
#  1. cree le materiau /Game/Chelles/Chevaux/M_Cheval_Robe : la robe de chaque cheval
#     (blanc, noir, marron, pie, FEU mouchete...) est choisie par le plugin ChellesChevaux
#     avec les reglages de Plugins\ChellesChevaux\Chevaux.txt
#  2. ajoute /Game/Chelles/Chevaux aux dossiers toujours cuits (jeu complet + serveur VPS)
#     dans Config\DefaultGame.ini (copie de sauvegarde DefaultGame.ini.avant_chevaux)
import os
import shutil
import unreal

DOSSIER = "/Game/Chelles/Chevaux"
NOM = "M_Cheval_Robe"
TEX = "/Game/HorseStarterKit/Texture/"
JOURNAL = []


def log(texte):
    JOURNAL.append(texte)
    unreal.log("[Chevaux] " + texte)


def charger(chemin):
    if not unreal.EditorAssetLibrary.does_asset_exist(chemin):
        log("introuvable : " + chemin)
        return None
    return unreal.EditorAssetLibrary.load_asset(chemin)


def type_echantillon(texture):
    """Le bon 'Sampler Type' selon la texture (sinon le materiau ne compile pas)."""
    T = unreal.TextureCompressionSettings
    S = unreal.MaterialSamplerType
    try:
        c = texture.get_editor_property("compression_settings")
        srgb = texture.get_editor_property("srgb")
    except Exception:
        return S.SAMPLERTYPE_COLOR
    if c == T.TC_NORMALMAP:
        return S.SAMPLERTYPE_NORMAL
    if c == T.TC_GRAYSCALE:
        return S.SAMPLERTYPE_GRAYSCALE if srgb else S.SAMPLERTYPE_LINEAR_GRAYSCALE
    if c == T.TC_MASKS:
        return S.SAMPLERTYPE_MASKS
    if c == T.TC_ALPHA:
        return S.SAMPLERTYPE_ALPHA
    return S.SAMPLERTYPE_COLOR if srgb else S.SAMPLERTYPE_LINEAR_COLOR


def creer_materiau():
    MEL = unreal.MaterialEditingLibrary
    chemin = DOSSIER + "/" + NOM
    if unreal.EditorAssetLibrary.does_asset_exist(chemin):
        unreal.EditorAssetLibrary.delete_asset(chemin)  # on le refait propre a chaque fois
    if not unreal.EditorAssetLibrary.does_directory_exist(DOSSIER):
        unreal.EditorAssetLibrary.make_directory(DOSSIER)
    outils = unreal.AssetToolsHelpers.get_asset_tools()
    mat = outils.create_asset(NOM, DOSSIER, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        log("ERREUR : impossible de creer " + chemin)
        return False
    mat.set_editor_property("used_with_skeletal_mesh", True)

    def noeud(classe, x, y):
        return MEL.create_material_expression(mat, classe, x, y)

    def scalaire(nom, valeur, x, y):
        n = noeud(unreal.MaterialExpressionScalarParameter, x, y)
        n.set_editor_property("parameter_name", nom)
        n.set_editor_property("default_value", valeur)
        return n

    def couleur(nom, valeur, x, y):
        n = noeud(unreal.MaterialExpressionVectorParameter, x, y)
        n.set_editor_property("parameter_name", nom)
        n.set_editor_property("default_value", valeur)
        rgb = noeud(unreal.MaterialExpressionComponentMask, x + 220, y)
        rgb.set_editor_property("r", True)
        rgb.set_editor_property("g", True)
        rgb.set_editor_property("b", True)
        rgb.set_editor_property("a", False)
        MEL.connect_material_expressions(n, "", rgb, "")
        return rgb

    def operation(classe, a, sa, b, sb, x, y):
        n = noeud(classe, x, y)
        MEL.connect_material_expressions(a, sa, n, "A")
        MEL.connect_material_expressions(b, sb, n, "B")
        return n

    def melange(a, sa, b, sb, alpha, salpha, x, y):
        n = noeud(unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, sa, n, "A")
        MEL.connect_material_expressions(b, sb, n, "B")
        MEL.connect_material_expressions(alpha, salpha, n, "Alpha")
        return n

    # --- Couleur de la robe ---
    tex_robe = charger(TEX + "Horse_Color_Light_Brown")
    robe = noeud(unreal.MaterialExpressionTextureSampleParameter2D, -1800, -200)
    robe.set_editor_property("parameter_name", "Robe")
    if tex_robe:
        robe.set_editor_property("texture", tex_robe)
        robe.set_editor_property("sampler_type", type_echantillon(tex_robe))

    poids = noeud(unreal.MaterialExpressionConstant3Vector, -1800, 60)
    poids.set_editor_property("constant", unreal.LinearColor(0.3, 0.59, 0.11, 0.0))
    gris = operation(unreal.MaterialExpressionDotProduct, robe, "RGB", poids, "", -1500, -100)
    gris2 = operation(unreal.MaterialExpressionMultiply, gris, "", gris, "", -1300, 0)
    gris_contraste = melange(gris, "", gris2, "", scalaire("Contraste", 0.0, -1500, 120), "", -1100, -40)
    base = melange(robe, "RGB", gris_contraste, "", scalaire("Desaturer", 0.0, -1300, 200), "", -900, -150)
    teinte = operation(unreal.MaterialExpressionMultiply, base, "",
                       couleur("Teinte", unreal.LinearColor(1, 1, 1, 1), -1100, 260), "", -650, -100)
    lumineux = operation(unreal.MaterialExpressionMultiply, teinte, "",
                         scalaire("Luminosite", 1.0, -850, 380), "", -450, -60)

    # --- Taches (mouchete) : bruit du pack, seuil, couleur des taches ---
    coord = noeud(unreal.MaterialExpressionTextureCoordinate, -1800, 600)
    uv = operation(unreal.MaterialExpressionMultiply, coord, "",
                   scalaire("TachesEchelle", 8.0, -1800, 720), "", -1550, 640)
    tex_bruit = charger("/Game/HorseStarterKit/Environment/T_Perlin_Noise_M")
    bruit = noeud(unreal.MaterialExpressionTextureSample, -1300, 600)
    if tex_bruit:
        bruit.set_editor_property("texture", tex_bruit)
        bruit.set_editor_property("sampler_type", type_echantillon(tex_bruit))
    MEL.connect_material_expressions(uv, "", bruit, "UVs")
    moins = operation(unreal.MaterialExpressionSubtract, bruit, "R",
                      scalaire("TachesSeuil", 0.6, -1300, 820), "", -1000, 640)
    vingt = noeud(unreal.MaterialExpressionConstant, -1000, 780)
    vingt.set_editor_property("r", 20.0)
    net = operation(unreal.MaterialExpressionMultiply, moins, "", vingt, "", -800, 660)
    borne = noeud(unreal.MaterialExpressionClamp, -620, 660)
    MEL.connect_material_expressions(net, "", borne, "")
    masque = operation(unreal.MaterialExpressionMultiply, borne, "",
                       scalaire("Taches", 0.0, -620, 820), "", -420, 700)
    finale = melange(lumineux, "", couleur("CouleurTaches", unreal.LinearColor(0.008, 0.007, 0.006, 1), -650, 480), "",
                     masque, "", -200, 100)
    MEL.connect_material_property(finale, "", unreal.MaterialProperty.MP_BASE_COLOR)

    # --- Relief et brillance du pack ---
    tex_normale = charger(TEX + "Horse_L2_Normal_Adjusted") or charger(TEX + "Horse_L2_Normal")
    if tex_normale:
        normale = noeud(unreal.MaterialExpressionTextureSample, -500, 500)
        normale.set_editor_property("texture", tex_normale)
        normale.set_editor_property("sampler_type", type_echantillon(tex_normale))
        MEL.connect_material_property(normale, "RGB", unreal.MaterialProperty.MP_NORMAL)
    tex_rugueux = charger(TEX + "Horse_Roungness")
    if tex_rugueux:
        rugueux = noeud(unreal.MaterialExpressionTextureSample, -500, 800)
        rugueux.set_editor_property("texture", tex_rugueux)
        rugueux.set_editor_property("sampler_type", type_echantillon(tex_rugueux))
        MEL.connect_material_property(rugueux, "R", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        r = noeud(unreal.MaterialExpressionConstant, -500, 800)
        r.set_editor_property("r", 0.6)
        MEL.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)

    MEL.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    log("materiau cree : " + chemin)
    return True


def cuisson():
    """Ajoute /Game/Chelles/Chevaux aux dossiers toujours cuits (sinon absent du jeu complet / VPS)."""
    ini = os.path.join(unreal.Paths.project_config_dir(), "DefaultGame.ini")
    ini = os.path.abspath(ini)
    if not os.path.isfile(ini):
        log("DefaultGame.ini introuvable : " + ini)
        return
    with open(ini, "r", encoding="utf-8", errors="replace") as f:
        lignes = f.read().splitlines()
    ligne = '+DirectoriesToAlwaysCook=(Path="%s")' % DOSSIER
    if any(l.strip() == ligne for l in lignes):
        log("cuisson : deja dans DefaultGame.ini")
        return
    sauvegarde = ini + ".avant_chevaux"
    if not os.path.isfile(sauvegarde):
        shutil.copy2(ini, sauvegarde)
    # juste apres la derniere ligne DirectoriesToAlwaysCook de la section du packaging
    section = None
    place = None
    for i, l in enumerate(lignes):
        s = l.strip()
        if s.startswith("["):
            section = s
        if section == "[/Script/UnrealEd.ProjectPackagingSettings]" and s.startswith("+DirectoriesToAlwaysCook="):
            place = i
    if place is None:
        lignes += ["", "[/Script/UnrealEd.ProjectPackagingSettings]", ligne]
    else:
        lignes.insert(place + 1, ligne)
    with open(ini, "w", encoding="utf-8") as f:
        f.write("\n".join(lignes) + "\n")
    log("cuisson : " + DOSSIER + " ajoute dans DefaultGame.ini (sauvegarde .avant_chevaux)")


try:
    ok = creer_materiau()
    cuisson()
    log("TERMINE" if ok else "TERMINE AVEC ERREUR")
except Exception as e:
    log("ERREUR : %r" % (e,))
finally:
    try:
        dossier = os.path.join(os.path.abspath(unreal.Paths.project_dir()), "Tools", "out")
        if not os.path.isdir(dossier):
            os.makedirs(dossier)
        with open(os.path.join(dossier, "chevaux_python.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(JOURNAL) + "\n")
    except Exception:
        pass
