"""EAU VIVANTE - riviere et lac de la carte Rachid en vraie eau low-poly (Unreal 4.27)

Lance par INSTALLER_EAU_VIVANTE.bat (Unreal ferme). Remplace les maillages d eau poses le 25/11 par
vegetation_eau.py (SM_Riviere_Eau / SM_Lac_Eau) par des maillages a facettes (SM_*_EauVive) et pose
les materiaux M_Riviere_Vive / M_Lac_Vive : petites vagues, facettes low-poly, courant visible.
L eau reste exactement au meme endroit. Copie de la map avant : Tools/Eau/Sauvegardes/.
RETIRER_EAU_VIVANTE.bat remet l ancienne eau. La flottaison et le courant sont dans le plugin ChellesEau.
"""
# >>> SAUVEGARDE AUTO CHELLES 3D (pose par Tools\Sauvegarde\brancher_sauvegarde_auto.py, ne pas modifier)
try:
    import os as _sa_os, sys as _sa_sys
    _sa_d = _sa_os.path.dirname(_sa_os.path.abspath(globals().get('__file__') or '.'))
    _sa_m = None
    while _sa_d:
        if _sa_os.path.isfile(_sa_os.path.join(_sa_d, 'Tools', 'Sauvegarde', 'sauvegarde_auto.py')):
            _sa_m = _sa_os.path.join(_sa_d, 'Tools', 'Sauvegarde')
            break
        _sa_p = _sa_os.path.dirname(_sa_d)
        _sa_d = None if _sa_p == _sa_d else _sa_p
    if _sa_m is None:
        import unreal as _sa_u
        _sa_m = _sa_os.path.join(_sa_u.Paths.convert_relative_path_to_full(_sa_u.Paths.project_dir()), 'Tools', 'Sauvegarde')
    if _sa_m not in _sa_sys.path:
        _sa_sys.path.insert(0, _sa_m)
    import sauvegarde_auto as _sa_mod
    _sa_mod.avant(globals().get('__file__') or 'script')
except Exception as _sa_e:
    print('[SauvegardeAuto] non faite : %s' % _sa_e)
# <<< SAUVEGARDE AUTO CHELLES 3D
import datetime, json, os, shutil, traceback

# =============================================================================================== reglages
CARTE = "/Game/Maps/Rachid"
DOSSIER_ASSETS = "/Game/Chelles/Eau"
MESHES = {  # acteur d'eau pose le 25/11 -> nouveau maillage low-poly
    "riviere": {"anciens": ("SM_Riviere_Eau", "SM_Riviere_EauVive"), "nouveau": "SM_Riviere_EauVive", "materiau": "M_Riviere_Vive"},
    "lac": {"anciens": ("SM_Lac_Eau", "SM_Lac_EauVive"), "nouveau": "SM_Lac_EauVive", "materiau": "M_Lac_Vive"},
}
TEXTURE_VAGUES = "/Game/Stylized_Landscape/textures/water_textures/T_noise_water_normal_A"
COUL_PROFONDE = (0.010, 0.075, 0.105)
COUL_CLAIRE = (0.030, 0.300, 0.310)
COUL_ECUME = (0.75, 0.88, 0.90)
VAGUES_CM = 3.0          # hauteur des petites vagues (le lit est peu profond : ne pas depasser ~4)
FACETTES = 6.0           # plus grand = facettes low-poly plus marquees


def lire_min_obj(chemin):
    """coin minimum d'un OBJ, dans le repere local Unreal (UE X = x, UE Y = -y, UE Z = z : mesure le 25/11)"""
    mn = [1e30, 1e30, 1e30]
    with open(chemin) as f:
        for l in f:
            if l.startswith("v "):
                x, y, z = (float(t) for t in l.split()[1:4])
                p = (x, -y, z)
                for k in range(3):
                    if p[k] < mn[k]:
                        mn[k] = p[k]
    return mn


def executer_dans_unreal():
    import unreal

    eal = unreal.EditorAssetLibrary
    ell = unreal.EditorLevelLibrary
    mel = unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    proj = unreal.SystemLibrary.get_project_directory()
    ici = os.path.join(proj, "Tools", "Eau")
    veg = os.path.join(proj, "Tools", "VegetationEau")
    journal = os.path.join(ici, "eau_vivante.log")
    etat_json = os.path.join(ici, "etat_eau_vivante.json")
    retirer = os.environ.get("CHELLES_EAU_MODE", "").upper() == "RETIRER"
    open(journal, "w", encoding="utf-8").write("")

    def log(msg):
        unreal.log("[EauVive] " + str(msg))
        with open(journal, "a", encoding="utf-8") as f:
            f.write(str(msg) + "\n")

    log("Eau vivante (%s) - %s" % ("RETIRER" if retirer else "INSTALLER", datetime.datetime.now().strftime("%d/%m/%Y %H:%M")))
    monde = ell.get_editor_world()
    if monde is None or monde.get_name() != "Rachid":
        log("chargement de %s ..." % CARTE)
        ell.load_level(CARTE)
        monde = ell.get_editor_world()
    log("Carte ouverte : %s" % monde.get_path_name())

    # ---- acteurs d'eau poses par vegetation_eau.py
    trouves = {}
    for a in ell.get_all_level_actors():
        if not isinstance(a, unreal.StaticMeshActor):
            continue
        c = a.static_mesh_component
        m = c.static_mesh if c else None
        if m is None:
            continue
        for cle, info in MESHES.items():
            if m.get_name() in info["anciens"] and cle not in trouves:
                trouves[cle] = a
    if not trouves:
        log("ABANDON : ni riviere ni lac trouves dans la map (SM_Riviere_Eau / SM_Lac_Eau). "
            "Lancez d'abord Tools\\VegetationEau\\INSTALLER_VEGETATION_EAU.bat. Rien n'a ete modifie.")
        return
    log("1/5 eau trouvee : %s" % ", ".join("%s (%s)" % (k, a.static_mesh_component.static_mesh.get_name()) for k, a in trouves.items()))

    # ---- sauvegarde de la map
    pkg = monde.get_outermost().get_name()
    rel = pkg[len("/Game/"):] if pkg.startswith("/Game/") else None
    dest = os.path.join(ici, "Sauvegardes", datetime.datetime.now().strftime("%Y-%m-%d_%Hh%M"))
    copies = 0
    if rel:
        base = os.path.join(unreal.SystemLibrary.get_project_content_directory(), *rel.split("/"))
        os.makedirs(dest, exist_ok=True)
        for suffixe in (".umap", "_BuiltData.uasset"):
            if os.path.exists(base + suffixe):
                shutil.copy2(base + suffixe, dest)
                copies += 1
    if not copies:
        log("ABANDON : impossible de copier le .umap (enregistrez la map puis relancez). Rien n'a ete modifie.")
        return
    log("2/5 copie de la map : %s" % dest)

    etat = {}
    if os.path.exists(etat_json):
        try:
            etat = json.load(open(etat_json, encoding="utf-8"))
        except Exception:
            etat = {}

    def min_attendu(nom_mesh):
        if nom_mesh.endswith("Vive"):
            return lire_min_obj(os.path.join(ici, nom_mesh + ".obj"))
        return lire_min_obj(os.path.join(veg, nom_mesh + ".obj"))

    def changer_mesh(a, nouveau_mesh, materiau):
        """remplace le maillage SANS deplacer l'eau : on recale avec les coins minimum attendus"""
        c = a.static_mesh_component
        ancien = c.static_mesh
        b_old = ancien.get_bounding_box()
        b_new = nouveau_mesh.get_bounding_box()
        mo = min_attendu(ancien.get_name())
        mn = min_attendu(nouveau_mesh.get_name())
        decal_old = unreal.Vector(b_old.min.x - mo[0], b_old.min.y - mo[1], b_old.min.z - mo[2])
        decal_new = unreal.Vector(b_new.min.x - mn[0], b_new.min.y - mn[1], b_new.min.z - mn[2])
        delta = unreal.Vector(decal_old.x - decal_new.x, decal_old.y - decal_new.y, decal_old.z - decal_new.z)
        t = a.get_actor_transform()
        delta_monde = unreal.MathLibrary.transform_direction(t, delta)
        loc = a.get_actor_location()
        c.set_static_mesh(nouveau_mesh)
        if materiau is not None:
            c.set_material(0, materiau)
        a.set_actor_location(unreal.Vector(loc.x + delta_monde.x, loc.y + delta_monde.y, loc.z + delta_monde.z), False, False)
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        c.set_editor_property("cast_shadow", False)
        return delta_monde

    # ================================================================== RETIRER
    if retirer:
        n = 0
        for cle, a in trouves.items():
            e = etat.get(cle)
            if not e:
                continue
            m = eal.load_asset(e["mesh"]) if eal.does_asset_exist(e["mesh"].split(".")[0]) else None
            if m is None:
                log("   %s : ancien maillage %s introuvable" % (cle, e["mesh"]))
                continue
            mat = None
            if e.get("materiau") and eal.does_asset_exist(e["materiau"].split(".")[0]):
                mat = eal.load_asset(e["materiau"])
            changer_mesh(a, m, mat)
            n += 1
            log("   %s : ancienne eau remise (%s)" % (cle, m.get_name()))
        if ell.save_current_level():
            log("5/5 TERMINE : %d eau(x) remise(s) comme avant. Le plugin ChellesEau reste (mettre Active=Non dans Eau.txt pour l'arreter)." % n)
        else:
            log("ATTENTION : la map n'a pas pu etre enregistree (faites Ctrl+S dans Unreal).")
        return

    # ================================================================== INSTALLER
    if not eal.does_directory_exist(DOSSIER_ASSETS):
        eal.make_directory(DOSSIER_ASSETS)

    # ---- 3. materiaux
    def creer_materiau(nom, riviere):
        chemin = DOSSIER_ASSETS + "/" + nom
        if eal.does_asset_exist(chemin):
            eal.delete_asset(chemin)
        mat = tools.create_asset(nom, DOSSIER_ASSETS, unreal.Material, unreal.MaterialFactoryNew())
        mat.set_editor_property("two_sided", True)

        def ex(classe, x, y):
            return mel.create_material_expression(mat, classe, x, y)

        def const(v, x, y):
            e = ex(unreal.MaterialExpressionConstant, x, y)
            e.set_editor_property("r", v)
            return e

        def const3(c, x, y):
            e = ex(unreal.MaterialExpressionConstant3Vector, x, y)
            e.set_editor_property("constant", unreal.LinearColor(c[0], c[1], c[2], 1.0))
            return e

        def op(classe, a, b, x, y, sa="", sb=""):
            e = ex(classe, x, y)
            mel.connect_material_expressions(a, sa, e, "A")
            mel.connect_material_expressions(b, sb, e, "B")
            return e

        def un(classe, a, x, y, sa=""):
            e = ex(classe, x, y)
            mel.connect_material_expressions(a, sa, e, "")
            return e

        def masque(a, x, y, r=False, g=False, b=False):
            e = ex(unreal.MaterialExpressionComponentMask, x, y)
            e.set_editor_property("r", r)
            e.set_editor_property("g", g)
            e.set_editor_property("b", b)
            e.set_editor_property("a", False)
            mel.connect_material_expressions(a, "", e, "")
            return e

        # --- petites vagues (World Position Offset) : deux ondes qui se croisent
        P = ex(unreal.MaterialExpressionWorldPosition, -2600, 900)
        T = ex(unreal.MaterialExpressionTime, -2600, 1100)
        px = masque(P, -2400, 850, r=True)
        py = masque(P, -2400, 950, g=True)
        def onde(fx, fy, ft, y):
            s = op(unreal.MaterialExpressionAdd,
                   op(unreal.MaterialExpressionMultiply, px, const(fx, -2300, y), -2150, y),
                   op(unreal.MaterialExpressionMultiply, py, const(fy, -2300, y + 60), -2150, y + 60), -2000, y)
            s = op(unreal.MaterialExpressionAdd, s, op(unreal.MaterialExpressionMultiply, T, const(ft, -2150, y + 120), -2000, y + 120), -1850, y)
            return un(unreal.MaterialExpressionSine, s, -1700, y)
        h = op(unreal.MaterialExpressionAdd, onde(0.0045, 0.0021, 1.6, 800), onde(-0.0027, 0.0051, 1.1, 1000), -1550, 900)
        h = op(unreal.MaterialExpressionMultiply, h, const(VAGUES_CM * 0.5, -1550, 1050), -1400, 900)
        h = op(unreal.MaterialExpressionAdd, h, const(1.5, -1400, 1050), -1250, 900)
        wpo = op(unreal.MaterialExpressionMultiply, const3((0.0, 0.0, 1.0), -1250, 1050), h, -1100, 900)
        mel.connect_material_property(wpo, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)

        # --- normale "low-poly" : calculee sur chaque triangle (facettes), toujours vers le haut, inclinaison exageree
        dx = un(unreal.MaterialExpressionDDX, P, -2400, 300)
        dy = un(unreal.MaterialExpressionDDY, P, -2400, 400)
        n = un(unreal.MaterialExpressionNormalize, op(unreal.MaterialExpressionCrossProduct, dy, dx, -2250, 350), -2100, 350)
        nz = masque(n, -1950, 450, b=True)
        n = op(unreal.MaterialExpressionMultiply, n, un(unreal.MaterialExpressionSign, nz, -1800, 450), -1650, 350)
        nxy = op(unreal.MaterialExpressionMultiply, masque(n, -1500, 300, r=True, g=True), const(FACETTES, -1500, 380), -1350, 300)
        nz2 = masque(n, -1500, 450, b=True)
        # detail : texture de vagues qui glisse (dans le sens du courant pour la riviere)
        tex = eal.load_asset(TEXTURE_VAGUES) if eal.does_asset_exist(TEXTURE_VAGUES) else None
        ecume = None
        if tex is not None:
            vitesses = ((-0.22, 0.0, 1.0), (-0.15, 0.03, 0.55)) if riviere else ((0.012, 0.006, 1.0), (-0.008, 0.011, 0.6))
            normale = str(tex.get_editor_property("compression_settings")).upper().find("NORMAL") >= 0
            echantillons = []
            for k, (vx, vy, tuile) in enumerate(vitesses):
                uv = ex(unreal.MaterialExpressionTextureCoordinate, -2600, -200 + k * 220)
                uv.set_editor_property("u_tiling", tuile)
                uv.set_editor_property("v_tiling", tuile)
                pan = ex(unreal.MaterialExpressionPanner, -2400, -200 + k * 220)
                pan.set_editor_property("speed_x", vx)
                pan.set_editor_property("speed_y", vy)
                mel.connect_material_expressions(uv, "", pan, "Coordinate")
                ts = ex(unreal.MaterialExpressionTextureSample, -2200, -200 + k * 220)
                ts.set_editor_property("texture", tex)
                ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normale
                                       else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
                mel.connect_material_expressions(pan, "", ts, "UVs")
                echantillons.append(ts)
            somme = op(unreal.MaterialExpressionAdd, echantillons[0], echantillons[1], -1950, -100, sa="RGB", sb="RGB")
            # somme de 2 textures : couleur 0..2 (milieu 1), normale -2..2 (milieu 0) -> petit decalage de la normale
            milieu = 0.0 if normale else 1.0
            rg = masque(somme, -1800, -100, r=True, g=True)
            det = op(unreal.MaterialExpressionMultiply,
                     op(unreal.MaterialExpressionSubtract, rg, const(milieu, -1650, 0), -1500, -100),
                     const(0.18 if normale else 0.35, -1500, 0), -1350, -100)
            nxy = op(unreal.MaterialExpressionAdd, nxy, det, -1200, 200)
            if riviere:
                # traits d'ecume qui descendent la riviere
                r = masque(somme, -1800, -250, r=True)
                ecume = un(unreal.MaterialExpressionSaturate,
                           op(unreal.MaterialExpressionMultiply,
                              op(unreal.MaterialExpressionSubtract, r, const(milieu + (0.55 if normale else 0.28), -1650, -200), -1500, -250), const(4.0, -1500, -200), -1350, -250),
                           -1200, -250)
        nf = un(unreal.MaterialExpressionNormalize, op(unreal.MaterialExpressionAppendVector, nxy, nz2, -1050, 300), -900, 300)
        mat.set_editor_property("tangent_space_normal", False)
        mel.connect_material_property(nf, "", unreal.MaterialProperty.MP_NORMAL)

        # --- couleur : sombre a plat, turquoise sur les facettes penchees (+ ecume)
        pente = un(unreal.MaterialExpressionSaturate,
                   op(unreal.MaterialExpressionMultiply,
                      op(unreal.MaterialExpressionSubtract, const(1.0, -900, 550), masque(nf, -900, 450, b=True), -750, 500),
                      const(2.5, -750, 600), -600, 500), -450, 500)
        coul = ex(unreal.MaterialExpressionLinearInterpolate, -300, 500)
        mel.connect_material_expressions(const3(COUL_PROFONDE, -500, 650), "", coul, "A")
        mel.connect_material_expressions(const3(COUL_CLAIRE, -500, 750), "", coul, "B")
        mel.connect_material_expressions(pente, "", coul, "Alpha")
        if ecume is not None:
            c2 = ex(unreal.MaterialExpressionLinearInterpolate, -150, 500)
            mel.connect_material_expressions(coul, "", c2, "A")
            mel.connect_material_expressions(const3(COUL_ECUME, -300, 650), "", c2, "B")
            mel.connect_material_expressions(op(unreal.MaterialExpressionMultiply, ecume, const(0.55, -300, 300), -150, 300), "", c2, "Alpha")
            coul = c2
        mel.connect_material_property(coul, "", unreal.MaterialProperty.MP_BASE_COLOR)
        mel.connect_material_property(const(0.07, -300, 850), "", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(const(0.7, -300, 950), "", unreal.MaterialProperty.MP_SPECULAR)
        mel.recompile_material(mat)
        eal.save_loaded_asset(mat)
        return mat

    def materiau_simple(nom, riviere):
        """secours si l'eau low-poly ne se construit pas : couleur + vagues qui glissent"""
        chemin = DOSSIER_ASSETS + "/" + nom
        if eal.does_asset_exist(chemin):
            eal.delete_asset(chemin)
        mat = tools.create_asset(nom, DOSSIER_ASSETS, unreal.Material, unreal.MaterialFactoryNew())
        mat.set_editor_property("two_sided", True)
        c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -500, -200)
        c.set_editor_property("constant", unreal.LinearColor(COUL_PROFONDE[0] * 1.5, COUL_PROFONDE[1] * 1.6, COUL_PROFONDE[2] * 1.5, 1.0))
        mel.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
        r = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, 0)
        r.set_editor_property("r", 0.06)
        mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.recompile_material(mat)
        eal.save_loaded_asset(mat)
        return mat

    materiaux = {}
    for cle, info in MESHES.items():
        if cle not in trouves:
            continue
        try:
            materiaux[cle] = creer_materiau(info["materiau"], cle == "riviere")
            log("3/5 materiau %s : eau low-poly (vagues, facettes%s)" % (info["materiau"], ", courant" if cle == "riviere" else ""))
        except Exception as e:
            log("3/5 materiau %s : version low-poly impossible (%s) -> version simple" % (info["materiau"], e))
            try:
                materiaux[cle] = materiau_simple(info["materiau"], cle == "riviere")
            except Exception as e2:
                log("   materiau simple impossible aussi (%s) : on garde l'ancien" % e2)
                materiaux[cle] = None

    # ---- 4. maillages low-poly
    def importer_obj(fichier, nom):
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("import_animations", False)
        sm = ui.get_editor_property("static_mesh_import_data")
        sm.set_editor_property("combine_meshes", True)
        sm.set_editor_property("auto_generate_collision", False)
        sm.set_editor_property("generate_lightmap_u_vs", False)
        try:
            sm.set_editor_property("remove_degenerates", False)
        except Exception:
            pass
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", fichier)
        t.set_editor_property("destination_path", DOSSIER_ASSETS)
        t.set_editor_property("destination_name", nom)
        t.set_editor_property("automated", True)
        t.set_editor_property("replace_existing", True)
        t.set_editor_property("save", False)
        t.set_editor_property("options", ui)
        tools.import_asset_tasks([t])
        chemin = "%s/%s" % (DOSSIER_ASSETS, nom)
        return eal.load_asset(chemin) if eal.does_asset_exist(chemin) else None

    for cle, a in trouves.items():
        info = MESHES[cle]
        fichier = os.path.join(ici, info["nouveau"] + ".obj")
        if not os.path.exists(fichier):
            log("   %s introuvable : %s garde l'ancienne eau" % (fichier, cle))
            continue
        c = a.static_mesh_component
        ancien = c.static_mesh
        if cle not in etat and not ancien.get_name().endswith("Vive"):
            mats = c.get_materials()
            etat[cle] = {"mesh": ancien.get_path_name(),
                         "materiau": mats[0].get_path_name() if mats and mats[0] else ""}
        m = importer_obj(fichier, info["nouveau"])
        if m is None:
            log("   ATTENTION : import de %s rate : %s garde l'ancienne eau" % (info["nouveau"], cle))
            continue
        if materiaux.get(cle) is not None:
            m.set_material(0, materiaux[cle])
        try:
            bs = m.get_editor_property("body_setup")
            if bs:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        except Exception:
            pass
        eal.save_loaded_asset(m)
        d = changer_mesh(a, m, materiaux.get(cle))
        log("4/5 %s : maillage low-poly %s pose, recale de (%.1f, %.1f, %.1f) cm" % (cle, info["nouveau"], d.x, d.y, d.z))

    etat["date"] = datetime.datetime.now().strftime("%d/%m/%Y %H:%M")
    json.dump(etat, open(etat_json, "w", encoding="utf-8"), indent=1)
    if ell.save_current_level():
        log("5/5 map Rachid enregistree.")
    else:
        log("5/5 ATTENTION : la map n'a pas pu etre enregistree (faites Ctrl+S dans Unreal).")
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    log("TERMINE. Faites Play : l'eau bouge, des objets descendent la riviere. Console : Chelles.Eau Aller puis Chelles.Eau Objet")


def _quitter_si_bat():
    import unreal as _u
    if os.environ.get("CHELLES_QUITTER") == "1":
        try:
            _u.SystemLibrary.quit_editor()
        except Exception:
            pass


try:
    import unreal as _unreal_present  # noqa: F401   (absent hors d'Unreal : rien ne se lance)
except ImportError:
    _unreal_present = None
if _unreal_present is not None:
    try:
        executer_dans_unreal()
    except Exception:
        msg = "ERREUR :\n" + traceback.format_exc()
        _unreal_present.log_error(msg)
        try:
            p = os.path.join(_unreal_present.SystemLibrary.get_project_directory(), "Tools", "Eau", "eau_vivante.log")
            open(p, "a", encoding="utf-8").write(msg + "\n")
        except Exception:
            pass
    _quitter_si_bat()
