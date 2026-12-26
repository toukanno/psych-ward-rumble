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
bool WallHit(V P, double Margin)
{
    double Local=P.X-530*FMath::Clamp(FMath::RoundToInt(P.X/530.),-1,1); double X=FMath::Abs(Local);
    double Y = FMath::Abs(P.Y);
    return (FMath::Abs(Y - Threshold) < Margin + 13 && X > 106.5 - Margin) ||
           (Y > Threshold - Margin && X > 255 - Margin) || (FMath::Abs(Y-1185.) < 110.5 + Margin && X < 57.5 + Margin) ||
        (FMath::Abs(Y-1226)<33+Margin && FMath::Abs(Local+163)<46.5+Margin) ||
        (Y>870 && FMath::Abs(Local-85)<6+Margin && FMath::Abs(Y-1185)<32+Margin);
}
bool Sight(V A,V B,double Width=14){
    int Steps=FMath::Max(1,FMath::CeilToInt(V::Dist2D(A,B)/12.));
    for(int j=1;j<=Steps;++j)if(WallHit(FMath::Lerp(A,B,double(j)/Steps),Width))return false;
    return true;
}
V Constrain(V Start,V End);
V SeparateFighter(V Start,V Push,bool Ally){
    V Goal=Start+Push;
    const int From=Bay(Start);
    if(Ally && From>=0 && Bay(Goal)!=From)
        Goal.Y=FMath::Sign(Start.Y)*(Threshold+1.);
    return Constrain(Start,Goal);
}
V SpawnLane(int Slot,bool Staff){
    constexpr double Lanes[]={0.,-422.,422.};
    return V(Lanes[Slot%3],Staff?553.:-553.,0);
}
constexpr double KnockRadius=166.,KnockHalfWidth=99.;
bool InReach(V Point,int RoomId){
    auto D=Door(RoomId);
    return (Bay(Point)<0||Bay(Point)==RoomId)&&FMath::Abs(Point.X-D.X)<=KnockHalfWidth &&
        V::Dist2D(Point,D)<=KnockRadius && Sight(Point,D,7);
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
// Preserve a clear lane for each approaching member of a pair. Keep a
// detour long enough to round the obstruction instead of flipping each tick.
V FollowRoute(FWardRoute& Path,V Pos,V Target,float Dt,int Lane)
{
    if(!Path.Active || V::Dist2D(Target,Path.Goal)>95 || Bay(Target)!=Bay(Path.Goal)){
        Path=FWardRoute{};
        Path.Active=true;
        Path.Anchor=Pos;
    }
    Path.Goal=Target;
    double Remaining=V::Dist2D(Pos,Target);
    Path.Arrived=Remaining<(Path.Arrived?20.:7.);
    if(Path.Arrived){
        Path.Blocked=Path.Hold=0;
        Path.Anchor=Pos;
        return V::ZeroVector;
    }
    V Point=ViaDoor(Pos,Target);
    if(Bay(Pos)!=Bay(Target) && FMath::Abs(FMath::Abs(Point.Y)-Threshold)<165 &&
       FMath::Abs(Point.X-530.*FMath::RoundToInt(Point.X/530.))<10)
        Point.X+=Lane*43;
    Path.Hold-=Dt;
    if(Path.Hold>0 && V::Dist2D(Pos,Path.Detour)>12)Point=Path.Detour;
    else {
        Path.Hold=0;
        if(V::Dist2D(Pos,Path.Anchor)>14){
            Path.Anchor=Pos;
            Path.Blocked=0;
        }
        Path.Blocked+=Dt;
        if(Path.Blocked>.32f){
            V Forward=(Point-Pos).GetSafeNormal2D();
            double Best=0;
            for(double Angle:{45.,-45.,90.,-90.,132.,-132.,180.}){
                V Step=Forward.RotateAngleAxis(Angle*(Lane<0?-1:1),V::UpVector)*138.;
                V Candidate=Constrain(Pos,Pos+Step);
                if(V::Dist2D(Pos,Candidate)<62 || !Sight(Pos,Candidate,28))continue;
                double Score=V::Dist2D(Candidate,Pos)-.28*FMath::Abs(Angle)
                           +(Sight(Candidate,Point,29)?100.:0.);
                if(Score>Best){Path.Detour=Candidate; Best=Score;}
            }
            if(Best>0){Point=Path.Detour; Path.Hold=.49f;}
            Path.Blocked=0;
            Path.Anchor=Pos;
        }
    }
    return (Point-Pos).GetClampedToMaxSize(35)/35.;
}
// Test the full cart footprint throughout a dash, including its front corners.
bool CartPath(V Start,V End,V Heading)
{
    int Steps=FMath::Max(1,FMath::CeilToInt(V::Dist2D(Start,End)/10.));
    V Forward=Heading.GetSafeNormal2D(),Right(-Forward.Y,Forward.X,0);
    for(int J=0;J<=Steps;J++){
        V Origin=FMath::Lerp(Start,End,double(J)/Steps);
        for(int I=0;I<=4;I++)for(int K=-2;K<=2;K++){
            V Edge=Origin+Forward*(32.+15.*I)+Right*(K*17.);
            if(FMath::Abs(Edge.X)>735 || FMath::Abs(Edge.Y)>1307 || WallHit(Edge,7))return false;
        }
    }
    return !Forward.IsNearlyZero();
}
// The character root is at the soles. Keep the rotated torso and legs inside the free floor area.
double KnockScale(V P, float Wait, const FQuat& Attitude)
{
    const double Base=FMath::Clamp((Wait-1.76)*1.35,.001,.7);
    const double Span=65. + 191.*Attitude.GetAxisZ().Size2D();
    if(!WallHit(P,Span*Base))return Base;
    double Low=0.,High=Base;
    for(int i=0;i<10;i++){
        const double Mid=(Low+High)*.5;
        if(WallHit(P,Mid*Span))High=Mid;
        else Low=Mid;
    }
    return FMath::Max(.001,Low);
}
constexpr float NurseDelay=4.1f;
bool KnockInput(bool Automatic,bool Pressed,bool& Consumed,float Remaining){
    if(Automatic)return Remaining<=7.f-NurseDelay;
    if(!Pressed||Consumed)return false;
    Consumed=true;
    return true;
}
float TrackFacing(float From,float To,float Speed,float Dt,bool ChargingCart){
    // A charge locks the direction of play. Limit the transition on release.
    return FMath::FixedTurn(From,To,FMath::Min(Speed,ChargingCart?84.f:215.f)*Dt);
}
double OverheadHeight(double Shake,double Level,double Clock){
    return FMath::Clamp(725.+Shake*55.*Level*FMath::Sin(Clock*63.),600.,948.);
}
V OverheadEye(V P,double Shake,double Level,double Clock){
    return V(-756 + P.X * .80f, P.Y * .79f, OverheadHeight(Shake,Level,Clock));
}
V BehindPlayer(V P,R Direction,double Side,float Dt,float& Length,int ClosedRoom=-1)
{
    const V Pivot=P+V(0,0,173);
    V End=P+Direction.RotateVector(V(-237,64*Side,183));
    End.X=FMath::Clamp(End.X,-786.,786.);
    End.Y=FMath::Clamp(End.Y,-1320.,1320.);
    const V Ray=End-Pivot;
    float Limit=1;
    for(int step=1;step<=64;step++){
        V Sample=Pivot+Ray*(step/64.);
        if(ClosedRoom>=0 && Bay(P)!=ClosedRoom && Bay(Sample)==ClosedRoom){
            Limit=(step-1)/64.f;
            break;
        }
        if(WallHit(Sample,16)&&(FMath::Abs(Sample.Y)<1050||
             FMath::Abs(Sample.X-530*FMath::RoundToInt(Sample.X/530.))>224)){
            Limit=(step-1)/64.f;
            break;
        }
    }
    Length=FMath::Min(Limit,FMath::FInterpTo(Length,Limit,Dt,8));
    return Pivot+Ray*Length;
}
bool CameraOverlap(V P,V Eye,bool Self,float Length)
{
    return (Self && Length<.32f)||V::DistSquared2D(P,Eye)<78.*78.;
}
} // namespace
void AWardHUD::UpdateVisibility(const V& Eye){
    if(Curtain)Curtain->SetActorScale3D(V(1.,1.,ShoulderView?1.:.30));
    for(int i=0;i<6;i++){
        auto& Actor=People[i];
        const bool Obscures=ShoulderView && CameraOverlap(Actor.P,Eye,i==0,ArmLength);
        Actor.Body->SetActorHiddenInGame(Private(i)||Obscures);
    }
}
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
        // A matching bedside light, book stack and blanket make each bay easy to identify.
        const int Palette[]={0x4e9491,0xe59955,0x697dbc,0xd2ac53,0xaf6991,0x5b9074};
        int Accent=Palette[i];
        Part(Room,{D.X,S*1150.,94},{107,55,4},Accent);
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
    for (int j = -13; j <= 13; j++)
        Part(Curtain, {j * 8., j % 2 * 4., 113}, {9, 8, 222}, j % 2 ? 0x537f89 : 0x86b4b9);
    Part(Curtain, {0, 0, 228}, {236, 9, 7}, Steel);
    for (int k = 0; k < 26; k++)
    {
        double t = k * 2 * PI / 26.;
        double x = 16 * FMath::Pow(FMath::Sin(t), 3.);
        double z = 13 * FMath::Cos(t) - 5 * FMath::Cos(2 * t) - 2 * FMath::Cos(3 * t) - FMath::Cos(4 * t);
        Part(Curtain, {x * 2.2, 0, 282 + z * 2.2}, {11, 11, 11}, 0xfa5676, 1, 2.4f);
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
    Responder=-1;
    CallTime=0;
    KnockConsumed=false;
    NoticeSide=Side;
    NextCall = Left - MatchRandom.FRandRange(11.f, 19.f);
    if (Side < 0){
        Notice.Reset();
        NoticeTime=0;
        return;
    }
    Notice = Side ? TEXT("ノック成功！  ご歓談は談話室で   医療 +1") : TEXT("時間切れ！  ノックが間に合わず患者 +1");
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
        if(Responder>=0&&People[Responder].Wait>0){
            for(int k=0;k<6;++k)if(People[k].Job==1&&People[k].Wait<=0){Responder=k;break;}
        }
        const bool Pressed=PlayerOwner->WasInputKeyJustPressed(Bound[8]) ||
                           PlayerOwner->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left);
        if ((Responder||!IdleTrial)&&ReadyToKnock() &&
            KnockInput(Responder!=0 || Test,Pressed,KnockConsumed,CallTime))
        {
            People[Responder].Knocks++;
            EndCall(1);
        }
        else if (CallTime <= 0)
            EndCall(0);
    }
}
