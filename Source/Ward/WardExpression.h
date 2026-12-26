#pragma once
#include <cmath>

// 頭部・眼球・表情で共有する計算。入力の時間はゲーム内の秒、距離はcm。
namespace WardExpression
{
inline double Unit(double A) { return A < 0. ? 0. : A > 1. ? 1. : A; }
inline double Ease(double A)
{
    A=Unit(A);
    return A*A*(3.-2.*A);
}

struct Point { double X,Y,Z; };

// 眼球の中心にも皮膚と同じ頭部変換を適用する。座標の順序は元の頭部で左右、前後、高さ。
struct EyeFrame
{
    double Width, Height, Loft, Scale;
    Point Position(double Side,double Forward,double Z) const
    {
        const double T=Unit((Z-158.)/7.);
        return {(Forward-2.7)*(1.+T*.07)*Scale,
                Side*Width*.97*(1.+T*Loft*.09)*Scale,
                ((Z-147.)*Height+T*Loft+.63)*Scale};
    }
    Point Center(bool Right) const
    {
        return Position(Right?3.185:-3.185,9.555,160.745);
    }
    Point Normal(double Side,double Forward,double Z) const
    {
        // 非一様な頭部変換の逆転置。角膜の反射方向にも高さ別の幅と奥行きを反映。
        const double T=Unit((Z-158.)/7.), Dt=Z>158. && Z<165.?1./7.:0.;
        const double X=(Forward-9.555)/(1.+T*.07);
        const double Y=(Side-(Side>0.?3.185:-3.185))/(Width*.97*(1.+T*Loft*.09));
        const double Dz=(Z-160.745-X*(Forward-2.7)*.07*Dt-Y*Side*Width*.97*Loft*.09*Dt)
                        /(Height+Loft*Dt);
        return {X,Y,Dz};
    }
};

inline double Blink(double Phase,int Actor,double Period)
{
    // 閉じるときは速く、開くときはゆっくり。低頻度更新でも閉じ切る区間を一回は通過する。
    const double T=std::fmod(Phase,3.48+.13*Actor)-1.2;
    const double Hold=.5*(Period+.018);
    return Ease((T+Hold+.073)/.073)*(1.-Ease((T-Hold)/.117));
}
inline double LidFold(double HeightFromLid,double Influence,double Closure)
{
    // 目の中心部で上下の縁を合わせる。眉・頬側は変形量を滑らかに減らす。
    return Ease((Influence-.02)/.64)*Unit(Closure)*(1.-Ease((std::abs(HeightFromLid)-.56)/.94));
}
inline int LidSkinRow(double HeightFromLid)
{
    // 目を閉じる際、写真の虹彩を引き伸ばさず、上・下それぞれのまぶたの肌へ寄せる。
    return HeightFromLid>=0.?52:61;
}
inline double IrisUV(double Delta,double Radius)
{
    // 虹彩と白目を混ぜる帯でテクスチャの反対側を繰り返し参照しない。
    const double U=.5-Delta/(2.*Radius);
    return U<.001?.001:U>.999?.999:U;
}
inline double PoreU(double Side,double Forward,double Temple)
{
    // 横向きの面で横幅だけを参照すると、同じ列が耳の前後に伸びる。
    // 写真UVの切れ目で値が飛ばないよう表裏で同じ奥行き座標を使う。
    const double Arc=.65*(1.-std::tanh((Forward-2.)/6.));
    return .5+.055*(Side+(Side<0.?-1.:1.)*Arc*Temple);
}
inline double GazeOffset(double Yaw)
{
    // 真後ろに回った相手に対して atan2 の ±180 度境界で瞳が左右に飛ぶのを防ぐ。
    const double Limit=Yaw< -9.?-9.:Yaw>9.?9.:Yaw;
    return Limit*.45*(1.-Ease((std::abs(Yaw)-55.)/35.));
}
inline double Impact(double Remaining)
{
    // WardMode の被弾タイマーは .23 秒。QAで使用する残り .19 秒で最大にする。
    return Ease((.23-Remaining)/.04)*Ease(Remaining/.19);
}
inline double ThrowTension(double Remaining,bool Npc)
{
    const double Start=Npc?.93:.68, End=Npc?.68:.44;
    return Ease((Start-Remaining)/.055)*Ease((Remaining-End)/(Start-End-.055));
}
inline double Breath(double Phase,bool InMatch)
{
    const double Cycle=Phase*(InMatch?4.:1.86);
    return .5+.5*std::sin(Cycle+.08*std::sin(2.*Cycle));
}

// 21チャネルを一括検証する。不正なフレームで左右だけが別々の表情になるのを防ぐ。
inline bool CaptureFrame(const float (&Raw)[21],float (&Values)[21])
{
    for(float V:Raw)if(!std::isfinite(V))return false;
    for(int I=0;I<21;++I)Values[I]=float(Unit(Raw[I]));
    return true;
}
}
