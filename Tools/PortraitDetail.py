"""Build Ward face/eye materials from the project's existing local textures."""
import unreal as u
import os
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
prop=u.MaterialProperty
assets=u.EditorAssetLibrary
mat=None

def start(name):
    global mat
    path='/Game/Real/'+name
    if assets.does_asset_exist(path):
        if not os.getenv('WARD_REFRESH_DETAIL'):return False
        mat=u.load_asset(path)
        lib.delete_all_material_expressions(mat)
    else:
        mat=tools.create_asset(name,'/Game/Real',u.Material,u.MaterialFactoryNew())
    assert mat
    mat.set_editor_property('two_sided',True)
    return True

def node(cls,x,y):return lib.create_material_expression(mat,cls,x,y)
def link(a,b,pin):
    src,out=a if isinstance(a,tuple) else (a,'')
    if not lib.connect_material_expressions(src,out,b,pin):raise RuntimeError(str((src,out,b,pin)))
def final(a,kind):
    if not lib.connect_material_property(a,'',kind):raise RuntimeError(str(kind))
def uv(slot,scale,y):
    v=node(u.MaterialExpressionTextureCoordinate,-1780,y)
    v.set_editor_property('coordinate_index',slot)
    for field in ('u_tiling','v_tiling'):v.set_editor_property(field,scale)
    return v
def tex(name,slot,y,scale=1,normal=False):
    t=node(u.MaterialExpressionTextureSampleParameter2D if slot==1 and name.startswith('Scan') else u.MaterialExpressionTextureSample,-1470,y)
    if slot==1 and name.startswith('Scan'):t.set_editor_property('parameter_name','Uniform')
    t.texture=u.load_asset('/Game/Real/'+name)
    if not t.texture:raise RuntimeError(name)
    if normal:t.set_editor_property('sampler_type',u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(uv(slot,scale,y),t,'UVs')
    return (t,'RGB')
def scalar(value,y):
    v=node(u.MaterialExpressionConstant,-350,y)
    v.set_editor_property('r',value)
    return v
def shader(label,code,dim,x,y,**args):
    v=node(u.MaterialExpressionCustom,x,y)
    v.set_editor_property('description',label)
    v.set_editor_property('output_type',getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim)))
    inputs=[]
    for name in args:
        field=u.CustomInput()
        field.set_editor_property('input_name',name)
        inputs.append(field)
    v.set_editor_property('inputs',inputs)
    v.set_editor_property('code',code)
    for name,a in args.items():link(a,v,name)
    return v
def param(name,y):
    a=node(u.MaterialExpressionScalarParameter,-1480,y)
    a.set_editor_property('parameter_name',name)
    return a
def finish():
    lib.recompile_material(mat)
    if not assets.save_loaded_asset(mat,False):raise RuntimeError(mat.get_name())
    u.log('WARD_SURFACE '+mat.get_name())

# All masks use head-space centimetres. The rear of the head has its own
# projection, so limit cosmetics and expression lines to the forward surface.
regions="""
float x=(region.x-.5)/.055, a=abs(x), h=145+region.y/.043;
float face=smoothstep(4.,8.,depth.x);
float lip=face*(1.-smoothstep(.52,1.15,length(float2(x/2.68,(h-153.55)/1.08))));
float cheek=face*exp(-pow(abs(a-4.4)*.45,2.)-pow(abs(h-157.3)*.41,2.));
float brow=face*smoothstep(162.,164.,h)*(1.-smoothstep(165.,167.,h))*(1.-smoothstep(4.,6.,a));
float eye=face*exp(-pow(abs(a-3.15)*.68,2.)-pow(abs(h-160.65)*1.3,2.));
float corner=face*exp(-pow(abs(a-5.25)*1.25,2.)-pow(abs(h-160.35)*.92,2.));
float nose=face*(1.-smoothstep(.36,1.1,length(float2(x/2.,(h-158.9)/3.7))));
float ear=smoothstep(-2.,-.2,depth.x)*smoothstep(6.45,7.65,a)*(1.-smoothstep(2.,5.,abs(h-158.)))*(1.-smoothstep(3.75,5.55,depth.x));
float collar=smoothstep(-20.,-12.,depth.x)*(1.-smoothstep(146.,152.,h));
float skin=max(.38*collar,max(ear,face*(1.-smoothstep(165.,168.,h))*smoothstep(148.,151.,h)));
"""
for i in range(6):
    if not start('M_WardSkin'+str(i)):continue
    mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_SUBSURFACE)
    photo=tex('Scan'+str([0,8,2,5,6,9][i]),0,-700)
    collar=tex('Scan'+str(i if i<3 else 0),1,-360)
    tint=node(u.MaterialExpressionVertexColor,-1490,-60)
    region=uv(2,1,290)
    depth=uv(3,1,500)
    normal=tex('T_SkinMicroNormal',2,800,3.8,True)
    smile=param('Smile',1160)
    forehead=param('Brow',1320)
    flush=param('Flush',1480)
    albedo=shader('Skin tone and perfusion',regions+"""
float3 c=lerp(src,neck*shade,alpha);
float lum=dot(c,float3(.2126,.7152,.0722));
float tissue=skin*smoothstep(.03,.15,lum);
c+=tissue*(.205-lum)*.14;
c*=1.+cheek*(.25+heat)*float3(.12,-.036,-.054);
c*=1.+ear*float3(.038,-.018,-.028);
float3 inner=lerp(float3(.094,.017,.022),float3(.46,.41,.33),saturate(depth.y));
float occlusion=.14+.56*smoothstep(8.9,11.95,depth.x);
return lerp(max(c,.001),inner*occlusion,saturate(abs(depth.y)));
""",3,-970,-720,src=photo,neck=collar,shade=tint,alpha=(tint,'A'),region=region,depth=depth,heat=flush)
    final(albedo,prop.MP_BASE_COLOR)
    final(shader('Warm transmission',regions+"""
return base*float3(1.,.34,.21)*(.02+.19*cheek+.48*ear+.08*nose);
""",3,-510,-570,base=albedo,region=region,depth=depth),prop.MP_SUBSURFACE_COLOR)
    final(shader('Surface scattering',regions+'return .99-.10*cheek-.33*ear-.08*nose;',1,-500,-280,region=region,depth=depth),prop.MP_OPACITY)
    final(shader('Indirect fill','return base*.095;',3,-500,-50,base=albedo),prop.MP_EMISSIVE_COLOR)
    final(shader('Facial roughness',regions+"""
return clamp(.55-.12*nose-.085*brow-.07*cheek-.23*lip-.11*eye+.036*(grain.x+grain.y),.25,.62);
""",1,-580,200,region=region,depth=depth,grain=normal),prop.MP_ROUGHNESS)
    final(shader('Skin dielectric',regions+'return .31+.08*skin+.11*lip+.05*nose;',1,-550,450,region=region,depth=depth),prop.MP_SPECULAR)
    final(shader('Pores and dynamic expression lines',regions+"""
float2 slope=grain.xy*(.10+.32*skin)*(1.-.7*eye-.45*lip);
float f=(h+.053*x*x+.037*sin(x*3.1))*10.4;
float t=(h-160.45)*12.+(a-4.8)*2.3;
slope.y+=brow*raiseAmount*(.083*sin(f)+.039*sin(2.*f));
slope.y+=corner*grin*(.083*sin(t)+.028*sin(1.8*t));
return normalize(float3(slope,1.));
""",3,-640,780,region=region,depth=depth,grain=normal,grin=smile,raiseAmount=forehead),prop.MP_NORMAL)
    finish()

if start('M_WardEye'):
    iris=tex('T_Iris001_01_D',0,-410)
    sclera=tex('T_EyeSclera_D',1,10)
    coords=uv(0,1,240)
    base=shader('Limbus and sclera',"""
float r=length(st-.5)*2.;
float edge=smoothstep(.92,1.09,r);
float ring=.45+.55*smoothstep(.025,.22,abs(r-.905));
float3 white=lerp(float3(.75,.72,.68),scleraColor,.44)*float3(.56,.54,.52);
float3 brown=irisColor*float3(1.3,1.08,.88)*(.12+.88*smoothstep(.33,.44,r));
float lid=.58+.42*smoothstep(.05,.59,st.y);
return lerp(brown*ring,white,edge)*lid*lerp(1.,.69,smoothstep(1.1,2.3,r));
""",3,-740,0,st=coords,irisColor=iris,scleraColor=sclera)
    final(base,prop.MP_BASE_COLOR)
    final(scalar(.125,290),prop.MP_ROUGHNESS)
    final(scalar(.54,450),prop.MP_SPECULAR)
    reflection=node(u.MaterialExpressionReflectionVectorWS,-1110,790)
    final(shader('Overhead strip reflection',"""
float3 R=normalize(ray);
float2 d=float2((R.z-.69)*15., (R.x+.63*R.y)*3.1);
float card=(1.-smoothstep(.54,1.,abs(d.x)))*(1.-smoothstep(.55,1.,abs(d.y)));
return base*.095+card*float3(.38,.42,.49);
""",3,-610,770,ray=reflection,base=base),prop.MP_EMISSIVE_COLOR)
    finish()
