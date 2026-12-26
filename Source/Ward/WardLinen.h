#pragma once
#include <algorithm>
#include <cmath>

namespace WardLinen
{
// 生成は病棟の組み立て時に一度だけ。シーツ、縁取り、部屋別の帯を同一曲面で分ける。
constexpr int Beds=6, Sections=Beds+2;
constexpr int Colors[Sections]={0x98b1b5,0xd2dcda,0x4e9491,0xe59955,0x697dbc,0xd2ac53,0xaf6991,0x5b9074};
// 玉縁と垂れ下がる四辺だけ頂点間隔を詰める。単位はcm。
constexpr double Xs[]={-49.5,-48.8,-47,-45,-43,-37,-29,-21,-14,-7,0,7,14,21,29,37,43,45,47,48.8,49.5};
constexpr double Ys[]={-67,-66,-63,-59,-52,-46,-40,-34,-28,-26,-20,-10,0,10,20,26,28,34,40,46,52,59,63,66,67};
constexpr int Columns=sizeof(Xs)/sizeof(Xs[0]), Rows=sizeof(Ys)/sizeof(Ys[0]);
constexpr int Points=Columns*Rows;
struct Vertex
{
    double X,Y,Z,NX,NY,NZ,U,V;
};

inline double Edge(double distance)
{
    const double t=std::clamp(1.-distance/7.,0.,1.);
    return std::sqrt(1.-t*t);
}

inline double Crease(double distance)
{
    // 盛り上がりに寄り添う浅い谷。照明方向が変わっても法線から陰影が出る。
    const double r=distance/5.5;
    return 2.1*std::exp(-r*r)-.75*std::exp(-(r-1.25)*(r-1.25));
}

inline double Height(int bed,double x,double y)
{
    const double phase=bed*1.37;
    const double hem=Edge(49.5-std::abs(x))*Edge(67.-std::abs(y));
    const double upper=Crease(y-42.+.17*x+4.*std::sin(x*.07+phase));
    const double lower=Crease(y+45.-.21*x-3.*std::cos(x*.08+phase));
    const double tuck=Crease(x-18.*std::sin(phase)-.19*y+3.*std::cos(y*.11));
    const double band=std::clamp((30.-std::abs(y))*.25,0.,1.);
    // 周囲はマットレス面(z=82)の下まで巻き、帯は端だけ少し厚くする。
    return 81.5+hem*(10.2+upper+.86*lower+.51*tuck+band*(1.7+.42*std::exp(-std::pow((std::abs(y)-26.)/2.,2))));
}

template<class AddVertex,class AddTriangle>
void Build(int bed,double centerX,double side,AddVertex addVertex,AddTriangle addTriangle)
{
    Vertex points[Points]{};
    for(int row=0;row<Rows;++row)
        for(int col=0;col<Columns;++col)
        {
            const double x=Xs[col], y=Ys[row];
            points[row*Columns+col]={centerX+x,side*(1150.+y),Height(bed,x,y),0.,0.,1.,
                                     (x+49.5)/99.,(y+67.)/134.};
        }
    // 材質境界をまたいで法線を計算してから、境界の頂点だけを各セクションに複製する。
    for(int row=0;row<Rows;++row)
        for(int col=0;col<Columns;++col)
        {
            const int i=row*Columns+col;
            auto &p=points[i];
            const auto &l=points[col?i-1:i], &r=points[col+1<Columns?i+1:i];
            const auto &a=points[row?i-Columns:i], &b=points[row+1<Rows?i+Columns:i];
            const double nx=(l.Z-r.Z)/(r.X-l.X), ny=(a.Z-b.Z)/(b.Y-a.Y);
            p.NZ=1./std::sqrt(nx*nx+ny*ny+1.);
            p.NX=nx*p.NZ;
            p.NY=ny*p.NZ;
        }
    int used[3][Points]{};
    for(int row=0;row<Rows-1;++row)
        for(int col=0;col<Columns-1;++col)
        {
            const double x=std::abs(Xs[col]+Xs[col+1])*.5, y=std::abs(Ys[row]+Ys[row+1])*.5;
            const bool seam=(x>43. && x<45.) || (x<=43. && y>26.);
            const int material=y>=28.?0:seam?1:2;
            const int section=material==2?bed+2:material;
            auto index=[&](int vertex){
                int &slot=used[material][vertex];
                if(!slot) slot=1+addVertex(section,points[vertex]);
                return slot-1;
            };
            const int i=row*Columns+col;
            const int a=index(i), b=index(i+1), c=index(i+Columns), d=index(i+Columns+1);
            // UEの表面は時計回り。対面側の病床ではY反転に合わせて頂点順も反転。
            if(side>0)
            {
                addTriangle(section,a,c,b);
                addTriangle(section,b,c,d);
            }
            else
            {
                addTriangle(section,a,b,c);
                addTriangle(section,b,d,c);
            }
        }
}
}
