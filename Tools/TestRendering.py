"""元画像・Groom生成と、照明・演出設定の実式を検査する。UE描画は別途確認。"""
import re
import runpy
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import unittest
from RenderingAudit import ROOT, SCANS, inspect, rgba_bytes, settings, rendering_target


def section(code,start,end):
    i=code.index(start)
    return code[i:code.index(end,i)]


class Lighting(unittest.TestCase):
    mode=(ROOT/'Source/Ward/WardMode.cpp').read_text(encoding='utf8')
    options=(ROOT/'Source/Ward/Options.inl').read_text(encoding='utf8')

    def test_shadow_inputs_and_rim_material(self):
        # 143/144。顔の法線合成と輪郭での法線強度・材質設定まで。接触影の画質は未判定。
        post=settings(ROOT/'Config/DefaultEngine.ini')['/Script/Engine.RendererSettings']
        self.assertEqual(post['r.DefaultFeature.AmbientOcclusion'],['True'])
        self.assertEqual(post['r.DefaultFeature.Bloom'],['True'])
        self.assertIn('FMath::Lerp(F.Normal[K], N, .8 * (1. - F.NeckAnchor[K])).GetSafeNormal()',self.mode)
        self.assertIn('F.NeckAnchor.Add(Locked ? 1.f',self.mode)
        self.assertIn('Undo.RotateVector(F.Normal[N])',self.mode)
        self.assertIn('L->SetCastShadows(Shadow)',self.mode)
        self.assertIn('WardLights.Add({L, Pig(C), Strength})',self.mode)
        self.assertIn('WardCollarTint(ID, 200., S)',self.mode)
        self.assertIn('WardCollarTint(Portrait, Y, S)',self.mode)
        material=(ROOT/'Tools/Portrait.py').read_text(encoding='utf8')
        for link in ("connect(vertex,'A',inv,'Input')","connect(inv,'',strength,'A')",
                     "strength.set_editor_property('const_b',.32)","connect(strength,'',soft,'Alpha')",
                     "output(soft,'',u.MaterialProperty.MP_NORMAL)",'(.49,.74,u.MaterialProperty.MP_ROUGHNESS',
                     '(.31,.50,u.MaterialProperty.MP_SPECULAR'):
            self.assertIn(link,material)

    def test_quality_groups_and_reduced_effects(self):
        # 173/176/180/193。全品質グループの設定先とQAの例外、HUD側の軽減条件。
        self.assertEqual(set(re.findall(r'TEXT\("sg\.(\w+)"\)',self.options)),
                         {'ShadowQuality','PostProcessQuality','EffectsQuality','TextureQuality','AntiAliasingQuality'})
        self.assertIn('BenchQuality>=0 && BenchQuality<=2',self.options)
        quality=section(self.options,'if (!Test || FixedQuality)','void AWardHUD::Settings')
        self.assertIn('ApplyDetailQuality();',quality)
        self.assertIn('CVar->Set(Options[15], ECVF_SetByGameSetting)',quality)
        for key in ('VignetteIntensity','BloomIntensity'):
            self.assertIn(f'Post.bOverride_{key} = true;',self.mode)
        for gate in ('HitClock > 0 && Mode == 1 && !Options[16]',
                     'Mode == 1 && Flash > 0 && !CallState && !Options[16]',
                     '!Test && !Options[16] && TransitionFade > 0'):
            self.assertIn('if ('+gate+')',self.mode)

    @unittest.skipUnless(shutil.which('c++'),'C++ compiler unavailable')
    def test_native_light_presets_and_reduction(self):
        # C++本体から演算式を抽出。UEのライト・表示切替・カメラ設定先のみ記録用に置き換える。
        source=r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <vector>
#include "WardBodyData.h"
struct FLinearColor {
    double r,g,b,a;
    FLinearColor(double x=0,double y=0,double z=0,double w=1):r(x),g(y),b(z),a(w){}
};
namespace FMath {
    double SmoothStep(double a,double b,double x){return WardBody::Smooth(a,b,x);}
    double Sin(double x){return std::sin(x);}
    double Abs(double x){return std::abs(x);}
    double Max(double a,double b){return std::max(a,b);}
    FLinearColor Lerp(FLinearColor a,FLinearColor b,double t){
        return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t};
    }
}
struct Component {
    bool visible=false,shadow=false;
    double intensity=0,cull=0;
    FLinearColor color;
    void SetVisibility(bool v){visible=v;}
    void SetIntensity(double v){intensity=v;}
    void SetLightColor(FLinearColor c){color=c;}
    void SetCastShadow(bool v){shadow=v;}
    void SetCullDistance(double v){cull=v;}
    Component* Get(){return this;}
} lamp,day,dust,rain,torch;
struct Light {Component *ComponentRef; FLinearColor Color; float Intensity;};
struct Lights:std::vector<Light>{bool IsValidIndex(int n){return n>=0 && n<int(size());}};
Lights WardLights;
Component *DayRays[]={&day},*DustMesh=&dust,*RainMesh=&rain,*Torch=&torch;
struct Weak {Component *ref; Component* Get(){return ref;}};
Component decor;
Weak DistantDecor[]={{&decor}};
int DriftLight=0,Mode=1,Options[21]={};
bool ShoulderView=true;
double Time;
bool near(double a,double b){return std::abs(a-b)<1.e-5;}
"""
        source+=section(self.options,'constexpr int OptionMax','static float WardVolume')
        source+=section(self.mode,'FLinearColor WardCollarTint','void AnatomySection')
        controls=section(self.mode,'void AWardHUD::ApplyDetailQuality','if (Time - LastAtmosphereUpdate')
        controls+=section(self.mode,'if (Cinematic && WardLights.IsValidIndex','void AWardHUD::Build()')
        source+=controls.replace('AWardHUD::','').replace('Light.Component->','Light.ComponentRef->')
        source+=r"""
void checkLights(){
    struct V {double x,y,z;};
    constexpr int Ink=0,Snow=1;
    auto B=[](V,V,int,int=0,int=0){};
    int count=0,shadows=0;
    auto Light=[&](V pos,int color,float power,float radius,bool shadow){
        assert(pos.x==(count/3-1)*606 && pos.y==(count%3-1)*808 && pos.z==408);
        assert(color==(pos.y<0 ? 0xffebd7 : pos.y>0 ? 0xc9eeff : 0xf2faff));
        assert(power==7200 && radius==1040 && shadow==(pos.x==0 || pos.y==0));
        ++count;
        shadows+=shadow;
    };
"""
        source+=section(self.mode,'for (int X = -1; X <= 1; X++)','DustMesh = NewObject')
        source+=r"""
    assert(count==9 && shadows==5);
}
int main(){
    checkLights();
    assert(WardDefaults[15]==2 && WardDefaults[16]==0 && WardDefaults[17]==0);
    assert(OptionMax[0]==4 && OptionMax[15]==2 && OptionMax[16]==1 && OptionMax[17]==3);
    WardLights.push_back({&lamp,{.5,.5,.5},7200});
    const double gain[]={1.,1.20,.55,.27};
    const FLinearColor colors[]={{.5,.5,.5},{.6292,.6496,.67},{.775,.456,.39},{.5544,.58,.6344}};
    for(int p=0;p<6;p++)for(int i=-25;i<=25;i++){
        double s=std::sin(i*3.141592653589793/50.);
        auto ring=WardCollarTint(p,200,s),mirror=WardCollarTint(p,200,-s);
        assert(near(ring.r,mirror.r) && near(ring.g,mirror.g) && near(ring.b,mirror.b));
        assert(ring.g>.4 && ring.g<ring.b && ring.b<ring.r && ring.r<1. && ring.a==1.);
        assert(ring.r<WardCollarTint(p,232,s).r && WardCollarTint(p,290,s).r==1.);
    }
    for(int q=0;q<=2;q++)for(int light=0;light<=3;light++)for(int reduce=0;reduce<=1;reduce++)
    for(int film=0;film<=1;film++)for(int wet=0;wet<=1;wet++){
        Options[15]=q;Options[16]=reduce;Options[17]=light;Options[19]=film;Options[20]=wet;
        ApplyLighting();ApplyDetailQuality();
        assert(day.visible==(light==1) && near(lamp.intensity/7200.,gain[light]));
        assert(near(lamp.color.r,colors[light].r) && near(lamp.color.g,colors[light].g)
               && near(lamp.color.b,colors[light].b));
        assert(decor.shadow==(q>0) && decor.cull==(q?0:2350));
        struct {double BloomIntensity,VignetteIntensity,FilmGrainIntensity;} Post;
"""
        source+=section(self.options,'Post.BloomIntensity=','Post.bOverride_ColorSaturation')
        source+=section(self.options,'Post.FilmGrainIntensity=',';')+';'
        source+=r"""
        assert(near(Post.BloomIntensity,reduce?.08:.26));
        assert(near(Post.VignetteIntensity,reduce?.10:.27));
        assert(near(Post.FilmGrainIntensity,film && !reduce?.025:0.));
        for(int frame=0;frame<=100;frame++){
            Time=frame*.1;
            UpdateAtmosphere();
            assert(dust.visible==bool(film && !reduce && q) && rain.visible==bool(wet && !reduce));
            const double factor=lamp.intensity/(7200*gain[light]);
            assert(near(factor,film && !reduce?.97+.03*std::sin(Time*.71):1.));
        }
        for(int level=0;level<=4;level++)for(int J:{0,1}){
            Options[0]=level;
            Time=3.141592653589793/126.;
            double Shake,ShakeLevel;
"""
        source+=section(self.mode,'Shake = J ?', ';')+';'
        source+=section(self.options,'ShakeLevel=',';')+';'
        source+='double offset='+section(self.mode,'Shake * 55','}')+';'
        source+=r"""
            assert(near(offset,reduce?0.:(J?.08:.19)*55*level/4.));
        }
    }
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe=Path(tmp)/'lighting.exe'
            subprocess.run([shutil.which('c++'),'-std=c++17','-Wall','-Wextra','-Werror',
                            '-I',str(ROOT/'Source/Ward'),'-x','c++','-','-o',str(exe)],
                           input=source,text=True,encoding='utf8',check=True)
            subprocess.run([str(exe)],cwd=tmp,check=True)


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
