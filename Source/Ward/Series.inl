// Use real match state and collision logic at fixed dt. Keep one match per tick so UE can retire actors.
void AWardHUD::SeriesStep(){
    static int Run=0;
    static FString Data=TEXT("Run,Variant,Job,Patient,Medical,Seconds,FirstPoint,PlayerDamage,CpuDamage,QuickKO,Calls,Knocks,PatientUses,PatientHits,CartUses,CartHits,StampUses,StampHits,Shots,PeakShots,EndHP,PrivateSeconds,CartSeconds,MemoryMiB\n");
    int Matches=90;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("WardLongSeries")))Matches=120;
#endif
    if(Run>=Matches){
        FFileHelper::SaveStringToFile(Data,*(FPaths::ProjectSavedDir()/TEXT("Series.csv")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));return;
    }
    int Seed=Run/3,Variant=Run%3;
    Test=true;Series=true;IdleTrial=Variant==2;NoCall=Variant==1;
    MatchRandom.Initialize(51833+Seed);
    Time=Seed*.541f; Lead=Seed%4;
    BeginRound(Seed%3);
    int First=-1,Peak=0,Calls=0;
    float Locked=0,CartSeconds=0;
    for(int Frame=0;Frame<2750&&Mode==1;Frame++){
        int Before=CallState;Time+=1.f/30;
        Play(1.f/30);
        if(First<0 && Points[0]+Points[1]>0)First=Points[0]>0?0:1;
        if(Before!=2&&CallState==2)Calls++;
        if(CallState==2)Locked+=1.f/30;
        if(People[0].Dash>0)CartSeconds+=1.f/30;
        Peak=FMath::Max(Peak,Shots.Num());
    }
    int Knocks=0;for(auto &P:People)Knocks+=P.Knocks;
    Data+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%.2f,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%d\n"),
        Seed,Variant,Choice,Points[0],Points[1],90-Left,First,Deal[0],Deal[1],RepeatKO,Calls,Knocks,
        Casts[0],Hits[0],Casts[1],Hits[1],Casts[2],Hits[2],ShotCount,Peak,int(People[0].HP),Locked,CartSeconds,
        int(FPlatformMemory::GetStats().UsedPhysical/(1024*1024)));
    Run++;
}
