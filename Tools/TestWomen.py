"""予備モデル専用マテリアルの依存素材・配線・保存を模擬UEで検査する。"""
from pathlib import Path
import runpy
import sys
import tempfile
from types import SimpleNamespace as NS
import unittest
from unittest.mock import patch


FOLDER='/Game/Real/'
BODIES=[FOLDER+f'M_WardWomenBodyV1_{i}' for i in range(3)]


class Material:
    def __init__(self,path):
        self.path=path
        self.nodes=0
        self.properties={}

    def get_path_name(self):
        return self.path+'.'+self.path.split('/')[-1]

    def set_editor_property(self,key,value):
        self.properties[key]=value

    def get_editor_property(self,key):
        return self.properties[key]


class Texture(Material):
    pass


class Women(unittest.TestCase):
    def path(self,path):
        return self.root/'Content/Real'/(path.split('/')[-1]+'.uasset')

    def generate(self):
        with patch.dict(sys.modules,{'unreal':self.ue}):
            runpy.run_path(str(self.script))

    def expression(self,mat,kind,x,y):
        mat.nodes+=1
        return Material(kind)

    def create_asset(self,name,folder,*args):
        key=folder+'/'+name
        self.assertNotIn(key,self.db)
        self.db[key]=Material(key)
        return self.db[key]

    def does_asset_exist(self,key):
        return key in self.db

    def save_loaded_asset(self,mat,dirty_only):
        self.assertFalse(dirty_only)
        self.assertIn(mat.path,BODIES)
        if self.failure==mat.path:return False
        self.saved.append(mat.path)
        return True

    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        (self.root/'Content/Real').mkdir(parents=True)
        self.script=Path(__file__).with_name('Women.py')
        self.failure=None
        self.saved=[]
        self.db={FOLDER+name:Texture(FOLDER+name) for name in
                 ('Scan0','Scan1','Scan2','Scan5','Scan6','Scan8','Scan9','WardMenV1','WardMenV2','WardWomenV1')}
        for i in range(6):
            key=FOLDER+f'M_WardFaceSeamV4_{i}'
            self.db[key]=Material(key)
        self.lib=NS(recompile_material=lambda mat:None,get_num_material_expressions=lambda mat:mat.nodes)
        self.ue=NS(Paths=NS(convert_relative_path_to_full=str,project_dir=lambda:str(self.root)),
            MaterialEditingLibrary=self.lib,AssetToolsHelpers=NS(get_asset_tools=lambda:self),
            EditorAssetLibrary=self,Material=Material,Texture2D=Texture,MaterialFactoryNew=object,
            load_asset=self.db.get,BlendMode=NS(BLEND_OPAQUE=0),
            MaterialProperty=NS(MP_BASE_COLOR=1,MP_EMISSIVE_COLOR=2,MP_ROUGHNESS=3))
        for kind in ('Constant','Multiply','TextureCoordinate','TextureSampleParameter2D','TextureSample',
                     'VertexColor','LinearInterpolate','ComponentMask','Subtract','Saturate'):
            setattr(self.ue,'MaterialExpression'+kind,kind)
        self.outputs={}
        self.links={}
        def node(mat,kind,x,y):
            result=self.expression(mat,kind,x,y)
            result.owner=mat.path
            return result
        def wire(src,pin,dest,slot):
            self.assertEqual(src.owner,dest.owner)
            self.links[dest,slot]=(src,pin)
            return True
        def output(src,pin,prop):
            self.assertEqual(pin,'')
            self.outputs[src.owner,prop]=src
            return True
        self.lib.create_material_expression=node
        self.lib.connect_material_expressions=wire
        self.lib.connect_material_property=output

    def input_node(self,dest,slot,kind,pin=''):
        src,out=self.links[dest,slot]
        self.assertEqual((src.path,out),(kind,pin))
        return src

    def sample(self,dest,slot,index,texture,parameter=None):
        kind='TextureSampleParameter2D' if parameter else 'TextureSample'
        src=self.input_node(dest,slot,kind,'RGB')
        self.assertEqual(src.properties.get('parameter_name'),parameter)
        self.assertIs(src.texture,self.db[FOLDER+texture])
        coord=self.input_node(src,'UVs','TextureCoordinate')
        self.assertEqual(coord.properties['coordinate_index'],index)
        return coord

    def test_only_missing_bodies_and_all_uv_routes(self):
        original=self.db.copy()
        self.generate()
        self.assertEqual(self.saved,BODIES)
        self.assertEqual(set(self.db)-set(original),set(BODIES))
        mp=self.ue.MaterialProperty
        for i,path in enumerate(BODIES):
            self.assertEqual(self.db[path].nodes,21)
            self.assertEqual(self.db[path].properties,{'two_sided':True,'blend_mode':0})
            base=self.outputs[path,mp.MP_BASE_COLOR]
            self.assertEqual(base.path,'LinearInterpolate')
            emit=self.outputs[path,mp.MP_EMISSIVE_COLOR]
            self.assertEqual(self.links[emit,'A'],(base,''))
            self.assertEqual(emit.properties['const_b'],.17)
            self.assertEqual(self.outputs[path,mp.MP_ROUGHNESS].properties['r'],.74)
            vertex=self.input_node(base,'Alpha','VertexColor','B')
            gain=self.input_node(base,'A','Multiply')
            self.assertEqual(self.links[gain,'B'],(vertex,'R'))
            uniform=self.input_node(gain,'A','LinearInterpolate')
            self.assertEqual(self.links[uniform,'Alpha'],(vertex,'A'))
            self.sample(uniform,'A',0,f'Scan{i}')
            self.sample(uniform,'B',1,f'Scan{i}')
            head=self.input_node(base,'B','LinearInterpolate')
            self.assertEqual(self.links[head,'Alpha'],(vertex,'G'))
            front,side=2,3
            axis=self.input_node(head,'A','LinearInterpolate')
            uv=self.sample(axis,'A',front,'WardWomenV1','WardPortraitAtlas')
            rear=self.input_node(axis,'Alpha','Saturate')
            scale=self.input_node(rear,'','Multiply')
            offset=self.input_node(scale,'A','Subtract')
            x=self.input_node(offset,'A','ComponentMask')
            self.assertEqual(x.properties,dict(r=True,g=False,b=False,a=False))
            self.assertEqual(self.links[x,''],(uv,''))
            self.assertNotIn((scale,'B'),self.links)
            self.assertNotIn((offset,'B'),self.links)
            bias,k=offset.properties['const_b'],scale.properties['const_b']
            self.assertEqual((bias,k),(.42,10.))
            for u,expected in ((0.,0.),(.40,0.),(.42,0.),(.47,.5),(.52,1.),(.55,1.),(1.,1.)):
                self.assertAlmostEqual(max(0.,min(1.,(u-bias)*k)),expected)
            self.assertIs(self.sample(axis,'B',front,'Scan0','WardBackTexture'),uv)
            self.sample(head,'B',side,'WardWomenV1','WardPortraitAtlas')

        self.saved.clear()
        self.generate()
        self.assertEqual(self.saved,[])
        del self.db[BODIES[1]]
        self.generate()
        self.assertEqual(self.saved,[BODIES[1]])
        for key,item in original.items():
            self.assertIs(self.db[key],item)
            self.assertEqual((item.nodes,item.properties),(0,{}))

    def test_missing_or_redirected_texture_stops_before_saving(self):
        for name in ('Scan8','WardMenV2','WardWomenV1'):
            key=FOLDER+name
            original=self.db.pop(key)
            with self.assertRaisesRegex(RuntimeError,name):self.generate()
            self.db[key]=self.db[FOLDER+'Scan0']
            with self.assertRaisesRegex(RuntimeError,name):self.generate()
            self.db[key]=original
        self.assertEqual(self.saved,[])

    def test_unregistered_or_incomplete_existing_asset_is_not_overwritten(self):
        bad=BODIES[-1]
        self.path(bad).write_bytes(b'original')
        with self.assertRaisesRegex(RuntimeError,'unregistered'):self.generate()
        self.assertEqual(self.path(bad).read_bytes(),b'original')
        self.db[bad]=Material(bad)
        with self.assertRaisesRegex(RuntimeError,'Incomplete'):self.generate()
        self.assertEqual(self.saved,[])

    def test_link_and_save_failures(self):
        with patch.object(self.lib,'connect_material_expressions',return_value=False):
            with self.assertRaisesRegex(RuntimeError,'Cannot connect'):self.generate()
        del self.db[BODIES[0]]
        self.failure=BODIES[0]
        with self.assertRaisesRegex(RuntimeError,'Cannot save'):self.generate()
        self.assertEqual(self.saved,[])


if __name__=='__main__':
    unittest.main()
