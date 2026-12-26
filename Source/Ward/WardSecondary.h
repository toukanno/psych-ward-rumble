#pragma once
#include <cmath>

// バネはすべて無次元。衣服の出力だけを cm へ変換する。
// 1フレーム中に目標値が一定の場合の臨界減衰の解析解を使用する。
namespace WardSecondary
{
inline double Limit(double x,double lo,double hi)
{
    return x<lo ? lo : x>hi ? hi : x;
}

struct Spring
{
    double Position=0., Velocity=0.;

    void Advance(double dt,double target,double omega)
    {
        if(!(dt>0.) || !std::isfinite(dt) || !std::isfinite(target) ||
           !(omega>0.) || !std::isfinite(omega) || dt>.25)
        {
            Position=Velocity=0.;
            return;
        }
        target=Limit(target,-1.,1.);
        const double error=Position-target;
        const double c=Velocity+omega*error;
        const double decay=std::exp(-omega*dt);
        Velocity=(Velocity-omega*c*dt)*decay;
        Position=Limit(target+(error+c*dt)*decay,-1.,1.);
        if(std::abs(Position)<1.e-6 && std::abs(Velocity)<1.e-6)
            Position=Velocity=0.;
    }
};

struct Motion
{
    Spring Sleeve, Trouser, Hair;

    void Advance(double dt,double speed,double walk,double impact)
    {
        // プレビューのポーズ切り替え、停止時間の長いフレーム、異常値で初期化。
        if(!(dt>0.) || dt>.25 || !std::isfinite(speed) ||
           !std::isfinite(walk) || !std::isfinite(impact))
        {
            *this=Motion{};
            return;
        }
        constexpr double Cycle=6.2831853071795864769;
        const double phase=Cycle*std::fmod(walk,1.);
        const double drive=Limit(speed/435.,0.,1.);
        const double hit=Limit(impact/.21,0.,1.);
        Sleeve.Advance(dt,drive*std::sin(phase)+hit*.40,24.);
        Trouser.Advance(dt,drive*std::sin(phase-.5)+hit*.22,19.);
        Hair.Advance(dt,drive*(.67*std::sin(phase*2.)+.33*std::sin(phase))+hit*.65,16.);
    }
};

struct Drift
{
    double Offset, Slope;
};

// 肘・膝を原点に、手首・足首までの途中で変位と接線を両方ゼロにする。
// 表裏の UV 切れ目は同一の高さと同一の変位を共有する。
inline Drift Cloth(double distalCm,double bodyScale,bool leg,int side,double spring,int job=0)
{
    if(!(bodyScale>0.) || !std::isfinite(bodyScale) || !std::isfinite(distalCm) ||
       !std::isfinite(spring)) return {0.,0.};
    // Scan1 は半袖。肘より上の 285..336 行のみを対象にし、露出した前腕を動かさない。
    const bool shortSleeve=!leg && job==1;
    const double begin=(leg?18.:shortSleeve?-158.:12.)*bodyScale;
    const double span=(leg?180.:shortSleeve?51.:100.)*bodyScale;
    const double t=(distalCm-begin)/span;
    if(t<=1.e-10 || t>=1.-1.e-10)return {0.,0.};
    const double magnitude=(leg?.18:shortSleeve?.048:.10)*(side?-1.:1.)*Limit(spring,-1.,1.);
    const double q=t*(1.-t);
    return {16.*magnitude*q*q,32.*magnitude*q*(1.-2.*t)/span};
}

// 毛根は固定。先端のみ少し遅れて動く。短髪は動きを弱くする。
inline double TipAmount(double t,int portrait)
{
    if(!std::isfinite(t))return 0.;
    t=Limit(t,0.,1.);
    const double reach=portrait==3?.035:portrait==5?.38:portrait==4?.22:.13;
    return reach*t*t;
}
}
