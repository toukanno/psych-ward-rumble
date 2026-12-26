// UE で生成する断面と同じ頂点・対角線を使い、肩の平らな上端の露出を測る。
#include "../Source/Ward/WardShoulder.h"
#include "../Source/Ward/WardApparel.h"
#include "../Source/Ward/WardBodyData.h"
#include "../Source/Ward/WardSeam.h"
#include "../Source/Ward/Profiles.inl"
#include "../Source/Ward/Locomotion.inl"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
constexpr double Rad=3.14159265358979323846/180.;
struct V
{
    double x,y,z;
    V operator+(V b) const {return {x+b.x,y+b.y,z+b.z};}
    V operator-(V b) const {return {x-b.x,y-b.y,z-b.z};}
    V operator*(double s) const {return {x*s,y*s,z*s};}
    double dot(V b) const {return x*b.x+y*b.y+z*b.z;}
    V cross(V b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    V unit() const {return *this*(1./std::sqrt(dot(*this)));}
    // UE の FRotator(Pitch,0,Roll) はロール、ピッチの順。
    V rotate(double pitch,double roll) const
    {
        const double c=std::cos(roll*Rad),s=std::sin(roll*Rad);
        const double a=std::cos(pitch*Rad),b=std::sin(pitch*Rad);
        const double h=z*c-y*s;
        return {x*a-h*b,y*c+z*s,x*b+h*a};
    }
};
using Ring=std::array<V,50>;
using Torso=std::vector<Ring>;
double center(int job){return job==0?340.:job==1?343.:326.;}
Torso torso(int job,int portrait)
{
    Torso rings;
    for (const auto &r:Anatomy)
    {
        if (r[0]!=job || r[1]!=0 || r[2]<225 || r[2]>320) continue;
        const double row=r[2],half=(r[4]-r[3])*.5;
        const double depth=std::min(87.,half*.76)*WardBody::TorsoDepth(portrait,row);
        const double breadth=WardBody::TorsoBreadth(portrait,row);
        const double middle=center(job)-(r[3]+r[4])*.5;
        Ring ring;
        for (int i=0;i<50;i++)
        {
            const double angle=(180.*i/25.-90.)*Rad,c=std::cos(angle),s=std::sin(angle);
            ring[i]={depth*c+WardBody::CollarRelief(row,c,s),(middle+half*s)*breadth,1231.-row};
        }
        rings.push_back(ring);
    }
    return rings;
}

// 同じ前後座標・高さの胴体外縁に対する左右軸の差。最短距離や見た目の合否ではない。
double exposure(const Torso &rings,V point,double sign)
{
    auto lower=std::lower_bound(rings.begin(),rings.end(),point.z,
        [](const Ring &ring,double z){return ring[0].z>z;});
    assert(lower!=rings.begin() && lower!=rings.end());
    const auto &a=*(lower-1),&b=*lower;
    const double t=(a[0].z-point.z)/(a[0].z-b[0].z);
    double edge=-1.e6;
    auto segment=[&](V p,V q){
        if ((point.x-p.x)*(point.x-q.x)>1.e-9 || std::abs(q.x-p.x)<1.e-10) return;
        const double u=(point.x-p.x)/(q.x-p.x);
        edge=std::max(edge,sign*(p.y+(q.y-p.y)*u));
    };
    // FWardSurface::Row の上段 i+1 と下段 i を結ぶ斜辺でも分割する。
    for (int i=0;i<50;i++)
    {
        const int next=(i+1)%50;
        const V mid=a[next]*(1.-t)+b[i]*t;
        segment(a[i]*(1.-t)+b[i]*t,mid);
        segment(mid,a[next]*(1.-t)+b[next]*t);
    }
    assert(edge>0.);
    return sign*point.y-edge;
}

struct Stats
{
    int cases=0,outside=0;
    double worst=-1.e6;
    void add(double value)
    {
        ++cases;
        if (value>.01) ++outside;
        worst=std::max(worst,value);
    }
};

void panelNormals()
{
    // 袖と脚で、同じ位置の表裏の法線を実際の輪郭と断面間の傾きで比較。
    struct Row{double middle,width,depth,offset,y;};
    int cases=0;
    double low=1.,old=1.;
    for(int job=0;job<3;++job)
    for(int portrait=0;portrait<6;++portrait)
    for(int section=1;section<=4;++section)
    {
        std::vector<Row> rows;
        const double br=WardBody::Breadths[portrait];
        for(const auto &r:Anatomy)
        {
            if(r[0]!=job || r[1]!=section || r[2]<(section<3?230:570) || r[2]>(section<3?750:1240))continue;
            const double y=r[2],radius=(r[4]-r[3])*.5;
            const double shoe=section>=3?WardBody::Smooth(1150.,1210.,y):0.;
            double middle=(center(job)-.5*(r[3]+r[4]))*br;
            double width=radius*br*(section<3?WardBody::HandWidth(portrait,y):1.);
            double depth=section<3?WardBody::WristDepth(y,radius):radius*1.12+shoe*56.;
            WardShoulder::Fit(section,y,br,middle,width,depth);
            rows.push_back({middle,width,depth,shoe*44.,y});
        }
        for(int sign:{-1,1})
        {
            auto at=[&](int i){const auto &r=rows[i];return V{r.offset,r.middle+sign*r.width,-r.y};};
            const int last=static_cast<int>(rows.size())-1;
            // 靴底の追加断面に隣接する最下段はここでは比較しない。
            for(int i=0;i<=last-(section>=3);++i)
            {
                const V along=at(std::min(i+1,last))-at(std::max(i-1,0));
                const auto &r=rows[i];
                auto normal=[&](bool rear,bool fixed){
                    const double da=180.*Rad/WardApparel::LimbColumns;
                    const double dx=WardBody::EdgeTangentX((sign<0)!=rear,rear);
                    V across=fixed?V{dx,0.,0.}:V{dx*r.depth*std::sin(da),(rear?-1.:1.)*r.width*(1.-std::cos(da)),0.};
                    V n=across.cross(along).unit();
                    if(n.y*sign<0.)n=n*(-1.);
                    assert(n.y*sign>0.);
                    return (V{0.,double(sign),0.}*.25+n*.75).unit();
                };
                low=std::min(low,normal(false,true).dot(normal(true,true)));
                old=std::min(old,normal(false,false).dot(normal(true,false)));
                ++cases;
            }
        }
    }
    assert(cases>10000 && old<.999 && low>1.-1.e-12);
    std::printf("Limb edge samples %d; worst normal dot %.6f -> %.6f\n",cases,old,low);
}

int captured=0;
double worstCaptured=-1.e6, cropRatio=0.;
void checkShot(int view,V local)
{
    // 肩関節を原点に、カメラの水平視野角と16:9の画角で投影。遮蔽はUEで確認。
    using namespace WardShoulder;
    const double yaw=Shots[view].Yaw*Rad,elev=Shots[view].Elevation*Rad;
    const V dir{std::cos(yaw)*std::cos(elev),std::sin(yaw)*std::cos(elev),std::sin(elev)};
    const V right{-std::sin(yaw),std::cos(yaw),0},up=dir.cross(right);
    const V delta=local-V{0,-5,4};
    const double z=ShotDistance-delta.dot(dir),half=z*std::tan(ShotFOV*.5*Rad);
    assert(z>10.);
    cropRatio=std::max(cropRatio,std::max(std::abs(delta.dot(right)),std::abs(delta.dot(up))*16./9.)/half);
}

void test(int job,int portrait,int side,bool fit,Stats &motion,Stats &throws)
{
    const auto body=torso(job,portrait);
    const auto &joint=WardApparel::Limb[job][side];
    const double br=WardBody::Breadths[portrait],scale=WardSeam::Scale(job,portrait),sign=1-2*side;
    const V pivot{0,joint.Shoulder*br,1231.-276};
    std::vector<V> cap;
    for (const auto &r:Anatomy)
    {
        if (r[0]!=job || r[1]!=side+1 || r[2]<230) continue;
        const double row=r[2],radius=.5*(r[4]-r[3]),mid=(center(job)-.5*(r[3]+r[4]))*br;
        double width=radius*br,depth=radius,middle=mid;
        if (fit) WardShoulder::Fit(side+1,row,br,middle,width,depth);
        assert(width>0. && depth>0.);
        assert(std::abs((middle-sign*width)-(mid-sign*radius*br))<1.e-8);
        assert((std::abs(middle-mid)+radius*br-width)*scale<1.02);
        if (row>=260.) assert(width==radius*br && depth==radius && middle==mid);
        if (row!=245.) continue;
        for (int i=0;i<2*WardApparel::LimbColumns;i++)
        {
            const double angle=(180.*i/WardApparel::LimbColumns-90.)*Rad;
            cap.push_back(V{depth*std::cos(angle),middle+width*std::sin(angle),1231.-row}-pivot);
        }
        cap.push_back(V{0,middle,1231.-row}-pivot);
    }
    assert(cap.size()==2*WardApparel::LimbColumns+1);
    auto measure=[&](Stats &stats,auto rotate){
        double peak=-1.e6;
        for (V point:cap)
            peak=std::max(peak,scale*exposure(body,pivot+rotate(point),sign));
        stats.add(peak);
    };
    auto pose=[&](double pitch){
        measure(motion,[&](V v){return v.rotate(pitch,7*sign);});
    };
    pose(0.);
    pose(28.);
    const int channel=4*(1-side)+2;
    for (const auto &frame:WalkCycle) pose(frame[channel]);
    for (const auto &frame:RunCycle) pose(frame[channel]);
    if (side!=0) return;
    // 投球の中央区間は ApplyMotion の Mix=1。FindBetweenNormals の最短回転を再現。
    const V arm=V{0,(joint.Elbow-joint.Shoulder)*br,-167}.unit();
    const int last=int(sizeof(ThrowPose)/sizeof(ThrowPose[0]))-1;
    for (int i=0;i<=last;i++)
    {
        if (4*i<last || 4*(last-i)<last) continue;
        const auto &frame=ThrowPose[i];
        const V aim=V{frame[0],frame[1],frame[2]}.unit(),axis=arm.cross(aim);
        auto rotate=[&](V v){return v+axis.cross(v)+axis.cross(axis.cross(v))*(1./(1.+arm.dot(aim)));};
        measure(throws,rotate);
        for(int view=0;fit && view<4;++view)
        {
            if(WardShoulder::Shots[view].Frame!=i)continue;
            ++captured;
            const double phase=(.68-static_cast<float>(WardShoulder::FireTime(view)))/.48;
            assert(std::abs(phase*last-i)<1.e-5);
            for(V point:cap)
            {
                V vertex=rotate(point);
                checkShot(view,vertex*scale);
                worstCaptured=std::max(worstCaptured,scale*exposure(body,pivot+vertex,sign));
            }
            for(int j=0;j<50;++j)
            {
                const double angle=(180.*j/25.-90.)*Rad;
                const V neck{30.*std::cos(angle)-6.,WardSeam::Width(portrait)*std::sin(angle),1031.};
                checkShot(view,(neck-pivot)*scale);
            }
        }
    }
}
}

int main()
{
    panelNormals();
    Stats motion[2],throws[2];
    for (int fit=0;fit<2;fit++)
        for (int job=0;job<3;job++)
            for (int portrait=0;portrait<6;portrait++)
                for (int side=0;side<2;side++)
                    test(job,portrait,side,fit,motion[fit],throws[fit]);
    assert(motion[0].cases==4032 && motion[1].cases==motion[0].cases);
    assert(motion[0].worst>2. && motion[1].worst<0. && motion[1].outside==0);
    assert(throws[0].cases>0 && throws[0].cases==throws[1].cases);
    assert(throws[1].worst<throws[0].worst && throws[1].outside<throws[0].outside);
    assert(captured==72 && std::abs(worstCaptured-throws[1].worst)<1.e-8);
    std::printf("Throw QA: %d projected cases, maximum frame fraction %.3f\n",captured,cropRatio);
    assert(cropRatio<.9);
    std::printf("Shoulder cap lateral offset (cm): %d motion %.3f -> %.3f, %d throw %.3f -> %.3f\n",
                motion[0].cases,motion[0].worst,motion[1].worst,throws[0].cases,throws[0].worst,throws[1].worst);
}
