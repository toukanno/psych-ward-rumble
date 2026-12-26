// ApplyMotion が設定した今フレームの姿勢から補間。顔、足元、当たり判定は動かさない。
static void WardPatrolPose(FContender &F, int I, double Elapsed, bool Reduced)
{
    const double Weight = WardPatrol::PoseWeight(Elapsed, I, Reduced);
    if (Weight <= 0. || F.Wait > 0 || F.Dash > 0 || F.Windup > 0) return;
    for (int K = 0; K < 2; ++K)
        if (!F.Arms[K] || !F.Elbows[K]) return;

    // 何もしていなかったように両手を背中側へ。動き軽減時は腕を体側に沿わせる。
    for (int K = 0; K < 2; ++K)
    {
        const double Side = K == 0 ? 1. : -1.;
        const auto Upper = FRotator(Reduced ? -7. : -38., 0., Side * 10.).Quaternion();
        const auto Lower = FRotator(Reduced ? 8. : 10., 0., Side * (Reduced ? 4. : 27.)).Quaternion();
        const auto Arm = F.Arms[K]->GetRelativeRotation().Quaternion();
        const auto Elbow = F.Elbows[K]->GetRelativeRotation().Quaternion();
        F.Arms[K]->SetRelativeRotation(FQuat::Slerp(Arm, Upper, Weight));
        F.Elbows[K]->SetRelativeRotation(FQuat::Slerp(Elbow, Lower, Weight));
    }
    // 袖は肘の回転を直接参照する。ApplyMotion の布の揺れは同じ値で引き継ぐ。
    F.SkinArms(F.Secondary.Offset);
}
