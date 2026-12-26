#pragma once
#include <algorithm>
#include <cstddef>
#include <deque>
#include <vector>

// 試合時刻で前後の姿勢を切り取る。描画フレーム数やポーズ時間には依存しない。
namespace WardMoment
{
enum class Kind { None, Rally, Knockout, Fountain, Patrol, Approved, Rejected, Return, Spill };
constexpr double Before=1.45, After=1.15, Interval=1./30.;
constexpr std::size_t HistoryLimit=48, ClipLimit=86;
constexpr double PlaybackSpeed=.75;

template<class Frame> struct Tape
{
    struct Sample {double Second; Frame Scene;};
    std::deque<Sample> History;
    std::vector<Sample> Clip;
    Kind Best=Kind::None;
    double At=-1.;
    bool Mark(Kind event,double now)
    {
        if(event==Kind::None || event<=Best)return false;
        Best=event;
        At=now;
        Clip.clear();
        Clip.reserve(ClipLimit);
        for(const auto &entry:History)
            if(entry.Second>=now-Before && entry.Second<now)Clip.push_back(entry);
        return true;
    }
    bool Due(double now) const
    {
        return History.empty() || (now>History.back().Second &&
            (now-History.back().Second>=Interval-.00001 || At>History.back().Second));
    }
    void Add(double now,const Frame &frame,bool finalFrame=false)
    {
        if(!History.empty() && now<=History.back().Second)return;
        if(!finalFrame && !Due(now))return;
        History.push_back({now,frame});
        while(History.size()>HistoryLimit || History.front().Second<now-Before)History.pop_front();
        if(Best!=Kind::None && now>=At && now<=At+After && Clip.size()<ClipLimit)Clip.push_back(History.back());
    }
    bool Ready() const {return Clip.size()>=2 && Clip.back().Second>Clip.front().Second;}
    double Length() const {return Ready()?(Clip.back().Second-Clip.front().Second)/PlaybackSpeed:0.;}
    std::size_t Index(double elapsed) const
    {
        if(!Ready() || elapsed<=0.)return 0;
        const double now=Clip.front().Second+elapsed*PlaybackSpeed;
        auto it=std::upper_bound(Clip.begin(),Clip.end(),now,[](double t,const Sample& s){return t<s.Second;});
        return it==Clip.begin()?0:std::size_t(it-Clip.begin()-1);
    }
};
}
