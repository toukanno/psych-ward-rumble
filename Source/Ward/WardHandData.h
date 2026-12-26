#pragma once
#include <array>
#include <cmath>

// Original hand-proportion blockout. Units are cm; not fitted to a production character.
namespace WardHand
{
struct Vec { double X,Y,Z; };
struct Digit { std::array<Vec,4> Joint{}; int Segments; double Width; };
constexpr double Ratios[6]={1,.96,1.03,1.06,1.02,.94};
constexpr double Length[5][3]={{3.1,2.5,0},{3.4,2.2,1.7},{3.8,2.5,1.9},{3.5,2.3,1.7},{2.8,1.8,1.45}};
constexpr double Width[5]={2.05,1.70,1.78,1.64,1.40};
constexpr double Offset[5]={-3.5,-2.45,-.65,1.12,2.75};
inline double Scale(int profile){return Ratios[profile>=0&&profile<6?profile:0];}
inline Digit Pose(int profile,int digit,int pose)
{
    if(digit<0||digit>4)digit=0;
    if(pose<0||pose>2)pose=0;
    const double s=Scale(profile);
    const bool thumb=digit==0;
    Digit d{};
    d.Segments=thumb?2:3;
    d.Width=Width[digit]*s;
    d.Joint[0]={0,Offset[digit]*s,(thumb?2.:5.)*s};
    constexpr double pi=3.14159265358979323846;
    const double flex[3][3]={{4,8,8},{24,35,22},{64,75,48}};
    double angle=0;
    double spread=(thumb?-36.:(digit-2)*4.)*pi/180.;
    for(int i=0;i<d.Segments;++i)
    {
        angle+=flex[pose][i]*pi/180.*(thumb?.49:1.);
        double l=Length[digit][i]*s;
        const Vec a=d.Joint[i];
        d.Joint[i+1]={a.X+l*std::sin(angle),a.Y+l*std::sin(spread)*std::cos(angle),
                      a.Z+l*std::cos(spread)*std::cos(angle)};
    }
    return d;
}
}
