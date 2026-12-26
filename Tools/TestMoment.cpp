#include "MomentStub.h"
#include "../Source/Ward/WardMoment.inl"
#include <cassert>
#include <cmath>
#include <iostream>

using WardMoment::Kind;

static void WindowAndPriority()
{
    using namespace WardMoment;
    Tape<int> film;
    for(int tick=0;tick<=3600;++tick)
    {
        const double now=tick/240.;
        if(tick==700)assert(film.Mark(Kind::Knockout,now));
        if(tick==2401)assert(film.Mark(Kind::Spill,now));
        if(tick==2500)assert(!film.Mark(Kind::Return,now));
        if(tick==2600)assert(!film.Mark(Kind::Spill,now));
        film.Add(now,tick);
        film.Add(film.History.back().Second,-1,true); // 同時刻の二重登録を拒否。
        assert(film.History.size()<=HistoryLimit && film.Clip.size()<=ClipLimit);
    }
    assert(film.Ready() && film.Best==Kind::Spill && film.At==2401/240.);
    assert(film.Clip.front().Second>=film.At-Before && film.Clip.front().Second<=film.At-Before+Interval);
    assert(film.Clip.back().Second<=film.At+After && film.Clip.back().Second>=film.At+After-Interval);
    int last=-1;
    bool hasEvent=false;
    for(const auto &s:film.Clip){
        assert(s.Scene>last);
        if(s.Scene==2401)hasEvent=true;
        last=s.Scene;
    }
    assert(hasEvent && film.Index(-1.)==0 && film.Index(99.)==film.Clip.size()-1);
    assert(std::abs(film.Length()*PlaybackSpeed-(film.Clip.back().Second-film.Clip.front().Second))<1.e-9);
    Tape<int> dense;
    for(int i=0;i<200;++i){
        if(i==80)dense.Mark(Kind::Rally,.08);
        dense.Add(i*.001,i,true);
    }
    assert(dense.History.size()==HistoryLimit && dense.Clip.size()==ClipLimit);
}

static void Playback()
{
    AWardHUD game;
    auto &p=game.People[0];
    p.Cart=game.Root();
    p.QuiltRoot=game.Root();
    p.Body->Pose.Id=10; p.Elbows[1]->Pose.Id=11; p.QuiltRoot->Pose.Id=12;
    p.Secondary.Offset=.25;
    game.Curtain->Pose.Id=13;
    game.BehindCurtain[1]=true;
    auto *live=game.Cargo[2].Body=game.Root();
    live->Pose.Id=14;
    game.Shots.Add({game.Root(),-3,false});
    game.Shots.Add({game.Root(),0,false});
    game.Shots.back().Body->Hidden=true;
    game.MarkMoment(Kind::Return,{1.,0.,0.});
    game.RecordMoment();
    game.ToggleMoment();
    assert(!game.ViewingMoment());
    game.RoundTime=.1;
    p.Body->Pose.Id=20; p.Elbows[1]->Pose.Id=21; p.QuiltRoot->Pose.Id=22;
    p.Secondary.Offset=.75;
    p.Cart->Hidden=p.QuiltRoot->Hidden=p.Body->Hidden=true;
    game.Curtain->Hidden=true;
    game.Curtain->Pose.Id=23;
    live->Pose.Id=24;
    game.BehindCurtain[1]=false;
    game.MarkMoment(Kind::Knockout,{2.,0.,0.});
    game.RecordMoment();
    game.ToggleMoment();
    assert(!game.ViewingMoment()); // 試合中は再生しない。
    game.Mode=2;
    auto &h=*game.Highlights;
    assert(h.Focus.X==1. && h.Film.Clip.front().Scene.Props.Num()==2);
    game.ToggleMoment();
    game.StepMoment(.15f);
    assert(game.ViewingMoment() && live->Hidden && game.Shots[0].Body->Hidden);
    assert(p.Body->Pose.Id==10 && !p.Body->Hidden && game.People[1].Body->Hidden);
    assert(p.Elbows[1]->Pose.Id==11 && p.QuiltRoot->Pose.Id==12 && p.Secondary.Offset==.25);
    assert(!p.Cart->Hidden && !p.QuiltRoot->Hidden && !game.Curtain->Hidden && game.Curtain->Pose.Id==13);
    assert(h.Copies.Num()==2);
    auto *copy=h.Copies.FindOrAdd(5).at(0);
    assert(copy!=live && copy->Pose.Id==14);
    auto restored=[&]{
        assert(!game.ViewingMoment() && !live->Hidden && !game.Shots[0].Body->Hidden && game.Shots[1].Body->Hidden);
        assert(p.Body->Pose.Id==20 && p.Body->Hidden && !game.People[1].Body->Hidden);
        assert(p.Elbows[1]->Pose.Id==21 && p.QuiltRoot->Pose.Id==22 && p.Secondary.Offset==.75);
        assert(p.Cart->Hidden && p.QuiltRoot->Hidden && game.Curtain->Hidden && game.Curtain->Pose.Id==23);
        assert(live->Pose.Id==24 && !live->Destroyed && game.Shots.Num()==2);
    };
    game.ToggleMoment(); // 手動キャンセル
    restored();
    assert(copy->Destroyed && h.Copies.empty() && h.Concealed.empty());
    game.ToggleMoment();
    game.StepMoment(.15f);
    copy=h.Copies.FindOrAdd(5).at(0);
    game.StepMoment(1.f);
    assert(h.Copies.FindOrAdd(5).Num()==1 && copy->Pose.Id==24);
    game.StepMoment(.01f); // 自動終了
    restored();
    assert(copy->Destroyed && h.Copies.empty());
    game.ToggleMoment();
    game.StepMoment(.01f);
    game.ResetMoments();
    restored();
    assert(!game.Highlights);
}

int main()
{
    WindowAndPriority();
    Playback();
    AWardHUD game;
    for(bool *flag:{&game.Test,&game.Series,&game.Practice}){
        *flag=true;
        game.MarkMoment(Kind::Spill,{});
        game.RecordMoment();
        assert(!game.Highlights);
        *flag=false;
    }
    for(int i=0;i<80;++i)game.Shots.Add({game.Root(),0,false});
    game.RecordMoment();
    game.RoundTime=.01;
    game.Mode=2;
    game.RecordMoment();
    const auto &film=game.Highlights->Film;
    assert(film.Best==Kind::Rally && film.Ready() && film.Clip.back().Scene.Props.Num()==64);
    std::cout << "Moment tape, priority, actor restoration and cleanup passed\n";
}
