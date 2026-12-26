// A real rendered QA turntable, invoked only with -WardVisualQA.
// Captures 6 portraits x 3 uniforms x 10 viewpoints without altering normal play.
void AWardHUD::DrawVisualQA()
{
    constexpr int Views = 10, FramesPerView = 12, Total = 6 * 3 * Views;
    static int Frame = 0;
    int Case = Frame / FramesPerView, Within = Frame % FramesPerView;
    if (Case >= Total)
    {
        FFileHelper::SaveStringToFile(TEXT("180\n"), *(FPaths::ProjectSavedDir() / TEXT("VisualQAComplete.txt")));
        PlayerOwner->ConsoleCommand(TEXT("quit"));
        return;
    }
    int Portrait = Case / (3 * Views), Job = Case / Views % 3, View = Case % Views;
    Test = true;
    CaptureOff = true;
    if (Within == 0)
    {
        if (View == 0)
            Make(0, Job, Portrait);
        for (int I = 1; I < 6; ++I)
            if (People[I].Body)
                People[I].Body->SetActorHiddenInGame(true);
        Dividers->SetActorHiddenInGame(true);
        Curtain->SetActorHiddenInGame(true);
        Ceiling->SetActorHiddenInGame(true);
        auto &P = People[0];
        P.P = V::ZeroVector;
        P.Walk = .21f;
        P.Blend = 0.f;
        P.Impact = 0.f;
        for (int I = 0; I < 2; ++I)
        {
            P.Legs[I]->SetRelativeRotation(R::ZeroRotator);
            P.Knees[I]->SetRelativeRotation(R::ZeroRotator);
            P.Arms[I]->SetRelativeRotation(R(0, 0, I ? -6. : 6.));
            P.Elbows[I]->SetRelativeRotation(R(6, 0, 0));
        }
        P.SkinArms();
        P.Body->SetActorLocationAndRotation(P.P, R::ZeroRotator);
        if (!P.Skin)
        {
            FFileHelper::SaveStringToFile(TEXT("Missing face geometry"), *(FPaths::ProjectSavedDir() / TEXT("VisualQAError.txt")));
            PlayerOwner->ConsoleCommand(TEXT("quit"));
            return;
        }
    }
    Time += 1.f / 60;
    auto &P = People[0];
    if (View == 7 || View == 8)
    {
        P.Blend = 1.f;
        ApplyMotion(P, 0, View == 7 ? 165. : 435., 1.f / 60, V(1, 0, 0));
    }
    if (View == 9)
        P.Impact = .19f;
    AnimateFace(0);
    double Yaw = View < 4 ? View * 90. : View == 7 ? 45. : View == 8 ? -45. : 0.;
    double Elevation = View == 4 ? 27. : View == 5 ? -22. : 0.;
    bool Whole = View >= 6 && View <= 8;
    V Aim = Whole ? P.Body->GetActorLocation() + V(0, 0, 88) : P.Head->GetComponentLocation() + V(0, 0, 5);
    V Eye = Aim + R(Elevation, Yaw, 0).RotateVector(V(Whole ? 440. : 106., 0, 0));
    Cam->GetCameraComponent()->SetFieldOfView(Whole ? 47.f : 42.f);
    Cam->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
    if (Within == FramesPerView - 4)
        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Neck_P%02d_J%d_V%02d.png"), Portrait, Job, View), false, false);
    ++Frame;
}
