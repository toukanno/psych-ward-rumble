namespace{
bool WardStoreText(const FString &Data,const FString &Path){
    const FString Temp=Path+TEXT(".tmp");
    if(!FFileHelper::SaveStringToFile(Data,*Temp))return false;
    if(IFileManager::Get().Move(*Path,*Temp,true,true))return true;
    IFileManager::Get().Delete(*Temp,false,true);
    return false;
}
const TCHAR* Actions[]={TEXT("前進"),TEXT("後退"),TEXT("左へ移動"),TEXT("右へ移動"),TEXT("攻撃"),TEXT("攻撃 予備"),TEXT("必殺技"),TEXT("必殺技 予備"),TEXT("ノック"),TEXT("視点"),TEXT("布団返し")};
const FKey InitialKeys[]={EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::SpaceBar,EKeys::LeftMouseButton,EKeys::LeftShift,EKeys::E,EKeys::F,EKeys::Q,EKeys::RightMouseButton};
constexpr int ActionCount = UE_ARRAY_COUNT(InitialKeys);
bool AllowedKey(FKey Key){
    return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D()
      && Key!=EKeys::Tab&& Key!=EKeys::B&&Key!=EKeys::P&&Key!=EKeys::Enter&&Key!=EKeys::Escape&&Key!=EKeys::F8
      &&Key!=EKeys::Delete&&Key!=EKeys::Left&&Key!=EKeys::Right&&Key!=EKeys::Up&&Key!=EKeys::Down
      &&Key!=EKeys::LeftAlt&&Key!=EKeys::RightAlt&&Key!=EKeys::LeftCommand&&Key!=EKeys::RightCommand;
}
bool RestoreKeys(const FString &Data, FKey (&Restored)[ActionCount]){
    for(int i=0;i<ActionCount;++i)Restored[i]=InitialKeys[i];
    TArray<FString> Saved;
    Data.ParseIntoArray(Saved,TEXT(","),false);
    if(!Saved.IsEmpty() && Saved.Last().TrimStartAndEnd().IsEmpty())Saved.Pop();
    if(Saved.Num()!=ActionCount && Saved.Num()!=ActionCount-1)return false;
    TSet<FKey> Unique;
    FKey Candidate[ActionCount];
    for(int i=0;i<Saved.Num();++i){
        FString Value=Saved[i].TrimStartAndEnd();
        if(Value.IsEmpty()||Value.Len()>64)return false;
        Candidate[i]=FKey(FName(*Value));
        if(!AllowedKey(Candidate[i])||Unique.Contains(Candidate[i]))return false;
        Unique.Add(Candidate[i]);
    }
    // 旧10項目を保持。右クリックを別操作に使用中なら重ならないキーを選ぶ。
    if(Saved.Num()==ActionCount-1){
        for(const FKey &Key:{EKeys::RightMouseButton,EKeys::LeftControl,EKeys::C,EKeys::G,EKeys::H,
                             EKeys::J,EKeys::K,EKeys::L,EKeys::X,EKeys::RightShift,EKeys::RightControl})
            if(!Unique.Contains(Key)){Candidate[ActionCount-1]=Key;break;}
    }
    for(int i=0;i<ActionCount;++i)Restored[i]=Candidate[i];
    return true;
}
}
bool AWardHUD::KeyMap(bool Load){
    FString Path=FPaths::ProjectSavedDir()/TEXT("Controls.ini");
    if(Load){
        FString Data;
        if(!Test)FFileHelper::LoadFileToString(Data,*Path);
        return RestoreKeys(Data,Bound);
    }else if(!Test){
        FString Data;
        for(auto &Key:Bound)Data+=Key.ToString()+TEXT(",");
        return WardStoreText(Data,Path);
    }
    return true;
}
FString AWardHUD::KeyName(int i)const{
    auto Key=Bound[i];
    if(Key==EKeys::LeftMouseButton)return TEXT("左クリック");
    if(Key==EKeys::RightMouseButton)return TEXT("右クリック");
    if(Key==EKeys::MiddleMouseButton)return TEXT("中央クリック");
    if(Key==EKeys::SpaceBar)return TEXT("スペース");
    if(Key==EKeys::LeftShift)return TEXT("左Shift");
    if(Key==EKeys::RightShift)return TEXT("右Shift");
    return Key.GetDisplayName().ToString().Left(14);
}
void AWardHUD::ChangeKeys(){
    auto Press=[this](FKey Key){return PlayerOwner->WasInputKeyJustPressed(Key);};
    if(Choosing){
        if(Press(EKeys::Escape)){Choosing=false;KeyMessage.Empty();return;}
        TArray<FKey> All;
        EKeys::GetAllKeys(All);
        for(FKey Key:All)if(AllowedKey(Key)&&Press(Key)){
            for(int i=0;i<ActionCount;i++)if(i!=ActionIndex&&Bound[i]==Key){
                KeyMessage=FString::Printf(TEXT("使用中   %s"),Actions[i]);return;
            }
            Bound[ActionIndex]=Key;Choosing=false;KeyMessage=KeyMap(false)?TEXT("保存しました"):TEXT("保存できません（今回のみ適用）");return;
        }
    }else{
        if(Press(EKeys::Up))ActionIndex=(ActionIndex+ActionCount-1)%ActionCount;
        if(Press(EKeys::Down))ActionIndex=(ActionIndex+1)%ActionCount;
        if(Press(EKeys::Enter)){Choosing=true;KeyMessage=TEXT("キーを押してください   /   ESC 取消");}
        if(Press(EKeys::Delete)){
            for(int i=0;i<ActionCount;i++)Bound[i]=InitialKeys[i];
            KeyMessage=KeyMap(false)?TEXT("初期設定に戻しました"):TEXT("保存できません（今回のみ適用）");
        }
    }
}
