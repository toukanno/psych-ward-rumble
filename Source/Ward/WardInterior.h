#pragma once

// 描画用の寸法（cm）。移動・当たり判定は Bays.inl 側のまま維持する。
namespace WardInterior
{
constexpr double FloorLeft = -1600., FloorRight = 1000.;
constexpr double FloorCenter = (FloorLeft + FloorRight) / 2.;
constexpr double FloorWidth = FloorRight - FloorLeft;
constexpr double HalfOpening = 110., BayHalfWidth = 265.;
constexpr double PanelWidth = BayHalfWidth - HalfOpening;
constexpr double PanelCenter = HalfOpening + PanelWidth / 2.;
constexpr double PostCenter = HalfOpening + 4.5;
constexpr double LinerFace = 255., RailCenter = LinerFace - 3.;
constexpr double GuideY = 617.;
struct GuideSpan
{
    double Left, Right;
};
// 各病室の開口部で案内帯を切り、両側の廊下の見通しを揃える。
constexpr GuideSpan Guides[] = {
    {-3 * BayHalfWidth, -2 * BayHalfWidth - HalfOpening}, {-2 * BayHalfWidth + HalfOpening, -HalfOpening},
    {HalfOpening, 2 * BayHalfWidth - HalfOpening}, {2 * BayHalfWidth + HalfOpening, 3 * BayHalfWidth}};

constexpr double CeilingFace = 362., PipeZ = 344., PipeY = 701.;
constexpr double WheelRadius = 9.5, MattressWidth = 104., MattressLength = 206.;
constexpr double SheetY = 1150., CoverLength = 55.;
constexpr double CabinetTop = 94., BookX = 18., BookY = 7., CupY = -17., LampX = -22.;
constexpr double FurnitureX = 854., FurnitureY = 1224.;
constexpr double CounterTop = 128., CounterBottom = 122.;
} // namespace WardInterior
