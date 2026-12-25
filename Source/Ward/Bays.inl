// Six bays. World-space dimensions are in centimetres.
namespace
{
constexpr double Threshold = 730.;
int Bay(V P)
{
    if (FMath::Abs(P.Y) < Threshold)
        return -1;
    return FMath::Clamp(FMath::RoundToInt(P.X / 530.), -1, 1) + 1 + (P.Y > 0 ? 3 : 0);
}
V Door(int Index)
{
    return V(((Index % 3) - 1) * 530., Index < 3 ? -Threshold : Threshold, 0);
}
V ViaDoor(V P, V Goal)
{
    int A = Bay(P), B = Bay(Goal);
    if (A == B)
        return Goal;
    if (A >= 0)
    {
        V Exit = Door(A);
        if (FMath::Abs(P.X - Exit.X) > 54 && FMath::Abs(P.Y) > 920)
            return V(P.X, FMath::Sign(P.Y) * 900, 0);
        return Exit - V(0, FMath::Sign(Exit.Y) * 120, 0);
    }
    V Entry = Door(B);
    if (FMath::Abs(P.X - Entry.X) > 65)
        return Entry - V(0, FMath::Sign(Entry.Y) * 120, 0);
    return Entry + V(0, FMath::Sign(Entry.Y) * 148, 0);
}
bool WallHit(V P, double Margin)
{
    double X = FMath::Abs(P.X - 530 * FMath::Clamp(FMath::RoundToInt(P.X / 530.), -1, 1));
    double Y = FMath::Abs(P.Y);
    return (FMath::Abs(Y - Threshold) < Margin + 11 && X > 110 - Margin) ||
           (Y > Threshold - Margin && X > 255 - Margin) || (Y > 1072 - Margin && X < 59 + Margin);
}
V Constrain(V Start, V End)
{
    int Steps = FMath::Max(1, FMath::CeilToInt((End - Start).Size() / 12.));
    V D = (End - Start) / Steps;
    for (int K = 0; K < Steps; K++)
    {
        V A = Start;
        A.X = FMath::Clamp(Start.X + D.X, -710., 708.);
        if (!WallHit(A, 29))
            Start = A;
        A = Start;
        A.Y = FMath::Clamp(Start.Y + D.Y, -1280., 1280.);
        if (!WallHit(A, 29))
            Start = A;
    }
    return Start;
}
} // namespace
void AWardHUD::BuildBays()
{
    Dividers = Root();
    Curtain = Root();
    Curtain->SetActorHiddenInGame(true);
    for (int i = 0; i < 6; i++)
    {
        V D = Door(i);
        double S = i < 3 ? -1. : 1.;
        int Color = i % 3 == 0 ? 0x336775 : i % 3 == 1 ? 0x985c48 : 0x476448;
        auto Box = [&](double x, double y, double z, V size, int c, float glow = 0.f) {
            Part(Dividers, D + V(x, S * y, z), size, c, 0, glow);
        };
        if (i % 3 == 0)
            Box(-265, 303, 157, {16, 608, 314}, 0xe5e3da);
        Box(265, 303, 157, {16, 608, 314}, 0xe5e3da);
        for (int J : {-1, 1})
        {
            Box(J * 187, 0, 156, {155, 18, 312}, 0xeee9da);
            Box(J * 187, -10, 56, {155, 4, 112}, 0x9cad9f);
            Box(J * 187, -15, 109, {156, 6, 7}, 0x966c44);
            Box(J * 111, 0, 119, {9, 26, 238}, Color);
            Box(J * 187, -11, 8, {154, 5, 16}, Steel);
            Box(J * 253, 309, 98, {6, 580, 8}, 0xb18e63);
        }
        Box(0, 0, 274, {238, 20, 78}, 0xe8e4d8);
        Box(0, -12, 251, {228, 6, 11}, Color);
        Box(0, -18, 267, {98, 6, 19}, Snow, 1);
        // Bedside cabinet, slippers and folded linens.
        double X = D.X - 163, Y = D.Y + S * 496;
        Part(Room, {X, Y, 44}, {88, 62, 88}, 0xb08765);
        Part(Room, {X, Y, 91}, {93, 66, 6}, Snow);
        for (int j = 0; j < 3; j++)
        {
            Part(Room, {X, Y - S * 32, 17. + j * 27}, {84, 3, 24}, 0xd6b18a);
            Part(Room, {X, Y - S * 35, 19. + j * 27}, {22, 6, 4}, Steel);
        }
        Part(Room, {X, Y, 104}, {14, 14, 21}, Color, 2);
        for (int j : {-1, 1})
            Part(Room, {D.X + 130 + j * 14, D.Y + S * 333, 5}, {19, 39, 10}, Color, 1);
        Part(Room, D + V(0, -S * 46, 1), {204, 55, 1}, Color);
    }
    for (int j = -13; j <= 13; j++)
        Part(Curtain, {j * 8., j % 2 * 4., 113}, {9, 8, 222}, j % 2 ? 0x537f89 : 0x86b4b9);
    Part(Curtain, {0, 0, 228}, {236, 9, 7}, Steel);
    for (int k = 0; k < 26; k++)
    {
        double t = k * 2 * PI / 26.;
        double x = 16 * FMath::Pow(FMath::Sin(t), 3.);
        double z = 13 * FMath::Cos(t) - 5 * FMath::Cos(2 * t) - 2 * FMath::Cos(3 * t) - FMath::Cos(4 * t);
        Part(Curtain, {x * 2.2, 0, 282 + z * 2.2}, {11, 11, 11}, 0xfa5676, 1, 2.4);
    }
}
bool AWardHUD::Private(int I) const
{
    return CallState == 2 && (I == Couple[0] || I == Couple[1]);
}
void AWardHUD::EndCall(int Side)
{
    for (int I : Couple)
        if (People[I].Body)
        {
            People[I].Body->SetActorHiddenInGame(false);
            People[I].Safe = 1;
        }
    Curtain->SetActorHiddenInGame(true);
    CallState = 0;
    NextCall = Left - FMath::FRandRange(11.f, 19.f);
    if (Side < 0)
        return;
    Notice = Side ? TEXT("ノック成功！  ご歓談は談話室で   医療 +1") : TEXT("消灯後の密会成功！  患者 +1");
    NoticeTime = 2.6f;
    PopSound(this, Side ? 200 : 680, Side ? 870 : 240, .27f);
    if (++Points[Side] >= 7)
        Mode = 2;
    // The intervention sets off an absurd pillow fountain.
    for (int J = 0; J < 12; J++)
    {
        auto A = Root();
        Part(A, {0, 0, 0}, {63, 39, 23}, J % 2 ? Snow : 0xf498ad, 1);
        V P = Door(CallBay) + V(0, 0, 115);
        A->SetActorLocation(P);
        Shots.Add({A, P, R(0, 30 * J, 0).RotateVector(V(420, 0, 390 + J * 12)), -3, 0});
    }
}
void AWardHUD::UpdateCall(float Dt)
{
    NoticeTime -= Dt;
    if (!CallState && Left <= NextCall && Left > 11)
    {
        NextCall = Left - 6;
        if (!Test && FMath::FRand() > .8)
            return;
        int Start = Choice ? 3 : 0;
        Couple[0] = Start + 1;
        Couple[1] = Start + 2;
        if (People[Couple[0]].Wait > 0 || People[Couple[1]].Wait > 0)
            return;
        CallBay = Test ? 4 : FMath::RandRange(0, 5);
        CallState = 1;
        CallTime = 8;
        Responder = -1;
        for (int i = 0; i < 6; i++)
            if (People[i].Job == 1)
            {
                Responder = i;
                break;
            }
        PopSound(this, 580, 980, .2);
    }
    if (!CallState)
        return;
    CallTime -= Dt;
    V D = Door(CallBay);
    V Inside = D + V(0, FMath::Sign(D.Y) * 160, 0);
    if (CallState == 1)
    {
        bool Ready = true;
        for (int I : Couple)
        {
            if (People[I].Wait > 0)
            {
                EndCall(-1);
                return;
            }
            if (V::Dist2D(People[I].P, Inside) > 141 || Bay(People[I].P) != CallBay)
                Ready = false;
        }
        if (Ready)
        {
            CallTime = 7;
            CallState = 2;
            for (int I : Couple)
                People[I].Body->SetActorHiddenInGame(true);
            Curtain->SetActorLocation(D);
            Curtain->SetActorHiddenInGame(false);
            PopSound(this, 440, 890, .32);
        }
        else if (CallTime <= 0)
            EndCall(-1);
    }
    else
    {
        Curtain->SetActorLocation(D + V(0, 0, 3 * FMath::Sin(Time * 4)));
        if (Responder >= 0 && People[Responder].Wait <= 0 && V::Dist2D(People[Responder].P, D) < 204 &&
            ((Responder || Test) ? CallTime < 4.7 : PlayerOwner->IsInputKeyDown(EKeys::F)))
            EndCall(1);
        else if (CallTime <= 0)
            EndCall(0);
    }
}
