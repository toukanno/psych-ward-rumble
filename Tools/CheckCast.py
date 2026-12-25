import unreal as u
import json
from pathlib import Path
profiles=[]
for i in range(6):
    name='WardCast'+str(i)
    character=u.load_asset('/Game/WardCast/'+name)
    head=u.load_asset('/Game/Real/'+name+'_Head')
    if not character or not head or not character.get_editor_property('has_face_dna_blendshapes'):
        raise RuntimeError('Missing head or blendshapes '+name)
    profiles.append(dict(character=name,blendshapes=True,head=head.get_name(),assetClass=head.get_class().get_name()))
Path(u.Paths.project_dir(),'Dist','Ward03-Rigs.json').write_text(json.dumps(profiles,indent=2),encoding='utf8')
u.log('Ward validated six rigged characters')
