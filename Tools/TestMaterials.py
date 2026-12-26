"""UE の素材保存処理を一時ディレクトリと偽のエディタ API で検査する。"""
from pathlib import Path
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

SCRIPT=Path(__file__).resolve().with_name('Atmosphere.py')
BASE='/Game/M_Ward'
INSTANCE='/Game/Real/M_WardInstancedV1'
DROP='/Game/Real/M_WardDropletV1'
USAGE='ISM'

class Material:
    def __init__(self,path,nodes=0):
        self.path=path
        self.nodes=nodes
        self.instanced=False
        self.properties={}

    def set_editor_property(self,key,value):
        if key=='used_with_instanced_static_meshes':self.instanced=value
        self.properties[key]=value

    def get_editor_property(self,key):
        if key=='used_with_instanced_static_meshes':return self.instanced
        return self.properties[key]

    def get_path_name(self):
        return self.path+'.'+self.path.rsplit('/',1)[1]

class MaterialTests(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.script=self.root/'Tools/Atmosphere.py'
        self.script.parent.mkdir()
        shutil.copyfile(SCRIPT,self.script)
        self.stamp=self.root/'Saved/WardGenerated/Atmosphere-v1.json'
        (self.root/'Content/Real').mkdir(parents=True)
        self.db={BASE:Material(BASE,4),'/Game/Real/WardWear':object()}
        self.path(BASE).write_bytes(b'original')
        self.path('/Game/Real/WardWear').write_bytes(b'wear')
        self.edited=[]
        self.saved=[]
        self.failure=None
        self.refuse=False
        self.lib=types.SimpleNamespace(
            create_material_expression=self.expression,
            connect_material_expressions=lambda *args:True,
            connect_material_property=lambda *args:True,
            get_num_material_expressions=lambda m:m.nodes,
            has_material_usage=lambda m,usage:m.instanced and usage==USAGE,
            set_base_material_usage=self.enable,
            recompile_material=lambda m:None)
        self.ue=types.SimpleNamespace(
            MaterialEditingLibrary=self.lib,Material=Material,
            MaterialUsage=types.SimpleNamespace(MATUSAGE_INSTANCED_STATIC_MESHES=USAGE),
            Paths=types.SimpleNamespace(project_dir=lambda:str(self.root),convert_relative_path_to_full=str),
            AssetToolsHelpers=types.SimpleNamespace(get_asset_tools=lambda:self),
            EditorAssetLibrary=self,load_asset=self.db.get,
            MaterialFactoryNew=object,LinearColor=lambda *args:args,
            BlendMode=types.SimpleNamespace(BLEND_TRANSLUCENT=1),
            MaterialShadingModel=types.SimpleNamespace(MSM_UNLIT=1),
            MaterialProperty=types.SimpleNamespace(MP_OPACITY=0,MP_BASE_COLOR=1,MP_EMISSIVE_COLOR=2,MP_ROUGHNESS=3))
        for name in ('Fresnel','Multiply','ScalarParameter','Add','Constant3Vector','Constant',
                     'VectorParameter','TextureSample'):
            setattr(self.ue,'MaterialExpression'+name,name)

    def path(self,name):
        return self.root/'Content'/(name.removeprefix('/Game/')+'.uasset')

    def does_asset_exist(self,name):
        return name in self.db

    def duplicate_asset(self,src,target):
        self.assertEqual(src,BASE)
        self.assertEqual(target,INSTANCE)
        self.assertNotIn(target,self.db)
        return self.create_asset('M_WardInstancedV1','/Game/Real',None,None,self.db[src].nodes)

    def create_asset(self,name,folder,*args):
        path=folder+'/'+name
        self.assertNotIn(path,self.db)
        self.db[path]=Material(path,args[2] if len(args)==3 else 0)
        return self.db[path]

    def expression(self,mat,kind,x,y):
        mat.nodes+=1
        return Material(kind)

    def enable(self,mat,usage,enabled=True):
        self.assertEqual(usage,USAGE)
        self.assertTrue(enabled)
        self.assertIsNot(mat,self.db[BASE])
        self.edited.append(mat.path)
        mat.instanced=not self.refuse
        # The UE 5.8 setter intentionally returns None.

    def save_loaded_asset(self,mat):
        self.assertIsNot(mat,self.db[BASE])
        if self.failure==mat.path:return False
        self.saved.append(mat.path)
        self.path(mat.path).write_text(str((mat.nodes,mat.instanced)))
        return True

    def generate(self):
        with patch.dict(sys.modules,{'unreal':self.ue}):
            runpy.run_path(str(self.script),run_name='__main__')

    def check(self):
        result=subprocess.run([sys.executable,'-B',str(self.script),'--check'],capture_output=True)
        self.assertEqual(result.stderr,b'')
        return result.returncode

    def test_property_only_usage_api(self):
        del self.lib.has_material_usage
        del self.lib.set_base_material_usage
        self.generate()
        self.assertTrue(self.db[INSTANCE].instanced)
        self.assertTrue(self.db[DROP].instanced)
        self.assertFalse(self.db[BASE].instanced)
        self.assertEqual(self.check(),0)

    def test_new_and_cached_instancing(self):
        self.assertEqual(self.check(),1)
        self.generate()
        self.assertEqual(self.edited,[INSTANCE,DROP])
        self.assertFalse(self.db[BASE].instanced)
        self.assertEqual(self.path(BASE).read_bytes(),b'original')
        self.assertEqual(self.check(),0)
        self.saved.clear()
        self.edited.clear()
        self.generate()
        self.assertEqual(self.saved,[])
        self.assertEqual(self.edited,[])
        for path in (DROP,INSTANCE):self.db[path].instanced=False
        self.generate()
        self.assertCountEqual(self.saved,[DROP,INSTANCE])
        self.assertCountEqual(self.edited,[DROP,INSTANCE])
        self.assertEqual(self.check(),0)

    def test_pre_58_api_and_rejected_flag(self):
        del self.lib.set_base_material_usage
        self.lib.set_material_usage=self.enable
        self.refuse=True
        with self.assertRaisesRegex(RuntimeError,'usage was not enabled'):self.generate()
        self.assertFalse(self.stamp.exists())
        self.refuse=False
        self.generate()
        self.assertEqual(self.check(),0)

    def test_save_failure_and_invalid_graph(self):
        self.generate()
        self.db[DROP].instanced=False
        self.failure=DROP
        with self.assertRaises(RuntimeError):self.generate()
        self.assertFalse(self.stamp.exists())
        self.db[DROP].nodes=1
        with self.assertRaisesRegex(RuntimeError,'incomplete material'):self.generate()
        self.assertFalse(self.stamp.exists())

    def test_redirector_cannot_mutate_base(self):
        self.db[INSTANCE]=self.db[BASE]
        with self.assertRaisesRegex(RuntimeError,'incomplete material'):self.generate()
        self.assertEqual(self.edited,[])
        self.assertFalse(self.db[BASE].instanced)

    def test_cache_detects_changed_and_missing_files(self):
        self.generate()
        for file in (self.path(INSTANCE),self.path(DROP),self.script,self.path(BASE)):
            contents=file.read_bytes()
            file.write_bytes(contents+b'\n')
            self.assertEqual(self.check(),1)
            file.write_bytes(contents)
        self.path(INSTANCE).unlink()
        self.assertEqual(self.check(),1)
        self.stamp.write_text('{')
        self.assertEqual(self.check(),1)

    def character_setup(self):
        self.script=self.root/'Tools/Surfaces.py'
        self.stamp=self.root/'Saved/WardGenerated/SurfaceStructure-v1.json'
        for filename in ('Surfaces.py','Portrait.py'):
            shutil.copyfile(SCRIPT.with_name(filename),self.script.with_name(filename))
        self.ue.tools_run=[]
        for filename in ('Head.py','Groom.py','Atmosphere.py'):
            self.script.with_name(filename).write_text(
                f'import unreal as u\nu.tools_run.append("{filename}")\n',encoding='utf8')
        for name in ('TextureSampleParameter2D','TextureCoordinate','VertexColor','LinearInterpolate','OneMinus'):
            setattr(self.ue,'MaterialExpression'+name,name)
        self.ue.MaterialProperty.MP_NORMAL=4
        self.ue.MaterialProperty.MP_SPECULAR=5
        self.ue.MaterialSamplerType=types.SimpleNamespace(SAMPLERTYPE_NORMAL=1)
        for name in [f'Scan{i}' for i in (0,1,2,3,4,5,6,8,9)]+[
                'T_SkinMicroNormal','T_Iris001_01_D','T_EyeSclera_D']:
            self.db['/Game/Real/'+name]=object()

    def test_character_materials_preserve_cached_assets(self):
        self.character_setup()
        with patch.dict('os.environ',WARD_MATERIAL_CHECK=''):
            self.generate()
        self.assertEqual(self.ue.tools_run,['Head.py','Groom.py','Atmosphere.py'])
        self.assertEqual(len(self.saved),19)
        self.assertEqual(self.db['/Game/Real/M_Neck1'].nodes,5)
        self.assertEqual(self.db['/Game/Real/M_WardFaceSeamV1_1'].nodes,15)
        self.assertEqual(self.db['/Game/Real/M_Cornea'].nodes,8)
        self.assertEqual(self.check(),0)
        self.saved.clear()
        self.ue.tools_run.clear()
        self.stamp.unlink()
        self.assertEqual(self.check(),1)
        with patch.dict('os.environ',WARD_MATERIAL_CHECK='1'):
            self.generate()
        self.assertEqual(self.saved,[])
        self.assertEqual(self.ue.tools_run,[])
        self.assertEqual(self.check(),0)
        self.path('/Game/Real/M_Neck1').write_bytes(b'changed')
        self.assertEqual(self.check(),1)
        self.db['/Game/Real/M_Neck1'].nodes=4
        with patch.dict('os.environ',WARD_MATERIAL_CHECK='1'):
            with self.assertRaisesRegex(RuntimeError,'incomplete Ward material'):self.generate()
        self.assertFalse(self.stamp.exists())
        self.assertEqual(self.saved,[])

    def test_invalid_character_graph_or_redirector_is_not_overwritten(self):
        self.character_setup()
        with patch.dict('os.environ',WARD_MATERIAL_CHECK=''):
            self.generate()
        self.saved.clear()
        self.db['/Game/Real/M_WardFaceSeamV1_1']=self.db['/Game/Real/M_WardFaceSeamV1_2']
        with patch.dict('os.environ',WARD_MATERIAL_CHECK='1'):
            with self.assertRaisesRegex(RuntimeError,'incomplete Ward material'):self.generate()
        self.assertFalse(self.stamp.exists())
        self.assertEqual(self.saved,[])

    def test_character_save_and_connect_failures(self):
        self.character_setup()
        with patch.dict('os.environ',WARD_MATERIAL_CHECK=''):
            self.lib.connect_material_expressions=lambda *args:False
            with self.assertRaisesRegex(RuntimeError,'Cannot connect'):self.generate()
            self.assertEqual(self.saved,[])
            self.assertFalse(self.stamp.exists())
            del self.db['/Game/Real/M_Scan0']
            self.lib.connect_material_expressions=lambda *args:True
            self.failure='/Game/Real/M_Neck1'
            with self.assertRaisesRegex(RuntimeError,'Cannot save'):self.generate()
            self.assertFalse(self.stamp.exists())
            del self.db[self.failure]
            self.failure=None
            self.lib.connect_material_property=lambda expr,pin,prop:prop!=self.ue.MaterialProperty.MP_NORMAL
            with self.assertRaisesRegex(RuntimeError,'Cannot connect'):self.generate()
            self.assertFalse(self.stamp.exists())
            self.assertNotIn('/Game/Real/M_WardFaceSeamV1_0',self.saved)
            del self.db['/Game/Real/M_WardFaceSeamV1_0']
            self.lib.connect_material_property=lambda *args:True
            self.failure='/Game/Real/M_Cornea'
            with self.assertRaisesRegex(RuntimeError,'Cannot save'):self.generate()
            self.assertFalse(self.stamp.exists())

    def test_bake_fails_on_stale_missing_and_malformed_outputs(self):
        self.script=SCRIPT.with_name('BakeFaces.py')
        path=self.root/'Saved/Expression-1.bin'
        path.parent.mkdir()
        path.write_bytes(struct.pack('<i',2))
        self.ue.WardMode=types.SimpleNamespace(bake_expressions=lambda i:False)
        with self.assertRaisesRegex(RuntimeError,'Cannot bake'):self.generate()
        self.ue.WardMode.bake_expressions=lambda i:True
        with self.assertRaisesRegex(RuntimeError,'not refreshed'):self.generate()
        path.unlink()
        with self.assertRaisesRegex(RuntimeError,'not refreshed'):self.generate()
        self.ue.WardMode.bake_expressions=lambda i:bool(path.write_bytes(b'bad'))
        with self.assertRaisesRegex(RuntimeError,'layers'):self.generate()
        path.unlink()
        self.ue.WardMode.bake_expressions=lambda i:bool(path.write_bytes(struct.pack('<i',2)))
        with self.assertRaisesRegex(RuntimeError,'layers'):self.generate()

    def test_bake_current_cast_only_and_reject_unregistered_faces(self):
        self.script=SCRIPT.with_name('BakeFaces.py')
        (self.root/'Saved').mkdir()
        head='/Game/Real/WardCast3_Head'
        self.path(head).write_bytes(b'head')
        called=[]
        def bake(style):
            called.append(style)
            layer=struct.pack('<ii3f',1,0,0.,0.,0.)
            (self.root/'Saved'/f'Expression{style}.bin').write_bytes(struct.pack('<i',2)+layer+layer)
            return True
        self.ue.WardMode=types.SimpleNamespace(bake_expressions=bake)
        with self.assertRaisesRegex(RuntimeError,'exists on disk'):self.generate()
        self.assertEqual(called,[-1])
        (self.root/'Saved/Expression-1.bin').unlink()
        called.clear()
        self.db[head]=object()
        self.generate()
        self.assertEqual(called,[-1,3])

    def test_build_checks_cached_and_new_character_assets(self):
        build=(SCRIPT.parents[1]/'Build.cmd').read_text(encoding='utf8')
        key='Tools\\Surfaces.py" --check'
        self.assertLess(build.index(key),build.index('set "WARD_MATERIAL_CHECK=1"'))
        self.assertLess(build.index('-script="%~dp0Tools\\Surfaces.py"'),build.rindex(key))
        self.assertIn('WardDNA.uasset" set "WARD_REFRESH=1"',build)
        self.assertIn('WardDNA.uasset" exit /b 1',build)

if __name__=='__main__':
    unittest.main()
