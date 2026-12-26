#pragma once

namespace WardScalp
{
inline double Bound(double x,double lo,double hi){return x<lo?lo:x>hi?hi:x;}
inline double Line(double depth,int style)
{
    const double t=Bound((depth+3.)/10.4,0.,1.);
    return 155.+11.8*t*t*(3.-2.*t)+(style==2?1.1:0.);
}

// 頭部と同じ座標変換。輪郭を曲げてから補間する順序が重要。
template<class Point>
Point Shape(const Point& q,int style)
{
    const double h=Bound((q.Z-158.)/7.,0.,1.);
    const double loft=style==3?.2:style==4?1.48:.84;
    const double width=style==3?1.11:(style==1||style==5)?.96:1.02;
    const double height=style==3?.98:style==4?1.065:1.;
    const double s=Bound(q.X,-6.2,6.2);
    return Point((q.Y-2.7)*(1.+h*.07),(s+.63*(q.X-s))*width*(1.+h*loft*.09)*.97,
                 (q.Z-147.)*height+h*loft+.63);
}
template<class Point>
Point Root(const Point& a,const Point& b,const Point& c,double u,double v,int style)
{
    const auto p=Shape(a,style);
    return p+(Shape(b,style)-p)*u+(Shape(c,style)-p)*v;
}
// 写真の生え際では太い毛が一列に並ばないよう、境界の1cmで太さを連続的に変える。
inline double Fibre(double above,double t)
{
    const double f=Bound((above+.35)/1.0,0.,1.);
    return .012*(.56+.44*f*f*(3.-2.*f))*(1.-.91*t*t);
}
}
