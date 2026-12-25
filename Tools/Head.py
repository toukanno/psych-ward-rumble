import unreal as u,os,struct
face=u.load_asset('/MetaHumanCharacter/Face/SKM_Face')
mesh=u.DynamicMesh()
lod=u.GeometryScriptMeshReadLOD()
lod.lod_index=2
u.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(face,mesh,u.GeometryScriptCopyMeshFromAssetOptions(),lod)
if not mesh.get_vertex_count() or not mesh.get_triangle_count():raise RuntimeError('MetaHuman face mesh is unavailable')
points=[mesh.get_vertex_position(i)[0] for i in range(mesh.get_vertex_count())]
tris=[mesh.get_triangle_indices(i)[0] for i in range(mesh.get_triangle_count())]
dest=os.path.join(u.Paths.project_content_dir(),'WardData')
os.makedirs(dest,exist_ok=True)
with open(os.path.join(dest,'Head.bin'),'wb') as f:
    f.write(struct.pack('<ii',len(points),len(tris)))
    for v in points:f.write(struct.pack('<fff',v.x,v.y,v.z))
    for v in tris:f.write(struct.pack('<iii',v.x,v.y,v.z))
# Preserve the native reference skeleton and all influences on the selected LOD.
dna='/Game/Real/WardDNA'
if not u.EditorAssetLibrary.does_asset_exist(dna):
    if not u.EditorAssetLibrary.duplicate_asset('/MetaHumanCharacter/Face/SKM_Face_DNA',dna):
        raise RuntimeError('Missing MetaHuman DNA')
    u.EditorAssetLibrary.save_asset(dna)
bones=mesh.get_all_bones_info()[1]
with open(os.path.join(dest,'Bind.bin'),'wb') as f:
    f.write(struct.pack('<ii',len(bones),len(points)))
    for b in bones:
        t=b.local_transform
        v,q=t.translation,t.rotation
        name=str(b.name).encode('ascii')+b'\0'
        f.write(struct.pack('<ii',b.parent_index,len(name))+name)
        f.write(struct.pack('<7f',v.x,v.y,v.z,q.x,q.y,q.z,q.w))
    for i in range(len(points)):
        weights=mesh.get_vertex_bone_weights(i)[1]
        f.write(struct.pack('<i',len(weights)))
        for w in weights:f.write(struct.pack('<if',w.bone_index,w.weight))
