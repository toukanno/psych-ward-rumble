#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif
#include "DNA.h"
#include "RigInstance.h"
#include "SharedRigRuntimeContext.h"

// Sequential evaluation on the HUD game thread. All actors share the bind pose.
struct FWardRig
{
    struct FBone
    {
        int Parent = -1, Joint = -1;
        // Positive for upper teeth, negative for lower teeth.
        int8 Arch=0;
        bool Tongue=false;
        FTransform Local, World, Inverse;
    };
    struct FLink
    {
        int Bone;
        float Weight;
    };
    TSharedPtr<FSharedRigRuntimeContext> Context;
    TUniquePtr<FRigInstance> Instance;
    TArray<FBone> Bones;
    TArray<TArray<FLink>> Weights;
    TMap<FString, int> Controls;
    FString Input;
    static FDateTime CaptureTimestamp(const FString& File){
#if PLATFORM_WINDOWS
        // UE rounds the Windows file timestamp down to whole seconds.
        // A 750 ms expiry needs the original 100 ns FILETIME ticks.
        const FString Path=IFileManager::Get().ConvertToAbsolutePathForExternalAppForRead(*File);
        WIN32_FILE_ATTRIBUTE_DATA Info{};
        if(!::GetFileAttributesExW(*Path,GetFileExInfoStandard,&Info))return FDateTime::MinValue();
        const auto Stamp=Info.ftLastWriteTime;
        const uint64 Ticks=(uint64(Stamp.dwHighDateTime)<<32)|Stamp.dwLowDateTime;
        const FDateTime Epoch(1601,1,1);
        if(Ticks>uint64(FDateTime::MaxValue().GetTicks()-Epoch.GetTicks()))return FDateTime::MinValue();
        return FDateTime(Epoch.GetTicks()+int64(Ticks));
#else
        return IFileManager::Get().GetTimeStamp(*File);
#endif
    }
    static bool FreshCapture(const FDateTime& Now,const FDateTime& Stamp){
        const double Age=(Now-Stamp).GetTotalSeconds();
        // On Windows the file timestamp can lead the clock read by a timer tick.
        // Allow that small skew, while rejecting stale or future-dated sessions.
        return Age>=-.05&&Age<.75;
    }
    int Mapped = 0;
    int Style = 0;
    // Warp the rest pose and bind points together, then recover parent-local offsets.
    FVector FitRest(FVector P) const
    {
        const double Jaw = 1. - FMath::SmoothStep(150., 159., P.Z);
        const double Face = FMath::SmoothStep(144., 151., P.Z);
        const double Mid = FMath::SmoothStep(5., 11., P.Y);
        const double Nose = Mid * FMath::Exp(-FMath::Square(P.X / 2.1) - FMath::Square((P.Z - 157.) / 2.6));
        const double Cheek =
            Mid * FMath::Exp(-FMath::Square((FMath::Abs(P.X) - 4.1) / 2.) - FMath::Square((P.Z - 157.5) / 2.3));
        constexpr double W[] = {1.02, .96, 1.035, 1.11, 1.02, .96}, H[] = {1., .985, 1.025, .98, 1.065, 1.};
        constexpr double J[] = {.03, -.055, .025, .05, -.06, -.045}, C[] = {.12, .08, -.12, .24, -.09, .15},
                         N[] = {.18, -.16, .29, .10, .24, -.11};
        return P + FVector(P.X * (W[Style] - 1 + Jaw * J[Style]), N[Style] * Nose + C[Style] * Cheek,
                           (P.Z - 159.) * (H[Style] - 1)) *
                       Face;
    }
    struct FOffset{int Vertex;FVector3f Delta;};
    struct FShape{int Channel;TArray<FOffset> Offsets;};
    TArray<FShape> Shapes;
    TArray<FVector3f> Correction;
    void LoadCorrections(){
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/FString::Printf(TEXT("WardData/Corrections%d.bin"),Style))))return;
        FMemoryReader Stream(Bytes);
        int Tag=0,Id=0,N=0;
        Stream<<Tag<<Id<<N;
        if(Tag!=0x57415244 || Id!=Style || N<1 || N>4096)return;
        TArray<FShape> Temp;
        for(int i=0;i<N;i++){
            FShape Shape{};
            int Count=0;
            Stream<<Shape.Channel<<Count;
            if(Count<0 || Count>5999 || Stream.IsError())return;
            Shape.Offsets.SetNumUninitialized(Count);
            for(auto &O:Shape.Offsets){
                Stream<<O.Vertex<<O.Delta;
                if(Stream.IsError() || O.Vertex<0 || O.Vertex>=5999 || O.Delta.ContainsNaN())return;
            }
            Temp.Add(MoveTemp(Shape));
        }
        if(Stream.AtEnd()&&!Stream.IsError())Shapes=MoveTemp(Temp);
    }
    bool Individual = false;
    bool Tested = false;
    TArray<FString> MissingJoints;
    TSet<int> BoundInputs;
    explicit FWardRig(int32 Portrait)
    {
        FParse::Value(FCommandLine::Get(), TEXT("WardFace="), Input);
        auto Path = FString::Printf(TEXT("/Game/Real/WardCast%d_Head.WardCast%d_Head"), Portrait, Portrait);
        bool SimulateMissing=false;
#if WITH_EDITOR
        int Skip=-1;
        SimulateMissing=FParse::Value(FCommandLine::Get(),TEXT("WardTestMissing="),Skip)&&Skip==Portrait;
#endif
        auto DNA = SimulateMissing?nullptr:LoadObject<UDNA>(nullptr, *Path, nullptr, LOAD_NoWarn);
        const bool CustomDNA = DNA != nullptr;
        if (!DNA)
            UE_LOG(LogTemp,Warning,TEXT("Ward missing individual DNA for %s (%s)"),WardNames[Portrait],*Path);
        if (!DNA)
            DNA = LoadObject<UDNA>(nullptr, TEXT("/Game/Real/WardDNA.WardDNA"));
        if (!DNA)
            return;
        Context = DNA->GetRigRuntimeContext();
        if (!Context || !Context->RigLogic || !Context->DNAReader)
            return;
        auto &Reader = *Context->DNAReader;
        TMap<FName, int> Names;
        for (int i = 0; i < Reader.GetJointCount(); ++i)
            Names.Add(FName(*Reader.GetJointName(i)), i);
        for (int i = 0; i < Reader.GetRawControlCount(); ++i)
            Controls.Add(Reader.GetRawControlName(i), i);
        TArray<uint8> Data;
        if (!FFileHelper::LoadFileToArray(Data, *(FPaths::ProjectContentDir() / TEXT("WardData/Bind.bin"))))
            return;
        FMemoryReader Ar(Data);
        int Count = 0, Verts = 0;
        Ar << Count << Verts;
        if (Count <= 0 || Count > 4096 || Verts <= 0 || Verts > 100000)
            return;
        for (int i = 0; i < Count; i++)
        {
            FBone B;
            int Len = 0;
            Ar << B.Parent << Len;
            if (Len < 1 || Len > 255 || B.Parent >= i || B.Parent < -1)
                return;
            char Name[256] = {};
            Ar.Serialize(Name, Len);
            float T[7] = {};
            Ar.Serialize(T, sizeof(T));
            B.Local = FTransform(FQuat(T[3], T[4], T[5], T[6]).GetNormalized(), FVector(T[0], T[1], T[2]));
            B.World = B.Parent < 0 ? B.Local : B.Local * Bones[B.Parent].World;
            B.Inverse = B.World.Inverse();
            const FString JointName=UTF8_TO_TCHAR(Name);
            B.Arch=JointName.EndsWith(TEXT("TeethUpper"))?1:JointName.EndsWith(TEXT("TeethLower"))?-1:0;
            B.Tongue=JointName.Contains(TEXT("Tongue"));
            if (auto J = Names.Find(FName(*JointName)))
            {
                B.Joint = *J;
                ++Mapped;
            }
            else MissingJoints.Add(UTF8_TO_TCHAR(Name));
            Bones.Add(B);
        }
        Style = Portrait;
        for (auto &Bone : Bones)
        {
            Bone.World.SetTranslation(FitRest(Bone.World.GetTranslation()));
            Bone.Inverse = Bone.World.Inverse();
        }
        for (auto &Bone : Bones)
            Bone.Local = Bone.Parent < 0 ? Bone.World : Bone.World.GetRelativeTransform(Bones[Bone.Parent].World);
        Weights.SetNum(Verts);
        for (auto &W : Weights)
        {
            int Size = 0;
            Ar << Size;
            if (Size < 0 || Size > 64)
                return;
            while (Size--)
            {
                FLink L{};
                Ar << L.Bone << L.Weight;
                if (!Bones.IsValidIndex(L.Bone))
                    return;
                W.Add(L);
            }
        }
        if (Ar.IsError() || !Ar.AtEnd() || !Mapped)
            return;
        Instance = MakeUnique<FRigInstance>(Context->RigLogic.Get());
        Instance->SetLOD(0);
        Individual=CustomDNA;
        if(Individual)LoadCorrections();
    }
    void PrepareMouth(FContender& Actor)const
    {
        // Paired seal edge of this LOD2 topology, right to left. Resolve
        // against the mesh reindexing, not the procedural vertex order.
        constexpr int Upper[]={146,145,144,165,166,178,183,188,193,202,201,208,213,2904,
            3284,3279,3272,3273,3264,3259,3254,3249,3237,3236,3215,3216,3217};
        constexpr int Lower[]={307,308,309,317,318,322,326,330,334,338,342,343,350,2884,
            3421,3414,3413,3409,3405,3401,3397,3393,3389,3388,3380,3379,3378};
        Actor.LipContact.Reset();
        Actor.MouthCorners.Reset();
        for(int K=0;K<UE_ARRAY_COUNT(Upper);++K){
            const int Top=Actor.BindIndices.Find(Upper[K]), Bottom=Actor.BindIndices.Find(Lower[K]);
            if(Top>=0&&Bottom>=0)Actor.LipContact.Emplace(Top,Bottom);
        }
        for(int K=0;K<Actor.BindIndices.Num();K++){
            if(Actor.BindIndices[K]>=5999)continue;
            const auto& Q=Actor.BindPose[K];
            const double Mask=FMath::SmoothStep(9.5,11.,Q.Y)*
                FMath::Exp(-FMath::Square((FMath::Abs(Q.X)-2.36)/.84)-FMath::Square((Q.Z-153.5)/.84));
            if(Mask>.015)Actor.MouthCorners.Add({K,float(Mask)});
        }
        for(int n=0;n<Actor.BindIndices.Num();++n){
            const int Id=Actor.BindIndices[n];
            if(Id<5999||Id>=7799||!Weights.IsValidIndex(Id))continue;
            const auto& Q=Actor.BindPose[n];
            double Arch=0,Tongue=0;
            for(const auto& Link:Weights[Id]){
                Arch+=Link.Weight*Bones[Link.Bone].Arch;
                if(Bones[Link.Bone].Tongue)Tongue+=Link.Weight;
            }
            // The largest oral island includes both arches and the tongue.
            // Never sample lip colour or enamel from the tongue.
            const bool Crown=Arch>.28 ? Q.Z<=154.68 : Arch<-.28 && Q.Z>=152.46;
            const bool Enamel=Crown && Tongue<.2;
            Actor.DepthUV[n].Y=Enamel?1.:-1.;
            if(Enamel)(Arch>0?Actor.UpperArch:Actor.LowerArch).Add(n);
            if(!Enamel)Actor.DepthUV[n].X=FMath::Min(Q.Y,Tongue>.2?10.65:9.8);
            if(Tongue>.55)Actor.TongueVertices.Add(n);
        }
    }
    bool Solve(FContender &F, TArray<FVector> &Pose, float Blink, float Brow, float Smile, float Jaw, float Hurt,
               bool Player, bool ApplyMorph=true, const float* TestInputs=nullptr)
    {
        if (!Instance)
            return false;
        float Values[21] = {Jaw};
        for (int k = 0; k < 2; k++)
        {
            float *P = Values + 1 + 10 * k;
            P[0] = Blink;
            P[1] = FMath::Max(Brow, 0.f);
            P[2] = FMath::Max(-Brow, 0.f);
            P[3] = FMath::Max(Smile, 0.f);
            P[4] = FMath::Max(-Smile, 0.f);
            P[5] = Hurt;
            P[6] = Hurt * .45f;
            P[7] = P[1] * .65f;
            P[8] = P[3] * .3f;
            P[9] = Jaw * .26f;
        }
        if(TestInputs)for(int I=0;I<21;++I)
            Values[I]=FMath::IsFinite(TestInputs[I])?FMath::Clamp(TestInputs[I],0.f,1.f):0.f;
        bool Captured = false;
        if (Player && !Input.IsEmpty())
        {
            TArray<uint8> Buf;
            if (FreshCapture(FDateTime::UtcNow(),CaptureTimestamp(Input)) && FFileHelper::LoadFileToArray(Buf, *Input) && Buf.Num() == sizeof(Values))
            {
                Captured = true;
                for (int i = 0; i < 21; i++)
                {
                    float A;
                    FMemory::Memcpy(&A, Buf.GetData() + 4 * i, 4);
                    if (FMath::IsFinite(A))
                        Values[i] = FMath::Clamp(A, 0.f, 1.f);
                }
            }
        }
        F.Grin=FMath::Clamp((Values[4]+Values[14])*.5f,0.f,1.f);
        F.Brow=FMath::Clamp((Values[2]+Values[12])*.5f,0.f,1.f);
        F.Lids[0]=FMath::Clamp(Values[1],0.f,1.f);
        F.Lids[1]=FMath::Clamp(Values[11],0.f,1.f);
        F.Lid=FMath::Clamp((Values[1]+Values[11])*.5f,0.f,1.f);
        auto Set = [&](const FString &Key, float A) {
            if (auto Id = Controls.Find(FString(TEXT("CTRL_expressions.")) + Key))
            {
                if(BoundInputs.Num()<21)BoundInputs.Add(*Id);
                Instance->SetRawControl(*Id, FMath::Clamp(A, 0.f, 1.f));
            }
        };
        Set(TEXT("jawOpen"), Values[0]);
        const TCHAR *Keys[] = {
            TEXT("eyeBlink"),           TEXT("browRaiseIn"),         TEXT("browDown"),    TEXT("mouthCornerPull"),
            TEXT("mouthCornerDepress"), TEXT("eyeSquintInner"),      TEXT("noseWrinkle"), TEXT("browRaiseOuter"),
            TEXT("eyeCheekRaise"),      TEXT("mouthLowerLipDepress")};
        for (int k = 0; k < 2; k++)
            for (int j = 0; j < 10; j++)
            {
                float Value=Values[1+k*10+j];
                // A wide jaw already pulls the oral commissure. Compress
                // only the end of each side's pull/depress range.
                if(j==3||j==4){
                    const float Tail=FMath::Max(0.f,Value-.5f);
                    Value=(FMath::Min(.5f,Value)+Tail/(1.f+1.85f*Tail))*
                          (1.f-.32f*FMath::SmoothStep(.22f,.9f,Values[0]));
                }
                Set(FString(Keys[j]) + (k ? TEXT("R") : TEXT("L")),Value);
            }
        Context->RigLogic->Calculate(Instance.Get());
        auto D = Instance->GetJointOutputs();
        auto Blends=Instance->GetBlendShapeOutputs();
        Correction.Reset();Correction.AddZeroed(5999);
        double MorphPeak=0;
        for(const auto &Shape:Shapes){
            if(!Blends.IsValidIndex(Shape.Channel))continue;
            float A=Blends[Shape.Channel];
            if(!FMath::IsFinite(A)||FMath::Abs(A)<.0001f)continue;
            for(const auto &O:Shape.Offsets)Correction[O.Vertex]+=O.Delta*A;
        }
        for (auto &B : Bones)
        {
            FTransform L = B.Local;
            if (B.Joint >= 0 && D.IsValidIndex(10 * B.Joint + 9))
            {
                auto A = D.GetData() + 10 * B.Joint;
                L.AddToTranslation(FVector(A[0], A[1], A[2]));
                FQuat Q(A[3], A[4], A[5], A[6]);
                if (Q.IsNormalized())
                    L.SetRotation((L.GetRotation() * Q).GetNormalized());
                L.SetScale3D(FVector(1 + A[7], 1 + A[8], 1 + A[9]));
            }
            B.World = B.Parent < 0 ? L : L * Bones[B.Parent].World;
        }
        for (auto &B : Bones)
            B.World = B.Inverse * B.World;
        double Peak = 0;
        for (int n = 0; n < Pose.Num(); n++)
        {
            if (!Weights.IsValidIndex(F.BindIndices[n]))
                continue;
            auto Ref = F.BindPose[n];
            FVector Offset = ApplyMorph && Correction.IsValidIndex(F.BindIndices[n])? FVector(Correction[F.BindIndices[n]]):FVector::ZeroVector;
            MorphPeak=FMath::Max(MorphPeak,Offset.Size());
            FVector Delta = FVector::ZeroVector;
            for (auto &L : Weights[F.BindIndices[n]])
                Delta += (Bones[L.Bone].World.TransformPosition(Ref+Offset) - Ref) * L.Weight;
            if (Delta.ContainsNaN())
                continue;
            Peak = FMath::Max(Peak, Delta.Size());
            Pose[n] += FVector(Delta.Y, Delta.X, Delta.Z).GetClampedToMaxSize(4.) * F.FaceScale;
        }
        // Preserve left/right movement while limiting sharp lateral spikes.
        for(const auto& Corner:F.MouthCorners){
            const int Id=Corner.Vertex;
            const FVector Delta=Pose[Id]-F.Neutral[Id];
            const int Side=F.BindPose[Id].X>0?0:10;
            const double Strength=FMath::Max(Values[4+Side],Values[5+Side]);
            const double Amount=Corner.Weight*FMath::SmoothStep(.14,.84,Strength);
            Pose[Id]-=FVector(Delta.X*.10,Delta.Y*.22,Delta.Z*.18)*Amount;
            Pose[Id].Z+=.21*Corner.Weight*Values[4+Side]*F.FaceScale;
        }
        const double Closed=1.-FMath::SmoothStep(.035,.17,double(Values[0]));
        if(Closed>0)for(const auto& Pair:F.LipContact){
            auto& Upper=Pose[Pair.X];
            auto& Lower=Pose[Pair.Y];
            const double Mid=.5*(Upper.Z+Lower.Z);
            Upper.Z=FMath::Lerp(Upper.Z,Mid-.003*F.FaceScale,Closed);
            Lower.Z=FMath::Lerp(Lower.Z,Mid+.003*F.FaceScale,Closed);
            const double Depth=.5*(Upper.X+Lower.X);
            Upper.X=FMath::Lerp(Upper.X,Depth+.004*F.FaceScale,Closed);
            Lower.X=FMath::Lerp(Lower.X,Depth,Closed);
        }
        // Align the visible incisor edges to the slightly longer photo lips.
        // The offsets taper to zero on closure. Preserve the solved jaw drive.
        const double Open=FMath::SmoothStep(.08,.54,double(Values[0]))*F.FaceScale;
        for(int n:F.UpperArch)Pose[n].Z-=.34*Open;
        for(int n:F.LowerArch)Pose[n].Z+=.12*Open;
        for(int n:F.TongueVertices)Pose[n]+=FVector(-.11,0,-.15)*Open;
        if (!Tested && FParse::Param(FCommandLine::Get(), TEXT("WardTest")) && Peak > .001 && (Shapes.IsEmpty()||MorphPeak>0.00001) &&
            (!Player || Input.IsEmpty() || Captured))
        {
            FFileHelper::SaveStringToFile(
                FString::Printf(TEXT("Individual=%d Mapped=%d Controls=%d Capture=%d PeakCm=%f Shapes=%d MorphCm=%.8f Style=%d"), int(Individual),
                                Mapped, Controls.Num(), int(Captured), Peak,Shapes.Num(),MorphPeak,Style),
                *(FPaths::ProjectSavedDir() / FString::Printf(TEXT("RigTest%d.txt"), Style)));
            Tested = true;
        }
        return true;
    }
};
