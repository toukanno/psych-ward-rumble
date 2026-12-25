"""Explicit, opt-in MetaHuman Creator auto-rig job for the six fictional cast profiles."""
import unreal as u
import os
cloud=os.environ.get('WARD_EPIC_RIG')=='1'
if not cloud and os.environ.get('WARD_LOCAL_CAST')!='1':
    raise RuntimeError('Opt in to the Epic cloud job with WARD_EPIC_RIG=1')
if not os.path.isdir(os.path.join(u.Paths.engine_plugins_dir(),'MetaHuman/MetaHumanCharacter/Content/Optional')):
    raise RuntimeError('Install MetaHuman Creator Core Data in the UE options first')
lib=u.EditorAssetLibrary
sub=u.get_editor_subsystem(u.MetaHumanCharacterEditorSubsystem)
tools=u.AssetToolsHelpers.get_asset_tools()
# Face width, height, cheek fullness, nose projection, mandibular width
profiles=[(1.02,1.,.12,.18,.03),(.96,.985,.08,-.16,-.055),(1.035,1.025,-.12,.29,.025),
          (1.11,.98,.24,.10,.05),(1.02,1.065,-.09,.24,-.06),(.96,1.,.15,-.11,-.045)]
for i,(width,height,cheek,nose,jaw) in enumerate(profiles):
    name='WardCast'+str(i)
    dest='/Game/Real/'+name+'_Head'
    if lib.does_asset_exist(dest):
        if not u.load_asset(dest):raise RuntimeError('Cannot load '+dest)
        continue
    path='/Game/WardCast/'+name
    fresh=not lib.does_asset_exist(path)
    if not cloud and not fresh:continue
    actor=tools.create_asset(name,'/Game/WardCast',u.MetaHumanCharacter,u.new_object(type=u.MetaHumanCharacterFactoryNew)) if fresh else u.load_asset(path)
    if not actor or not sub.try_add_object_to_edit(actor):
        raise RuntimeError('Cannot edit '+name)
    try:
        if fresh:
            marks=sub.get_face_landmarks(character=actor)
            if not marks:raise RuntimeError('No face landmarks')
            z0=(min(v.z for v in marks)+max(v.z for v in marks))*.5
            delta=[]
            for v in marks:
                chin=max(0.,min(1.,(z0-v.z)/7))
                side=min(1.,abs(v.x)/4.)
                delta.append(u.Vector(v.x*(width-1+jaw*chin),nose*(1-side)+cheek*side,v.z*(height-1)-z0*(height-1)))
            sub.translate_face_landmarks(character=actor,landmark_indices=list(range(len(marks))),deltas=delta)
            sub.commit_face_state(character=actor)
            lib.save_loaded_asset(actor,False)
        if not cloud:continue
        if not actor.get_editor_property('has_face_dna_blendshapes'):
            req=u.MetaHumanCharacterAutoRiggingRequestParams()
            req.blocking=True
            req.report_progress=False
            req.rig_type=next(getattr(u.MetaHumanRigType,k) for k in dir(u.MetaHumanRigType) if 'BLEND' in k and 'JOINT' in k)
            u.log('Ward requesting '+name)
            sub.request_auto_rigging(actor,req)
            if not actor.get_editor_property('has_face_dna_blendshapes'):
                raise RuntimeError('No rig with blendshapes returned for '+name)
            if not lib.save_loaded_asset(actor,False):
                raise RuntimeError('Cannot save rigged character '+name)
        export=u.MetaHumanDNAExportParams()
        export.project_path='/Game/Real'
        export.dna_head=True
        export.dna_body=False
        export.overwrite_existing_assets=False
        u.MetaHumanCharacterExportBlueprintLibrary.export_dna(actor,export)
        if not lib.does_asset_exist(dest):raise RuntimeError('No head DNA returned for '+name)
        if not lib.save_asset(dest,False):raise RuntimeError('Cannot save '+dest)
        u.log('Ward DNA saved '+dest)
    finally:
        if sub.is_object_added_for_editing(actor):sub.remove_object_to_edit(actor)
