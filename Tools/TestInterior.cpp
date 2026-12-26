// TestInterior.py が一時フォルダに展開したステージ生成式を cm 単位で検査する。
#include "../Source/Ward/WardInterior.h"
#include <cassert>
#include <cmath>
#include <vector>

struct V
{
    double X, Y, Z;
    V(double x, double y, double z) : X(x), Y(y), Z(z) {}
    V operator+(V b) const { return {X + b.X, Y + b.Y, Z + b.Z}; }
    V operator-(V b) const { return {X - b.X, Y - b.Y, Z - b.Z}; }
    bool operator==(V b) const { return X == b.X && Y == b.Y && Z == b.Z; }
};
using R = V;
#include "StageDoors.inl"

enum Owner { Room, Ceiling, Dividers };
constexpr int Ink = 1, Steel = 2, Snow = 3;
struct Piece
{
    Owner Parent;
    V Center, Size;
    double Bottom() const { return Center.Z - Size.Z * .5; }
    double Top() const { return Center.Z + Size.Z * .5; }
};
std::vector<Piece> Pieces;
void Part(Owner parent, V pos, V size, int, int = 0, float = 0, void * = nullptr, R rot = {0, 0, 0})
{
    // この抜粋に含まれるのは直角回転した円柱と無回転の基本形状のみ。
    if (rot == R(90, 0, 0)) size = V(size.Z, size.Y, size.X);
    else if (rot == R(0, 0, 90)) size = V(size.X, size.Z, size.Y);
    else assert(rot == R(0, 0, 0));
    assert(size.X > 0 && size.Y > 0 && size.Z > 0);
    Pieces.push_back({parent, pos, size});
}
void B(V pos, V size, int color, int shape = 0, float glow = 0) { Part(Room, pos, size, color, shape, glow); }
void Light(V, int, float, float, bool) {}
void Window(V, V) {}
void Generate()
{
#include "StageGeometry.inl"
}
Piece At(Owner parent, V pos)
{
    for (const Piece &p : Pieces)
        if (p.Parent == parent && p.Center == pos) return p;
    assert(false && "Expected stage component missing");
    return {parent, pos, V(0, 0, 0)};
}
int main()
{
    using namespace WardInterior;
    Generate();
    const Piece floor = At(Room, {FloorCenter, 0, -9.2});
    assert(std::abs(floor.Top() + .2) < 1.e-6);
    assert(floor.Center.X - floor.Size.X / 2 == -1600 && floor.Center.X + floor.Size.X / 2 == 1000);
    assert(GuideY - 2.5 > 553 + 29 && GuideY + 2.5 < 684 - 27.5);
    for (int i = 0; i < 6; ++i)
    {
        const V door = Door(i);
        const double s = i < 3 ? -1 : 1;
        assert(Guides[i % 3].Right == door.X - 110 && Guides[i % 3 + 1].Left == door.X + 110);
        const Piece bed = At(Room, {door.X, s * 1185, 72});
        assert(bed.Size.X < 2 * (55 - 2.5) && bed.Size.Y / 2 < 107 - 3.5);
        for (int j : {-1, 1})
        {
            const Piece post = At(Dividers, door + V(j * PostCenter, 0, 119));
            assert(PostCenter - post.Size.X * .5 == 110);
            const Piece wall = At(Dividers, door + V(j * PanelCenter, 0, 156));
            assert(PanelCenter - wall.Size.X * .5 == 110 && PanelCenter + wall.Size.X * .5 == 265);
            const Piece rail = At(Dividers, door + V(j * RailCenter, s * 309, 98));
            const Piece mount = At(Dividers, door + V(j * LinerFace, s * 309, 97));
            assert(LinerFace + mount.Size.X * .5 >= 257);
            assert(LinerFace - mount.Size.X * .5 < RailCenter + rail.Size.X * .5);
            for (int h : {-1, 1})
            {
                assert(At(Room, {door.X + j * 42, s * 1185 + h * 85, WheelRadius}).Bottom() == 0);
                const Piece support = At(Room, {door.X + j * 56, s * 1185 + h * 72, 82});
                assert(56 - support.Size.X * .5 > bed.Size.X * .5 && 56 + support.Size.X * .5 <= 59);
                assert(support.Bottom() < At(Room, {door.X, s * 1185, 55}).Top());
                assert(support.Top() > At(Room, {door.X + j * 55, s * 1185, 103}).Bottom());
            }
        }
        const Piece base = At(Room, {door.X + 85, s * 1185, 2.5});
        assert(base.Bottom() == 0 && base.Size.X <= 12 && base.Size.Y <= 16);
        const V cabinet(door.X - 163, s * 1226, 0);
        const Piece top = At(Room, cabinet + V(0, 0, 91));
        const Piece book = At(Room, cabinet + V(BookX, s * BookY, 95.5));
        const Piece cup = At(Room, cabinet + V(0, s * CupY, 104.5));
        const Piece lamp = At(Room, cabinet + V(LampX, s * BookY, 132));
        assert(book.Bottom() == top.Top() && cup.Bottom() == top.Top());
        assert(std::abs(book.Center.Y - cup.Center.Y) > (book.Size.Y + cup.Size.Y) / 2);
        assert(std::abs(lamp.Center.X - book.Center.X) > (lamp.Size.X + book.Size.X) / 2);
        for (const Piece &p : {book, cup, lamp})
        {
            assert(std::abs(p.Center.X - cabinet.X) + p.Size.X / 2 <= top.Size.X / 2);
            assert(std::abs(p.Center.Y - cabinet.Y) + p.Size.Y / 2 <= top.Size.Y / 2);
        }
    }
    assert(At(Ceiling, {54, 54, 359}).Top() == CeilingFace);
    assert(At(Ceiling, {162, 54, 358.5}).Top() == CeilingFace);
    for (int s : {-1, 1})
    {
        const Piece pipe = At(Ceiling, {0, s * PipeY, PipeZ});
        const Piece bracket = At(Ceiling, {0, s * PipeY, 353});
        assert(pipe.Size.X == 1560 && bracket.Bottom() <= pipe.Top() && bracket.Top() == CeilingFace);
        assert(PipeY - pipe.Size.Y / 2 > 594 + 77 && PipeY + pipe.Size.Y / 2 < 730 - 13);
        for (int j : {-1, 1})
            assert(At(Room, {FurnitureX + j * 19, FurnitureY + s * 29, 6}).Bottom() == 0);
    }
    assert(FurnitureX - 28 > 786 && FurnitureY - 48 > 892 + 3 * 72 + 36 && FurnitureY + 48 < 1296.5);
    assert(At(Room, {FurnitureX, -FurnitureY, 24}).Bottom() == 0);
    assert(At(Room, {901, 0, 61}).Top() == At(Room, {900, 0, 125}).Bottom());
    assert(At(Room, {891, 62, 129}).Bottom() == CounterTop);
}
