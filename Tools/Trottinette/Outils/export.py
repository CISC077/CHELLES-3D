import bpy, bmesh, mathutils, math, sys, os
OUT='/tmp/trot/out'
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath='/tmp/trot/scootFB.fbx')
dg=bpy.context.evaluated_depsgraph_get()
arm=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]
def centre_bone(n):
    b=arm.pose.bones[n]; return arm.matrix_world@b.head
RF=centre_bone('Wheel.front'); RB=centre_bone('Wheel.Back')
print('roues',tuple(RF),tuple(RB))
groupes={'Roue_Avant':[], 'Roue_Arriere':[], 'Carrosserie':[]}
for o in list(bpy.data.objects):
    if o.type!='MESH': continue
    e=o.evaluated_get(dg); me=e.to_mesh()
    # os dominant
    poids={}
    for v in me.vertices:
        for g in v.groups:
            if g.weight>0: 
                n=o.vertex_groups[g.group].name; poids[n]=poids.get(n,0)+g.weight
    dom=max(poids,key=poids.get) if poids else None
    pts=[e.matrix_world@v.co for v in me.vertices]
    mn=mathutils.Vector(map(min,*zip(*pts))) if False else mathutils.Vector([min(p[i] for p in pts) for i in range(3)])
    mx=mathutils.Vector([max(p[i] for p in pts) for i in range(3)])
    c=(mn+mx)/2; taille=max(mx-mn)
    if dom=='Leg':
        cle=None  # bequille : retiree
    elif dom=='Wheel.front' or (dom is None and (c-RF).length<0.015 and taille<0.21):
        cle='Roue_Avant'
    elif dom=='Wheel.Back' or (dom in (None,) and (c-RB).length<0.015 and taille<0.21):
        cle='Roue_Arriere'
    else:
        cle='Carrosserie'
    # mesh fige en monde
    nm=bpy.data.meshes.new_from_object(e)
    nm.transform(e.matrix_world)
    no=bpy.data.objects.new(o.name+'_f', nm)
    bpy.context.scene.collection.objects.link(no)
    print(o.name, dom, cle, round(taille,3))
    if cle: groupes[cle].append(no)
    e.to_mesh_clear()
# supprimer l'original
for o in list(bpy.data.objects):
    if not o.name.endswith('_f'): bpy.data.objects.remove(o, do_unlink=True)
# materiaux : noms propres, textures normales retirees, decals C3D 2048
img=bpy.data.images.load('/tmp/trot/out/T_Trottinette_Decals.jpg')
for m in list(bpy.data.materials):
    if m.name.startswith('M_Trottinette_'): continue
    nt=m.node_tree
    for n in list(nt.nodes):
        if n.type=='NORMAL_MAP' or (n.type=='TEX_IMAGE' and n.image and 'Normal' in n.image.name):
            nt.nodes.remove(n)
    for n in nt.nodes:
        if n.type=='TEX_IMAGE' and n.image and 'Decals' in n.image.name: n.image=img
    b=nt.nodes.get('Principled BSDF')
    if m.name=='Body.Black': b.inputs['Base Color'].default_value=(0.02,0.02,0.022,1)
    if m.name=='Rubber': b.inputs['Base Color'].default_value=(0.012,0.012,0.012,1); b.inputs['Metallic'].default_value=0; b.inputs['Roughness'].default_value=0.85
    m.name='M_Trottinette_'+m.name.replace('.','_')
# orientation : avant vers +X (l'avant etait vers -X), milieu des roues a l'origine
mil=(RF+RB)/2
rot=mathutils.Matrix.Rotation(math.pi,4,'Z')@mathutils.Matrix.Translation((-mil.x,-mil.y,0))
for k,objs in groupes.items():
    for o in objs: o.data.transform(rot)
for k,objs in groupes.items():
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active=objs[0]
    bpy.ops.object.join()
    j=bpy.context.view_layer.objects.active; j.name='SM_Trottinette_'+k; j.data.name=j.name
    bpy.ops.object.select_all(action='DESELECT'); j.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT,j.name+'.fbx'), use_selection=True, object_types={'MESH'},
        apply_unit_scale=True, apply_scale_options='FBX_SCALE_UNITS', axis_forward='X', axis_up='Z',
        path_mode='COPY', embed_textures=True, mesh_smooth_type='FACE', add_leaf_bones=False, bake_space_transform=True)
    print('EXPORT',j.name,len(j.data.polygons),[m.name for m in j.data.materials])
bpy.ops.wm.save_as_mainfile(filepath='/tmp/trot/out/trottinette.blend')
