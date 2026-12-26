// Isolated hand blockout, original proportions. Never replaces the current gameplay mesh.
void AWardHUD::DrawHandQA()
{
    constexpr int Views=2, Poses=3, Frames=24, Cases=6*Poses*Views;
    static int Frame=0;
    static AActor *Hand=nullptr;
    const int Case=Frame/Frames, Within=Frame%Frames;
    if(Case>=Cases)
    {
        FFileHelper::SaveStringToFile(TEXT("36\n"),*(FPaths::ProjectSavedDir()/TEXT("HandQAComplete.txt")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    }
    const int Portrait=Case/(Poses*Views), Pose=Case/Views%Poses, View=Case%Views;
    const V Origin(6000,0,145);
    Test=true; CaptureOff=true;
    if(Within==0 && View==0)
    {
        if(Hand) Hand->Destroy();
        Hand=Root(); Hand->SetActorLocation(Origin);
        const int Skin[]={0xb77e66,0xc69982,0xb88a70,0x9f705d,0xd0a38c,0xd7ad99};
        const int Nail[]={0xd0a69a,0xe0bcac,0xd2afa0,0xbf9b91,0xe4c1b2,0xe8c5b7};
        const double S=WardHand::Scale(Portrait);
        auto B=[&](V P,V Size,int C,int Shape=1,R Rot=R::ZeroRotator)
        {return Part(Hand,P,Size,C,Shape,0,nullptr,Rot);};
        auto Point=[](WardHand::Vec P){return V(P.X,P.Y,P.Z);};
        B(V(0,0,1.8)*S,V(3.2,7.3,7.9)*S,Skin[Portrait]);
        B(V(0,0,-2.8)*S,V(3.1,5.1,4.3)*S,Skin[Portrait]);
        B(V(0,-2.9,2.2)*S,V(3.3,2.9,4.1)*S,Skin[Portrait]);
        for(int D=0;D<5;++D)
        {
            auto Digit=WardHand::Pose(Portrait,D,Pose);
            for(int I=0;I<Digit.Segments;++I)
            {
                V A=Point(Digit.Joint[I]), E=Point(Digit.Joint[I+1]);
                V Direction=(E-A).GetSafeNormal();
                double W=Digit.Width*(1.-.105*I), Len=V::Dist(A,E);
                R Rotation=FQuat::FindBetweenNormals(V::UpVector,Direction).Rotator();
                // Overlapping capsule-like ellipsoids keep joint transitions rounded.
                B(A,V(W,W,W),Skin[Portrait]);
                B((A+E)*.5,V(W*.93,W,Len+W*.88),Skin[Portrait],1,Rotation);
                if(I==Digit.Segments-1)
                {
                    B(E,V(W*.84,W*.84,W*.84),Skin[Portrait]);
                    // Nail follows the distal joint and stays on the dorsal side.
                    V Dorsal=V(-Direction.Z,0,Direction.X).GetSafeNormal();
                    V NailCenter=E-Direction*(Len*.25)+Dorsal*(W*.45);
                    R NailRotation=FQuat::FindBetweenNormals(V::UpVector,Direction).Rotator();
                    B(NailCenter,V(W*.15,W*.67,Len*.56),Nail[Portrait],1,NailRotation);
                }
            }
        }
        // Backdrop and lights remain local to the inspection scene.
        auto Background=B(V(12,0,4),V(1,35,32),0x43585e,0); Background->SetCastShadow(false);
        for(int Y:{-22,22})
        {
            auto L=NewObject<UPointLightComponent>(Hand);
            L->SetupAttachment(Hand->GetRootComponent());
            L->SetRelativeLocation(V(-22,Y,24));
            L->SetIntensity(150); L->SetAttenuationRadius(150); L->SetSourceRadius(4);
            L->SetLightColor(Pig(Y<0?0xffe8d9:0xd8e8ff));
            L->RegisterComponent();
        }
    }
    V Target=Origin+V(0,0,4);
    // Both viewpoints stay on the camera-visible side of the backdrop.
    V Eye=Origin+(View?V(-32,-30,14):V(-42,4,8));
    Cam->GetCameraComponent()->SetFieldOfView(54.f);
    Cam->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
    if(Within==Frames-4)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Hand_P%d_M%d_V%d.png"),Portrait,Pose,View),false,false);
    ++Frame;
}
