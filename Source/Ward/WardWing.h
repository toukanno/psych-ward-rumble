#pragma once
#include <initializer_list>

// 西棟は肩越し視点の背景。対戦フロアには入れず、判定や部屋番号を増やさない。
// ゲームとテストが同じ配置データを通るよう、UE依存の描画処理はBays.inlに分離。
namespace WardWing
{
enum class Zone { Access, Exam, Courtyard, Dining, Wash };
constexpr int Plaster=0xd6d7ce, Tile=0xe3f2f6, Trim=0x95adc4, Wood=0xb79870, Teal=0x426e70;
constexpr int Graphite=0x263d48, Sky=0x203451, Distant=0x3d536b, Shadow=0x192b40;
constexpr int Lamp=0xffe0a5, Cool=0xa0cbe0;
constexpr int NearStart=1250, NearEnd=1550;
struct Piece
{
    Zone Area;
    double X,Y,Z,Depth,Width,Height;
    int Color;
    bool Detail;
    int Shape; // 0 箱、1 楕円、2 円柱
    double Roll;
    constexpr int Batch() const { return Color + (Shape<<24) + (int(Detail)<<26); }
    constexpr float Glow() const { return Color==Lamp ? 1.1f : Color==Cool ? .32f : 0.f; }
};

template<class Emit>
inline void Build(Emit Add)
{
    Zone Area=Zone::Access;
    auto Put=[&](double X,double Y,double Z,double D,double W,double H,int Color,
                 bool Detail=false,int Shape=0,double Roll=0.) {
        Add(Piece{Area,X,Y,Z,D,W,H,Color,Detail,Shape,Roll});
    };
    // 階段の踏面と連続手すり、閉じたエレベーターと階表示。
    Put(-1460,-990,171,12,560,342,Plaster);
    for (int N=0; N<11; ++N)
    {
        const double Y=-1247.+N*29, Top=(N+1)*17.;
        Put(-1260,Y,Top*.5,222,29,Top,Trim);
        Put(-1260,Y-12,Top+1,222,5,2,Tile,true);
        if (N%2==0) Put(-1154,Y,Top+44,5,5,88,Graphite);
    }
    Put(-1154,-1102,190,6,343,6,Graphite,false,0,-30.38);
    Put(-1240,-819,115,22,192,230,Graphite);
    for (int S : {-1,1}) Put(-1226,-819+S*41.,109,8,80,218,Trim);
    Put(-1223,-819,246,15,68,24,Graphite);
    for (int N=0;N<3;++N) Put(-1214,-819+N*12.-12,246,4,5,12,Lamp,true);
    Put(-1216,-925,117,10,15,41,Trim);
    Put(-1210,-925,120,3,6,6,Lamp,true);

    Area=Zone::Exam;
    for (int S : {-1,1})
    {
        Put(-1450,S*487.,165,12,438,330,Plaster);
        Put(-1441,S*487.,65,6,437,130,Teal);
        Put(-1436,S*487.,132,4,437,5,Wood);
        Put(-1336,S*268.,165,237,10,330,Plaster);
        Put(-1100,S*487.,290,28,438,54,Teal);
        Put(-1100,S*487.,260,12,278,4,Lamp);
        Put(-1100,S*701.,130,26,16,260,Plaster);
        Put(-1100,S*274.,130,26,16,260,Plaster);
    }
    // 診察台、枕、パーティションカーテン、視力表、モニターとワゴン。
    for (int S : {-1,1})
    {
        Put(-1210,-482+S*83.,34,64,6,68,Trim);
        Put(-1210,-482+S*83.,6,80,13,12,Graphite);
    }
    Put(-1210,-482,71,78,202,13,Trim);
    Put(-1210,-482,82,80,206,11,Teal);
    Put(-1210,-550,93,73,55,17,Tile,false,1);
    Put(-1210,-423,89,80,58,3,Tile);
    Put(-1300,-615,252,220,6,6,Trim);
    for(int N=0;N<8;++N) Put(-1390+N*10,-615+(N%2)*3,139,11,5,220,N%2 ? Teal:Trim);
    Put(-1435,-534,193,6,54,82,Tile);
    for(int N=0;N<5;++N)
        for(int J=0;J<=N;++J) Put(-1431,-534+(J-.5*N)*8,220-13*N,3,6-N*.65,8-N,Graphite,true);
    Put(-1435,-391,188,12,113,72,Graphite);
    Put(-1428,-391,188,3,101,59,Cool);
    for(int N=0; N<2; ++N)
    {
        Put(-1425,-418+N*54.,188,4,34,44,Distant,true,1);
        Put(-1130,-337,28+N*50,48,59,5,Trim);
        Put(-1130,-363+N*52.,43,4,4,82,Trim);
    }
    Put(-1130,-337,103,45,54,39,Plaster);
    Put(-1106,-337,103,5,43,27,Graphite);
    Put(-1102,-337,103,3,30,3,Cool,true);

    Area=Zone::Courtyard;
    // 近・遠の棟を別の奥行きに配置。窓枠の奥でカメラ移動に応じて視差が生じる。
    Put(-1535,0,173,8,547,346,Sky);
    for(int N=0;N<6;++N)
    {
        const double Y=-222.5+89*N, Height=152.+(N*71%104);
        Put(-1480,Y,Height*.5,38,88,Height,Distant);
        Put(-1480,Y,Height+3,41,89,6,Shadow);
        if(N%2==0) Put(-1480,Y,Height+14,25,34,17,Shadow);
        for(int Floor=0;Floor<4;++Floor)
            for(int Col=0;Col<3;++Col)
            {
                const int Code=(N*11+Floor*7+Col*5)%9;
                Put(-1459,Y+Col*24.-24,Height-20.-Floor*28,5,14,15,
                    Code<2 ? Lamp : Code==2 ? Cool : Shadow,Code>=3);
            }
    }
    // 陰になった渡り廊下の庇と支柱。遠景の小さな窓だけを距離で省略する。
    Put(-1300,0,89,48,528,13,Shadow);
    for(int N=-3;N<=3;++N) Put(-1300,N*83.,45,14,11,90,Shadow);
    Put(-1096,0,41,28,543,82,Teal);
    Put(-1095,0,84,36,543,5,Wood);
    Put(-1096,0,308,28,543,65,Plaster);
    for(int N=-2;N<=2;++N) Put(-1096,N*131.,181,16,8,190,Trim);
    Put(-1096,0,238,16,531,6,Trim);

    Area=Zone::Dining;
    // 食堂の配膳台、食器トレー、ベンチとテーブルを一体化。
    Put(-1395,482,44,83,352,88,Teal);
    Put(-1395,482,92,87,363,8,Wood);
    Put(-1395,482,143,80,353,6,Tile);
    for(int S : {-1,1})
    {
        Put(-1360,482+S*167.,119,6,6,46,Trim);
        Put(-1212,482+S*114.,36,77,7,72,Graphite);
    }
    for(int N=0;N<5;++N) Put(-1392,346+N*68.,103,52,50,13,Trim,true);
    Put(-1212,482,75,82,285,7,Wood);
    for(int S : {-1,1})
    {
        const double X=-1212.+S*69;
        Put(X,482,46,42,272,9,Teal);
        for(int J : {-1,1}) Put(X,482+J*98.,22,34,5,44,Graphite);
        for(int J=-1;J<=1;++J)
        {
            Put(-1212.+S*20,482+J*83.,80,34,55,3,Teal,true);
            Put(-1212.+S*21,476+J*83.,83,23,23,4,Tile,true,2);
            Put(-1212.+S*18,500+J*83.,87,10,10,12,Tile,true,2);
        }
    }
    Area=Zone::Wash;
    // 個室は施錠状態の扉のみ。洗面台は鏡、蛇口、排水管を分離。
    Put(-1460,990,171,12,560,342,Plaster);
    Put(-1240,1135,236,18,215,34,Teal);
    for(int N=0;N<2;++N)
    {
        const double Y=1080.+N*110;
        Put(-1250,Y,110,18,108,220,Teal);
        Put(-1239,Y,116,6,98,199,Plaster);
        Put(-1234,Y-34,110,7,6,19,Graphite,true);
        Put(-1234,Y,172,7,18,9,Teal,true);
    }
    Put(-1250,862,79,74,209,13,Tile);
    Put(-1290,862,134,10,211,154,Teal);
    for (int S : {-1,1})
    {
        double Y=862.+S*49;
        Put(-1281,Y,156,9,85,86,Cool);
        Put(-1238,Y,76,61,69,31,Tile,false,1);
        Put(-1237,Y,91,41,48,4,Trim,false,1);
        Put(-1269,Y,98,6,6,27,Trim,true);
        Put(-1258,Y,111,26,6,6,Trim,true);
        Put(-1238,Y,33,11,11,66,Trim,false,2);
    }
}
}
