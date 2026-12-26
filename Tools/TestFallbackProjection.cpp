// 製品の一体型メッシュをそのまま使い、三角形内部の写真座標とブレンド比を検査する。
#include "TestAnatomyShim.h"
#include "GameAnatomy.inl"
#include <fstream>
#include <set>
#include <vector>

namespace
{
constexpr int Size=1254,Tile=Size/2;
constexpr int Sheet[]={0,1,0,2,2,1},Bottom[]={0,0,1,0,1,1};
constexpr const char *Names[]={"WardMenV1","WardWomenV1","WardMenV2"};
constexpr const char *RearNames[]={"Scan0","Scan8","Scan2","Scan5","Scan6","Scan9"};
struct Photo
{
    int width=Size,height=Size;
    std::vector<unsigned char> background;
    void loadRear(std::ifstream &stream,int portrait)
    {
        if(portrait!=0 && portrait!=2){width=1774;height=887;}
        std::vector<unsigned char> pixels(width*height*3);
        stream.read(reinterpret_cast<char*>(pixels.data()),pixels.size());
        assert(stream);
        // ScanAudit.magenta と同じしきい値でマゼンタ背景を除外する。
        background.resize(width*height);
        int count=0;
        for(int i=0;i<width*height;++i)
        {
            const int rb=std::min(pixels[i*3],pixels[i*3+2]);
            background[i]=rb>165 && rb-pixels[i*3+1]>=80;
            count+=background[i];
        }
        std::printf("%s magenta: %d / %d texels\n",RearNames[portrait],count,width*height);
        assert(count>width*height/8 && count<width*height*3/4);
    }
    void load(std::ifstream &stream,int sheet)
    {
        std::vector<unsigned char> pixels(Size*Size*3);
        stream.read(reinterpret_cast<char*>(pixels.data()),pixels.size());
        assert(stream);
        // 原画の余白の実測中央値。輪郭内の瞳や服を背景と取り違えないよう、
        // この色域に入り、かつ外周から4近傍でつながる部分だけを背景とする。
        constexpr int median[][3]={{127,130,141},{125,128,138},{129,132,143}};
        background.resize(Size*Size);
        std::vector<int> queue;
        auto visit=[&](int i){
            if(background[i])return;
            for(int c=0;c<3;++c)
                if(std::abs(int(pixels[3*i+c])-median[sheet][c])>12)return;
            if(int(pixels[3*i+2])-pixels[3*i]<6)return;
            background[i]=1;
            queue.push_back(i);
        };
        for(int i=0;i<Size;++i)
        {
            visit(i);visit((Size-1)*Size+i);visit(i*Size);visit(i*Size+Size-1);
        }
        for(std::size_t k=0;k<queue.size();++k)
        {
            int i=queue[k];
            if(i%Size)visit(i-1);
            if(i%Size<Size-1)visit(i+1);
            if(i>=Size)visit(i-Size);
            if(i<Size*(Size-1))visit(i+Size);
        }
        // 原画変更で背景検出自体が無効になったときも見落とさない。
        std::printf("%s grey background: %zu / %d texels\n",Names[sheet],queue.size(),Size*Size);
        assert(queue.size()>Size*Size/8 && queue.size()<Size*Size*3/4);
    }
    double fraction(double u,double v) const
    {
        int x=int(u),y=int(v),i=y*width+x;
        const double dx=u-x,dy=v-y;
        return (1.-dy)*((1.-dx)*background[i]+dx*background[i+1])+
                    dy*((1.-dx)*background[i+width]+dx*background[i+width+1]);
    }
};

bool probe(const Photo &photo,const Photo &scan,int job,int portrait)
{
    AActor owner;
    USceneComponent parent;
    FContender actor;
    const double scale=WardBody::BodyScale(portrait);
    AnatomySection(&owner,&parent,job,portrait,0,0,800,V::ZeroVector,scale,&actor);
    assert(owner.Meshes.size()==2);
    WardUseTorsoLOD(actor,true);
    assert(!actor.ReducedTorso);
    int total[3]={},failed[3]={};
    std::set<int> examples[3];
    for(int back=0;back<2;++back)
    {
        const Section &s=*owner.Meshes[back]->GetProcMeshSection(0);
        const int n=s.ProcVertexBuffer.Num();
        assert(n && n==s.Tint.Num() && n==s.FrontUV.Num() && n==s.SideUV.Num());
        assert(n==s.UV.Num() && n==s.BlendUV.Num() && s.ProcIndexBuffer.Num()>0 && s.ProcIndexBuffer.Num()%3==0);
        for(const auto &color:s.Tint)
            assert(color.R>=0 && color.R<=1 && color.G>=0 && color.G<=1 && color.B>=0 && color.B<=1);
        for(int t=0;t<s.ProcIndexBuffer.Num();t+=3)
        {
            const int a=s.ProcIndexBuffer[t],b=s.ProcIndexBuffer[t+1],c=s.ProcIndexBuffer[t+2];
            assert(a>=0 && b>=0 && c>=0 && a<n && b<n && c<n);
            if(std::max({s.Tint[a].B,s.Tint[b].B,s.Tint[c].B})<.1f)continue;
            auto sample=[&](double u,double v,double w){
                const double head=u*s.Tint[a].B+v*s.Tint[b].B+w*s.Tint[c].B;
                if(head<.1-1.e-7)return;
                const double profile=u*s.Tint[a].G+v*s.Tint[b].G+w*s.Tint[c].G;
                const double photoU=u*s.FrontUV[a].X+v*s.FrontUV[b].X+w*s.FrontUV[c].X;
                const double rear=std::clamp((photoU-.42)*10.,0.,1.);
                assert(rear==back);
                // FrontUVは正面と後頭部の共用。横顔との補間後に実際に寄与する画素を検査する。
                const double weights[]={(1.-rear)*(1.-profile),profile,rear*(1.-profile)};
                const char *views[]={"front","side","rear"};
                for(int view=0;view<3;++view)
                {
                    const bool isRear=view==2;
                    const double weight=weights[view];
                    if(weight<.1-1.e-7)continue;
                    ++total[view];
                    const auto &image=isRear?scan:photo;
                    const auto &uv=view==1?s.SideUV:s.FrontUV;
                    const auto q=uv[a]*u+uv[b]*v+uv[c]*w;
                    const double x=q.X*image.width-.5,y=q.Y*image.height-.5;
                    const int left=isRear?image.width/2:view*Tile,top=isRear?0:Bottom[portrait]*Tile;
                    const bool inside=x>=left && x<left+image.width/2-1 && y>=top && y<top+(isRear?image.height:Tile)-1;
                    const double bg=inside?image.fraction(x,y):1.;
                    if(inside && bg<.1)continue;
                    ++failed[view];
                    const double row=1231.-(u*s.ProcVertexBuffer[a].Z+v*s.ProcVertexBuffer[b].Z+w*s.ProcVertexBuffer[c].Z)/scale;
                    if(examples[view].size()>=6 || !examples[view].insert(int(row/4)).second)continue;
                    std::printf("FAIL job=%d portrait=%d %s %s back=%d tri=%d row=%.2f texel=(%.2f,%.2f) "
                                "head=%.3f view=%.3f bg=%.3f %s\n",job,portrait,
                                isRear?RearNames[portrait]:Names[Sheet[portrait]],views[view],back,t/3,row,x,y,head,
                                weight,bg,inside?(isRear?"magenta":"grey"):"wrong tile");
                }
            };
            // 3頂点、各辺の1/4・中点・3/4と重心。共有辺も三角形ごとに計数する。
            for(int i=0;i<4;++i)
            {
                const double f=i*.25;
                sample(1.-f,f,0.);sample(0.,1.-f,f);sample(f,0.,1.-f);
            }
            sample(1./3,1./3,1./3);
        }
    }
    std::printf("job=%d portrait=%d contaminated/tested front=%d/%d side=%d/%d rear=%d/%d\n",
                job,portrait,failed[0],total[0],failed[1],total[1],failed[2],total[2]);
    return total[0]>0 && total[1]>0 && total[2]>0 && !failed[0] && !failed[1] && !failed[2];
}
}

int main()
{
    std::ifstream stream("PortraitRGB.bin",std::ios::binary);
    Photo images[3],rear[6];
    for(int i=0;i<3;++i)images[i].load(stream,i);
    for(int i=0;i<6;++i)rear[i].loadRear(stream,i);
    int failures=0;
    for(int job=0;job<3;++job)
        for(int portrait=0;portrait<6;++portrait)
            if(!probe(images[Sheet[portrait]],rear[portrait],job,portrait))++failures;
    return failures?1:0;
}
