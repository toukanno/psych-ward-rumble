// UE側のコンテナとメッシュ登録だけを記録用の型で代替する。
#include "TestAnatomyShim.h"
#include "GameAnatomy.inl"
#include <cassert>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <limits>

namespace
{
int testedMeshes=0,triangleCount=0,ringChecks=0;
double separation=0,lowestDot=1,largestStep=0,napeStep=0;

void checkSurface(const Section &mesh)
{
    ++testedMeshes;
    const int n=mesh.ProcVertexBuffer.Num();
    assert(n>0 && mesh.UV.Num()==n && mesh.Normals.Num()==n && mesh.Tint.Num()==n);
    assert(mesh.ProcIndexBuffer.Num()>0 && mesh.ProcIndexBuffer.Num()%3==0);
    for(int i=0;i<n;++i)
    {
        const auto &uv=mesh.UV[i];
        assert(uv.X>0. && uv.X<1. && uv.Y>0. && uv.Y<1.);
        assert(std::isfinite(mesh.ProcVertexBuffer[i].Size()));
        assert(std::abs(mesh.Normals[i].Size()-1.)<1.e-6);
        {
            const auto &t=mesh.Tint[i];
            const float maxBlend=mesh.FrontUV.Num()?.5f:1.f;
            assert((mesh.BlendUV.Num()?t.A>=0.f && t.A<=maxBlend:t.A==1.f) && t.R>0.f && t.R<=1.f && t.G>=0.f && t.G<=1.f && t.B>=0.f && t.B<=1.f);
        }
    }
    for(int t=0;t<mesh.ProcIndexBuffer.Num();t+=3)
    {
        int a=mesh.ProcIndexBuffer[t],b=mesh.ProcIndexBuffer[t+1],c=mesh.ProcIndexBuffer[t+2];
        assert(a>=0 && a<n && b>=0 && b<n && c>=0 && c<n);
        assert(a!=b && b!=c && a!=c);
        auto cross=V::CrossProduct(mesh.ProcVertexBuffer[b]-mesh.ProcVertexBuffer[a],mesh.ProcVertexBuffer[c]-mesh.ProcVertexBuffer[a]);
        assert(cross.Size()>1.e-9);
        ++triangleCount;
    }
}

void checkRim(const Section &m,int job,int profile,int back)
{
    const double scale=WardBody::BodyScale(profile);
    const auto neck=WardBody::FitNeck(Anatomy,profile);
    const auto rim=WardBody::CollarFor(profile);
    // 頭部から見た50点の閉路。左右の端を両面で検査、実メッシュの存在は仮定しない。
    for(int i=0;i<26;++i)
    {
        const int slot=(i+25*back)%50;
        const double angle=PI*(slot/25.-.5),c=std::cos(angle),s=std::sin(angle);
        const V head=V(rim.Depth*c-6.,rim.Width*s,-neck.Pivot)*scale+V(0.,0.,neck.Height()*scale);
        const V normal=V(c,s*rim.Depth/rim.Width,0.).GetSafeNormal();
        const FVector2D texture(WardThroatU(job,s)/1254.,200.5/1254.);
        assert(texture.X*1254.>=(job==2?304.:318.) && texture.X*1254.<=370.);
        const auto color=WardCollarTint(profile,200.,s);
        separation=std::max(separation,(m.ProcVertexBuffer[i]-head).Size());
        lowestDot=std::min(lowestDot,V::DotProduct(normal,m.Normals[i]));
        assert(std::abs(m.UV[i].X-texture.X)<1.e-7 && std::abs(m.UV[i].Y-texture.Y)<1.e-7);
        assert(std::abs(m.Tint[i].R-color.R)<1.e-6 && std::abs(m.Tint[i].G-color.G)<1.e-6 &&
               std::abs(m.Tint[i].B-color.B)<1.e-6 && m.Tint[i].A==0.f);
        ++ringChecks;
    }
}

void checkRig(int id)
{
    // 頭の実データがない環境でも、左右の眼球中心、耳、後頭部に対する写像を固定する。
    const double eyes[][2]={{280,395},{272,389},{276,390},{270,391},{283,391},{280,400}};
    const auto left=WardPortrait::Rig(id,3.185,9.555,160.745);
    const auto right=WardPortrait::Rig(id,-3.185,9.555,160.745);
    assert(left.Side==0. && right.Side==0.);
    assert(std::abs(left.FrontU*1254.-.5-eyes[id][0])<=3.);
    assert(std::abs(right.FrontU*1254.-.5-eyes[id][1])<=3.);
    assert(WardPortrait::Rig(id,7.,2.,159.).Side==1.);
    assert(WardPortrait::Rig(id,0.,-7.,159.).Side==0.);
    for(int row=0;row<=270;++row)
    {
        const double z=145.+row*.1;
        for(int k=0;k<=100;++k)
        {
            const double theta=2.*PI*k/100.;
            const auto v=WardPortrait::Rig(id,7.5*std::sin(theta),2.+9.*std::cos(theta),z);
            assert(v.Side>=0. && v.Side<=1. && v.FrontU>0. && v.FrontU<.42 && v.SideU>.5 && v.SideU<1.);
            const bool bottom=id==2 || id==4 || id==5;
            assert(v.FrontV>0. && v.FrontV<1. && (v.FrontV>.5)==bottom);
            assert(v.SideV>0. && v.SideV<1. && (v.SideV>.5)==bottom);
        }
    }
}

void run(int job,int profile)
{
    const double scale=WardBody::BodyScale(profile);
    AActor owner;
    USceneComponent parent;
    FContender actor;
    actor.Job=job;
    AnatomySection(&owner,&parent,job,profile,0,200,800,V::ZeroVector,scale,&actor);
    assert(owner.Meshes.size()==2 && actor.TorsoRimMeshes.Num()==2);
    const auto nearIndices=actor.TorsoRimMeshes[0]->GetProcMeshSection(0)->ProcIndexBuffer;
    // UE5.9では遠距離用の索引だけを交換する。両面が揃う前は変更しない。
    auto *saved=actor.TorsoRimMeshes[1];
    actor.TorsoRimMeshes[1]=nullptr;
    WardUseTorsoLOD(actor,true);
    actor.TorsoRimMeshes[1]=saved;
    assert(!actor.ReducedTorso && actor.TorsoFarIndices.IsEmpty());
    for(bool far:{false,true})
    {
        WardUseTorsoLOD(actor,far);
        WardUseTorsoLOD(actor,far);
        assert(actor.ReducedTorso==far);
        for(int back=0;back<2;++back)
        {
            auto mesh=actor.TorsoRimMeshes[back];
            assert(mesh->Registered && mesh->NoCollision && mesh->Parent==&parent);
            assert(mesh->GetMaterial(0)!=nullptr && !mesh->GetProcMeshSection(1));
            auto *part=mesh->GetProcMeshSection(0);
            assert(mesh->GetMaterial(0)->Path.find("M_WardCollarV2_"+std::to_string(job)+".")!=std::string::npos);
            assert(part && part->bSectionVisible && part->BlendUV.Num()==part->UV.Num() && !part->FrontUV.Num());
            const auto &other=*actor.TorsoRimMeshes[1-back]->GetProcMeshSection(0);
            for(int row=0;row+26<=part->UV.Num();row+=26)
                for(int col:{0,25}){
                    const int a=row+col,b=row+25-col;
                    assert(std::abs(part->UV[a].X-other.UV[b].X)<1.e-7);
                    assert(std::abs(part->BlendUV[a].X-other.BlendUV[b].X)<1.e-7);
                    assert(std::abs(part->Tint[a].A-other.Tint[b].A)<1.e-6);
                    assert(V::DotProduct(part->Normals[a],other.Normals[b])>.999999);
                }
            assert(part->ProcIndexBuffer==(far?actor.TorsoFarIndices:nearIndices));
            if(far)assert(part->ProcIndexBuffer.Num()<nearIndices.Num());
            checkSurface(*part);
            checkRim(*part,job,profile,back);
        }
    }
    WardUseTorsoLOD(actor,false);
    assert(!actor.ReducedTorso);
    for(auto *mesh:actor.TorsoRimMeshes)assert(mesh->GetProcMeshSection(0)->ProcIndexBuffer==nearIndices);
    for(int section=1;section<5;section++)
    {
        bool leg=section>=3;
        AnatomySection(&owner,&parent,job,profile,section,leg?570:230,leg?1240:750,
                       V::ZeroVector,scale,&actor,V::ZeroVector,WardBody::FitLimb(Anatomy,job,section,profile).LastRow);
    }
    assert(owner.Meshes.size()==10 && actor.Sleeves.Num()==4 && actor.TrouserLegs.Num()==4);
    for(int k=2;k<10;++k)
    {
        assert(owner.Meshes[k]->GetProcMeshSection(1)==nullptr);
        const auto &part=*owner.Meshes[k]->GetProcMeshSection(0);
        checkSurface(part);
        const auto &limb=(k>=6?actor.TrouserLegs:actor.Sleeves)[(k-2)%4];
        assert(limb.Tint==part.Tint && limb.Rest==part.ProcVertexBuffer);
        if(k>=6)
        {
            double sole=1.e6;
            for(const auto &vertex:part.ProcVertexBuffer)sole=std::min(sole,vertex.Z);
            assert(std::abs(sole-(WardBody::BaseRow-WardBody::SoleRow)*scale)<1.e-7);
        }
    }
    // 頭部データが使えない場合の一体型モデル。通常の胴体と混用しない。
    AActor spare;
    FContender fallback;
    fallback.Job=job;
    AnatomySection(&spare,&parent,job,profile,0,0,800,V::ZeroVector,scale,&fallback);
    assert(spare.Meshes.size()==2 && fallback.TorsoRimMeshes.Num()==0);
    for(auto &mesh:spare.Meshes)
    {
        assert(!mesh->GetProcMeshSection(1));
        auto &all=*mesh->GetProcMeshSection(0);
        checkSurface(all);
        const auto *material=static_cast<const UMaterialInstanceDynamic*>(mesh->GetMaterial(0));
        const int scans[]={0,8,2,5,6,9};
        const char *atlas=profile==1 || profile==5?"WardWomenV1":profile==0 || profile==2?"WardMenV1":"WardMenV2";
        const auto scan="Scan"+std::to_string(scans[profile]);
        assert(material->Textures.at("WardPortraitAtlas")==std::string("/Game/Real/")+atlas+"."+atlas);
        assert(material->Textures.at("WardBackTexture")=="/Game/Real/"+scan+"."+scan);
        assert(all.BlendUV.Num()==all.ProcVertexBuffer.Num());
        assert(mesh->GetMaterial(0)->Path.find("M_WardWomenBodyV1_"+std::to_string(job)+".")!=std::string::npos);
        assert(all.FrontUV.Num()==all.ProcVertexBuffer.Num() && all.SideUV.Num()==all.ProcVertexBuffer.Num());
        assert(all.Tint[all.ProcVertexBuffer.Num()-2].B==1.f && all.Tint[all.ProcVertexBuffer.Num()-1].B==0.f);
        for(int i=0;i<all.ProcVertexBuffer.Num()-2;++i)
        {
            const double row=std::round(1231.-all.ProcVertexBuffer[i].Z/scale);
            const bool back=mesh.get()==spare.Meshes[1].get();
            const double side=std::sin(PI*((i%26)/25.-.5+int(back)));
            const auto original=WardCollarTint(profile,row,side);
            const auto t=all.Tint[i];
            if(row<=166.)assert(t.B==1.f);
            const double front=(back?-1.:1.)*std::sqrt(std::max(0.,1.-side*side));
            // 元の服に写る別人の顎の高さで本人の首を使い、襟では元の服に完全に戻る。
            const double end=job==1?222.:job==0?216.:212.;
            if(row>=186. && (front<(job==1?.16:.37) || row>=end))assert(t.B==0.f);
            if(front>.84 && row<=190.)assert(t.B==1.f);
            if(front>.84 && row>193. && row<end)assert(t.B>0.f && t.B<1.f);
            if(row>166. && i>=26)assert(t.B<=all.Tint[i-26].B+1.e-6f);
            if(row<=170.)assert(t.R==1.f);
            else if(row<198.)assert(t.R>original.R && t.R<1.f);
            else if(row<221. && front>-.32)assert(t.R>original.R && t.R<1.f);
            else if(row<=280.)assert(t.R==original.R);
            else
            {
                // UE5.9の制服の皺とボタンに元の陰影を残す。
                const double shade=WardClothing::Torso(job,back,all.UV[i].X*1254.,row,2.*(i%26)/25.-1.).Shade;
                assert(std::abs(t.R-original.R*float(1.-shade))<1.e-6);
            }
            // 表裏の同じ物理点に貼る写真が、反対パネルの主UVと一致する。
            const auto &other=*spare.Meshes[!back]->GetProcMeshSection(0);
            const int col=i%26,paired=i-col+(25-col);
            assert((all.BlendUV[i]-other.UV[paired]).Size()<1.e-10);
            assert(all.BlendUV[i].Y==all.UV[i].Y && std::abs(t.A-other.Tint[paired].A)<1.e-6);
            if(col==0 || col==25)
            {
                assert(t.A==.5f && t.G==1.f);
                assert((all.SideUV[i]-other.SideUV[paired]).Size()<1.e-9);
                assert((all.ProcVertexBuffer[i]-other.ProcVertexBuffer[paired]).Size()<1.e-8);
                assert((all.Normals[i]-other.Normals[paired]).Size()<1.e-8);
            }
            if(col==12 || col==13)assert(t.A==0.f);
            if(col>0)assert(all.UV[i].X<all.UV[i-1].X);
            if(i>=26 && row>183. && row<=198.)
                largestStep=std::max(largestStep,std::abs(all.ProcVertexBuffer[i].X-all.ProcVertexBuffer[i-26].X));
            if(back && col==12 && row>158. && row<=200.)
                napeStep=std::max(napeStep,std::abs(all.ProcVertexBuffer[i].X-all.ProcVertexBuffer[i-26].X));
        }
    }
    // 旧環境では新しい顔のUVを旧素材に混ぜない。
    AActor previous;
    MissingPortrait=true;
    AnatomySection(&previous,&parent,job,profile,0,0,800,V::ZeroVector,scale);
    MissingPortrait=false;
    assert(previous.Meshes.size()==2);
    for(auto &mesh:previous.Meshes)
    {
        assert(mesh->GetMaterial(0)->Path.find("M_Neck"+std::to_string(job)+".")!=std::string::npos);
        const auto *part=mesh->GetProcMeshSection(0);
        assert(part && !part->BlendUV.Num() && !part->FrontUV.Num());
    }
    AActor legacy;
    MissingBlendMaterial=true;
    AnatomySection(&legacy,&parent,job,profile,0,0,800,V::ZeroVector,scale);
    MissingBlendMaterial=false;
    assert(legacy.Meshes.size()==2);
    for(int i=0;i<2;++i)
    {
        const auto &mesh=legacy.Meshes[i];
        assert(mesh->GetMaterial(0)->Path.find("M_Neck"+std::to_string(job)+".")!=std::string::npos);
        auto *part=mesh->GetProcMeshSection(0);
        assert(part && !part->BlendUV.Num());
        assert(part->ProcVertexBuffer==previous.Meshes[i]->GetProcMeshSection(0)->ProcVertexBuffer);
        const auto &current=*spare.Meshes[i]->GetProcMeshSection(0);
        for(int k=0;k<part->ProcVertexBuffer.Num();++k)
            if(1231.-part->ProcVertexBuffer[k].Z/scale>200.5)assert(part->ProcVertexBuffer[k]==current.ProcVertexBuffer[k]);
    }
}
}

int main()
{
    for(int p=0;p<6;++p)checkRig(p);
    for(int j=0;j<3;++j)for(int p=0;p<6;++p)run(j,p);
    std::printf("AnatomySection: %d surfaces, %d triangles, %d seam samples, gap %.10g cm, min dot %.10g, fallback dx %.6f cm, nape %.6f cm\n",
                testedMeshes,triangleCount,ringChecks,separation,lowestDot,largestStep,napeStep);
    // まとめ髪の耳下。原画幅が急変する箇所でも投影の水平ずれは1行あたり5画素未満。
    double maxHairStep=0.;
    for(int i=55;i<99;++i)
        for(double side:{-.965,-.7,.7,.965})
        {
            const auto a=WardBackUV(1,i,side),b=WardBackUV(1,i+1,side);
            assert(b.Y>a.Y);
            maxHairStep=std::max(maxHairStep,std::abs(a.X-b.X)*1774.);
        }
    std::printf("Max bun UV delta=%.6f pixels/row\n",maxHairStep);
    assert(maxHairStep>0. && maxHairStep<5.);
    assert(largestStep>0. && largestStep<.8 && napeStep<.2);
    assert(testedMeshes==252 && ringChecks==1872 && separation<1.e-6 && lowestDot>.999999);
}
