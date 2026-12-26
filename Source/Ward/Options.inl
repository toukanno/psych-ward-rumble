// Store a compact, versioned list in Saved. Never persist test fixtures.
namespace {
const TCHAR* WardNames[]={TEXT("悠"),TEXT("看護師"),TEXT("医師"),TEXT("誠"),TEXT("蓮"),TEXT("美咲")};
const TCHAR* OptionNames[]={TEXT("画面の揺れ"),TEXT("肩越しの画角"),TEXT("俯瞰の距離"),TEXT("肩の位置"),TEXT("自動旋回"),TEXT("効果音"),TEXT("文字サイズ"),TEXT("陣営の色"),TEXT("密会イベント"),TEXT("連射方式"),TEXT("練習モード"),TEXT("スティックの遊び"),TEXT("開始時の視点"),TEXT("上下反転"),TEXT("カメラ設定を初期化"),TEXT("グラフィック品質"),TEXT("演出軽減"),TEXT("照明モード"),TEXT("懐中電灯（肩越し）"),TEXT("映画風演出"),TEXT("窓の雨")};
constexpr int NumOptions=UE_ARRAY_COUNT(OptionNames);
constexpr int OptionMax[]={4,6,4,1,4,5,3,1,1,1,1,5,1,1,0,2,1,3,1,1,1};
constexpr int WardDefaults[]={4,3,2,1,3,5,1,0,1,0,0,2,0,0,0,2,0,0,0,0,0};
static float WardVolume=1;
}
void AWardHUD::Preferences(bool Write){
    FString Path=FPaths::ProjectSavedDir()/TEXT("NightShift-v1.ini");
    if(!Write){
        FString Data;TArray<FString> Items;
        if(!Test)FFileHelper::LoadFileToString(Data,*Path);
        Data.ParseIntoArray(Items,TEXT(","),false);
        for(int j=0;j<NumOptions;j++)
            Options[j]=(Items.IsValidIndex(j)&&Items[j].IsNumeric())?FMath::Clamp(FCString::Atoi(*Items[j]),0,OptionMax[j]):WardDefaults[j];
    } else if(!Test){
        FString Data;
        for(int j=0;j<NumOptions;j++)Data+=FString::FromInt(Options[j])+TEXT(",");
        FFileHelper::SaveStringToFile(Data,*Path);
    }
    ShakeLevel=Options[0]*.25f;ViewFov=62+Options[1]*4;Zoom=.9f+Options[2]*.05f;
    ShoulderSide=Options[3]?1.f:-1.f;
    TurnRate=Options[4]*82.f;WardVolume=Options[5]*.2f;
    TextSize=.93f+Options[6]*.07f;HighContrast=Options[7]!=0;
    NoCall=Options[8]==0;AutoFire=Options[9]!=0;
    Practice=Options[10]!=0;
    // QA retains the engine defaults unless benchmark quality was explicitly requested.
    int BenchQuality=-1;
    bool FixedQuality=FParse::Param(FCommandLine::Get(),TEXT("WardBench")) &&
        FParse::Value(FCommandLine::Get(),TEXT("WardBenchQuality="),BenchQuality) &&
        BenchQuality>=0 && BenchQuality<=2;
    if (FixedQuality)
        Options[15]=BenchQuality;
    if (Cam)
    {
        auto &Post = Cam->GetCameraComponent()->PostProcessSettings;
        Post.BloomIntensity=Options[16] ? .08f : .26f;
        Post.VignetteIntensity=Options[16] ? .10f : .27f;
        Post.bOverride_ColorSaturation=true;
        Post.ColorSaturation=decltype(Post.ColorSaturation)(Options[19] && !Options[16] ? .94 : 1., Options[19] && !Options[16] ? .96 : 1., 1., 1.);
        Post.bOverride_FilmGrainIntensity=true;
        Post.FilmGrainIntensity=Options[19] && !Options[16] ? .025f : 0.f;
    }
    ApplyLighting();
    if (Torch)
        Torch->SetCastShadows(Options[15] > 0);
    if (AtmosphericFog)
        AtmosphericFog->GetComponent()->SetFogDensity(Options[19] && !Options[16] ? .011f : 0.f);
    if (WindowSheen)
        WindowSheen->SetScalarParameterValue(TEXT("Haze"),Options[20] && !Options[16] ? .075f : .025f);
    if (!Test || FixedQuality)
    {
        ApplyDetailQuality();
        for (const TCHAR *Name : {TEXT("sg.ShadowQuality"),TEXT("sg.PostProcessQuality"),
             TEXT("sg.EffectsQuality"),TEXT("sg.TextureQuality"),TEXT("sg.AntiAliasingQuality")})
            if (auto *CVar=IConsoleManager::Get().FindConsoleVariable(Name))
                CVar->Set(Options[15], ECVF_SetByGameSetting);
    }
}
void AWardHUD::Settings(){
    auto Press=[this](FKey K){return PlayerOwner->WasInputKeyJustPressed(K);};
    if(Press(EKeys::Up)||Press(EKeys::Gamepad_DPad_Up))MenuIndex=(MenuIndex+NumOptions-1)%NumOptions;
    if(Press(EKeys::Down)||Press(EKeys::Gamepad_DPad_Down))MenuIndex=(MenuIndex+1)%NumOptions;
    int Step=int(Press(EKeys::Right)||Press(EKeys::Gamepad_DPad_Right)||Press(EKeys::Enter)||Press(EKeys::Gamepad_FaceButton_Bottom))-int(Press(EKeys::Left)||Press(EKeys::Gamepad_DPad_Left));
    if(!Step)return;
    if(MenuIndex==14){
        for(int j:{0,1,2,3,4,12,13})Options[j]=WardDefaults[j];
        CamPitch=0;
    }else{
        int Num=OptionMax[MenuIndex]+1;
        Options[MenuIndex]=(Options[MenuIndex]+Num+Step)%Num;
    }
    Preferences(true);
}
