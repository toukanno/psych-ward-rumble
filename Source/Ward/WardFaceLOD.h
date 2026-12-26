#pragma once
// Temporal LOD only: topology and the pinned neck ring never change.
// Hysteresis avoids repeated cadence changes near a distance threshold.
namespace WardFaceLOD
{
inline int Band(double cm,int previous,int quality)
{
    if(quality<0||quality>2) quality=2;
    if(previous<0||previous>2) previous=0;
    if(quality>0 && previous==2) previous=1;
    if(quality==0 && (cm>=1450. || (previous==2 && cm>1250.))) return 2;
    if(cm>=850. || (previous>=1 && cm>750.))return 1;
    return 0;
}
inline float Period(int band)
{
    return band==2?.100f:band==1?.066f:.033f;
}
}
