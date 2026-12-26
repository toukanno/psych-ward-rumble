// Store a compact, append-only list in Saved. Never persist test fixtures.
#include "SettingsRules.h"
namespace {
const TCHAR* WardNames[]={TEXT("悠"),TEXT("看護師"),TEXT("医師"),TEXT("誠"),TEXT("蓮"),TEXT("美咲")};
const TCHAR* OptionNames[]={TEXT("画面の揺れ"),TEXT("肩越しの画角"),TEXT("俯瞰の距離"),TEXT("肩の位置"),TEXT("自動旋回"),TEXT("効果音"),TEXT("文字サイズ"),TEXT("陣営の色"),TEXT("密会イベント"),TEXT("連射方式"),TEXT("練習モード"),TEXT("スティックの遊び"),TEXT("開始時の視点"),TEXT("上下反転"),TEXT("カメラ設定を初期化"),TEXT("CPU難易度"),TEXT("試合ルール（次戦）"),TEXT("ステージ（次戦）")};
constexpr int NumOptions=UE_ARRAY_COUNT(OptionNames);
constexpr auto &OptionMax=WardSettings::Limits;
constexpr auto &WardDefaults=WardSettings::Defaults;
static_assert(NumOptions == UE_ARRAY_COUNT(OptionMax) && NumOptions == UE_ARRAY_COUNT(WardDefaults));
static float WardVolume=1;
}
void AWardHUD::Preferences(bool Write){
    static_assert(UE_ARRAY_COUNT(Options) == NumOptions);
    FString Path=FPaths::ProjectSavedDir()/TEXT("NightShift-v1.ini");
    if(!Write){
        FString Data;
        if(!Test)FFileHelper::LoadFileToString(Data,*Path);
        WardSettings::ReadOptions(TCHAR_TO_UTF8(*Data), Options);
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
