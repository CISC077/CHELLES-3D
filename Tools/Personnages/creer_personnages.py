# -*- coding: utf-8 -*-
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
# CHELLES 3D - personnages jouables de MERIDJA : LENA, SOFIA, LUCIA... (2026-11-24)
#
# A lancer dans Unreal : menu File > Execute Python Script... > Tools\Personnages\creer_personnages.py
# On peut le relancer sans risque : ce qui est deja fait est garde.
#
# Pour chaque personnage de la liste PERSONNAGES :
#  1. importe le corps AVEC SON SQUELETTE (fichier Mixamo du dossier Animations du Bureau)
#     -> /Game/Personnages/<DOSSIER>/Joueur/SK_<Nom>  (+ squelette, physique)
#  2. lui met ses couleurs (materiau texture_Mat du projet, sinon M_<Nom> cree avec texture_diffuse.png
#     et texture_normal.png du dossier Textures du Bureau) et l'ENREGISTRE (24/11 : elles etaient perdues)
#  3. importe ses animations Mixamo -> /Game/Personnages/<DOSSIER>/Joueur/Anims/A_<Nom>_<Etat>_Anim
#     (et supprime les copies du corps qu'Unreal cree en plus a chaque animation : 64 Mo chacune)
#  4. regle sa taille dans Plugins\ChellesWraith\Wraith.txt (ligne Heros=<Nom>)
#
# Les modeles importes avant dans /Game/Personnages/<DOSSIER> (base, lod...) ne sont pas modifies.
#
# NOUVEAU PERSONNAGE : ajouter un bloc dans PERSONNAGES, une ligne Heros= et Skin= dans Wraith.txt,
# et une ligne dans PersosWraithInfos (Plugins\ChellesMenu\...\HabillageChelles.cpp) pour le bouton du menu.

import os
import unreal

BUREAU = r"C:\Users\CISCO\Desktop"
# 13/12 : modeles ranges dans Images (scientifiques infectes)
IMAGES_COMBI = r"C:\Users\CISCO\Pictures\COMBI PERSOS"

PERSONNAGES = [
    {
        "nom": "Lena", "dossier": "LENA", "taille_cm": 175.0,
        "fbx": os.path.join(BUREAU, "LENA3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "/Game/Personnages/LENA/texture_Mat",  # deja dans le projet (couleurs + relief)
        "textures": os.path.join(BUREAU, "LENA3D", "Textures"),
        "anims": [
            ("Walking.fbx", "Marche"),
            ("Fast Run.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Rumba Dancing.fbx", "Rumba"),
            ("Twist Dance.fbx", "Twist"),
            ("Brooklyn Uprock.fbx", "Uprock"),
            ("Flair.fbx", "Flair"),
            ("Dancing Twerk.fbx", "Twerk"),
        ],
    },
    {
        "nom": "Sofia", "dossier": "SOFIA", "taille_cm": 170.0,
        "fbx": os.path.join(BUREAU, "SOFIA 3D", "Animations"),
        "corps": "lod_basic_shaded.fbx",
        "materiau": "",  # pas encore dans le projet : cree avec les images du dossier "textures"
        "textures": os.path.join(BUREAU, "SOFIA 3D", "Textures"),
        "anims": [
            ("Walking.fbx", "Marche"),
            ("Fast Run.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jump2.fbx", "Saut"),
            ("Rumba Dancing.fbx", "Danse"),
            ("Northern Soul Floor Combo.fbx", "Soul"),
            ("Flair.fbx", "Flair"),
        ],
    },
    {
        "nom": "Lucia", "dossier": "LUCIA", "taille_cm": 170.0,
        "affiche": "LINDA", "vip": True,  # 29/11 : affichee LINDA dans le jeu (fichiers LUCIA)
        "fbx": os.path.join(BUREAU, "LUCIA 3D", "Animations"),
        "corps": "lod_basic_shaded.fbx",
        "materiau": "/Game/Personnages/LUCIA/texture_Mat",  # deja dans le projet (couleurs + relief)
        "textures": os.path.join(BUREAU, "LUCIA 3D", "Textures"),
        "anims": [
            ("Walking.fbx", "Marche"),
            ("Fast Run.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jump.fbx", "Saut"),
            ("Hip Hop Dancing.fbx", "Danse"),
        ],
    },
    {
        # 25/11/2026 : BRENDA. Les fichiers du dossier Bureau\BRENDA 3D sont reconnus tout seuls (corps, marche,
        # course, vol, accroupi, saut, danses) et ses lignes Heros=/Skin=/Danses= sont ecrites dans Wraith.txt.
        "nom": "Brenda", "dossier": "BRENDA", "taille_cm": 170.0, "auto": True,
        "racine": os.path.join(BUREAU, "BRENDA 3D"),
        "fbx": os.path.join(BUREAU, "BRENDA 3D", "Animations"),
        "corps": "",
        "materiau": "",
        "textures": os.path.join(BUREAU, "BRENDA 3D", "Textures"),
        "anims": [],
    },
    {
        # 25/11/2026 : Mr.SHEMS, personnage VIP (code 2468 a taper dans le lobby, voir HabillageChelles.cpp).
        # Fichiers dans Bureau\SHEMS_3D ; dans Wraith.txt son nom est MR.SHEMS + une ligne VIP=MR.SHEMS
        # (la touche K le saute tant que le code n'a pas ete tape).
        "nom": "Shems", "dossier": "Shems", "taille_cm": 180.0, "auto": True,
        "affiche": "MR.SHEMS", "vip": True,
        "racine": os.path.join(BUREAU, "SHEMS_3D"),
        "fbx": os.path.join(BUREAU, "SHEMS_3D", "Animations"),
        "corps": "",
        "materiau": "",
        "textures": os.path.join(BUREAU, "SHEMS_3D", "Textures"),
        "anims": [],
    },
    {
        # 26/11/2026 : REBECCA. Textures deja importees par Rachid dans Content\Personnages\Rebecca.
        # Il faut des fbx Mixamo AVEC SKIN dans Bureau\REBECCA_3D\Animations (sinon elle est sautee).
        "nom": "Rebecca", "dossier": "Rebecca", "taille_cm": 168.0, "auto": True,
        "racine": os.path.join(BUREAU, "REBECCA_3D"),
        "fbx": os.path.join(BUREAU, "REBECCA_3D", "Animations"),
        "corps": "",
        "materiau": "",
        "textures": os.path.join(BUREAU, "REBECCA_3D", "Textures"),
        "anims": [],
    },
    {
        # 26/11/2026 : RACHID, personnage VIP (Plugins\ChellesMenu\VIP.txt : VIP=RACHID|8466, code perso 8466
        # ou code commun 2468). Fichiers Mixamo AVEC SKIN dans Bureau\Rachid_3D\Animations.
        # 27/11 : liste fixe (en auto, "Running Forward Flip" passait avant "Running" et devenait la course).
        # Pas d'Idle debout ni d'accroupi : repos = image 0 de la marche (ajouter un "Idle.fbx" Mixamo -> ("Idle.fbx", "Repos")).
        "nom": "Rachid", "dossier": "Rachid", "taille_cm": 178.0,
        "affiche": "RACHID", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "Rachid_3D"),
        "fbx": os.path.join(BUREAU, "Rachid_3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\Rachid_3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "Rachid_3D", "Textures"),
        "anims": [
            # 27/11 : nouvelles animations de Rachid (Idle, Jumping, 8 danses...) + les anciennes figures
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Jumping.fbx", "Saut"),
            ("Crouch To Stand.fbx", "Releve"),
            ("Idle(1).fbx", "Repos2"),
            ("Sad Idle.fbx", "ReposTriste"),
            # danses / gestes (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("House Dancing.fbx", "Danse2"),
            ("Salsa Dancing.fbx", "Danse3"),
            ("Swing Dancing.fbx", "Danse4"),
            ("Silly Dancing.fbx", "Danse5"),
            ("Robot Hip Hop Dance.fbx", "Danse6"),
            ("Bboy Hip Hop Move.fbx", "Danse7"),
            ("Wave Hip Hop Dance.fbx", "Danse8"),
            ("Flair.fbx", "Danse9"),
            ("Flair2.fbx", "Danse10"),
            ("Front Flip.fbx", "Danse11"),
            ("Running Forward Flip.fbx", "Danse12"),
            ("Hurricane Kick.fbx", "Danse13"),
            ("Fist Fight A.fbx", "Danse14"),
            ("Punching.fbx", "Danse15"),
            ("Punching Bag.fbx", "Danse16"),
        ],
    },
    {
        # 27/11/2026 : Mr.JONES, EN CREATION. Fichiers Mixamo AVEC SKIN dans Bureau\MR.JONES 3D\Animations.
        # Pour l'instant : import du corps + couleurs + animations SEULEMENT ("wraith": False = pas encore
        # jouable, rien n'est ecrit dans Wraith.txt). Le rendre jouable / VIP = demander a Rachid d'abord.
        "nom": "MrJones", "dossier": "MrJones", "taille_cm": 180.0,
        "affiche": "MR.JONES", "wraith": False,
        "racine": os.path.join(BUREAU, "MR.JONES 3D"),
        "fbx": os.path.join(BUREAU, "MR.JONES 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\MR.JONES 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "MR.JONES 3D", "Textures"),
        "anims": [
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching Idle.fbx", "Accroupi"),
            ("Jump.fbx", "Saut"),
            ("Crouched Walking.fbx", "AccroupiMarche"),
            ("Crouched Sneaking Left.fbx", "AccroupiGauche"),
            ("Crouched Sneaking Right.fbx", "AccroupiDroite"),
            ("Crouch To Stand.fbx", "Releve"),
            ("Crouched To Sprinting.fbx", "AccroupiSprint"),
            ("Jumping.fbx", "Saut2"),
            ("Jumping Up.fbx", "SautHaut"),
            ("Jumping Down.fbx", "SautBas"),
            ("Rifle Jump.fbx", "SautFusil"),
            # danses (touche J une fois jouable) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Gangnam Style.fbx", "Danse2"),
            ("House Dancing.fbx", "Danse3"),
            ("Samba Dancing.fbx", "Danse4"),
            ("Slide Hip Hop Dance.fbx", "Danse5"),
            ("Swing Dancing.fbx", "Danse6"),
            ("Thriller Part 1.fbx", "Danse7"),
            ("Thriller Part 3.fbx", "Danse8"),
            ("Tut Hip Hop Dance.fbx", "Danse9"),
            ("Wave Hip Hop Dance.fbx", "Danse10"),
            ("Jumping Rope.fbx", "Danse11"),
        ],
    },
    {
        # 27/11/2026 : PREVOR, personnage VIP (Plugins\ChellesMenu\VIP.txt : VIP=PREVOR, code commun 2468).
        # Fichiers Mixamo AVEC SKIN dans Bureau\PREVOR 3D\Animations. Pas de base_basic_shaded.fbx dans
        # Animations : le corps (avec os) est pris dans T-Pose.fbx. Couleurs : Bureau\PREVOR 3D\Textures.
        "nom": "Prevor", "dossier": "PREVOR", "taille_cm": 180.0,
        "affiche": "PREVOR", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "PREVOR 3D"),
        "fbx": os.path.join(BUREAU, "PREVOR 3D", "Animations"),
        "corps": "T-Pose.fbx",
        "materiau": "",  # cree avec Bureau\PREVOR 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "PREVOR 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching Idle.fbx", "Accroupi"),
            ("Jumping.fbx", "Saut"),
            ("Crouch To Stand.fbx", "Releve"),
            ("Crouched Sneaking Left.fbx", "AccroupiGauche"),
            # danses (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Swing Dancing.fbx", "Danse2"),
            ("Silly Dancing.fbx", "Danse3"),
            ("Bboy Hip Hop Move.fbx", "Danse4"),
        ],
    },
    {
        # 27/11/2026 : GINO, personnage VIP (Plugins\ChellesMenu\VIP.txt : VIP=GINO, code commun 2468).
        # Fichiers Mixamo AVEC SKIN dans Bureau\GINO 3D\Animations ; corps = Animations\base_basic_shaded.fbx.
        # Couleurs : Bureau\GINO 3D\Textures.
        "nom": "Gino", "dossier": "GINO", "taille_cm": 180.0,
        "affiche": "GINO", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "GINO 3D"),
        "fbx": os.path.join(BUREAU, "GINO 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\GINO 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "GINO 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching Idle.fbx", "Accroupi"),
            ("Jump.fbx", "Saut"),
            ("Crouch To Stand.fbx", "Releve"),
            ("Happy Idle.fbx", "Repos2"),
            ("Sad Idle.fbx", "ReposTriste"),
            # danses (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("House Dancing.fbx", "Danse2"),
            ("Salsa Dancing.fbx", "Danse3"),
            ("Swing Dancing.fbx", "Danse4"),
            ("Silly Dancing.fbx", "Danse5"),
            ("Robot Hip Hop Dance.fbx", "Danse6"),
            ("Bboy Hip Hop Move.fbx", "Danse7"),
            ("Wave Hip Hop Dance.fbx", "Danse8"),
            ("Moonwalk.fbx", "Danse9"),
            ("Bboy Uprock Start.fbx", "Danse10"),
            ("Hip Hop Dancing (1).fbx", "Danse11"),
            ("Swing Dancing (1).fbx", "Danse12"),
        ],
    },
    {
        # 28/11/2026 : CISCO, personnage VIP (Plugins\ChellesMenu\VIP.txt : VIP=CISCO, code commun 2468).
        # Fichiers Mixamo AVEC SKIN a mettre dans Bureau\CISCO_3D\Animations (meme liste que GINO :
        # Idle, Walking, Running, Flying, Crouching Idle, Jump, Crouch To Stand + danses). Reconnus tout seuls ;
        # tant que le dossier Animations est vide, CISCO est saute (rien de casse). Couleurs : Bureau\CISCO_3D\Textures.
        # Dossier du projet : Content\Personnages\Cisco (deja importe par Rachid, sans os).
        "nom": "Cisco", "dossier": "Cisco", "taille_cm": 178.0,
        "affiche": "CISCO", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "CISCO_3D"),
        "fbx": os.path.join(BUREAU, "CISCO_3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",
        "textures": os.path.join(BUREAU, "CISCO_3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jumping Up.fbx", "Saut"),
            ("Crouch To Stand.fbx", "Releve"),
            ("Breathing Idle.fbx", "Repos2"),
            # danses (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("House Dancing.fbx", "Danse2"),
            ("Robot Hip Hop Dance.fbx", "Danse3"),
            ("Swing Dancing.fbx", "Danse4"),
            ("Thriller Part 2.fbx", "Danse5"),
            ("Tut Hip Hop Dance.fbx", "Danse6"),
            ("Wave Hip Hop Dance.fbx", "Danse7"),
            ("Locking Hip Hop Dance.fbx", "Danse8"),
            ("Hip Hop Dancing(1).fbx", "Danse9"),
            ("House Dancing(1).fbx", "Danse10"),
            ("House Dancing(2).fbx", "Danse11"),
            ("House Dancing(3).fbx", "Danse12"),
            ("Tut Hip Hop Dance(1).fbx", "Danse13"),
            ("Wave Hip Hop Dance(1).fbx", "Danse14"),
            ("Locking Hip Hop Dance(1).fbx", "Danse15"),
        ],
    },
    {
        # 28/11/2026 : SABRINA, personnage VIP (Plugins\ChellesMenu\VIP.txt : VIP=SABRINA, code commun 2468).
        # Fichiers Mixamo AVEC SKIN dans Bureau\SABRINA 3D\Animations ; corps = Animations\base_basic_shaded.fbx.
        # Couleurs : Bureau\SABRINA 3D\Textures. Dossier du projet : Content\Personnages\SABRINA (deja importe, sans os).
        "nom": "Sabrina", "dossier": "SABRINA", "taille_cm": 170.0,
        "affiche": "SABRINA", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "SABRINA 3D"),
        "fbx": os.path.join(BUREAU, "SABRINA 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\SABRINA 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "SABRINA 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Run.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jumping.fbx", "Saut"),
            ("Orc Idle.fbx", "Repos2"),
            ("Sad Idle.fbx", "ReposTriste"),
            # danses / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Hip Hop Dancing(1).fbx", "Danse2"),
            ("Hip Hop Dancing(2).fbx", "Danse3"),
            ("Rumba Dancing.fbx", "Danse4"),
            ("Samba Dancing.fbx", "Danse5"),
            ("Northern Soul Spin.fbx", "Danse6"),
            ("Flair.fbx", "Danse7"),
            ("Breakdance Freeze Var 2.fbx", "Danse8"),
            ("Breakdance Freeze Var 3.fbx", "Danse9"),
            ("Breakdance Ending 1.fbx", "Danse10"),
            ("Hurricane Kick.fbx", "Danse11"),
        ],
    },
    {
        # 28/11/2026 : RACHDI, personnage VIP (Plugins\ChellesMenu\VIP.txt : VIP=RACHDI|8466 = code perso 8466,
        # le code commun 2468 marche aussi). Fichiers Mixamo AVEC SKIN dans Bureau\RACHDI 3D\Animations ;
        # corps = Animations\base_basic_shaded.fbx. Couleurs : Bureau\RACHDI 3D\Textures.
        # Dossier du projet : Content\Personnages\RACHDI (deja importe par Rachid, sans os).
        "nom": "Rachdi", "dossier": "RACHDI", "taille_cm": 178.0,
        "affiche": "ADMIN", "vip": True, "wraith": True,  # 29/11 : ADMIN = le createur du jeu (fichiers RACHDI)
        "racine": os.path.join(BUREAU, "RACHDI 3D"),
        "fbx": os.path.join(BUREAU, "RACHDI 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\RACHDI 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "RACHDI 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Jumping.fbx", "Saut"),
            ("Happy Idle.fbx", "Repos2"),
            ("Sad Idle.fbx", "ReposTriste"),
            # danses / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Robot Hip Hop Dance.fbx", "Danse2"),
            ("Salsa Dancing.fbx", "Danse3"),
            ("Swing Dancing.fbx", "Danse4"),
            ("Silly Dancing.fbx", "Danse5"),
            ("Wave Hip Hop Dance.fbx", "Danse6"),
            ("Moonwalk.fbx", "Danse7"),
            ("Swinging.fbx", "Danse8"),
            ("Drop Kick.fbx", "Danse9"),
            ("Illegal Elbow Punch.fbx", "Danse10"),
            ("Jump Over.fbx", "Danse11"),
        ],
    },
    {
        # 01/12/2026 : VALERIA, heroine (pas VIP) : LASER DES YEUX + VOL RAPIDE (Plugins\ChellesPouvoirs\Personnages.txt)
        # et CAPE NOIRE ajoutee par le jeu (Plugins\ChellesPouvoirs\Pouvoirs.txt : Capes=Valeria).
        # Fichiers Mixamo AVEC SKIN dans Bureau\VALERIA 3D\Animations ; corps = Animations\base_basic_shaded.fbx.
        # 01/12 13h40 : Rachid a ajoute Walking.fbx -> vraie marche ; course = Run, sprint = Fast Run (importe, pas utilise).
        "nom": "Valeria", "dossier": "VALERIA", "taille_cm": 172.0,
        "affiche": "VALERIA", "vip": True, "wraith": True,  # 01/12 15h55 : VIP code commun 2468
        "racine": os.path.join(BUREAU, "VALERIA 3D"),
        "fbx": os.path.join(BUREAU, "VALERIA 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\VALERIA 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "VALERIA 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Run.fbx", "Course"),
            ("Fast Run.fbx", "Sprint"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jump.fbx", "Saut"),
            ("Standing Idle.fbx", "Repos2"),
            ("Ninja Idle.fbx", "Repos3"),
            # danses / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Hip Hop Dancing(1).fbx", "Danse2"),
            ("Hip Hop Dancing(2).fbx", "Danse3"),
            ("Dancing.fbx", "Danse4"),
            ("Samba Dancing.fbx", "Danse5"),
            ("Breakdance Ready.fbx", "Danse6"),
            ("Breakdance 1990.fbx", "Danse7"),
            ("Breakdance Freeze Var 2.fbx", "Danse8"),
            ("Breakdance Freeze Var 3.fbx", "Danse9"),
            ("Breakdance Ending 1.fbx", "Danse10"),
        ],
    },
    {
        # 01/12/2026 : VENUSIA, heroine VIP (code commun 2468) : LASSO ELECTRIQUE + VOL RAPIDE
        # (Plugins\ChellesPouvoirs\Personnages.txt) ; le jeu lui met un lasso violet dans la main droite
        # (Plugins\ChellesPouvoirs\Pouvoirs.txt : Lassos=Venusia).
        # Fichiers Mixamo AVEC SKIN dans Bureau\VENUSIA 3D\Animations ; corps = Animations\base_basic_shaded.fbx.
        # Pas de Run.fbx : la course = Fast Run.
        "nom": "Venusia", "dossier": "VENUSIA", "taille_cm": 170.0,
        "affiche": "VENUSIA", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "VENUSIA 3D"),
        "fbx": os.path.join(BUREAU, "VENUSIA 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\VENUSIA 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "VENUSIA 3D", "Textures"),
        "anims": [
            ("Breathing Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Fast Run.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jump.fbx", "Saut"),
            ("Standing Idle.fbx", "Repos2"),
            ("Orc Idle.fbx", "Repos3"),
            ("Standing Idle To Fight Idle.fbx", "Combat"),
            # danses / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Rumba Dancing.fbx", "Danse2"),
            ("Shuffling.fbx", "Danse3"),
            ("Northern Soul Spin.fbx", "Danse4"),
            ("Brooklyn Uprock.fbx", "Danse5"),
            ("Breakdance Uprock Var 1.fbx", "Danse6"),
            ("Breakdance Uprock Var 2.fbx", "Danse7"),
            ("Breakdance 1990.fbx", "Danse8"),
            ("Flair.fbx", "Danse9"),
        ],
    },
    {
        # 01/12/2026 : VIPER, heros VIP (code commun 2468) : BOULE DE FEU lancee avec les POINGS + VOL RAPIDE
        # (Plugins\ChellesPouvoirs\Personnages.txt) ; le jeu fait bruler ses deux poings et tire une boule
        # de chaque main (Plugins\ChellesPouvoirs\Pouvoirs.txt : PoingsDeFeu=Viper).
        # Fichiers Mixamo AVEC SKIN dans Bureau\VIPER 3D\Animations ; corps = Animations\lod_basic_shaded.fbx.
        "nom": "Viper", "dossier": "VIPER", "taille_cm": 180.0,
        "affiche": "VIPER", "vip": True, "wraith": True,
        "racine": os.path.join(BUREAU, "VIPER 3D"),
        "fbx": os.path.join(BUREAU, "VIPER 3D", "Animations"),
        "corps": "lod_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\VIPER 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "VIPER 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Fast Run.fbx", "Sprint"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jumping.fbx", "Saut"),
            # danses / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("House Dancing.fbx", "Danse2"),
            ("Robot Hip Hop Dance.fbx", "Danse3"),
            ("Salsa Dancing.fbx", "Danse4"),
            ("Swing Dancing.fbx", "Danse5"),
            ("Silly Dancing.fbx", "Danse6"),
            ("Wave Hip Hop Dance.fbx", "Danse7"),
            ("Moonwalk.fbx", "Danse8"),
            ("Bboy Hip Hop Move.fbx", "Danse9"),
            ("Bboy Uprock Start.fbx", "Danse10"),
            ("Flair.fbx", "Danse11"),
        ],
    },
    {
        # 05/12/2026 : MORTIKA, heroine gothique LIBRE POUR TOUS (pas VIP) : CAMELEON + PLANEUR
        # (Plugins\ChellesPouvoirs\Personnages.txt).
        # Fichiers Mixamo AVEC SKIN dans Bureau\MORTIKA 3D\Animations. Le base_basic_shaded.fbx a la racine
        # n'a PAS d'os (export du modele) : le corps est pris dans Animations\T-Pose.fbx (comme PREVOR).
        # Pas d'accroupi ni de saut fournis : le saut prend l'animation de vol.
        "nom": "Mortika", "dossier": "MORTIKA", "taille_cm": 172.0,
        "affiche": "MORTIKA", "vip": False, "wraith": True,
        "racine": os.path.join(BUREAU, "MORTIKA 3D"),
        "fbx": os.path.join(BUREAU, "MORTIKA 3D", "Animations"),
        "corps": "T-Pose.fbx",
        "materiau": "",  # cree avec Bureau\MORTIKA 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "MORTIKA 3D", "Textures"),
        "anims": [
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Run.fbx", "Course"),
            ("Fast Run.fbx", "Sprint"),
            ("Flying.fbx", "Vol"),
            # danses / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Hip Hop Dancing.fbx", "Danse"),
            ("Twist Dance.fbx", "Danse2"),
            ("Salsa Dancing.fbx", "Danse3"),
            ("Samba Dancing.fbx", "Danse4"),
            ("Rumba Dancing.fbx", "Danse5"),
            ("Thriller Part 2.fbx", "Danse6"),
            ("Thriller Part 3.fbx", "Danse7"),
            ("Chicken Dance.fbx", "Danse8"),
            ("Dancing Twerk.fbx", "Danse9"),
            ("Flair.fbx", "Danse10"),
            ("Hip Hop Dancing(1).fbx", "Danse11"),
            ("Samba Dancing(1).fbx", "Danse12"),
        ],
    },
    {
        # 07/12/2026 : MORDICUS, medecin de peste (capuche, masque a bec, lanterne). BOULE DE NEIGE (teleporte a une sortie du teleporteur) + REGENERATION
        # (Plugins\ChellesPouvoirs\Personnages.txt). Libre pour tous par defaut ("vip": True = code 2468).
        # Fichiers Mixamo AVEC SKIN dans Bureau\MORDICUS 3D\Animations. base.fbx / base_basic_*.fbx a la racine
        # n'ont PAS d'os : le corps est pris dans Animations\Running.fbx.
        # Pas de marche ni d'attente fournies : marche = course (Running), attente = 1re image du sort a une main
        # ("repos_fige"). La lanterne brille (texture_emissive.png, "emissif").
        "nom": "Mordicus", "dossier": "MORDICUS", "taille_cm": 182.0,
        "affiche": "MORDICUS", "vip": False, "wraith": True,
        "repos_fige": "Danse3", "emissif": True,
        "racine": os.path.join(BUREAU, "MORDICUS 3D"),
        "fbx": os.path.join(BUREAU, "MORDICUS 3D", "Animations"),
        "corps": "Running.fbx",
        "materiau": "",  # cree avec Bureau\MORDICUS 3D\Textures\texture_diffuse.png + normal + emissive
        "textures": os.path.join(BUREAU, "MORDICUS 3D", "Textures"),
        "anims": [
            ("Running.fbx", "Marche"),
            ("Running.fbx", "Course"),
            ("Flying.fbx", "Vol"),
            ("Crouching.fbx", "Accroupi"),
            ("Jump.fbx", "Saut"),
            ("Crouch To Stand.fbx", "Releve"),
            # sorts / figures (touche J) : la 1re est celle de l'apercu du menu
            ("Standing 2H Magic Attack 01.fbx", "Danse"),
            ("Standing 2H Cast Spell 01.fbx", "Danse2"),
            ("Standing 1H Cast Spell 01.fbx", "Danse3"),
            ("Drop Kick.fbx", "Danse4"),
            ("Opening Door Inwards.fbx", "Danse5"),
        ],
    },
    {
        # 07/12/2026 : XENON ROUGE, cyborg rouge (pack CYBORGTOPIA B-37, logo CHELLES 3D sur le torse). LIBRE pour tous.
        # Fonction FLASH (court 3 fois plus vite, eclairs rouges) + LASER DES YEUX (Plugins\ChellesPouvoirs\Personnages.txt).
        # Bureau\XENON ROUGE 3D : base.fbx SANS os (prepare par Bureau\CYBORGS 3D\PREPARER_CYBORGS.bat, a envoyer sur
        # Mixamo) ; les FBX Mixamo "With Skin" vont dans Animations (reconnus tout seuls : Idle, Walking, Running...).
        # Visiere et yeux lumineux : Textures\texture_emissive.png ("emissif").
        "nom": "XenonRouge", "dossier": "XENON_ROUGE", "taille_cm": 182.0, "auto": True,
        "affiche": "XENON ROUGE", "vip": False, "wraith": True, "emissif": True,
        "racine": os.path.join(BUREAU, "XENON ROUGE 3D"),
        "fbx": os.path.join(BUREAU, "XENON ROUGE 3D", "Animations"),
        "corps": "",
        "materiau": "",
        "textures": os.path.join(BUREAU, "XENON ROUGE 3D", "Textures"),
        "anims": [],
    },
    {
        # 07/12/2026 : CYBORG ROSE, cyborg rose au visage humain (pack CYBORGTOPIA B-36, logo CHELLES 3D). LIBRE pour tous.
        # Fonction FLASH (court 3 fois plus vite, eclairs roses) + LASER DES YEUX. Meme preparation que XENON ROUGE.
        "nom": "CyborgRose", "dossier": "CYBORG_ROSE", "taille_cm": 178.0, "auto": True,
        "affiche": "CYBORG ROSE", "vip": False, "wraith": True, "emissif": True,
        "racine": os.path.join(BUREAU, "CYBORG ROSE 3D"),
        "fbx": os.path.join(BUREAU, "CYBORG ROSE 3D", "Animations"),
        "corps": "",
        "materiau": "",
        "textures": os.path.join(BUREAU, "CYBORG ROSE 3D", "Textures"),
        "anims": [],
    },
    {
        # 29/11/2026 : LOUP-GAROU, creature ENNEMIE (pas jouable : "wraith": False, rien dans Wraith.txt).
        # C'est le plugin Plugins\ChellesLoupGarou qui l'utilise (corps SK_LoupGarou + animations ci-dessous).
        # Fichiers Mixamo AVEC SKIN dans Bureau\LOUP-GAROUP 3D\Animations ; couleurs : Bureau\LOUP-GAROUP 3D\Textures.
        "nom": "LoupGarou", "dossier": "LoupGarou", "taille_cm": 215.0,
        "affiche": "LOUP-GAROU", "wraith": False,
        "racine": os.path.join(BUREAU, "LOUP-GAROUP 3D"),
        "fbx": os.path.join(BUREAU, "LOUP-GAROUP 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\LOUP-GAROUP 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "LOUP-GAROUP 3D", "Textures"),
        "anims": [
            # noms lus par le plugin ChellesLoupGarou (le 1er trouve de chaque groupe est utilise)
            ("mutant breathing idle.fbx", "Repos"),
            ("Zombie Idle.fbx", "Repos2"),
            ("mutant walking.fbx", "Marche"),
            ("Zombie Walk.fbx", "Marche2"),
            ("mutant run.fbx", "Course"),
            ("Zombie Run.fbx", "Course2"),
            ("Running.fbx", "Course3"),
            ("mutant swiping.fbx", "Griffe"),
            ("Mutant Punch.fbx", "Coup"),
            ("Zombie Attack.fbx", "Attaque2"),
            ("Zombie Neck Bite.fbx", "Croc"),
            ("Zombie Scream.fbx", "Cri"),
            ("mutant flexing muscles.fbx", "Muscles"),
            ("Standing React Large From Left.fbx", "Touche"),
            ("mutant dying.fbx", "Mort"),
            ("Zombie Death.fbx", "Mort2"),
            ("Zombie Biting.fbx", "Manger"),
        ],
    },
    {
        # 04/12/2026 : GROS ZOMBIE (chauve, gilet dechire, jean troue), ennemi de l'invasion (pas jouable).
        # C'est le plugin Plugins\ChellesZombies qui l'utilise (PeauZombie= dans Zombies.txt).
        # Fichiers Mixamo AVEC SKIN dans Bureau\ZOMBIE 3D\Animations ; couleurs : Bureau\ZOMBIE 3D\Textures.
        # Installation : Tools\Zombies\INSTALLER_NOUVEAU_ZOMBIE.bat
        "nom": "ZombieGros", "dossier": "ZombieGros", "taille_cm": 185.0,
        "affiche": "GROS ZOMBIE", "wraith": False,
        "racine": os.path.join(BUREAU, "ZOMBIE 3D"),
        "fbx": os.path.join(BUREAU, "ZOMBIE 3D", "Animations"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec Bureau\ZOMBIE 3D\Textures\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(BUREAU, "ZOMBIE 3D", "Textures"),
        "anims": [
            # noms lus par le plugin ChellesZombies
            ("Idle.fbx", "Repos"),
            ("Walking.fbx", "Marche"),
            ("Zombie Run.fbx", "Course"),
            ("Zombie Running.fbx", "Course2"),
            ("Zombie Attack.fbx", "Attaque"),
            ("Zombie Death.fbx", "Mort"),
        ],
    },
    {
        # 13/12/2026 : SCIENTIFIQUES INFECTES, ennemis (pas jouables : "wraith": False, rien dans Wraith.txt).
        # C'est le plugin Plugins\ChellesInfectes qui les utilise (corps SK_Infecte + animations ci-dessous).
        # Corps Mixamo AVEC SKIN : Images\COMBI PERSOS\CombiManJaune\ANIMATIONS (combinaison jaune).
        # La combinaison NOIRE = meme corps, couleurs M_InfecteNoir (textures recalculees sur le corps jaune,
        # dossier CombiManNoir\TEXTURES_CORPS_ANIME). Installation : Tools\Infectes\INSTALLER_SCIENTIFIQUES_INFECTES.bat
        "nom": "Infecte", "dossier": "Infectes", "taille_cm": 180.0,
        "affiche": "SCIENTIFIQUE INFECTE", "wraith": False,
        "racine": os.path.join(IMAGES_COMBI, "CombiManJaune"),
        "fbx": os.path.join(IMAGES_COMBI, "CombiManJaune", "ANIMATIONS"),
        "corps": "base_basic_shaded.fbx",
        "materiau": "",  # cree avec CombiManJaune\TEXTURES\texture_diffuse.png + texture_normal.png
        "textures": os.path.join(IMAGES_COMBI, "CombiManJaune", "TEXTURES"),
        "materiaux_en_plus": [
            {"nom": "InfecteNoir", "textures": os.path.join(IMAGES_COMBI, "CombiManNoir", "TEXTURES_CORPS_ANIME"),
             "emissif": True},
        ],
        "anims": [
            # noms lus par le plugin ChellesInfectes (le 1er trouve de chaque groupe est utilise)
            ("Zombie Idle.fbx", "Repos"),
            ("Idle.fbx", "Repos2"),
            ("zombie walk.fbx", "Marche"),
            ("Walking.fbx", "Marche2"),
            ("Zombie Running.fbx", "Course"),
            ("Zombie Run.fbx", "Course2"),
            ("Running.fbx", "Course3"),
            ("Zombie Attack.fbx", "Lancer"),
            ("Zombie Scream.fbx", "Cri"),
            ("Zombie Agonizing.fbx", "Touche"),
            ("Zombie Death.fbx", "Mort"),
            ("zombie dying.fbx", "Mort2"),
        ],
    },
]

# 04/12 : CHELLES_SEUL=ZombieGros (variable d'environnement) -> seulement ce personnage (installeur du zombie)
if os.environ.get("CHELLES_SEUL"):
    # 07/12 : plusieurs noms possibles, separes par des virgules (CHELLES_SEUL=XenonRouge,CyborgRose)
    PERSONNAGES = [p for p in PERSONNAGES if p["nom"] in os.environ.get("CHELLES_SEUL").split(",")]

# ---------------------------------------------------------------- reconnaissance automatique (25/11, BRENDA)
CLES_ANIMS = [
    (("idle", "pose"), "Repos"),
    (("dying", "death", "die"), "Mort"),
    (("walk",), "Marche"),
    (("fast run", "fast_run", "running", "run"), "Course"),
    (("fly",), "Vol"),
    (("crouch",), "Accroupi"),
    (("jump",), "Saut"),
]
MOTS_DANSE = ("danc", "dance", "rumba", "flair", "twerk", "soul", "uprock", "samba", "salsa", "hip hop", "hiphop",
              "breakdance", "twist", "shuffle", "macarena", "gangnam", "swing", "tango", "bboy", "robot", "thriller",
              "belly", "chicken", "silly", "cheer", "victory", "excited")
NOMS_CORPS = ("lod_basic_shaded.fbx", "base_basic_shaded.fbx", "lod_basic_pbr.fbx", "base_basic_pbr.fbx",
              "lod_model.fbx", "base.fbx", "model.fbx", "t-pose.fbx", "t pose.fbx", "tpose.fbx")
# 25/11 (SHEMS) : marche a reculons, de cote, avec un fusil, accroupi qui se releve... = pas l'etat de base
MOTS_EXCLUS = ("backward", "dwarf", "rifle", "strafe", "strafing", "sneak", "to stand", "left", "right", "pistol", "gun")
# Gestes joues avec J apres les danses (boxe, bagarre...)
MOTS_GESTE = ("boxing", "fist fight", "fight", "punch", "kick", "taunt", "salute", "wave", "flex")
IMAGES_COULEURS = ("texture_diffuse", "diffuse", "basecolor", "base_color", "albedo", "color", "shaded", "texture_pbr")
IMAGES_RELIEF = ("texture_normal", "normal")


def _tous_les_fichiers(racine, extensions):
    trouves = []
    for dossier, _, fichiers in os.walk(racine):
        for f in fichiers:
            if os.path.splitext(f)[1].lower() in extensions:
                trouves.append(os.path.join(dossier, f))
    return sorted(trouves)


def _image(dossiers, mots):
    for mot in mots:
        for d in dossiers:
            if not os.path.isdir(d):
                continue
            for f in _tous_les_fichiers(d, (".png", ".jpg", ".jpeg", ".tga")):
                if mot in os.path.basename(f).lower():
                    return f
    return ""


def preparer_auto(p):
    """Remplit corps / anims / textures d'un personnage "auto" a partir de ce qu'il y a dans son dossier du Bureau."""
    racine = p["racine"]
    if not os.path.isdir(racine):
        return "%s : dossier %s introuvable" % (p["nom"], racine)
    # Seulement les fichiers DIRECTEMENT dans Animations (pas les sous-dossiers : ex. "Capoeira Pack", sans peau)
    def directs(d):
        if not os.path.isdir(d):
            return []
        return [os.path.join(d, f) for f in os.listdir(d)
                if os.path.isfile(os.path.join(d, f)) and f.lower().endswith(".fbx")]
    if os.path.isdir(p["fbx"]) and not directs(p["fbx"]):
        # 26/11 (REBECCA) : dossier Animations vide -> les fbx du dossier n'ont pas d'os, on attend Mixamo
        return "%s : dossier Animations vide (exportez-la de Mixamo AVEC SKIN, en FBX, dans %s)" % (p["nom"], p["fbx"])
    fbx = directs(p["fbx"]) or directs(racine)
    # "Walking (1).fbx", "Flair(1).fbx" = copies : apres l'original
    import re
    fbx.sort(key=lambda f: ("(" in os.path.basename(f), os.path.basename(f).lower()))
    if not fbx:
        return "%s : aucun fichier .fbx dans %s (exportez-le de Mixamo AVEC SKIN, en FBX)" % (p["nom"], racine)
    noms = dict((os.path.basename(f).lower(), f) for f in fbx)
    corps = ""
    for n in NOMS_CORPS:
        if n in noms:
            corps = noms[n]
            break
    if not corps:
        for f in fbx:
            b = os.path.basename(f).lower()
            if any(m in b for m in ("shaded", "pbr", "lod", "pose", "model", "base", p["nom"].lower())):
                corps = f
                break
    anims, pris, danses = [], set(), 0
    a_danser = []  # (0 = danse, 1 = geste, fichier) : les vraies danses d'abord (la 1re est jouee dans le menu)
    for f in fbx:
        if f == corps or os.path.basename(f).lower() in NOMS_CORPS or re.match(r"^(base|lod|model)\s*\(\d+\)", os.path.basename(f).lower()):
            continue
        b = os.path.splitext(os.path.basename(f))[0].lower()
        etat = ""
        if not any(x in b for x in MOTS_EXCLUS):
            for mots, e in CLES_ANIMS:
                if e not in pris and any(m in b for m in mots) and not any(d in b for d in MOTS_DANSE + MOTS_GESTE):
                    etat = e
                    break
        if not etat:
            if any(d in b for d in MOTS_DANSE):
                a_danser.append((0, f, b))
            elif any(d in b for d in MOTS_GESTE):
                a_danser.append((1, f, b))
            continue
        pris.add(etat)
        anims.append((f, etat))
    for _, f, b in sorted(a_danser, key=lambda x: x[0]):
        simple = re.sub(r"\s*\(\d+\)$", "", b).strip()
        if simple in pris:
            continue  # copie d'une danse deja prise
        pris.add(simple)
        danses += 1
        anims.append((f, "Danse" if danses == 1 else "Danse%d" % danses))
    if not corps:
        # Mixamo "avec skin" : chaque animation contient aussi le corps -> on prend la marche (ou la 1re)
        corps = next((f for f, e in anims if e == "Marche"), fbx[0])
        dire("%s : pas de fichier corps reconnu, corps pris dans %s" % (p["nom"], os.path.basename(corps)))
    p["corps"] = corps
    p["anims"] = anims
    p["textures"] = p["textures"] if os.path.isdir(p["textures"]) else racine
    dire("%s : corps %s, animations : %s" % (p["nom"], os.path.basename(corps), ", ".join(e for _, e in anims) or "aucune"))
    return ""


def ecrire_wraith(p):
    """Lignes Heros=/Skin=/Danses= du personnage dans Plugins/ChellesWraith/Wraith.txt (une seule fois)."""
    nom, dossier = p["nom"], p["dossier"]
    reglages = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_plugins_dir()),
                            "ChellesWraith", "Wraith.txt")
    if not os.path.isfile(reglages):
        return
    with open(reglages, "r", encoding="latin-1", newline="") as f:
        lignes = f.read().replace("\r\n", "\n").split("\n")
    while lignes and lignes[-1] == "":
        lignes.pop()
    base = "/Game/Personnages/%s/Joueur/Anims/A_%s_" % (dossier, nom)

    def anim(etat):
        chemin = "%s%s_Anim" % (base, etat)
        return "%s.%s" % (chemin, chemin.split("/")[-1]) if EAL.does_asset_exist(chemin) else ""

    marche = anim("Marche")
    affiche = p.get("affiche", nom.upper())
    # Repos : la pose (SHEMS) en boucle, sinon l'image 0 de l'accroupi ou de la marche
    repos = anim("Repos") or ((anim("Accroupi") or marche) + "@0" if (anim("Accroupi") or marche) else "")
    # 07/12 (MORDICUS) : pas d'attente fournie -> 1re image d'une animation debout choisie ("repos_fige")
    if not anim("Repos") and p.get("repos_fige") and anim(p["repos_fige"]):
        repos = anim(p["repos_fige"]) + "@0"
    etats = [repos, marche, anim("Course") or marche, anim("Vol") or marche,
             anim("Accroupi"), anim("Saut") or anim("Vol")]
    heros = "Heros=%s|Anims:%s||%s||||||1|0" % (nom, ";".join(etats), anim("Mort") or anim("Accroupi"))
    danses = [anim(e) for _, e in p["anims"] if e.startswith("Danse")]
    danses = [d for d in danses if d]
    corps = "/Game/Personnages/%s/Joueur/SK_%s.SK_%s" % (dossier, nom, nom)
    change = False
    if not any(l.startswith("Heros=%s|" % nom) for l in lignes):
        pos = max([i + 1 for i, l in enumerate(lignes) if l.startswith("Heros=")] or [len(lignes)])
        lignes.insert(pos, heros)
        change = True
    if not any(l.upper().startswith("SKIN=%s|" % affiche.upper()) for l in lignes):
        pos = next((i for i, l in enumerate(lignes) if l.upper().startswith("SKIN=SOLDAT D'ORIGINE")), len(lignes))
        lignes.insert(pos, "Skin=%s|%s||1||%s" % (affiche.upper(), corps, nom))
        change = True
    if p.get("vip") and not any(l.upper().replace(" ", "") == "VIP=%s" % affiche.upper() for l in lignes):
        pos = next((i for i, l in enumerate(lignes) if l.upper().startswith("SKIN=%s|" % affiche.upper())), len(lignes))
        lignes.insert(pos, "VIP=%s" % affiche.upper())
        change = True
    if danses and not any(l.startswith("Danses=%s|" % nom) for l in lignes):
        pos = max([i + 1 for i, l in enumerate(lignes) if l.startswith("Danses=")] or [len(lignes)])
        lignes.insert(pos, "Danses=%s|%s" % (nom, ";".join(danses)))
        change = True
    if change:
        sauvegarde = reglages + ".avant_" + nom.lower()
        if not os.path.isfile(sauvegarde):
            import shutil
            shutil.copy2(reglages, sauvegarde)
        with open(reglages, "w", encoding="latin-1", newline="") as f:
            f.write("\r\n".join(lignes) + "\r\n")
        dire("Wraith.txt : %s ajoute(e) (%d danses, touche J)" % (affiche.upper(), len(danses)))

EAL = unreal.EditorAssetLibrary
resultats = []
TRAVAIL = {"import": False}  # vrai si ce passage a importe quelque chose (le menage se fera au passage suivant)


def dire(texte):
    unreal.log("[Personnages] " + texte)


def importer(fichier, destination, nom, options):
    tache = unreal.AssetImportTask()
    tache.set_editor_property("filename", fichier)
    tache.set_editor_property("destination_path", destination)
    tache.set_editor_property("destination_name", nom)
    tache.set_editor_property("automated", True)
    tache.set_editor_property("replace_existing", True)
    tache.set_editor_property("save", True)
    tache.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([tache])
    return list(tache.get_editor_property("imported_object_paths") or [])


def nom_court(chemin):
    return chemin.split("/")[-1].split(".")[0]


def classe(chemin):
    donnees = EAL.find_asset_data(chemin)
    try:
        return str(donnees.asset_class)
    except Exception:
        return ""


def sauver(objet):
    """Enregistre tout de suite (meme si Unreal ne le croit pas modifie) : si Unreal plante ensuite, rien n'est perdu."""
    if objet:
        try:
            EAL.save_loaded_asset(objet, False)
        except Exception:
            pass


def memoire():
    try:
        unreal.SystemLibrary.collect_garbage()
    except Exception:
        pass


def squelette_de(anim):
    try:
        sq = anim.get_editor_property("skeleton")
        return sq.get_path_name() if sq else ""
    except Exception:
        return ""


def ranger_animations(dossier_anims, squelette):
    """Dans le dossier Anims, on ne garde que les animations du squelette du personnage.
    On supprime : les copies du corps (SkeletalMesh / PhysicsAsset / Skeleton) creees par les anciens imports,
    et les animations rattachees a ces copies (elles ne marchent pas sur le personnage)."""
    if not EAL.does_directory_exist(dossier_anims):
        return
    a_supprimer = []
    for chemin in EAL.list_assets(dossier_anims, recursive=False):
        chemin = chemin.split(".")[0]
        c = classe(chemin)
        if c in ("SkeletalMesh", "PhysicsAsset", "Skeleton"):
            a_supprimer.append(chemin)
        elif c == "AnimSequence":
            anim = EAL.load_asset(chemin)
            if not anim or squelette_de(anim) != squelette.get_path_name():
                a_supprimer.append(chemin)
    # les animations d'abord, puis les copies du corps
    a_supprimer.sort(key=lambda x: 0 if classe(x) == "AnimSequence" else 1)
    supprimes = 0
    for chemin in a_supprimer:
        if EAL.does_asset_exist(chemin) and EAL.delete_asset(chemin):
            supprimes += 1
    if supprimes:
        dire("%d fichiers en trop supprimes dans %s" % (supprimes, dossier_anims))
    memoire()


def importer_texture(fichier, destination, nom):
    if not os.path.isfile(fichier):
        return None
    tache = unreal.AssetImportTask()
    tache.set_editor_property("filename", fichier)
    tache.set_editor_property("destination_path", destination)
    tache.set_editor_property("destination_name", nom)
    tache.set_editor_property("automated", True)
    tache.set_editor_property("replace_existing", True)
    tache.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([tache])
    return EAL.load_asset("%s/%s" % (destination, nom))


def creer_materiau(p):
    """M_<Nom> : texture_diffuse (couleurs) + texture_normal (relief) du dossier Textures du Bureau."""
    nom, dossier = p["nom"], p["dossier"]
    destination = "/Game/Personnages/%s/Joueur" % dossier
    chemin = "%s/M_%s" % (destination, nom)
    if EAL.does_asset_exist(chemin):
        return EAL.load_asset(chemin)
    dossier_tex = p.get("textures", "")
    fichier_couleurs = os.path.join(dossier_tex, "texture_diffuse.png")
    if not os.path.isfile(fichier_couleurs):
        fichier_couleurs = _image([dossier_tex, p.get("racine", "")], IMAGES_COULEURS) or fichier_couleurs
    fichier_relief = os.path.join(dossier_tex, "texture_normal.png")
    if not os.path.isfile(fichier_relief):
        fichier_relief = _image([dossier_tex, p.get("racine", "")], IMAGES_RELIEF) or fichier_relief
    # 25/11 : textures deja importees par Rachid dans /Game/Personnages/<DOSSIER> (BRENDA) : on les reprend
    deja = "/Game/Personnages/%s/" % dossier
    couleurs = EAL.load_asset("%s/T_%s_Couleurs" % (destination, nom)) or \
        (EAL.load_asset(deja + "texture_diffuse") if EAL.does_asset_exist(deja + "texture_diffuse") else None) or \
        importer_texture(fichier_couleurs, destination, "T_%s_Couleurs" % nom)
    if not couleurs:
        unreal.log_warning("[Personnages] %s : pas de texture_diffuse.png dans %s" % (nom, dossier_tex))
        return None
    relief = EAL.load_asset("%s/T_%s_Relief" % (destination, nom)) or \
        (EAL.load_asset(deja + "texture_normal") if EAL.does_asset_exist(deja + "texture_normal") else None) or \
        importer_texture(fichier_relief, destination, "T_%s_Relief" % nom)
    MEL = unreal.MaterialEditingLibrary
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "M_" + nom, destination, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        return None
    ex = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, -100)
    ex.set_editor_property("texture", couleurs)
    MEL.connect_material_property(ex, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    if relief:
        try:
            relief.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            relief.set_editor_property("srgb", False)
            sauver(relief)
        except Exception:
            pass
        exn = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 200)
        exn.set_editor_property("texture", relief)
        exn.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_property(exn, "RGB", unreal.MaterialProperty.MP_NORMAL)
    # 07/12 (MORDICUS) : la lanterne brille avec texture_emissive.png (lumiere x4)
    fichier_lumiere = os.path.join(dossier_tex, "texture_emissive.png")
    if p.get("emissif") and os.path.isfile(fichier_lumiere):
        lumiere = EAL.load_asset("%s/T_%s_Lumiere" % (destination, nom)) or \
            importer_texture(fichier_lumiere, destination, "T_%s_Lumiere" % nom)
        if lumiere:
            exl = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureSample, -400, 500)
            exl.set_editor_property("texture", lumiere)
            fois = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 500)
            fois.set_editor_property("const_b", 4.0)
            MEL.connect_material_expressions(exl, "RGB", fois, "A")
            MEL.connect_material_property(fois, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mat.set_editor_property("two_sided", False)
    # 25/11 (SHEMS gris) : sans ce drapeau, en jeu Unreal remplace le materiau par le gris par defaut
    mat.set_editor_property("used_with_skeletal_mesh", True)
    MEL.recompile_material(mat)
    sauver(mat)
    dire("%s : materiau M_%s cree avec ses textures" % (nom, nom))
    return mat


def effacer_dossier(dossier):
    """Efface tout ce qu'il y a dans un dossier (animations d'abord)."""
    if not EAL.does_directory_exist(dossier):
        return 0
    chemins = [c.split(".")[0] for c in EAL.list_assets(dossier, recursive=True)]
    chemins.sort(key=lambda x: 0 if classe(x) == "AnimSequence" else (2 if classe(x) == "Skeleton" else 1))
    n = 0
    for chemin in chemins:
        if EAL.does_asset_exist(chemin) and EAL.delete_asset(chemin):
            n += 1
    return n


def regler_taille(nom, taille):
    reglages = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_plugins_dir()),
                            "ChellesWraith", "Wraith.txt")
    if not os.path.isfile(reglages):
        return
    with open(reglages, "r", encoding="latin-1", newline="") as f:
        lignes = f.read().split("\n")
    change = False
    for i, ligne in enumerate(lignes):
        if ligne.startswith("Heros=" + nom + "|"):
            fin = "\r" if ligne.endswith("\r") else ""
            morceaux = ligne.rstrip("\r").split("|")
            while len(morceaux) < 11:
                morceaux.append("")
            morceaux[9] = str(taille)
            lignes[i] = "|".join(morceaux) + fin
            change = True
    if change:
        with open(reglages, "w", encoding="latin-1", newline="") as f:
            f.write("\n".join(lignes))
        dire("Wraith.txt : taille de %s = %s" % (nom, taille))
    else:
        unreal.log_warning("[Personnages] Pas de ligne Heros=%s dans Wraith.txt." % nom)


def creer(p):
    nom, dossier = p["nom"], p["dossier"]
    if p.get("auto"):
        erreur = preparer_auto(p)
        if erreur:
            unreal.log_warning("[Personnages] " + erreur)
            return erreur
    destination = "/Game/Personnages/%s/Joueur" % dossier
    dossier_anims = destination + "/Anims"
    chemin_corps = "%s/SK_%s" % (destination, nom)

    # ---- 0. corps abime (squelette jamais enregistre : Unreal avait plante pendant l'import du 24/11) -> on refait
    if EAL.does_asset_exist(chemin_corps):
        ancien = EAL.load_asset(chemin_corps)
        if not ancien or not isinstance(ancien, unreal.SkeletalMesh) or not ancien.get_editor_property("skeleton"):
            ancien = None
            memoire()
            n = effacer_dossier(destination)
            dire("%s : corps sans squelette, on recommence (%d fichiers effaces)" % (nom, n))
            memoire()

    # ---- 1. corps avec squelette
    if not EAL.does_asset_exist(chemin_corps):
        fbx = os.path.join(p["fbx"], p["corps"])
        if not os.path.isfile(fbx):
            unreal.log_error("[Personnages] %s : fichier introuvable %s" % (nom, fbx))
            return "%s : fichier %s introuvable" % (nom, fbx)
        ui = unreal.FbxImportUI()
        ui.set_editor_property("automated_import_should_detect_type", False)
        ui.set_editor_property("original_import_type", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("create_physics_asset", True)
        ui.skeletal_mesh_import_data.set_editor_property("import_morph_targets", False)
        dire("%s : import du corps %s" % (nom, fbx))
        TRAVAIL["import"] = True
        importer(fbx, destination, "SK_" + nom, ui)
    corps = EAL.load_asset(chemin_corps)
    if not corps or not isinstance(corps, unreal.SkeletalMesh):
        unreal.log_error("[Personnages] %s : l'import du corps a echoue (voir Output Log)." % nom)
        return "%s : import du corps rate" % nom
    squelette = corps.get_editor_property("skeleton")
    if not squelette:
        unreal.log_error("[Personnages] %s : le corps n'a pas de squelette." % nom)
        return "%s : corps sans squelette" % nom
    # squelette et physique enregistres TOUT DE SUITE
    sauver(squelette)
    try:
        sauver(corps.get_editor_property("physics_asset"))
    except Exception:
        pass

    # ---- 2. couleurs
    materiau = EAL.load_asset(p["materiau"]) if p["materiau"] and EAL.does_asset_exist(p["materiau"]) else None
    if not materiau:
        TRAVAIL["import"] = True
        materiau = creer_materiau(p)
    if materiau and isinstance(materiau, unreal.Material) and not materiau.get_editor_property("used_with_skeletal_mesh"):
        # 25/11 : materiau deja cree sans "Used with Skeletal Mesh" (M_Shems) -> corrige une fois
        materiau.set_editor_property("used_with_skeletal_mesh", True)
        unreal.MaterialEditingLibrary.recompile_material(materiau)
        sauver(materiau)
        dire("%s : %s marque pour les corps animes (n'etait plus gris en jeu)" % (nom, materiau.get_name()))
    # 13/12 (infectes) : autres couleurs du MEME corps (ex. combinaison noire), choisies par le plugin en jeu
    for autre in p.get("materiaux_en_plus", []):
        chemin_autre = "/Game/Personnages/%s/Joueur/M_%s" % (dossier, autre["nom"])
        if not EAL.does_asset_exist(chemin_autre):
            TRAVAIL["import"] = True
            creer_materiau(dict(p, nom=autre["nom"], textures=autre["textures"], racine=autre["textures"],
                                emissif=autre.get("emissif", False)))
    if materiau:
        mats = corps.get_editor_property("materials")
        for i in range(len(mats)):
            m = mats[i]
            m.set_editor_property("material_interface", materiau)
            mats[i] = m  # en Python UE, mats[i] est une COPIE : il faut la remettre
        corps.set_editor_property("materials", mats)
        dire("%s : couleurs %s" % (nom, materiau.get_path_name()))
    else:
        unreal.log_warning("[Personnages] %s : pas de materiau, %s restera gris(e)." % (nom, nom))
    sauver(corps)
    memoire()

    # ---- 3. animations (seulement l'animation : plus de copie du corps de 130 Mo a chaque fois)
    ranger_animations(dossier_anims, squelette)
    faites = 0
    for fichier, etat in p["anims"]:
        voulu = "%s/A_%s_%s_Anim" % (dossier_anims, nom, etat)
        if EAL.does_asset_exist(voulu):
            faites += 1
            continue
        fbx = os.path.join(p["fbx"], fichier)
        if not os.path.isfile(fbx):
            unreal.log_warning("[Personnages] %s : animation absente %s" % (nom, fbx))
            continue
        ua = unreal.FbxImportUI()
        ua.set_editor_property("automated_import_should_detect_type", False)
        ua.set_editor_property("original_import_type", unreal.FBXImportType.FBXIT_ANIMATION)
        ua.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        ua.set_editor_property("import_mesh", False)
        ua.set_editor_property("import_as_skeletal", True)
        ua.set_editor_property("import_animations", True)
        ua.set_editor_property("import_materials", False)
        ua.set_editor_property("import_textures", False)
        ua.set_editor_property("create_physics_asset", False)
        ua.set_editor_property("skeleton", squelette)
        ua.anim_sequence_import_data.set_editor_property(
            "animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        TRAVAIL["import"] = True
        importer(fbx, dossier_anims, "A_%s_%s_Anim" % (nom, etat), ua)
        if not EAL.does_asset_exist(voulu):
            # selon la version, Unreal ajoute ou non "_Anim" au nom
            for autre in ("%s/A_%s_%s" % (dossier_anims, nom, etat), voulu + "_Anim"):
                if EAL.does_asset_exist(autre) and classe(autre) == "AnimSequence":
                    EAL.rename_asset(autre, voulu)
                    break
        anim = EAL.load_asset(voulu) if EAL.does_asset_exist(voulu) else None
        if anim and squelette_de(anim) == squelette.get_path_name():
            sauver(anim)
            faites += 1
        else:
            unreal.log_warning("[Personnages] %s : animation non creee (%s)" % (nom, fichier))
        memoire()
    ranger_animations(dossier_anims, squelette)
    dire("%s : %d animations sur %d." % (nom, faites, len(p["anims"])))

    # 27/11 : "wraith": False (Mr.JONES en creation) = importe mais pas encore jouable
    if p.get("wraith", p.get("auto", False)):
        ecrire_wraith(p)

    # ---- 4. taille
    try:
        hauteur = corps.get_bounds().box_extent.z * 2.0
    except Exception:
        hauteur = 0.0
    if hauteur > 10.0:
        taille = round(max(0.2, min(5.0, p["taille_cm"] / hauteur)), 3)
        dire("%s mesure %.0f cm -> taille %s" % (nom, hauteur, taille))
        if p.get("wraith", True):
            regler_taille(nom, taille)
    return "%s : pret(e), %d animations" % (nom.upper(), faites)


def alleger(p):
    """FLUIDITE : ajoute 3 versions simplifiees (LOD) du corps, utilisees de loin (autres joueurs, apercus).
    De pres rien ne change. Une seule fois par personnage (si le corps n'a qu'une version)."""
    nom, dossier = p["nom"], p["dossier"]
    chemin = "/Game/Personnages/%s/Joueur/SK_%s" % (dossier, nom)
    corps = EAL.load_asset(chemin) if EAL.does_asset_exist(chemin) else None
    if not corps:
        return ""
    try:
        lib = unreal.EditorSkeletalMeshLibrary
        if lib.get_lod_count(corps) > 1:
            return ""
        dire("%s : creation des versions allegees (LOD)..." % nom)
        if lib.regenerate_lod(corps, 4, False, False):
            sauver(corps)
            return "%s : allege(e) (4 niveaux de detail)" % nom.upper()
    except Exception as e:
        unreal.log_warning("[Personnages] %s : LOD non crees (%s)" % (nom, e))
    return ""


# Doublons de l'import fait a la main de LUCIA (24/11) : un corps de 129 Mo + squelette + physique par animation,
# inutilisables (chacun son squelette). Supprimes seulement quand LUCIA est prete (SK_Lucia + ses animations),
# et seulement s'ils ne sont utilises nulle part ailleurs (carte Rachid, blueprint...). Accord de MERIDJA le 24/11.
DOUBLONS = {
    "LUCIA": ["Walking", "Crouching", "Fast_Run", "Flying", "Flying_1_", "Flying_Kick",
              "Hip_Hop_Dancing", "Jump", "T-Pose", "lod_basic_shaded"],
}
SUFFIXES = ["", "_Anim", "_Skeleton", "_PhysicsAsset"]


def nettoyer_doublons(dossier, noms, nom_perso):
    base = "/Game/Personnages/" + dossier
    if not EAL.does_asset_exist("%s/Joueur/SK_%s" % (base, nom_perso)) or \
            not EAL.does_asset_exist("%s/Joueur/Anims/A_%s_Marche_Anim" % (base, nom_perso)):
        dire("%s pas encore prete : doublons gardes." % nom_perso)
        return ""
    candidats = []
    for n in noms:
        for suf in SUFFIXES:
            chemin = "%s/%s%s" % (base, n, suf)
            if EAL.does_asset_exist(chemin):
                candidats.append(chemin)
    paquets = set(candidats)
    gardes, supprimes = [], 0
    for chemin in candidats:
        try:
            refs = EAL.find_package_referencers_for_asset(chemin, False) or []
        except Exception:
            refs = []
        autres = [r for r in refs if r.split(".")[0] not in paquets]
        if autres:
            gardes.append("%s (utilise par %s)" % (chemin, autres[0]))
    if gardes:
        # Un doublon sert ailleurs : on ne supprime rien (ils dependent les uns des autres)
        for g in gardes:
            unreal.log_warning("[Personnages] Utilise ailleurs : " + g)
        texte = "%s : doublons gardes, %d sont utilises ailleurs (voir Output Log)" % (dossier, len(gardes))
        dire(texte)
        return texte
    # petits fichiers d'abord, puis les gros corps un par un en vidant la memoire entre chaque
    # (le 24/11 Unreal a plante, memoire pleine, en les effacant tous d'affilee)
    candidats.sort(key=lambda x: 1 if classe(x) == "SkeletalMesh" else 0)
    for chemin in candidats:
        if EAL.does_asset_exist(chemin) and EAL.delete_asset(chemin):
            supprimes += 1
        memoire()
    texte = "%s : %d doublons supprimes (environ 1,3 Go)" % (dossier, supprimes)
    dire(texte)
    return texte


for perso in PERSONNAGES:
    resultats.append(creer(perso))
    memoire()
EAL.save_directory("/Game/Personnages", only_if_is_dirty=True, recursive=True)
memoire()

if TRAVAIL["import"]:
    # Pour ne pas remplir la memoire : le menage et l'allegement se font au passage SUIVANT (rien a importer)
    resultats.append("\nRELANCEZ CE SCRIPT UNE 2e FOIS (apres avoir rouvert Unreal) :\n"
                     "il fera le menage des doublons et allegera les personnages (LOD).")
else:
    for perso in PERSONNAGES:
        t = alleger(perso)
        if t:
            resultats.append(t)
        memoire()
    for perso in PERSONNAGES:
        if perso["dossier"] in DOUBLONS:
            t = nettoyer_doublons(perso["dossier"], DOUBLONS[perso["dossier"]], perso["nom"])
            if t:
                resultats.append(t)
    EAL.save_directory("/Game/Personnages", only_if_is_dirty=True, recursive=True)

texte = "\n".join(resultats)
dire("TERMINE.\n" + texte)
try:
    if os.environ.get("CHELLES_SANS_FENETRE"):
        raise RuntimeError("lance par CREER_PERSONNAGES.bat")
    unreal.EditorDialog.show_message(
        "CHELLES 3D - personnages",
        texte + "\n\nFermez Unreal, compilez ChellesWraith et ChellesMenu,\npuis JOUER > HABILLAGE.",
        unreal.AppMsgType.OK)
except Exception:
    pass
