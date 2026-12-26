"""リポジトリの9枚の実素材と、模擬UE APIでのGroom生成を検査する。"""
import runpy
import sys
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import unittest
from RenderingAudit import ROOT, SCANS, inspect, rgba_bytes, settings, rendering_target


class Rendering(unittest.TestCase):
    def test_target_and_actual_scan_dimensions(self):
        if any(not (ROOT/'Art'/f'Scan{i}.png').is_file() for i in SCANS):
            self.skipTest('Original scans unavailable')
        report=inspect()
        self.assertTrue(report['dx11SM5'] and report['blurDefaultOff'] and report['exposureDefaultOff'])
        self.assertEqual(report['naniteAssessment'],'excluded-by-current-target')
        self.assertEqual(len(report['scans']),9)
        self.assertTrue(report['importNeverStream'])
        self.assertIsNone(report['measuredVRAM'])
        target=report['meshTarget']
        self.assertIn('Source/Ward/Bays.inl',target['scannedSources'])
        self.assertIn('Source/Ward/WardSecondary.inl',target['scannedSources'])
        self.assertGreaterEqual(target['allocationSites']['UProceduralMeshComponent'],4)
        self.assertGreater(report['totals']['fullMipRGBA8'],report['totals']['baseRGBA8'])
        self.assertEqual(rgba_bytes(5,3),4*(15+2+1))
        self.assertEqual(rgba_bytes(1,4),4*(4+2+1))

    def test_graphics_target_inventory(self):
        win=settings(ROOT/'Config/DefaultEngine.ini')['/Script/WindowsTargetPlatform.WindowsTargetSettings']
        mode=(ROOT/'Source/Ward/WardMode.cpp').read_text(encoding='utf8')
        data=rendering_target(win,mode)
        self.assertEqual(data['assessment'],'excluded-by-current-target')
        self.assertFalse(data['runtimeCapabilityVerified'])
        self.assertFalse(data['meshConversionPerformed'])
        self.assertEqual(data['basicShapeReferences'],[f'/Engine/BasicShapes/{x}.{x}'
                         for x in ('Cube','Cylinder','Sphere')])
        sites=data['allocationSites']
        self.assertGreaterEqual(sites['UProceduralMeshComponent'],2)
        self.assertGreaterEqual(sites['UInstancedStaticMeshComponent'],4)
        self.assertGreaterEqual(sites['UStaticMeshComponent'],1)
        # 追加だけでなく配列の直接代入や別APIがあってもDX11専用と判定しない。
        for key in ('D3D12TargetedShaderFormats','+D3D12TargetedShaderFormats',
                    '.D3D12TargetedShaderFormats','+VulkanTargetedShaderFormats','+TargetedRHIs'):
            conflicted=rendering_target({**win,key:['test']},mode)
            self.assertFalse(conflicted['dx11SM5'])
            self.assertEqual(conflicted['assessment'],'review-target')

    def setUp(self):
        self.built=[]
        self.assets={'/Game/Real/MisakiBob':object()}
        self.fail_at=-1
        def create(name,folder,*args):
            mat=SimpleNamespace(nodes=[],set_editor_property=lambda *args:None)
            self.assets[folder+'/'+name]=mat
            return mat
        def expression(mat,*args):
            node=SimpleNamespace()
            node.set_editor_property=lambda k,v:setattr(node,k,v)
            mat.nodes.append(node)
            return node
        def build(style,mat):
            if style==self.fail_at:return False
            self.assets['/Game/Real/WardGroomV2_'+str(style)]=object()
            self.built.append((style,mat.nodes[1].r))
            return True
        self.api=SimpleNamespace(
            EditorAssetLibrary=SimpleNamespace(does_asset_exist=self.assets.__contains__,save_loaded_asset=lambda _:True),
            MaterialEditingLibrary=SimpleNamespace(set_base_material_usage=lambda *args:None,
                 create_material_expression=expression,get_num_material_expressions=lambda m:len(m.nodes),
                 connect_material_property=lambda *args:True,recompile_material=lambda _:None),
            AssetToolsHelpers=SimpleNamespace(get_asset_tools=lambda:SimpleNamespace(create_asset=create)),
            Material=object,MaterialFactoryNew=object,MaterialShadingModel=SimpleNamespace(MSM_HAIR=1),
            MaterialUsage=SimpleNamespace(MATUSAGE_HAIR_STRANDS=1),MaterialExpressionConstant3Vector=object,
            MaterialExpressionConstant=object,LinearColor=lambda *a:a,WardMode=SimpleNamespace(build_ward_groom=build),
            MaterialProperty=SimpleNamespace(MP_BASE_COLOR=1,MP_ROUGHNESS=2),load_asset=self.assets.get)

    def generate(self):
        with patch.dict(sys.modules,{'unreal':self.api}):
            runpy.run_path(str(ROOT/'Tools/Groom.py'))

    def test_groom_cache_and_legacy(self):
        old=self.assets['/Game/Real/MisakiBob']
        self.generate()
        self.generate()
        self.assertEqual([i for i,r in self.built],list(range(7)))
        self.assertTrue(all(.40<=r<=.55 for i,r in self.built))
        self.assertIs(self.assets['/Game/Real/MisakiBob'],old)
        del self.assets['/Game/Real/WardGroomV2_3']
        self.generate()
        self.assertEqual([i for i,r in self.built],list(range(7))+[3])

    def test_failure_does_not_claim_groom(self):
        self.fail_at=2
        with self.assertRaisesRegex(RuntimeError,'fitted roots'):
            self.generate()
        self.assertNotIn('/Game/Real/WardGroomV2_2',self.assets)
        self.fail_at=-1
        self.generate()
        self.assertEqual([i for i,r in self.built],list(range(7)))


if __name__=='__main__':
    unittest.main()
