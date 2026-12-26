// Six bays. World-space dimensions are in centimetres.
#include "WardLinen.h"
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
V RightLane(V P,V Move){
    int Lane=FMath::Clamp(FMath::RoundToInt(P.X/530.),-1,1);
    if(FMath::Abs(FMath::Abs(P.Y)-730)<168 && FMath::Abs(Move.Y)>.28 && FMath::Abs(P.X-Lane*530.)<110)
        Move.X=FMath::Clamp((Lane*530.+FMath::Sign(Move.Y)*55-P.X)/45.,-1.,1.);
    return Move;
}
bool WallHit(V P, double Margin)
{
    double Local=P.X-530*FMath::Clamp(FMath::RoundToInt(P.X/530.),-1,1); double X=FMath::Abs(Local);
    double Y = FMath::Abs(P.Y);
    return (FMath::Abs(Y - Threshold) < Margin + 11 && X > 110 - Margin) ||
           (Y > Threshold - Margin && X > 255 - Margin) || (Y > 1072 - Margin && X < 59 + Margin) ||
        (FMath::Abs(Y-1226)<33+Margin && FMath::Abs(Local+163)<45+Margin) ||
        (Y>870 && FMath::Abs(Local-85)<6+Margin && FMath::Abs(Y-1185)<8+Margin);
}
bool Sight(V A,V B,double Width=14){
    int Steps=FMath::Max(1,FMath::CeilToInt(V::Dist2D(A,B)/12.));
    for(int j=1;j<=Steps;++j)if(WallHit(FMath::Lerp(A,B,double(j)/Steps),Width))return false;
    return true;
}
V SpawnLane(int Slot,bool Staff){
    constexpr double Lanes[]={0.,-422.,422.};
    return V(Lanes[Slot%3],Staff?553.:-553.,0);
}
bool InReach(V Point,int RoomId){
    auto D=Door(RoomId);
    return (Bay(Point)<0||Bay(Point)==RoomId)&&FMath::Abs(Point.X-D.X)<102 &&
        V::Dist2D(Point,D)<=166 && Sight(Point,D,7);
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
    auto WearMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardWearV1.M_WardWearV1"));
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
            // 通行判定と同じ 220 cm の有効開口に揃える。
            const double Center = J * WardInterior::PanelCenter;
            Box(Center, 0, 156, {WardInterior::PanelWidth, 18, 312}, 0xeee9da);
            Box(Center, -10, 56, {WardInterior::PanelWidth, 4, 112}, 0x9cad9f);
            Box(Center, -15, 109, {WardInterior::PanelWidth, 6, 7}, 0x966c44);
            Box(J * WardInterior::PostCenter, 0, 119, {9, 26, 238}, Color);
            Box(Center, -11, 8, {WardInterior::PanelWidth, 5, 16}, Steel);
            // 腰壁を間仕切りに密着させ、巾木と手すりの浮きをなくす。
            Box(J * (WardInterior::LinerFace + 1), 304, 44, {2, 606, 88}, 0xb2bfb4);
            Box(J * (WardInterior::LinerFace - 2), 302, 5, {4, 573, 10}, 0x858e85);
            Box(J * WardInterior::RailCenter, 309, 98, {4, 580, 8}, 0xb18e63);
            for (double Mount : {25., 309., 593.})
                Box(J * WardInterior::LinerFace, Mount, 97, {5, 6, 4}, Steel);
        }
        Box(0, 0, 274, {238, 20, 78}, 0xe8e4d8);
        Box(0, -12, 251, {228, 6, 11}, Color);
        // Open sliding leaf parked beside the entrance; its handle remains outside the walking lane.
        Box(174, -20, 119, {116, 6, 238}, 0xb7a48c);
        Box(174, -24, 119, {110, 2, 230}, 0xc6b79e);
        Box(125, -28, 115, {5, 7, 27}, Steel);
        Box(125, -32, 115, {3, 6, 19}, 0x77817e);
        if (WearMaterial)
        {
            FWardSurface Wear;
            V Center = D + V(-187, -S*17, 51);
            Wear.Vertices = {Center + V(-63,0,42), Center + V(63,0,42), Center + V(-63,0,-42), Center + V(63,0,-42)};
            Wear.Normals.Init(V(0,-S,0),4);
            Wear.UV = {{0,0},{1,0},{0,1},{1,1}};
            Wear.Indices = {0,1,2,2,1,3};
            auto Layer = Wear.Finish(Dividers,Dividers->GetRootComponent(),3);
            Layer->SetMaterial(0,WearMaterial);
            Layer->SetCastShadow(false);
        }
        Box(0, -18, 267, {98, 6, 19}, Snow, .25f);
        // Physical room number; attached to the divider so the overhead cutaway stays consistent.
        auto Number = NewObject<UTextRenderComponent>(Dividers);
        Number->SetupAttachment(Dividers->GetRootComponent());
        Number->SetRelativeLocation(D + V(0, -S * 23, 260));
        Number->SetRelativeRotation(R(0, S > 0 ? -90 : 90, 0));
        Number->SetHorizontalAlignment(EHTA_Center);
        Number->SetWorldSize(15);
        Number->SetTextRenderColor(Pig(Ink).ToFColorSRGB());
        Number->SetText(FText::AsNumber(301+i));
        Number->RegisterComponent();
        for (int J : {-1, 1})
            Box(J * WardInterior::PostCenter, -12, 230, {5, 6, 18}, Steel);
        // Bedside cabinet, slippers and folded linens.
        double X = D.X - 163, Y = D.Y + S * 496;
        // A matching bedside light, book stack and blanket make each bay easy to identify.
        const int Palette[]={0x4e9491,0xe59955,0x697dbc,0xd2ac53,0xaf6991,0x5b9074};
        int Accent=Palette[i];
        Part(Room,{D.X,S*WardInterior::SheetY,94},{WardInterior::MattressWidth,WardInterior::CoverLength,4},Accent);
        // Bed linen seams and rounded pillow edges; visual-only details.
        for (int k : {-1, 1})
        {
            Part(Room, {D.X + k * 51, S * WardInterior::SheetY, 96}, {2, 53, 1}, 0xd2dcda);
            Part(Room, {D.X + k * 38, S * 1255., 86}, {11, 43, 13}, Snow, 1);
        }
        Part(Room, {D.X, S * 1124., 96}, {98, 2, 1}, 0xd2dcda);
        Box(255, 180, 200, {4, 45, 62}, 0xd6d7ce);
        Box(252, 180, 212, {2, 35, 37}, Snow);
        for (int k=0;k<4;++k)
            Box(250.5,180,204+k*5,{1,26,1},0x8e9b97);
        // 天板を各小物の基準面にする。本とカップは奥行き方向に離す。
        const V BookBase(X + WardInterior::BookX, Y + S * WardInterior::BookY, WardInterior::CabinetTop);
        for (int n = 0; n <= i; n++)
            Part(Room, BookBase + V(0, 0, 1.5 + n * 3), {29, 22, 3}, n % 2 ? Snow : Accent);
        const V LampBase(X + WardInterior::LampX, Y + S * WardInterior::BookY, WardInterior::CabinetTop);
        Part(Room, LampBase + V(0, 0, 20), {4, 4, 40}, Steel, 2);
        Part(Room, LampBase + V(0, 0, 38), {25, 25, 21}, Accent, 2, .32f);
        // 柵を寝具の外側に逃がし、支柱はフレームまで下ろす。
        for (int k : {-1, 1})
        {
            Part(Room, {D.X + k * 56, S * 1185., 86}, {5, 167, 4}, Steel);
            for (int j : {-1, 1})
                Part(Room, {D.X + k * 56, S * 1185. + j * 72, 82}, {6, 6, 42}, Steel, 2);
        }
        Part(Room, {X, Y, 44}, {88, 62, 88}, 0xb08765);
        Part(Room, {X, Y, WardInterior::CabinetTop - 3}, {93, 66, 6}, Snow);
        for (int j = 0; j < 3; j++)
        {
            Part(Room, {X, Y - S * 32, 17. + j * 27}, {84, 3, 24}, 0xd6b18a);
            Part(Room, {X, Y - S * 35, 19. + j * 27}, {22, 6, 4}, Steel);
        }
        Part(Room, {X, Y + S * WardInterior::CupY, WardInterior::CabinetTop + 10.5}, {14, 14, 21}, Color, 2);
        for (int j : {-1, 1})
            Part(Room, {D.X + 130 + j * 14, D.Y + S * 333, 5}, {19, 39, 10}, Color, 1);
        Part(Room, D + V(0, -S * 46, 1), {204, 55, 1}, Color);
    }
    // Linen surface: 6床を同じ塗色の1セクションにまとめ、生成後の更新は不要。
    if (!Series)
    {
        FWardSurface Linen;
        Linen.Vertices.Reserve(6*WardLinen::Vertices);
        Linen.Normals.Reserve(6*WardLinen::Vertices);
        Linen.Indices.Reserve(18*WardLinen::Triangles);
        for (int i=0;i<6;++i)
            WardLinen::Build(i,Door(i).X,i<3?-1.:1.,
                [&](double X,double Y,double Z,double NX,double NY,double NZ){
                    Linen.Normals.Add(V(NX,NY,NZ));
                    return Linen.Vertices.Add(V(X,Y,Z));
                },
                [&](int A,int B,int C){Linen.Indices.Append({A,B,C});});
        auto Sheets=NewObject<UProceduralMeshComponent>(Room);
        Sheets->SetupAttachment(Room->GetRootComponent());
        Sheets->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Sheets->CreateMeshSection_LinearColor(0,Linen.Vertices,Linen.Indices,Linen.Normals,Linen.UV,
                                              Linen.Tint,TArray<FProcMeshTangent>(),false,false);
        auto Cloth=UMaterialInstanceDynamic::Create(Base,Sheets);
        const auto LinenColor=Pig(0x98b1b5);
        Cloth->SetVectorParameterValue(TEXT("Paint"),LinenColor);
        Cloth->SetVectorParameterValue(TEXT("Glow"),LinenColor*.165f);
        Cloth->SetScalarParameterValue(TEXT("Steel"),.03f);
        Cloth->SetScalarParameterValue(TEXT("Finish"),.51f);
        Sheets->SetMaterial(0,Cloth);
        Sheets->RegisterComponent();
    }
    UMaterialInstanceDynamic *Fabric[2]{};
    if (auto Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardCurtainV1.M_WardCurtainV1")))
    {
        for (int I = 0; I < 2; ++I)
        {
            Fabric[I] = UMaterialInstanceDynamic::Create(Material, Curtain);
            Fabric[I]->SetVectorParameterValue(TEXT("Paint"), Pig(I ? 0x537f89 : 0x86b4b9));
        }
    }
    for (int j = -13; j <= 13; j++)
    {
        int I = FMath::Abs(j) % 2;
        auto Fold = Part(Curtain, {j * 8., j % 2 * 4., 113}, {9, 8, 222}, I ? 0x537f89 : 0x86b4b9);
        if (Fabric[I])
            Fold->SetMaterial(0, Fabric[I]);
    }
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
            People[I].Safe = Side<0?0.f:1.f;
        }
    Curtain->SetActorHiddenInGame(true);
    CallState = 0;
    NextCall = Left - MatchRandom.FRandRange(11.f, 19.f);
    if (Side < 0)
        return;
    Notice = Side ? TEXT("ノック成功！  ご歓談は談話室で   医療 +1") : TEXT("消灯後の密会成功！  患者 +1");
    NoticeTime = 2.6f;
    PopSound(this, Side ? 200 : 680, Side ? 870 : 240, .27f);
    Award(Side);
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
bool AWardHUD::ReadyToKnock()const{
    return CallState==2 && Responder>=0 && People[Responder].Wait<=0 && InReach(People[Responder].P,CallBay);
}
void AWardHUD::UpdateCall(float Dt)
{
    NoticeTime -= Dt;
    if (!NoCall && !Practice && !CallState && Left <= NextCall && Left > 11)
    {
        NextCall = Left - 6;
        if ((!Test||Series) && MatchRandom.FRand() > .8)
            return;
        int Start = Choice ? 3 : 0;
        Couple[0] = Start + 1;
        Couple[1] = Start + 2;
        if (People[Couple[0]].Wait > 0 || People[Couple[1]].Wait > 0)
            return;
        CallBay = (Test&&!Series) ? 4 : MatchRandom.RandRange(0, 5);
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
        if(Responder>=0&&People[Responder].Wait>0 && Responder!=0){
            for(int k=0;k<6;++k)if(People[k].Job==1&&People[k].Wait<=0){Responder=k;break;}
        }
        if ((Responder||!IdleTrial)&&ReadyToKnock() &&
            ((Responder || Test) ? CallTime < 2.9 : (PlayerOwner->WasInputKeyJustPressed(Bound[8])||PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))))
        {
            People[Responder].Knocks++;
            EndCall(1);
        }
        else if (CallTime <= 0)
            EndCall(0);
    }
}
