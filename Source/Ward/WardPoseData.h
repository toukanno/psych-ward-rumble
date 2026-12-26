#pragma once
#include <array>

// Original procedural preview keyframes. Units are degrees and centimetres at the nominal scale.
// These are not motion-capture assets or finished gameplay animations.
namespace WardPose
{
enum Channel { Pitch, Roll, Height, Forward, ThighL, ThighR, ShinL, ShinR, ArmL, ArmR, ElbowL, ElbowR, Count };
using Sample = std::array<double, Count>;
constexpr int Actions=5;
constexpr Sample Keys[Actions][3]={
    // Sit: lower the hips, bend thighs forward, keep shins near vertical.
    {{0,0,0,0,0,0,0,0,5,5,8,8},{-12,0,-21,-7,47,47,-53,-53,22,22,25,25},{0,0,-39,-14,88,88,-88,-88,10,10,18,18}},
    // Stand: the reverse of the seated transition.
    {{0,0,-39,-14,88,88,-88,-88,10,10,18,18},{-12,0,-21,-7,47,47,-53,-53,22,22,25,25},{0,0,0,0,0,0,0,0,5,5,8,8}},
    // Lie onto a preview bed, ending face up.
    {{0,0,0,0,0,0,0,0,5,5,8,8},{48,0,40,38,18,18,-28,-28,28,28,20,20},{90,0,88,80,0,0,0,0,4,4,8,8}},
    // Roll over longitudinally while remaining on the bed.
    {{90,0,88,80,0,0,0,0,4,4,8,8},{90,45,90,80,10,25,-10,-25,35,12,55,25},{90,90,88,80,5,15,-8,-18,18,16,35,25}},
    // Pick up an object: bend knees and reach towards the floor.
    {{0,0,0,0,0,0,0,0,5,5,8,8},{-20,0,-19,-4,34,40,-55,-65,25,45,15,10},{-38,0,-42,-7,62,70,-91,-98,35,75,20,8}}
};

inline Sample At(int action,double phase)
{
    if(action<0||action>=Actions)action=0;
    phase=phase<0?0:phase>1?1:phase;
    int segment=phase<.5?0:1;
    double t=phase*2-segment;
    t=t*t*(3-2*t);
    Sample output{};
    for(int i=0;i<Count;++i)output[i]=Keys[action][segment][i]*(1-t)+Keys[action][segment+1][i]*t;
    return output;
}
}
