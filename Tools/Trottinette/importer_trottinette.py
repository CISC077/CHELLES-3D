# CHELLES 3D - 07/12/2026 : trottinette pilotable (modele achete par Rachid, dossier Bureau\TROTINETTE 3D, version noire).
# Lance par INSTALLER_TROTTINETTE.bat (Unreal ferme). Ne touche PAS a la carte.
#  1) importe les 3 pieces (Modeles\*.fbx, deja nettoyees : logos de marque remplaces par CHELLES 3D / C3D, bequille retiree)
#     dans /Game/Chelles/Trottinette/Pieces : carrosserie + roue avant + roue arriere (meme origine)
#  2) importe 2 sons en boucle (roulement des roues, presque rien a l'arret) dans /Game/Chelles/Trottinette/Sons
#  3) cree BP_Trottinette_Chelles : Blueprint ENFANT de la Horo (conduite, klaxon H...). Le plugin cache la Horo,
#     pose dessus la trottinette (roues qui tournent, elle penche) et le joueur debout sur le plateau.
#  4) VolVoiture.txt : Decor.Trottinette + 1 trottinette posee derriere la mairie + trottinettes garees au bord des rues
#  5) DefaultGame.ini : le dossier de la trottinette est inclus dans le jeu complet
import io, os, shutil
import unreal

# 08/12 : lance depuis une copie dans %TEMP% (chemin sans espace) ; le vrai dossier est donne par TROTTINETTE_ICI
ICI = os.environ.get('TROTTINETTE_ICI') or os.path.dirname(os.path.abspath(__file__))
ICI = ICI.rstrip('\\/')
PROJET = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
JOURNAL = os.path.join(ICI, 'importer_trottinette.log')
DOSSIER = '/Game/Chelles/Trottinette'
PIECES = DOSSIER + '/Pieces'
HORO = '/Game/DV_Car_Horo/Blueprints/BP_Car_Hatchback_Horo'
NOM_BP = 'BP_Trottinette_Chelles'
SONS = DOSSIER + '/Sons'
CLASSE = '%s/%s.%s_C' % (DOSSIER, NOM_BP, NOM_BP)
MODELES = ['SM_Trottinette_Carrosserie', 'SM_Trottinette_Roue_Avant', 'SM_Trottinette_Roue_Arriere']

eal = unreal.EditorAssetLibrary
outils = unreal.AssetToolsHelpers.get_asset_tools()
lignes = []


def ecrire(t):
    lignes.append(t)
    unreal.log('[Trottinette] ' + t)
    with io.open(JOURNAL, 'w', encoding='utf-8') as f:
        f.write('\n'.join(lignes) + '\n')


def lire(chemin):
    brut = io.open(chemin, 'rb').read()
    if brut.startswith(b'\xff\xfe') or brut.startswith(b'\xfe\xff'):
        return brut.decode('utf-16'), 'utf-16'
    if brut.startswith(b'\xef\xbb\xbf'):
        return brut[3:].decode('utf-8'), 'utf-8-sig'
    try:
        return brut.decode('utf-8'), 'utf-8'
    except UnicodeDecodeError:
        return brut.decode('cp1252'), 'cp1252'


def sauver(chemin, texte, codage):
    if not os.path.exists(chemin + '.avant_trottinette'):
        shutil.copy2(chemin, chemin + '.avant_trottinette')
    with io.open(chemin, 'w', encoding=codage, newline='') as f:
        f.write(texte)


ecrire('Debut')

# ---- 1) les 3 pieces
eal.make_directory(PIECES)
taches = []
for nom in MODELES:
    fbx = os.path.join(ICI, 'Modeles', nom + '.fbx')
    if not os.path.isfile(fbx):
        ecrire('ERREUR : fichier manquant ' + fbx)
        raise SystemExit(1)
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', False)
    ui.set_editor_property('import_animations', False)
    ui.set_editor_property('import_materials', True)
    ui.set_editor_property('import_textures', True)
    ui.set_editor_property('automated_import_should_detect_type', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property('static_mesh_import_data')
    sm.set_editor_property('combine_meshes', True)
    sm.set_editor_property('auto_generate_collision', False)
    sm.set_editor_property('generate_lightmap_u_vs', False)
    sm.set_editor_property('import_uniform_scale', 1.0)
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', fbx)
    t.set_editor_property('destination_path', PIECES)
    t.set_editor_property('destination_name', nom)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('automated', True)
    t.set_editor_property('save', False)
    t.set_editor_property('options', ui)
    taches.append(t)
outils.import_asset_tasks(taches)

for nom in MODELES:
    chemin = PIECES + '/' + nom
    mesh = unreal.load_asset(chemin)
    if not isinstance(mesh, unreal.StaticMesh):
        ecrire('ERREUR : import rate ' + chemin)
        raise SystemExit(1)
    b = mesh.get_bounding_box()
    ecrire('%s OK (boite %s -> %s cm)' % (nom, b.min, b.max))
    eal.save_loaded_asset(mesh)
# Materiaux et textures importes avec les pieces
for a in eal.list_assets(PIECES, recursive=False, include_folder=False):
    o = unreal.load_asset(a)
    if isinstance(o, unreal.Texture2D):
        o.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_VEHICLE)
        o.set_editor_property('max_texture_size', 2048)
    if o:
        eal.save_loaded_asset(o)

# ---- 1b) sons (boucles)
eal.make_directory(SONS)
taches = []
for nom in ['S_Trottinette_Roule', 'S_Trottinette_Arret']:
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', os.path.join(ICI, 'Sons', nom + '.wav'))
    t.set_editor_property('destination_path', SONS)
    t.set_editor_property('destination_name', nom)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('automated', True)
    t.set_editor_property('save', False)
    taches.append(t)
outils.import_asset_tasks(taches)
for nom in ['S_Trottinette_Roule', 'S_Trottinette_Arret']:
    son = unreal.load_asset(SONS + '/' + nom)
    if isinstance(son, unreal.SoundWave):
        son.set_editor_property('looping', True)
        eal.save_loaded_asset(son)
        ecrire(nom + ' OK (boucle)')
    else:
        ecrire('(son ' + nom + ' non importe : la trottinette aura le bruit de la Horo)')

# ---- 2) Blueprint enfant de la Horo
if eal.does_asset_exist(DOSSIER + '/' + NOM_BP):
    ecrire(NOM_BP + ' existe deja')
else:
    parent = eal.load_blueprint_class(HORO)
    if parent is None:
        ecrire('ERREUR : ' + HORO + ' introuvable')
        raise SystemExit(1)
    fab = unreal.BlueprintFactory()
    fab.set_editor_property('parent_class', parent)
    bp = outils.create_asset(NOM_BP, DOSSIER, unreal.Blueprint, fab)
    if bp is None:
        ecrire('ERREUR : creation de ' + NOM_BP + ' refusee')
        raise SystemExit(1)
    eal.save_loaded_asset(bp)
    ecrire(NOM_BP + ' cree (enfant de la Horo)')

# ---- 3) VolVoiture.txt
vv = os.path.join(PROJET, 'Plugins', 'ChellesVolVoiture', 'VolVoiture.txt')
texte, codage = lire(vv)
fin = '\r\n' if '\r\n' in texte else '\n'
rangees = texte.split(fin)
change = False
for i, r in enumerate(rangees):
    if r.startswith('Garees =') and NOM_BP not in r and r.strip() != 'Garees =':
        rangees[i] = r.rstrip() + ', ' + CLASSE + ' *1'
        change = True
if 'Decor.Trottinette' not in texte:
    rangees += [
        '',
        '# --- 07/12 : TROTTINETTE (achetee par Rachid, Tools\\Trottinette) : E pour monter, Z/S accelerer/freiner, H klaxon ---',
        '# Apparence posee sur une Horo ; le joueur reste visible debout dessus. Camera, vitesse max : Trottinette.txt',
        '# Pieces dans /Game/Chelles/Trottinette/Pieces (dossier finissant par /). Echelle 1 = taille reelle.',
        'Decor.Trottinette = ' + PIECES + '/',
        'Decor.Trottinette.Rotation = 0',
        'Decor.Trottinette.Echelle = 1',
        'Decor.Trottinette.SonRalenti = ' + SONS + '/S_Trottinette_Arret.S_Trottinette_Arret',
        'Decor.Trottinette.SonHaut = ' + SONS + '/S_Trottinette_Roule.S_Trottinette_Roule',
        '# 1 trottinette toujours posee derriere la mairie, pres des motos (changez X et Y pour la deplacer, # devant = enlevee)',
        'Posee = ' + CLASSE + ' | -7200 | 21700 | 0',
        '',
    ]
    change = True
if change:
    sauver(vv, fin.join(rangees), codage)
    ecrire('VolVoiture.txt mis a jour')
else:
    ecrire('VolVoiture.txt deja a jour')

# ---- 5) DefaultGame.ini (jeu complet)
ini = os.path.join(PROJET, 'Config', 'DefaultGame.ini')
texte, codage = lire(ini)
ligne = '+DirectoriesToAlwaysCook=(Path="%s")' % DOSSIER
if ligne not in texte:
    fin = '\r\n' if '\r\n' in texte else '\n'
    rangees = texte.split(fin)
    section = '[/Script/UnrealEd.ProjectPackagingSettings]'
    if section in rangees:
        i = rangees.index(section)
        place = i + 1
        for j in range(i + 1, len(rangees)):
            if rangees[j].startswith('['):
                break
            if rangees[j].startswith('+DirectoriesToAlwaysCook='):
                place = j + 1
        rangees.insert(place, ligne)
    else:
        rangees += ['', section, ligne]
    sauver(ini, fin.join(rangees), codage)
    ecrire('DefaultGame.ini : dossier de la trottinette ajoute au jeu complet')

ecrire('Etape terminee')
