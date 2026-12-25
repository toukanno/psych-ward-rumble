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
