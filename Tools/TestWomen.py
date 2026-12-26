"""顔画像の取込、頂点カラー・UV配線、再実行時の保護を模擬UEで検査する。"""
from pathlib import Path
import hashlib
import json
import shutil
import struct
import unittest

import TestMaterials as mocks


NAMES=('WardWomenV1','WardMenV1','WardMenV2')
FOLDER='/Game/Real/'
BODY='M_WardWomenBodyV1_'
FACE='M_WardWomenFaceV1'


def header(w,h,mode=2):
    # エディタの代わりにPNGヘッダのみを読み、取込寸法を再現する。
    return b'\x89PNG\r\n\x1a\n'+struct.pack('>I4sIIBB',13,b'IHDR',w,h,8,mode)


class Women(unittest.TestCase):
    def setUp(self):
        f=self.f=mocks.MaterialTests()
        self.addCleanup(f.doCleanups)
        f.setUp()
        f.character_setup()
        f.script=f.script.with_name('Women.py')
        shutil.copyfile(Path(__file__).with_name('Women.py'),f.script)
        f.stamp=f.root/'Saved/WardGenerated/Women-v1.json'
        for name,side in zip(NAMES,(1254,1024,1536)):
            self.source(name).write_bytes(header(side,side))
        self.imports=[]
        f.import_asset_tasks=self.import_tasks
        f.ue.MaterialExpressionComponentMask='ComponentMask'
        f.ue.MaterialExpressionSubtract='Subtract'
        f.ue.MaterialExpressionSaturate='Saturate'
        f.ue.BlendMode.BLEND_OPAQUE=0
        self.outputs={}
        self.links={}
        def node(mat,kind,x,y):
            result=f.expression(mat,kind,x,y)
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
        f.lib.create_material_expression=node
        f.lib.connect_material_expressions=wire
        f.lib.connect_material_property=output

    def source(self,name):
        return self.f.root/'Art'/f'{name}.png'

    def import_tasks(self,tasks):
        task,=tasks
        png=Path(task.filename)
        self.assertIn(png.stem,NAMES)
        self.assertEqual(png,self.source(png.stem))
        self.assertTrue(task.automated)
        self.assertFalse(task.replace_existing or task.save)
        key=task.destination_path+'/'+png.stem
        self.assertEqual(key,FOLDER+png.stem)
        self.assertNotIn(key,self.f.db)
        self.imports.append(png.stem)
        self.f.db[key]=mocks.Texture(key,struct.unpack_from('>II',png.read_bytes(),16))
        self.f.db[key].properties.clear()

    def input_node(self,dest,slot,kind,pin=''):
        src,out=self.links[dest,slot]
        self.assertEqual((src.path,out),(kind,pin))
        return src

    def sample(self,dest,slot,index,texture,parameter=None):
        kind='TextureSampleParameter2D' if parameter else 'TextureSample'
        src=self.input_node(dest,slot,kind,'RGB')
        self.assertEqual(src.properties.get('parameter_name'),parameter)
        self.assertIs(src.texture,self.f.db[FOLDER+texture])
        coord=self.input_node(src,'UVs','TextureCoordinate')
        self.assertEqual(coord.properties['coordinate_index'],index)
        return coord

    def test_all_graph_routes_and_cache(self):
        f=self.f
        self.assertEqual(f.check(),1)
        f.generate()
        self.assertEqual(self.imports,list(NAMES))
        self.assertEqual(f.saved,[FOLDER+n for n in (*NAMES,BODY+'0',BODY+'1',BODY+'2',FACE)])
        for name in NAMES:
            self.assertEqual(f.db[FOLDER+name].properties,{'never_stream':True,'compression_settings':'editor-icon'})
        mp=f.ue.MaterialProperty
        for i,name in enumerate((BODY+'0',BODY+'1',BODY+'2',FACE)):
            path=FOLDER+name
            self.assertEqual(f.db[path].nodes,17 if name==FACE else 21)
            self.assertEqual(f.db[path].properties,{'two_sided':True,'blend_mode':0})
            base=self.outputs[path,mp.MP_BASE_COLOR]
            self.assertEqual(base.path,'LinearInterpolate')
            emit=self.outputs[path,mp.MP_EMISSIVE_COLOR]
            self.assertEqual(self.links[emit,'A'],(base,''))
            self.assertEqual(emit.properties['const_b'],.17)
            self.assertEqual(self.outputs[path,mp.MP_ROUGHNESS].properties['r'],.74)
            if name==FACE:
                vertex=self.input_node(base,'Alpha','VertexColor','A')
                collar=self.input_node(base,'B','Multiply')
                self.assertEqual(self.links[collar,'B'],(vertex,''))
                self.sample(collar,'A',1,'Scan0','WardCollarTexture')
                head=self.input_node(base,'A','LinearInterpolate')
                mask=self.input_node(head,'Alpha','ComponentMask')
                self.assertEqual(mask.properties,dict(r=True,g=False,b=False,a=False))
                weights=self.input_node(mask,'','TextureCoordinate')
                self.assertEqual(weights.properties['coordinate_index'],3)
                front,side=0,2
            else:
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
            uv=self.sample(axis,'A',front,NAMES[0],'WardPortraitAtlas')
            if name==FACE:
                rear=self.input_node(axis,'Alpha','ComponentMask')
                self.assertEqual(rear.properties,dict(r=False,g=True,b=False,a=False))
                self.assertEqual(self.links[rear,''],(weights,''))
            else:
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
            self.sample(head,'B',side,NAMES[0],'WardPortraitAtlas')
        self.assertEqual(f.check(),0)
        self.imports.clear()
        f.saved.clear()
        f.generate()
        self.assertEqual((self.imports,f.saved,f.ue.tools_run),([],[],[]))
        self.assertEqual(f.check(),0)

    def test_source_change_requires_matching_reimport(self):
        f=self.f
        f.generate()
        f.saved.clear()
        source=self.source(NAMES[1])
        source.write_bytes(source.read_bytes()+b'changed')
        self.assertEqual(f.check(),1)
        with self.assertRaisesRegex(RuntimeError,'Cannot verify'):f.generate()
        self.assertFalse(f.stamp.exists())
        f.get_tag_values=lambda path:{'SourceFile':json.dumps([{'FileHash':'1'*32}])}
        with self.assertRaisesRegex(RuntimeError,'Stale texture'):f.generate()
        f.get_tag_values=lambda path:{'SourceFile':json.dumps([{'FileHash':hashlib.md5(
            self.source(Path(path).name).read_bytes(),usedforsecurity=False).hexdigest()}])}
        f.generate()
        self.assertEqual(f.check(),0)
        self.assertEqual(f.saved,[])

    def test_corrupt_headers_and_unregistered_assets(self):
        f=self.f
        missing=self.source(NAMES[2])
        original=missing.read_bytes()
        missing.unlink()
        with self.assertRaises(FileNotFoundError):f.generate()
        missing.write_bytes(original)
        for name,bad in [(NAMES[0],header(1024,1024)),(NAMES[1],header(1024,1023)),
                         (NAMES[2],header(800,800)),(NAMES[2],header(2048,2048,6))]:
            path=self.source(name)
            original=path.read_bytes()
            path.write_bytes(bad)
            with self.assertRaisesRegex(ValueError,'RGB'):f.generate()
            path.write_bytes(original)
            self.assertFalse(f.stamp.exists())
        for name in (NAMES[2],BODY+'1'):
            package=f.path(FOLDER+name)
            package.write_bytes(b'original')
            with self.assertRaisesRegex(RuntimeError,'unregistered'):f.generate()
            self.assertEqual(package.read_bytes(),b'original')
            package.unlink()
        self.assertEqual((self.imports,f.saved),([],[]))
        f.generate()
        self.assertEqual(self.imports,list(NAMES))

    def test_incomplete_graph_and_redirector(self):
        f=self.f
        f.generate()
        f.saved.clear()
        mat=f.db[FOLDER+FACE]
        mat.nodes-=1
        with self.assertRaisesRegex(RuntimeError,'Incomplete'):f.generate()
        self.assertEqual(f.check(),1)
        f.db[FOLDER+FACE]=f.db[FOLDER+BODY+'1']
        with self.assertRaisesRegex(RuntimeError,'redirected'):f.generate()
        self.assertEqual(f.saved,[])

    def test_save_failure_and_import_retry(self):
        f=self.f
        f.failure=FOLDER+FACE
        with self.assertRaisesRegex(RuntimeError,'Cannot save'):f.generate()
        self.assertFalse(f.stamp.exists())
        del f.db[f.failure]
        f.failure=None
        f.generate()
        self.assertEqual(self.imports,list(NAMES))
        self.assertEqual(f.check(),0)
        for path in (f.script,f.path(FOLDER+FACE),f.path(FOLDER+'Scan2'),f.path(FOLDER+NAMES[0])):
            original=path.read_bytes()
            path.write_bytes(original+b'new')
            self.assertEqual(f.check(),1)
            path.write_bytes(original)

    def test_build_sequence(self):
        build=(Path(__file__).resolve().parents[1]/'Build.cmd').read_text(encoding='utf8')
        check='Tools\\Women.py" --check'
        run='-script="%~dp0Tools\\Women.py"'
        self.assertLess(build.index(check),build.index(run))
        self.assertLess(build.index(run),build.rindex(check))
        self.assertIn('if errorlevel 1 exit /b 1',build[build.rindex(check):].split(')',1)[0])


if __name__=='__main__':
    unittest.main()
