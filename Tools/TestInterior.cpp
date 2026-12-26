// TestInterior.py が一時フォルダに展開したステージ生成式を cm 単位で検査する。
#include "../Source/Ward/WardInterior.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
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
// 文字の描画自体は行わず、実際の配置関数の登録結果を検査する。
using TCHAR=char;
#define TEXT(x) x
constexpr int EHTA_Center=1;
constexpr double PI=3.141592653589793;
namespace FMath {
double Cos(double a){return std::cos(a);}
double Sin(double a){return std::sin(a);}
}
namespace FText {
std::string FromString(const char *text){return text;}
std::string AsNumber(int n){return std::to_string(n);}
}
struct Pig {
    int value;
    explicit Pig(int v):value(v){}
    int ToFColorSRGB() const {return value;}
};
struct UTextRenderComponent
{
    Owner parent;
    V position{0,0,0},rotation{0,0,0};
    std::string message;
    double height=0.;
    int color=0;
    bool aligned=false,attached=false,registered=false;
    explicit UTextRenderComponent(Owner owner):parent(owner){}
    void SetupAttachment(Owner owner){attached=parent==owner;}
    void SetRelativeLocation(V v){position=v;}
    void SetRelativeRotation(R r){rotation=r;}
    void SetText(const std::string &s){message=s;}
    void SetHorizontalAlignment(int anchor){aligned=anchor==EHTA_Center;}
    void SetWorldSize(double h){height=h;}
    void SetTextRenderColor(int c){color=c;}
    void RegisterComponent(){registered=true;}
};
std::vector<UTextRenderComponent> Signs;
template<class T> T *NewObject(Owner owner){return &Signs.emplace_back(owner);}
struct Piece
{
    Owner Parent;
    V Center, Size;
    int Shape;
    double Bottom() const { return Center.Z - Size.Z * .5; }
    double Top() const { return Center.Z + Size.Z * .5; }
};
std::vector<Piece> Pieces;
void Part(Owner parent, V pos, V size, int, int shape = 0, float = 0, void * = nullptr, R rot = {0, 0, 0})
{
    // この抜粋に含まれるのは直角回転した円柱と無回転の基本形状のみ。
    if (rot == R(90, 0, 0)) size = V(size.Z, size.Y, size.X);
    else if (rot == R(0, 0, 90)) size = V(size.X, size.Z, size.Y);
    else assert(rot == R(0, 0, 0));
    assert(size.X > 0 && size.Y > 0 && size.Z > 0);
    Pieces.push_back({parent, pos, size, shape});
}
void B(V pos, V size, int color, int shape = 0, float glow = 0) { Part(Room, pos, size, color, shape, glow); }
void Light(V, int, float, float, bool) {}
std::vector<std::pair<V,V>> Windows;
void Window(V a, V b) {Windows.emplace_back(a,b);}
void Generate()
{
#include "StageGeometry.inl"
}
Piece At(Owner parent, V pos)
{
    for (const Piece &p : Pieces)
        if (p.Parent == parent && p.Center == pos) return p;
    assert(false && "Expected stage component missing");
    return {parent, pos, V(0, 0, 0),0};
}
void label(const std::string &message,Piece plate,R rotation,V position,double height,int color)
{
    int found=0;
    for (const auto &text:Signs)
        if(text.message==message)
        {
            ++found;
            assert(text.parent==plate.Parent && text.attached && text.aligned && text.registered);
            assert(text.rotation==rotation && text.position==position && text.color==color);
            assert(text.height==height && position.Z>=plate.Bottom() && position.Z+height<=plate.Top());
        }
    assert(found==1);
}

void fixtures()
{
    assert(Windows.size()==9);
    int side=0;
    for (auto [a,b]:Windows)
    {
        if (a.Y!=b.Y)continue;
        ++side;
        const double y=a.Y,sign=y>0?1.:-1.,center=(a.X+b.X)*.5;
        assert(std::abs(y)==1310. && (a.X-b.X)*sign==1020.);
        Piece post=At(Room,{center,y-sign*6,162});
        Piece cross=At(Room,{center,y-sign*6,222});
        Piece sill=At(Room,{center,y-sign*5,92});
        assert(post.Bottom()<sill.Bottom() && post.Top()>cross.Top());
        assert(post.Size.Y*.5>6. && cross.Size.Y*.5<6. && cross.Size.X==1010.);
        assert(sill.Size.X==std::abs(a.X-b.X) && sill.Size.Y*.5>5.);
    }
    assert(side==4);
    for (int s:{-1,1})
    {
        const Piece skirt=At(Room,{-260,s*1331.,4});
        const Piece wall=At(Room,{0,s*1336.,72});
        assert(skirt.Bottom()==0. && skirt.Top()==8.);
        assert(std::abs(skirt.Center.Y-wall.Center.Y)<(skirt.Size.Y+wall.Size.Y)*.5);
        const Piece board=At(Room,{923,s*560.,247});
        assert(board.Center.X-board.Size.X*.5-918.==1.5);
        label(s<0?"EXIT":"301 - 306",board,{0,180,0},{918,s*560.,238},s<0?20.:15.,Snow);
    }
    const Piece rim=At(Room,{916,0,281}),dial=At(Room,{911,0,281});
    assert(rim.Shape==2 && dial.Shape==2 && rim.Size==V(7,47,47) && dial.Size==V(3,42,42));
    assert(dial.Center.X+dial.Size.X*.5==rim.Center.X-rim.Size.X*.5);
    bool marks[12]={};
    for (const auto &p:Pieces)
        if(p.Parent==Room && p.Center.X==908 && std::abs(p.Center.Y)<22 && std::abs(p.Center.Z-281)<22)
        {
            const double y=p.Center.Y,z=p.Center.Z-281;
            assert(std::abs(std::hypot(y,z)-17.)<1.e-6);
            const int mark=(int(std::lround(std::atan2(y,z)*6./PI))+12)%12;
            assert(!marks[mark] && std::abs(y-17.*std::sin(mark*PI/6))<1.e-6);
            assert(std::abs(z-17.*std::cos(mark*PI/6))<1.e-6);
            marks[mark]=true;
        }
    for (bool present:marks)assert(present);
    const Piece up=At(Room,{906,0,286}),right=At(Room,{905,5,281});
    assert(up.Bottom()<=281 && up.Top()<298 && right.Size.Y*.5>=5. && right.Size.Y*.5+5.<17.);
    assert(up.Size.Z>up.Size.Y && right.Size.Y>right.Size.Z);
}
int main()
{
    using namespace WardInterior;
    Generate();
    fixtures();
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
        const Piece plate=At(Dividers,door+V(0,-s*18,267));
        assert(23.-18.-plate.Size.Y*.5==2.);
        label(std::to_string(301+i),plate,{0,-s*90,0},door+V(0,-s*23,260),15,Ink);
        const Piece board=At(Dividers,door+V(255,s*180,200));
        const Piece paper=At(Dividers,door+V(252,s*180,212));
        assert(board.Center.X-board.Size.X*.5==paper.Center.X+paper.Size.X*.5);
        assert(paper.Bottom()>board.Bottom() && paper.Top()<board.Top() && paper.Size.Y<board.Size.Y);
        for(int row=0;row<4;++row)
        {
            auto line=At(Dividers,door+V(250.5,s*180,204+row*5));
            assert(line.Center.X+line.Size.X*.5==paper.Center.X-paper.Size.X*.5);
            assert(line.Bottom()>paper.Bottom() && line.Top()<paper.Top() && line.Size.Y<paper.Size.Y);
        }
        const Piece pillow=At(Room,{door.X,s*1255,87});
        assert(pillow.Shape==1 && pillow.Bottom()<bed.Top() && pillow.Top()>bed.Top());
        assert(70.+pillow.Size.Y*.5<bed.Size.Y*.5 && pillow.Size.X<bed.Size.X);
        for (int j : {-1, 1})
        {
            const Piece edge=At(Room,{door.X+j*52,s*1185,76});
            assert(edge.Size.Y==203 && edge.Size.Y<bed.Size.Y && edge.Size.X==1.4);
            assert(edge.Top()<bed.Top() && edge.Bottom()>bed.Bottom());
            const Piece curve=At(Room,{door.X+j*38,s*1255,86});
            assert(curve.Shape==1 && curve.Bottom()<bed.Top() && curve.Top()>bed.Top());
            assert(38.+curve.Size.X*.5<=pillow.Size.X*.5 && curve.Size.Y<pillow.Size.Y);
            const Piece liner=At(Dividers,door+V(j*(LinerFace+1),s*304,44));
            const Piece skirting=At(Dividers,door+V(j*(LinerFace-2),s*302,5));
            assert(skirting.Bottom()==0 && skirting.Top()==10);
            assert(std::abs(liner.Center.X-skirting.Center.X)==(liner.Size.X+skirting.Size.X)*.5);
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
    std::puts("6 room labels, 12 mattress trims, 6 pillows + 12 ends, 4 side windows, 14 skirtings, 12 clock marks + 2 hands, EXIT + directions, 6 boards + 24 lines");
}
