// v1は上書きせず、変更時のみ統合版v2として保存する。自動テストは完全に隔離する。
#include "SettingsRules.h"
namespace {
const TCHAR* WardNames[]={TEXT("悠"),TEXT("看護師"),TEXT("医師"),TEXT("誠"),TEXT("蓮"),TEXT("美咲")};
const TCHAR* OptionNames[]={TEXT("画面の揺れ"),TEXT("肩越しの画角"),TEXT("俯瞰の距離"),TEXT("肩の位置"),TEXT("自動旋回"),TEXT("効果音"),TEXT("文字サイズ"),TEXT("陣営の色"),TEXT("密会イベント"),TEXT("連射方式"),TEXT("練習モード"),TEXT("スティックの遊び"),TEXT("開始時の視点"),TEXT("上下反転"),TEXT("カメラ設定を初期化"),TEXT("CPU難易度"),TEXT("試合ルール（次戦）"),TEXT("ステージ（次戦）"),
    TEXT("グラフィック品質"),TEXT("演出軽減"),TEXT("照明モード"),TEXT("懐中電灯（肩越し）"),TEXT("映画風演出"),TEXT("窓の雨")};
constexpr int NumOptions=UE_ARRAY_COUNT(OptionNames);
constexpr auto &OptionMax=WardSettings::Limits;
constexpr auto &WardDefaults=WardSettings::Defaults;
static_assert(NumOptions == UE_ARRAY_COUNT(OptionMax) && NumOptions == UE_ARRAY_COUNT(WardDefaults));
static float WardVolume=1;
}
void AWardHUD::Preferences(bool Write){
    static_assert(UE_ARRAY_COUNT(Options) == NumOptions);
    const FString Path=FPaths::ProjectSavedDir()/TEXT("NightShift-v2.ini");
    if(!Write){
        FString Data;
        auto Layout = WardSettings::Layout::Unified;
        if (!Test && !FFileHelper::LoadFileToString(Data, *Path))
        {
            const FString OldPath = FPaths::ProjectSavedDir()/TEXT("NightShift-v1.ini");
            FFileHelper::LoadFileToString(Data, *OldPath);
            Layout = FParse::Param(FCommandLine::Get(), TEXT("WardLegacyGraphics"))
                ? WardSettings::Layout::LegacyGraphics : WardSettings::Layout::LegacyAuto;
        }
        WardSettings::ReadOptions(TCHAR_TO_UTF8(*Data), Options, Layout);
    } else if(!Test){
        FString Data;
        for(int j=0;j<NumOptions;j++)Data+=FString::FromInt(Options[j])+TEXT(",");
        PreferencesSaved=WardStoreText(Data,Path);
    }
    ShakeLevel=Options[0]*.25f;ViewFov=62+Options[1]*4;Zoom=.9f+Options[2]*.05f;
    ShoulderSide=Options[3]?1.f:-1.f;
    TurnRate=Options[4]*82.f;WardVolume=Options[5]*.2f;
    TextSize=.93f+Options[6]*.07f;HighContrast=Options[7]!=0;
    NoCall=Options[8]==0;AutoFire=Options[9]!=0;
    Practice=Options[10]!=0;
    // ベンチマークの設定を照明とポストプロセスの適用前に確定する。
    int BenchQuality=-1;
    const bool FixedQuality=Test && FParse::Param(FCommandLine::Get(),TEXT("WardBench")) &&
        FParse::Value(FCommandLine::Get(),TEXT("WardBenchQuality="),BenchQuality) &&
        BenchQuality>=0 && BenchQuality<=2;
    if (FixedQuality) Options[18]=BenchQuality;
    const bool Reduced=Options[19]!=0;
    const bool Cinematic=Options[22] && !Reduced;
    if (Cam)
    {
        auto &Post = Cam->GetCameraComponent()->PostProcessSettings;
        Post.BloomIntensity=Reduced ? .08f : .26f;
        Post.bOverride_MotionBlurAmount=true;
        Post.MotionBlurAmount=WardLens::Blur(FParse::Param(FCommandLine::Get(),TEXT("WardMotionBlur")),
                                              Cinematic,Reduced,Options[18]);
        Post.VignetteIntensity=Reduced ? .10f : .27f;
        Post.bOverride_ColorSaturation=true;
        Post.ColorSaturation=FVector4(Cinematic ? .94 : 1., Cinematic ? .96 : 1., 1., 1.);
        Post.bOverride_FilmGrainIntensity=true;
        Post.FilmGrainIntensity=Cinematic ? .025f : 0.f;
        // 映画風かつ高品質の場合だけ奥行きの表現を加える。演出軽減時は解除。
        const bool UseFocus=Cinematic && Options[18]==2;
        Post.bOverride_DepthOfFieldFocalDistance=UseFocus;
        Post.bOverride_DepthOfFieldFstop=UseFocus;
        Post.DepthOfFieldFocalDistance=UseFocus ? 450.f : 0.f;
        Post.DepthOfFieldFstop=5.6f;
    }
    ApplyLighting();
    ApplyDetailQuality();
    if (Torch)
        Torch->SetCastShadows(Options[18] > 0);
    if (AtmosphericFog)
        AtmosphericFog->GetComponent()->SetFogDensity(Cinematic ? .011f : 0.f);
    if (WindowSheen)
        WindowSheen->SetScalarParameterValue(TEXT("Haze"),Options[23] && !Reduced ? .075f : .025f);
    if (!Test || FixedQuality)
    {
        for (const TCHAR *Name : {TEXT("sg.ShadowQuality"),TEXT("sg.PostProcessQuality"),
             TEXT("sg.EffectsQuality"),TEXT("sg.TextureQuality"),TEXT("sg.AntiAliasingQuality")})
            if (auto *CVar=IConsoleManager::Get().FindConsoleVariable(Name))
                CVar->Set(Options[18], ECVF_SetByGameSetting);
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
