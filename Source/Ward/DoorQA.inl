#include "WardDoor.h"

// ドア開閉の試作専用。通常のノック判定、移動判定、病室の扉は変更しない。
void AWardHUD::DrawDoorQA()
{
    constexpr int ShotsPerPerson=3,FramesPerShot=16,Total=6*3*ShotsPerPerson;
    static int Frame=0;
    static AActor *Leaf=nullptr;
    const int Case=Frame/FramesPerShot,Within=Frame%FramesPerShot;
    if(Case>=Total)
    {
        FFileHelper::SaveStringToFile(FString::FromInt(Total),*(FPaths::ProjectSavedDir()/TEXT("DoorQAComplete.txt")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    }
    const int Person=Case/9,Job=Case/3%3,Phase=Case%3;
    Test=true; CaptureOff=true; Mode=0;
    if(Frame==0)
    {
        Leaf=Root();
        Part(Leaf,V(12,50,119),V(6,116,238),0xb7a48c);
        Part(Leaf,V(8,50,119),V(2,110,230),0xc6b79e);
        Part(Leaf,V(0,0,WardDoor::HandleZ),V(3,3,27),Steel,2);
        for(double Z:{-12.,12.})Part(Leaf,V(4,0,WardDoor::HandleZ+Z),V(8,3,3),Steel);
        for(int I=1;I<6;++I)if(People[I].Body)People[I].Body->SetActorHiddenInGame(true);
        Dividers->SetActorHiddenInGame(true);
        Ceiling->SetActorHiddenInGame(true);
        Curtain->SetActorHiddenInGame(true);
    }
    if(Within==0 && Phase==0)Make(0,Job,Person);
    auto &P=People[0];
    if(Within<FramesPerShot-5)
    {
        // 次の構図へ連続移動し、撮影時に開始・中間・終了位置を静止させる。
        const double T=Phase==0?0.:.5*(Phase-1+(Within+1.)/(FramesPerShot-5));
        const double Y=WardDoor::HandleY(T);
        Leaf->SetActorLocation(V(WardDoor::HandleX,Y,0.));
        P.P=V::ZeroVector;
        P.Body->SetActorLocationAndRotation(P.P,R::ZeroRotator);
        const V Shoulder=P.Arms[0]->GetRelativeLocation();
        const V Upper=P.Elbows[0]->GetRelativeLocation();
        const auto &Row=WardApparel::Limb[Job][0];
        const double Breadth=WardBody::Select(WardBody::Breadths,Person);
        const V Lower=V(0,(WardDoor::Palm[Job]-Row.Elbow)*Breadth,443.-WardDoor::PalmRow)*P.BodyScale;
        const V ToGrip=V(WardDoor::HandleX,Y,WardDoor::HandleZ)-Shoulder;
        const auto Bend=WardDoor::Solve(Upper.Size(),Lower.Size(),ToGrip.Size());
        if(!Bend.Valid || !P.Skin || !P.SeamReady)
        {
            FFileHelper::SaveStringToFile(TEXT("Missing mesh or unreachable grip"),*(FPaths::ProjectSavedDir()/TEXT("DoorQAError.txt")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
        const V Forward=ToGrip.GetSafeNormal();
        const V Plane=V::VectorPlaneProject(V(0,.25,-1.),Forward).GetSafeNormal();
        const V Elbow=Forward*Bend.Along+Plane*Bend.Down;
        const auto A=FQuat::FindBetweenNormals(Upper.GetSafeNormal(),Elbow.GetSafeNormal());
        const auto B=FQuat::FindBetweenNormals(Lower.GetSafeNormal(),(ToGrip-Elbow).GetSafeNormal());
        P.Arms[0]->SetRelativeRotation(A);
        P.Elbows[0]->SetRelativeRotation(A.Inverse()*B);
        P.SkinArms();
        Time+=1.f/60;
        AnimateFace(0);
        const V Eye(-86,196,152);
        Cam->GetCameraComponent()->SetFieldOfView(48.f);
        Cam->SetActorLocationAndRotation(Eye,(V(25,10,121)-Eye).Rotation());
    }
    if(Within==FramesPerShot-4)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Door_P%d_J%d_T%d.png"),Person,Job,Phase),false,false);
    ++Frame;
}
