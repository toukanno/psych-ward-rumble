#include "WardWing.h"
#include "WardLinen.h"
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
        if(FMath::Abs(P.X-Exit.X)>74)
            return Exit+V(0,FMath::Sign(Exit.Y)*116,0);
        return Exit - V(0, FMath::Sign(Exit.Y) * 120, 0);
    }
    V Entry = Door(B);
    // Clear the jamb before turning towards another door in the same corridor.
    if(FMath::Abs(P.Y)>664 && FMath::Abs(P.X-Entry.X)>160)
        return V(P.X,FMath::Sign(P.Y)*608,0);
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
bool BaseWallHit(V P, double Margin)
{
    double Local=P.X-530*FMath::Clamp(FMath::RoundToInt(P.X/530.),-1,1); double X=FMath::Abs(Local);
    double Y = FMath::Abs(P.Y);
    return (FMath::Abs(Y - Threshold) < Margin + 13 && X > 106.5 - Margin) ||
           (Y > Threshold - Margin && X > 255 - Margin) || (FMath::Abs(Y-1185.) < 110.5 + Margin && X < 57.5 + Margin) ||
        (FMath::Abs(Y-1226)<33+Margin && FMath::Abs(Local+163)<46.5+Margin) ||
        (Y>870 && FMath::Abs(Local-85)<6+Margin && FMath::Abs(Y-1185)<32+Margin);
}
V SpawnLane(int Slot,bool Staff){
    constexpr double Lanes[]={0.,-422.,422.};
    return V(Lanes[Slot%3],Staff?553.:-553.,0);
}

bool CameraOverlap(V P,V Eye,bool Self,float Length)
{
    return (Self && Length<.32f)||V::DistSquared2D(P,Eye)<78.*78.;
}
} // namespace
bool AWardHUD::WallHit(V P, double Margin) const
{
    return BaseWallHit(P, Margin) || (RoundArena == 1 && WardCombat::LoungeBlocked(P.X,P.Y,Margin));
}
float AWardHUD::WallFraction(V A,V B,double Width) const
{
    int Steps=FMath::Max(1,FMath::CeilToInt(V::Dist2D(A,B)/6.));
    if(WallHit(A,Width))return 0;
    for(int j=1;j<=Steps;++j)if(WallHit(FMath::Lerp(A,B,double(j)/Steps),Width))
    {
        double Low=double(j-1)/Steps, High=double(j)/Steps;
        for(int k=0;k<8;k++){double Mid=(Low+High)*.5; if(WallHit(FMath::Lerp(A,B,Mid),Width))High=Mid;else Low=Mid;}
        return float(High);
    }
    return 2;
}
bool AWardHUD::Sight(V A,V B,double Width) const
{
    const int Steps=FMath::Max(1,FMath::CeilToInt(V::Dist2D(A,B)/12.));
    for(int j=0;j<=Steps;++j)if(WallHit(FMath::Lerp(A,B,double(j)/Steps),Width))return false;
    return true;
}
bool AWardHUD::InReach(V P,int RoomId) const
{
    const V D=Door(RoomId);
    return (Bay(P)<0||Bay(P)==RoomId)&&FMath::Abs(P.X-D.X)<102&&V::Dist2D(P,D)<=166&&Sight(P,D,7);
}
V AWardHUD::Constrain(V Start, V End) const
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
V AWardHUD::SeparateFighter(V Start,V Push,bool Ally) const
{
    V Goal=Start+Push;
    const int From=Bay(Start);
    if(Ally && From>=0 && Bay(Goal)!=From)
        Goal.Y=FMath::Sign(Start.Y)*(Threshold+1.);
    return Constrain(Start,Goal);
}
// The character root is at the soles. Keep the rotated torso and legs inside the free floor area.
double AWardHUD::KnockScale(V P, float Wait, const FQuat& Attitude) const
{
    const double ScaleLimit=FMath::Clamp((Wait-1.76)*1.35,.001,.7);
    const double Span=65. + 191.*Attitude.GetAxisZ().Size2D();
    if(!WallHit(P,Span*ScaleLimit))return ScaleLimit;
    double Low=0.,High=ScaleLimit;
    for(int i=0;i<10;i++){
        const double Mid=(Low+High)*.5;
        if(WallHit(P,Mid*Span))High=Mid;
        else Low=Mid;
    }
    return FMath::Max(.001,Low);
}
V AWardHUD::BehindPlayer(V P,R Direction,double Side,float Dt,float& Length) const
{
    const V Pivot=P+V(0,0,173);
    V End=P+Direction.RotateVector(V(-237,64*Side,183));
    End.X=FMath::Clamp(End.X,-786.,786.);
    End.Y=FMath::Clamp(End.Y,-1320.,1320.);
    // 談話室の家具にも共通の連続判定を使い、障害物手前でカメラを止める。
    const float Contact=WallFraction(Pivot,End,16);
    const float Limit=Contact<=1.f ? FMath::Max(0.f,Contact-.025f) : 1.f;
    Length=FMath::Min(Limit,FMath::FInterpTo(Length,Limit,Dt,8.f));
    return Pivot+(End-Pivot)*Length;
}
void AWardHUD::BuildBays()
{
    static_assert(WardCorridor::HallEdge==Threshold);
    // 西棟は天井と一緒に切り替える。俯瞰カメラや人物撮影時には非表示。
    if (!Series)
    {
        InstallFittings(Room, Room->GetRootComponent(), WardCorridor::Group::Floor);
        InstallFittings(Ceiling, Ceiling->GetRootComponent(), WardCorridor::Group::Header);
        TMap<int,UInstancedStaticMeshComponent*> Batches;
        WardWing::Build([&](const WardWing::Piece &Piece) {
            auto &Batch=Batches.FindOrAdd(Piece.Batch());
            if (!Batch)
            {
                // 空の色だけは照明に追従する。固定色の複製を作らず既存の天井材で形状を取得。
                const int Prototype=Piece.Color==WardWing::Sky ? WardWing::Plaster : Piece.Color;
                auto Model=Part(Ceiling,V::ZeroVector,V(1.),Prototype,Piece.Shape,Piece.Glow());
                if (!Model) return;
                Batch=NewObject<UInstancedStaticMeshComponent>(Ceiling);
                Batch->SetupAttachment(Ceiling->GetRootComponent());
                Batch->SetStaticMesh(Model->GetStaticMesh());
                Batch->SetMaterial(0,Model->GetMaterial(0));
                if (Piece.Color==WardWing::Sky && Base)
                {
                    WestSky=UMaterialInstanceDynamic::Create(Base,this);
                    if (WestSky)
                    {
                        WestSky->SetVectorParameterValue(TEXT("Paint"),Pig(WardWing::Sky));
                        WestSky->SetVectorParameterValue(TEXT("Glow"),Pig(WardWing::Sky)*.65f);
                        Batch->SetMaterial(0,WestSky);
                    }
                }
                Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Batch->SetCastShadow(false);
                if (Piece.Detail) Batch->SetCullDistances(WardWing::NearStart,WardWing::NearEnd);
                Batch->RegisterComponent();
                Model->DestroyComponent();
            }
            Batch->AddInstance(FTransform(R(0,0,Piece.Roll),V(Piece.X,Piece.Y,Piece.Z),
                                          V(Piece.Depth,Piece.Width,Piece.Height)*.01));
        });
        auto Plaque=[&](double X,double Y,double Z,const TCHAR *Name) {
            auto Text=NewObject<UTextRenderComponent>(Ceiling);
            Text->SetupAttachment(Ceiling->GetRootComponent());
            Text->SetRelativeLocation(V(X,Y,Z));
            Text->SetHorizontalAlignment(EHTA_Center);
            Text->SetWorldSize(19);
            Text->SetTextRenderColor(Pig(Snow).ToFColorSRGB());
            Text->SetText(FText::FromString(Name));
            Text->SetCastShadow(false);
            Text->RegisterComponent();
        };
        Plaque(-1085,-487,281,TEXT("EXAM  03"));
        Plaque(-1085,487,281,TEXT("DINING"));
        Plaque(-1230,1135,228,TEXT("WC"));
        // 背景の診察室は両引き戸。開閉中も上部の開口から室内が見える。
        const double EntryX=WardCorridor::ExamX, EntryY=WardCorridor::ExamY;
        Part(Ceiling,V(EntryX,EntryY,246),V(10,409,12),WardWing::Graphite);
        Part(Ceiling,V(EntryX+6,EntryY,246),V(5,16,4),WardWing::Cool);
        for(int Index=0;Index<2;++Index)
        {
            const double Side=Index?1.:-1.;
            auto Leaf=Joint(Ceiling,Ceiling->GetRootComponent(),
                            V(EntryX,EntryY+Side*ExamDoor.Offset(),0));
            ExamLeaves[Index]=Leaf;
            const double Width=WardCorridor::LeafWidth;
            Part(Ceiling,V(0,0,44),V(4,Width,86),WardWing::Teal,0,0,Leaf);
            Part(Ceiling,V(0,0,90),V(5,Width,6),WardWing::Wood,0,0,Leaf);
            Part(Ceiling,V(0,0,232),V(4,Width,14),WardWing::Plaster,0,0,Leaf);
            for(int Edge:{-1,1})
                Part(Ceiling,V(0,Edge*(Width*.5-2),159),V(4,4,132),WardWing::Trim,0,0,Leaf);
            Part(Ceiling,V(0,0,125),V(3,Width-8,5),WardWing::Teal,0,0,Leaf);
        }
    }
    Lounge = Root();
    Lounge->SetActorHiddenInGame(true);
    for (int Sign : {-1,1})
    {
        const double X = Sign * 440.;
        // Two upholstered booth islands, inside the same collision footprints.
        Part(Lounge,{X,0,1},{258,286,2},0x9b896b);
        Part(Lounge,{X,0,26},{192,222,52},0x544b42);
        Part(Lounge,{X,0,51},{200,230,22},0x426e70,1);
        Part(Lounge,{X+Sign*83,0,84},{34,230,70},0x426e70,1);
        for (int End : {-1,1})
            Part(Lounge,{X,End*98.,74},{200,34,46},0x365b60,1);
        for(int Cushion=-1;Cushion<=1;++Cushion)
        {
            Part(Lounge,{X-Sign*8,Cushion*57.,64},{138,54,13},0x6d9a94,1);
            Part(Lounge,{X+Sign*70,Cushion*57.,100},{22,54,37},0x6d9a94,1);
        }
        Part(Lounge,{X-Sign*42,-36,79},{42,30,12},0xd0af89,1);
        Part(Lounge,{X-Sign*46,42,80},{42,28,12},0xd7d9c1,1);
    }
    Part(Lounge,{0,0,1},{300,490,2},0x537b7d);
    for(int Mark:{-1,1})
        Part(Lounge,{Mark*137.,0,2},{5,472,1},0xb4c7b6);
    Dividers = Root();
    Curtain = Root();
    Curtain->SetActorHiddenInGame(true);
    auto WearMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Real/M_WardWearV1.M_WardWearV1"));
    FWardSurface Sheets[WardLinen::Sections];
    for (int i = 0; i < WardLinen::Beds; i++)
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
            Box(J * (WardCorridor::Opening+9)*.5, 0, WardCorridor::DoorHeight*.5,
                {9, 26, WardCorridor::DoorHeight}, Color);
            Box(J * 187, -11, 8, {154, 5, 16}, Steel);
            Box(J * 253, 309, 98, {6, 580, 8}, 0xb18e63);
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
        {
            Box(J * 108, -12, 230, {5, 6, 18}, Steel);
            Box(J * 240, 302, 5, {6, 573, 10}, 0x858e85);
        }
        // Bedside cabinet, slippers and folded linens.
        double X = D.X - 163, Y = D.Y + S * 496;
        // A matching bedside light, book stack and blanket make each bay easy to identify.
        const int Accent=WardLinen::Colors[i+2];
        WardLinen::Build(i,D.X,S,
            [&](int Section,const WardLinen::Vertex &P) {
                auto &Sheet=Sheets[Section];
                Sheet.Normals.Add(V(P.NX,P.NY,P.NZ));
                Sheet.UV.Add({P.U,P.V});
                return Sheet.Vertices.Add(V(P.X,P.Y,P.Z));
            },
            [&](int Section,int A,int B,int C) { Sheets[Section].Indices.Append({A,B,C}); });
        for (int k : {-1, 1})
            Part(Room, {D.X + k * 38, S * 1255., 86}, {11, 43, 13}, Snow, 1);
        Box(242, 180, 200, {4, 45, 62}, 0xd6d7ce);
        Box(239, 180, 212, {2, 35, 37}, Snow);
        for (int k=0;k<4;++k)
            Box(237,180,204+k*5,{1,26,1},0x8e9b97);
        for(int n=0;n<=i;n++)Part(Room,{X+16,Y,97.+n*3},{29,22,3},n%2?Snow:Accent);
        Part(Room,{X-18,Y,112},{4,4,40},Steel,2);
        Part(Room,{X-18,Y,132},{25,25,21},Accent,2,.32f);
        for(int k:{-1,1}){
            Part(Room,{D.X+k*54,S*1185.,86},{5,167,4},Steel);
            for(int j:{-1,1})Part(Room,{D.X+k*54,S*1185.+j*72,92},{7,7,21},Steel,2);
        }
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
    // 帯と縁を別の箱で重ねない。同じ布面を色ごとに分割し、既存の寝具と本の塗りを共有する。
    auto Bedding=NewObject<UProceduralMeshComponent>(Room);
    Bedding->SetupAttachment(Room->GetRootComponent());
    Bedding->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bedding->SetCastShadow(false);
    for (int Section=0; Section<WardLinen::Sections; ++Section)
    {
        const auto &Sheet=Sheets[Section];
        Bedding->CreateMeshSection_LinearColor(Section,Sheet.Vertices,Sheet.Indices,Sheet.Normals,Sheet.UV,
                                               Sheet.Tint,TArray<FProcMeshTangent>(),false,false);
        const uint64 Key=WardFinishes::PaintKey(WardLinen::Colors[Section],0.f);
        if (auto Paint=Paints.FindRef(Key))
            Bedding->SetMaterial(Section,Paint);
    }
    Bedding->RegisterComponent();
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
        // 織物を使う時は専用の単色マテリアルを重複生成しない。
        const int Paint = Fabric[I] ? Snow : (I ? 0x537f89 : 0x86b4b9);
        auto Fold = Part(Curtain, {j * 8., j % 2 * 4., 113}, {9, 8, 222}, Paint);
        if (Fabric[I])
            Fold->SetMaterial(0, Fabric[I]);
    }
    Part(Curtain, {0, 0, 228}, {236, 9, 7}, Steel);
    for (int k = 0; k < 26; k++)
    {
        double t = k * 2 * PI / 26.;
        double x = 16 * FMath::Pow(FMath::Sin(t), 3.);
        double z = 13 * FMath::Cos(t) - 5 * FMath::Cos(2 * t) - 2 * FMath::Cos(3 * t) - FMath::Cos(4 * t);
        Part(Curtain, {x * 2.2, 0, 282 + z * 2.2}, {11, 11, 11}, 0xfa5676, 1, 2.4f);
    }
}
void AWardHUD::InstallFittings(AActor *Host, USceneComponent *Mount, WardCorridor::Group Group)
{
    if (Series) return;
    // 所有者ごとに集約。ワゴンは従来のカートの可視性・向き・移動を継承する。
    TMap<int,UInstancedStaticMeshComponent*> Batches;
    WardCorridor::Build(Group,[&](const WardCorridor::Piece &Item) {
        auto &Batch=Batches.FindOrAdd(Item.Batch());
        if (!Batch)
        {
            auto Model=Part(Host,V::ZeroVector,V(100.),Item.Color,Item.Shape,0,Mount);
            if (!Model) return;
            Batch=NewObject<UInstancedStaticMeshComponent>(Host);
            Batch->SetupAttachment(Mount);
            Batch->SetStaticMesh(Model->GetStaticMesh());
            Batch->SetMaterial(0,Model->GetMaterial(0));
            Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Batch->SetCastShadow(Group==WardCorridor::Group::Trolley);
            Batch->RegisterComponent();
            Model->DestroyComponent();
        }
        Batch->AddInstance(FTransform(R(0,0,Item.Roll),V(Item.X,Item.Y,Item.Z),
                                      V(Item.Depth,Item.Width,Item.Height)*.01f));
    });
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
    MarkMoment(WardMoment::Kind::Fountain,Door(CallBay));
    Award(Side);
    // The intervention sets off an absurd pillow fountain.
    for (int J = 0; J < 12; J++)
    {
        auto A = Root();
        Part(A, {0, 0, 0}, {63, 39, 23}, J % 2 ? Snow : 0xf498ad, 1);
        V P = Door(CallBay) + V(0, 0, 115);
        const V Launch=R(0, 30 * J, 0).RotateVector(V(420, 0, 390 + J * 12));
        // 決勝点では時間が止まるので、最後の一枚でも12個が扇状に見える位置に置く。
        if (Mode==2) P+=Launch*.18+V(0,0,-18.63);
        A->SetActorLocation(P);
        Shots.Add({A, P, Launch, -3, 0});
    }
}
bool AWardHUD::ReadyToKnock()const{
    if(CallState!=2 || Responder<0 || People[Responder].Wait>0)return false;
    return InReach(People[Responder].P,CallBay);
}
void AWardHUD::UpdateCall(float Dt)
{
    NoticeTime -= Dt;
    if (!NoCall && !Practice && !Patrol.Active() && !CallState && Left <= NextCall && Left > 11)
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
        PopSound(this, 580, 980, .2f);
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
            PopSound(this, 440, 890, .32f);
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
