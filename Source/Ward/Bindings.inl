namespace{
const TCHAR* Actions[]={TEXT("前進"),TEXT("後退"),TEXT("左へ移動"),TEXT("右へ移動"),TEXT("攻撃"),TEXT("攻撃 予備"),TEXT("必殺技"),TEXT("必殺技 予備"),TEXT("ノック"),TEXT("視点")};
const FKey InitialKeys[]={EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::SpaceBar,EKeys::LeftMouseButton,EKeys::LeftShift,EKeys::E,EKeys::F,EKeys::Q};
bool AllowedKey(FKey Key){
    return Key.IsValid() && !Key.IsGamepadKey() && !Key.IsAxis1D() && !Key.IsAxis2D() && !Key.IsAxis3D()
      && Key!=EKeys::Tab&& Key!=EKeys::B&&Key!=EKeys::P&&Key!=EKeys::Enter&&Key!=EKeys::Escape&&Key!=EKeys::F8
      &&Key!=EKeys::Delete&&Key!=EKeys::Left&&Key!=EKeys::Right&&Key!=EKeys::Up&&Key!=EKeys::Down
      &&Key!=EKeys::LeftAlt&&Key!=EKeys::RightAlt&&Key!=EKeys::LeftCommand&&Key!=EKeys::RightCommand;
}
}
void AWardHUD::KeyMap(bool Load){
    FString Path=FPaths::ProjectSavedDir()/TEXT("Controls.ini");
    if(Load){
        FString Data;TArray<FString> Saved;
        if(!Test)FFileHelper::LoadFileToString(Data,*Path);
        Data.ParseIntoArray(Saved,TEXT(","),true);
        TSet<FKey> Unique;
        if(Saved.Num()==10)for(int i=0;i<10;++i){
            Bound[i]=FKey(FName(*Saved[i]));
            if(AllowedKey(Bound[i]))Unique.Add(Bound[i]);
        }
        if(Unique.Num()!=10)for(int i=0;i<10;i++)Bound[i]=InitialKeys[i];
    }else if(!Test){
        FString Data;
        for(auto &Key:Bound)Data+=Key.ToString()+TEXT(",");
        FFileHelper::SaveStringToFile(Data,*Path);
    }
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
            for(int i=0;i<10;i++)if(i!=ActionIndex&&Bound[i]==Key){
                KeyMessage=FString::Printf(TEXT("使用中   %s"),Actions[i]);return;
            }
            Bound[ActionIndex]=Key;Choosing=false;KeyMap(false);KeyMessage=TEXT("保存しました");return;
        }
    }else{
        if(Press(EKeys::Up))ActionIndex=(ActionIndex+9)%10;
        if(Press(EKeys::Down))ActionIndex=(ActionIndex+1)%10;
        if(Press(EKeys::Enter)){Choosing=true;KeyMessage=TEXT("キーを押してください   /   ESC 取消");}
        if(Press(EKeys::Delete)){
            for(int i=0;i<10;i++)Bound[i]=InitialKeys[i];
            KeyMap(false);KeyMessage=TEXT("初期設定に戻しました");
        }
    }
}
