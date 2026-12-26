"""UE の素材保存処理を一時ディレクトリと偽のエディタ API で検査する。"""
from pathlib import Path
import runpy
import shutil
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

if __name__=='__main__':
    unittest.main()
