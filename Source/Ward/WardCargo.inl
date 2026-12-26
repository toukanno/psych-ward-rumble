#include "WardCargo.h"

namespace WardCargo
{
// 同じ形を荷台の部品と空中の演出に使う。Part は衝突なしで生成する。
template<class Emit>
inline void Pillow(int j, Emit emit)
{
    emit(V(17., 47., 16.), Fabric(j), 1);
    emit(V(15., 43.,  5.), 0xf2eee6, 0);
}

template<class Item>
inline void Place(Item &item, int j, double stature)
{
    const Pose pose = Sample(j, item.Age, stature);
    if (pose.Scale <= 0.)
    {
        item.Body->Destroy();
        item = Item{};
        return;
    }
    const V position = item.Origin + item.Toss*pose.Reach + V(0., 0., pose.Z);
    const R rotation(pose.Pitch, item.Toss.Rotation().Yaw + pose.Yaw, pose.Roll);
    item.Body->SetActorLocationAndRotation(position,rotation);
    item.Body->SetActorScale3D(V::OneVector*pose.Scale);
}
}

void AWardHUD::LoadCargo(FContender &F)
{
    if (Series || !F.Cart) return;
    for (int J=0; J<WardCargo::Count; ++J)
    {
        const V Offset(WardCargo::TrayX, 0., WardCargo::TrayZ(J));
        WardCargo::Pillow(J, [&](V Size, int Color, int Shape) {
            Part(F.Body, Offset, Size, Color, Shape, 0.f, F.Cart);
        });
    }
}

void AWardHUD::SpillCargo(int I)
{
    if (Series || I<0 || I>=6) return;
    const auto &F = People[I];
    if (F.Job!=1 || F.SpecialHit || F.Wait>0 || F.Drive.IsNearlyZero()) return;
    const double Yaw = F.Drive.Rotation().Yaw;
    auto Direction = [Yaw](double Angle) { return R(0., Yaw+Angle, 0.).RotateVector(V(1., 0., 0.)); };
    auto Clearance = [&](double Angle, double Range)
    {
        const V Ray = Direction(Angle);
        V End = F.P + Ray*Range;
        // 壁・家具に加え、ステージ外周も越えない。端点は同一の直線上で短くする。
        if (End.X < -710. || End.X > 708.)
            Range = (FMath::Clamp(End.X,-710.,708.) - F.P.X)/Ray.X;
        End = F.P + Ray*Range;
        if (End.Y < -1280. || End.Y > 1280.)
            Range = (FMath::Clamp(End.Y,-1280.,1280.) - F.P.Y)/Ray.Y;
        const float Contact = WallFraction(F.P,F.P + Ray*Range,WardCargo::Radius);
        return Contact <= 1.f ? FMath::Max(0., Range*Contact - 1.) : Range;
    };
    // 人物ごとに3枠を固定。再びぶつかっても古い演出を残さない。
    for (int J=0; J<WardCargo::Count; ++J)
    {
        auto &Item = Cargo[I*WardCargo::Count + J];
        if (Item.Body) Item.Body->Destroy();
        Item = FWardCargo{};
        const auto Path = WardCargo::Choose(J, Clearance);
        if (Path.Distance < 1.) continue;
        Item.Body = Root();
        Item.Origin = F.P;
        Item.Toss = Direction(Path.Angle)*Path.Distance;
        WardCargo::Pillow(J, [&](V Size, int Color, int Shape) {
            Part(Item.Body, V::ZeroVector, Size, Color, Shape);
        });
        WardCargo::Place(Item, J, F.BodyScale*1213.);
    }
}

void AWardHUD::StepCargo(float Dt)
{
    if (Series || !(Dt>0.f) || !std::isfinite(Dt)) return;
    int Slot = 0;
    for (auto &Item : Cargo)
    {
        if (Item.Body)
        {
            Item.Age += Dt;
            WardCargo::Place(Item, Slot%WardCargo::Count, People[Slot/WardCargo::Count].BodyScale*1213.);
        }
        ++Slot;
    }
}

void AWardHUD::ResetCargo()
{
    for (auto &Item : Cargo)
    {
        if (Item.Body) Item.Body->Destroy();
        Item = FWardCargo{};
    }
}
