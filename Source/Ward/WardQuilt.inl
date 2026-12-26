// 布団はキャラクターに一度だけ取り付け、開閉では親の姿勢だけを更新する。
void AWardHUD::MakeQuilt(FContender &F)
{
    if (Series || !F.Body || F.QuiltRoot || (F.Job != 1 && F.Job != 2))
        return;
    F.QuiltRoot = Joint(F.Body, F.Body->GetRootComponent(), V::ZeroVector);
    const int Hem = F.Job == 1 ? 0x20888c : 0x446ca1;
    auto Piece = [&](V Center, V Size, int Color, int Shape)
    {
        auto Mesh = Part(F.Body, Center, Size, Color, Shape, 0.f, F.QuiltRoot);
        Mesh->SetCastShadow(false);
    };
    // 縁取りと両面に膨らむキルト。正面・背面・俯瞰のどの視点でも折り目が見える。
    Piece(V::ZeroVector, V(4, 100, 74), Hem, 0);
    Piece(V::ZeroVector, V(5, 95, 69), 0xc5ded9, 0);
    for (int Row = 0; Row < 3; ++Row)
        for (int Col = 0; Col < 4; ++Col)
        {
            V Center(0, (Col - 1.5) * 23., (Row - 1) * 22.);
            Piece(Center, V(12, 25, 24), (Row + Col) % 2 ? 0xe4f1ec : 0xfff8e9, 1);
        }
    F.QuiltRoot->SetVisibility(false, true);
}

void AWardHUD::PoseQuilt(FContender &F)
{
    if (!F.QuiltRoot)
        return;
    const bool ShowQuilt = F.Quilt.Visible() && F.Wait <= 0;
    if (F.QuiltRoot->IsVisible() != ShowQuilt)
        F.QuiltRoot->SetVisibility(ShowQuilt, true);
    if (!ShowQuilt)
        return;
    const auto Pose = WardQuilt::Fabric(F.Quilt);
    // 狙いが途中で切り替わっても、受けた枕の方向に向けて布団を押し出す。
    const FQuat Facing = F.Body->GetActorQuat().Inverse() * R(0, F.Quilt.Yaw, 0).Quaternion();
    const V Position = Facing.RotateVector(V(Pose.Reach, 0, Pose.Height));
    const FQuat Tilt = Facing * R(Pose.Pitch, 0, 0).Quaternion();
    F.QuiltRoot->SetRelativeTransform(FTransform(Tilt, Position, V(1., Pose.WidthScale, Pose.HeightScale)));
}
