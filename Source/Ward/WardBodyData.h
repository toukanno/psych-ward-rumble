#pragma once
#include <cmath>
#include <cstddef>

// Restrained silhouette variations around the existing photographed body profiles.
// Head and torso share one rim at scan row 200, independent of the uniform.
namespace WardBody
{
constexpr double Breadths[]={1.00,.975,1.025,1.040,1.015,.965};
constexpr double Depths[]={1.00,.985,1.025,1.020,.995,.975};
constexpr double Hands[]={1.00,.980,1.020,1.015,1.005,.975};
// 身長は衣装ではなく人物に紐づける。原画の頭頂18行から基準面1231行まで。
constexpr double Heights[]={177.,165.,181.,177.*.975,177.*1.018,164.};
constexpr double BaseRow=1231., CollarRow=200., ShoulderRow=276., ElbowRow=443.;
constexpr double HipRow=654., KneeRow=905., SoleRow=1225.;
static_assert(KneeRow-HipRow==251. && SoleRow-KneeRow==320., "Keep ApplyMotion contact lengths");
inline double Select(const double (&values)[6],int portrait)
{
    return values[portrait>=0&&portrait<6?portrait:0];
}
inline double Smooth(double lo,double hi,double x)
{
    double t=(x-lo)/(hi-lo);
    t=t<0?0:t>1?1:t;
    return t*t*(3-2*t);
}
inline double BodyScale(int portrait)
{
    return Select(Heights,portrait)/(BaseRow-18.);
}
// Radii in scan pixels. The throat narrows above the base, with room for the nape behind it.
struct Collar { double Width, Depth; };
constexpr Collar CollarFor(int portrait)
{
    constexpr Collar base[]={{32.,35.},{28.5,31.},{33.,36.},{34.,36.},{32.,35.},{28.,31.}};
    return base[portrait>=0 && portrait<6 ? portrait : 0];
}
inline double Center(int job)
{
    return job==2 ? 326. : job==1 ? 343. : 340.;
}
inline double Midline(const int *r)
{
    return Center(r[0])-.5*(r[3]+r[4]);
}
inline double ScanRadius(const int *r)
{
    return .25*(r[4]-r[3]+r[6]-r[5]);
}
struct NeckFit
{
    double Pivot, Thickness;
    double Height() const { return BaseRow-CollarRow+Pivot; }
    double LocalZ(double z, double forward) const
    {
        // 襟の固定端から顎までだけを伸縮し、目と髪のローカル座標は維持。
        return (5.-Pivot)*.145*(1.-Smooth(147.5,152.4,z))*(1.-Smooth(5.2,8.,forward));
    }
};
template<std::size_t N>
NeckFit FitNeck(const int (&rows)[N][7], int portrait)
{
    // 各人物の元のスキャンで首から肩に広がり始める高さを探す。
    const int source = portrait==1 || portrait==2 ? portrait : 0;
    double radius=0.;
    for (const auto &r:rows)
    {
        if (r[0]!=source || r[1]!=0 || r[2]<180 || r[2]>200) continue;
        if (r[2]==180) radius=ScanRadius(r);
        if (radius<=0. || ScanRadius(r)<1.1*radius) continue;
        const double thickness=.8+.2*radius/36.;
        return {5.+.2*(r[2]-190), thickness<.97 ? .97 : thickness>1.03 ? 1.03 : thickness};
    }
    return {5.,1.};
}
struct Limb
{
    double Root, Bend;
    double LastRow;
};
template<std::size_t N>
Limb FitLimb(const int (&rows)[N][7], int job, int section, int portrait)
{
    // 左右それぞれの断面中心を関節高で補間する。白衣で腰が隠れた場合は
    // 最初の太腿断面を使い、膝や肘のスキニング用の高さは変えない。
    const double root=section<3 ? ShoulderRow : HipRow;
    const double bend=section<3 ? ElbowRow : KneeRow;
    const double breadth=Select(Breadths,portrait);
    const int *previous=nullptr;
    Limb limb{};
    for (const auto &r:rows)
    {
        if (r[0]!=job || r[1]!=section) continue;
        auto at=[&](double y)
        {
            if (!previous || r[2]<=previous[2] || y>=r[2]) return Midline(r);
            const double fraction=(y-previous[2])/(r[2]-previous[2]);
            return Midline(previous)+(Midline(r)-Midline(previous))*fraction;
        };
        if (!previous || previous[2]<root) limb.Root=at(root)*breadth;
        if (!previous || previous[2]<bend) limb.Bend=at(bend)*breadth;
        limb.LastRow=r[2];
        previous=r;
    }
    return limb;
}
// 袖口の輪郭が1行で急に細くなる箇所は前後の写真と隣接断面を併用する。
// 上腕だけを補正し、肘下の幅と手指の基準は変えない。
template<std::size_t N>
double UpperArmRadius(const int (&rows)[N][7],std::size_t index)
{
    const auto &r=rows[index];
    const double raw=(r[4]-r[3])*.5;
    if (index==0 || index+1==N || r[1]<1 || r[1]>2 || r[2]<=245 || r[2]>=430) return raw;
    const auto &prev=rows[index-1], &next=rows[index+1];
    if (prev[0]!=r[0] || prev[1]!=r[1] || next[0]!=r[0] || next[1]!=r[1]) return raw;
    const double average=(ScanRadius(prev)+2.*ScanRadius(r)+ScanRadius(next))*.25;
    const double delta=average-raw, limit=.04*raw;
    return raw+Smooth(245,280,r[2])*(1.-Smooth(400,430,r[2]))*
               (delta>limit ? limit : delta < -limit ? -limit : delta);
}
struct Boot
{
    double Width, Depth, Shift, Row;
};
inline Boot Shoe(const int *r, int portrait, double lastRow)
{
    const double row=r[2], raw=.5*(r[4]-r[3]);
    const double shoe=Smooth(1150.,1210.,row), arch=Smooth(1170.,1200.,row);
    // 足幅は両面の輪郭、つま先までの張り出しは人物の奥行きから決定。
    const double width=raw+(ScanRadius(r)-raw)*arch;
    const double length=shoe*(1.+(Select(Depths,portrait)-1.)*arch);
    const double lift=std::abs(lastRow-SoleRow)<=1. ? (SoleRow-lastRow)*arch : 0.;
    return {width,width*1.12+length*56.,length*44.,row+lift};
}
inline double TorsoBreadth(int portrait,double row)
{
    return 1.+(Select(Breadths,portrait)-1.)*Smooth(200,246,row);
}
inline double TorsoDepth(int portrait,double row)
{
    return 1.+(Select(Depths,portrait)-1.)*Smooth(206,268,row);
}
inline double HandWidth(int portrait,double row)
{
    return 1.+(Select(Hands,portrait)-1.)*Smooth(610,660,row);
}
// Taper the arm depth into the palm without a step at the wrist.
inline double WristDepth(double row,double width)
{
    const double palm=width*1.48<32.?width*1.48:32.;
    return width+(palm-width)*Smooth(580.,640.,row);
}
// 水平断面の前後を独立に決める。顎を引いた分だけうなじが前進する現象を防ぐ。
struct Contour
{
    double HalfDepth, Offset;
};
inline Contour FallbackHead(double row, double width, int job)
{
    const double throat[] = {36., 33.5, 40.};
    const double neck = throat[job];
    const double crown = std::fmin(1., width / 54.);
    const double jaw = Smooth(106., 162., row);
    const double chin = Smooth(162., 191., row);
    const double face = (66. - 6. * jaw) * crown;
    const double front = face + (neck - 2. - face) * chin;
    const double skull = (77. - 32. * Smooth(102., 164., row)) * crown;
    const double nape = skull + (neck + 4. - skull) * Smooth(152., 181., row);
    const double chest = Smooth(190., 225., row);
    const double depth = (front + nape) * .5;
    return {depth + (std::fmin(87., width * .76) - depth) * chest,
            (front - nape) * .5 * (1. - chest)};
}

inline double HeadSample(double row, double sine, double cosine)
{
    // 真横では sin の傾きがゼロになる。耳の帯に限り奥行きも使ってUVを進める。
    const double ear = Smooth(65., 98., row) * (1. - Smooth(140., 166., row));
    const double edge = Smooth(.78, 1., std::abs(sine));
    return sine * (1. - .18 * ear * edge * std::abs(cosine));
}

inline double CollarRelief(double row,double front,double side)
{
    if(front<=0)return 0;
    double envelope=Smooth(205,222,row)*(1-Smooth(236,265,row));
    double ridge=std::exp(-std::pow((std::abs(side)-.52)/.24,2));
    return 1.35*envelope*ridge*front;
}
inline double NeckRelief(double z,double forward,double side)
{
    // Preserve the rim and face; very small relief on the front/lateral neck only.
    double env=Smooth(147.5,149,z)*(1-Smooth(151,153.4,z))*Smooth(2,6,forward);
    double lateral=std::exp(-std::pow((std::abs(side)-2.15)/.85,2));
    double center=std::exp(-std::pow(side/.95,2));
    return env*(.13*lateral+.075*center);
}
}
