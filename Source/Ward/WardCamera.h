#pragma once
#include <cmath>
#include "WardInterior.h"

// 肩越しカメラだけで使う。プレイヤーの移動・視線判定は変更しない。
namespace WardCamera
{
// 最短方向で補間する。投擲・突進の照準や当たり判定は入力どおりに保つ。
inline double Facing(double from,double target,double dt,bool aiming)
{
    if(aiming)return target;
    const double delta=std::remainder(target-from,360.);
    const double limit=dt>0.?dt*720.:0.;
    return from+(delta>limit?limit:delta< -limit?-limit:delta);
}

struct Ray
{
    double X,Y,DX,DY;
    double Limit=1.;

    static bool Axis(double origin,double delta,double lo,double hi,double& enter,double& leave)
    {
        if(std::abs(delta)<1.e-9)return origin>=lo && origin<=hi;
        const double a=(lo-origin)/delta,b=(hi-origin)/delta;
        const double nearT=a<b?a:b, farT=a>b?a:b;
        if(nearT>enter)enter=nearT;
        if(farT<leave)leave=farT;
        return enter<=leave;
    }
    void Box(double x,double y,double hx,double hy)
    {
        // 近クリップ面を考慮して広げた壁との最初の交点を求める。
        constexpr double margin=14.;
        double enter=0.,leave=Limit;
        if(Axis(X,DX,x-hx-margin,x+hx+margin,enter,leave) &&
           Axis(Y,DY,y-hy-margin,y+hy+margin,enter,leave) && leave>0. && enter<Limit)
            Limit=enter;
    }
};

inline double Allowed(double x,double y,double dx,double dy)
{
    Ray ray{x,y,dx,dy};
    for(int side=-1;side<=1;side+=2)
    {
        // 窓面は外壁より40cm手前。枠の最も室内側の面は1296.5cm。
        ray.Box(0.,side*1310.,1800.,13.5);
        if(std::abs(y)+std::abs(dy)<685.)continue;
        for(int divider=-3;divider<=3;divider+=2)
            ray.Box(divider*265.,side*1033.,8.,304.);
        for(int room=-1;room<=1;++room)
        {
            double center=room*530.;
            for(int half=-1;half<=1;half+=2)
            {
                ray.Box(center+half*WardInterior::PanelCenter,side*730.,WardInterior::PanelWidth*.5,9.);
                ray.Box(center+half*WardInterior::PostCenter,side*730.,4.5,13.);
            }
            // 通路側の引き戸パネル。ベッドや低い家具はカメラの高さに届かない。
            ray.Box(center+174.,side*709.,58.,4.);
            ray.Box(center+85.,side*1185.,2.,2.);
        }
    }
    return ray.Limit;
}

// 遮蔽時は即座に短縮し、解放時はフレームレートに依存しない指数補間で戻す。
inline double Approach(double previous,double limit,double dt)
{
    if(previous>=limit)return limit;
    return dt>0.?limit-(limit-previous)*std::exp(-8.*dt):previous;
}
}
