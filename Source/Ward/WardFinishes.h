#pragma once
#include <cstdint>
#include <cstring>
#include <initializer_list>

namespace WardFinishes
{
constexpr int Brushed=0x95adc4, Grille=0x162237, Trim=0x9c9f99, Linen=0xd2dcda;
constexpr int TileA=0xa4aba0, TileB=0xabb3a9;
struct Response { float Metallic, Roughness; };
constexpr Response ForColor(int color)
{
    // 金属は磨き上げすぎず、床は隣り合うタイルで反射のぼけ方をわずかに変える。
    switch (color)
    {
        case Brushed: return {.88f,.29f};
        case 0x77817e: return {.75f,.37f};
        case TileA: return {0.f,.34f};
        case TileB: return {0.f,.38f};
        case 0xeee9da: case 0xe8e4d8: case 0xe5e3da:
        case 0xdedbd1: case 0xd6d7ce: return {0.f,.78f}; // 上壁・天井
        case 0x949f86: case 0x9cad9f: return {0.f,.47f}; // 腰壁の保護塗装
        case Linen: case 0x98b1b5: return {0.f,.84f};
        default: return {.03f,.51f};
    }
}

inline std::uint64_t PaintKey(int color,float glow)
{
    // 同色・同発光の部品は形状を問わず共用。小数点以下2桁で切り捨てると弱い発光が衝突する。
    static_assert(sizeof(float)==sizeof(std::uint32_t));
    std::uint32_t bits;
    std::memcpy(&bits,&glow,sizeof(bits));
    return std::uint64_t(color) | (std::uint64_t(bits)<<24);
}

enum class Area { Ceiling, Pipe, Mattress, Reception };
struct Piece
{
    Area Zone;
    double X,Y,Z,Depth,Width,Height;
    int Color,Shape;
    float Glow;
    double Roll;
    bool Overhead()const{return Zone==Area::Ceiling || Zone==Area::Pipe;}
    std::uint64_t Batch()const
    {
        return PaintKey(Color,Glow) | (std::uint64_t(Shape)<<56) | (std::uint64_t(Overhead())<<58);
    }
};

template<class Emit>
inline void Build(Emit emit)
{
    Area area=Area::Ceiling;
    auto put=[&](double x,double y,double z,double d,double w,double h,int color,
                 int shape=0,float glow=0.f,double roll=0.) {
        emit(Piece{area,x,y,z,d,w,h,color,shape,glow,roll});
    };
    // 既存の格子、照明器具、ルーバーは位置・形・発光を保ったまままとめる。
    put(-250,0,367,2740,2780,10,0xd6d7ce);
    for(int j=-13;j<=9;++j) put(j*108.,0,361,1,2690,2,Trim);
    for(int k=-12;k<=12;++k) put(-250,k*108.,361,2580,1,2,Trim);
    for(int j=-3;j<=1;++j)
        for(int k=-2;k<=2;++k)
        {
            const double x=j*432.+54, y=k*540.+54;
            put(x,y,357,46,154,6,0xb6b9bc);
            put(x,y,353,42,150,4,0x71828c);
            for(int s:{-1,1}) put(x+s*9,y,350,14,143,3,0xf7faff,0,3.8f);
            if(j%2==0)
            {
                put(x+108,y,357,54,54,7,Brushed);
                for(int h=-5;h<=5;++h) put(x+108+h*4,y,353,2,45,2,Grille);
            }
        }
    // 梁を避けて並走する配管。架台ごと天井の表示切替に従う。
    area=Area::Pipe;
    for(int x:{-941,686})
    {
        for(int s:{-1,1}) put(x+s*11,0,337,8,8,2600,Brushed,2,0.f,90);
        for(int k=-3;k<=3;++k)
        {
            put(x,k*400.,330,38,4,4,Trim);
            for(int s:{-1,1})
            {
                put(x+s*18,k*400.,347,2,4,30,Trim);
                put(x+s*11,k*400.,337,10,10,6,Grille,2,0.f,90);
            }
        }
    }
    area=Area::Mattress;
    for(int s:{-1,1})
        for(int j=-1;j<=1;++j)
        {
            const double x=j*530., y=s*1185.;
            // ベッド柵の内側にクッションと上下2本の玉縁を収める。
            put(x,y,71,109,216,18,Linen);
            put(x,y,81,106,212,2,0xe3f2f6);
            for(int side:{-1,1})
            {
                put(x+side*53,y,80,3.5,212,4,Linen,1);
                for(int z:{65,78}) put(x+side*54.5,y,z,1.2,206,1.4,0x98b1b5);
            }
        }
    area=Area::Reception;
    // 受付カウンターの見付け、巾木、記入用紙と卓上ベル。通行域とカメラ域の外。
    put(893,0,61,16,378,122,0x9cad9f);
    put(883,0,8,5,378,16,Brushed);
    for(int j=-2;j<=2;++j) put(884,j*90.,69,3,2,106,0xb99469);
    put(882,0,77,5,136,26,0x234748);
    for(int y:{-118,118})
    {
        put(895,y,129,35,26,2,0x537486);
        put(894,y,130.5,30,21,1,0xe3f2f6);
        put(895,y+7,131.6,20,1,1,Grille);
    }
    put(888,-27,129,14,14,2,Grille,2);
    put(888,-27,131,12,12,8,Brushed,1);
    put(888,-27,136,3,3,2,Brushed,2);
}
}
