// 90 real simulation runs: three difficulties, two stages, three presets, five seeds.
// One complete match per draw tick; no animation work in series mode.
void AWardHUD::MatrixStep()
{
    static int Run=0;
    static FString Data=TEXT("Run,Difficulty,Arena,Preset,Seed,Role,Patient,Medical,Elapsed,Remaining,Target,Duration,Finished,Finite,QuickKO,Shots,PeakShots,PlayerDamage,CpuDamage\n");
    if(Run>=90)
    {
        FFileHelper::SaveStringToFile(Data,*(FPaths::ProjectSavedDir()/TEXT("Matrix.csv")));
        FPlatformMisc::RequestExit(false);
        return;
    }
    Matrix=Series=Test=true;
    IdleTrial=false;Practice=false;NoCall=false;
    const int SeedIndex=Run%5, Preset=(Run/5)%3, Arena=(Run/15)%2, Difficulty=Run/30;
    Options[15]=Difficulty;Options[16]=Preset;Options[17]=Arena;
    MatchCode=51833+SeedIndex;MatchRandom.Initialize(MatchCode);
    Time=0;Lead=SeedIndex%4;
    BeginRound(SeedIndex%3);
    int Peak=0;bool Finite=true;
    for(int Frame=0;Frame<RoundDuration*30+5&&Mode==1;++Frame)
    {
        Play(1.f/30);Peak=FMath::Max(Peak,Shots.Num());
        for(const auto &P:People)Finite&=!P.P.ContainsNaN()&&!P.V.ContainsNaN()&&FMath::IsFinite(P.HP);
    }
    Data+=FString::Printf(TEXT("%d,%d,%d,%d,%d,%d,%d,%d,%.3f,%.3f,%d,%d,%d,%d,%d,%d,%d,%d,%d\n"),
        Run,Difficulty,Arena,Preset,MatchCode,Choice,Points[0],Points[1],RoundTime,Left,RoundTarget,RoundDuration,
        int(Mode==2),int(Finite),RepeatKO,ShotCount,Peak,Deal[0],Deal[1]);
    ++Run;
}
