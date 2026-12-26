#include "DNA.h"
#include "RigInstance.h"
#include "SharedRigRuntimeContext.h"
#include "WardRigGuard.h"

// Sequential evaluation on the HUD game thread. All actors share the bind pose.
struct FWardRig
{
    struct FBone
    {
        int Parent = -1, Joint = -1;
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
    explicit FWardRig(int32 Portrait)
    {
        if (Portrait < 0 || Portrait >= 6)
            return;
        FParse::Value(FCommandLine::Get(), TEXT("WardFace="), Input);
        auto Path = FString::Printf(TEXT("/Game/Real/WardCast%d_Head.WardCast%d_Head"), Portrait, Portrait);
        auto DNA = LoadObject<UDNA>(nullptr, *Path, nullptr, LOAD_NoWarn);
        const bool CustomDNA = DNA != nullptr;
        if (!DNA)
            DNA = LoadObject<UDNA>(nullptr, TEXT("/Game/Real/WardDNA.WardDNA"));
        if (!DNA)
            return;
        Individual = CustomDNA;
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
        if (Ar.IsError() || Count <= 0 || Count > 4096 || Verts <= 0 || Verts > 100000)
            return;
        for (int i = 0; i < Count; i++)
        {
            FBone B;
            int Len = 0;
            Ar << B.Parent << Len;
            if (Ar.IsError() || Len < 1 || Len > 255 || B.Parent >= i || B.Parent < -1)
                return;
            char Name[256] = {};
            Ar.Serialize(Name, Len);
            float T[7] = {};
            Ar.Serialize(T, sizeof(T));
            if (Ar.IsError() || !WardRigGuard::ValidBind(T))
                return;
            B.Local = FTransform(FQuat(T[3], T[4], T[5], T[6]).GetNormalized(), FVector(T[0], T[1], T[2]));
            B.World = B.Parent < 0 ? B.Local : B.Local * Bones[B.Parent].World;
            B.Inverse = B.World.Inverse();
            if (auto J = Names.Find(FName(UTF8_TO_TCHAR(Name))))
            {
                B.Joint = *J;
                ++Mapped;
            }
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
            if (Ar.IsError() || Size < 0 || Size > 64)
                return;
            double TotalWeight = 0.;
            while (Size--)
            {
                FLink L{};
                Ar << L.Bone << L.Weight;
                if (Ar.IsError() || !Bones.IsValidIndex(L.Bone) || !WardRigGuard::ValidWeight(L.Weight))
                    return;
                L.Weight = FMath::Clamp(L.Weight, 0.f, 1.f);
                TotalWeight += L.Weight;
                W.Add(L);
            }
            const float Factor = WardRigGuard::WeightScale(TotalWeight);
            if (Factor != 1.f)
                for (auto &Influence : W)
                    Influence.Weight *= Factor;
        }
        if (Ar.IsError() || !Ar.AtEnd() || !Mapped)
            return;
        Instance = MakeUnique<FRigInstance>(Context->RigLogic.Get());
        Instance->SetLOD(0);
        if(Individual)LoadCorrections();
    }
    bool Solve(FContender &F, TArray<FVector> &Pose, float Blink, float Brow, float Smile, float Jaw, float Hurt,
               bool Player)
    {
        if (!Instance || !Context || !Context->RigLogic || Pose.Num() != F.BindIndices.Num() ||
            Pose.Num() != F.BindPose.Num() || Pose.Num() != F.Neutral.Num() || !FMath::IsFinite(F.FaceScale))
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
        bool Captured = false;
        if (Player && !Input.IsEmpty())
        {
            const double Age=(FDateTime::UtcNow()-IFileManager::Get().GetTimeStamp(*Input)).GetTotalSeconds();
            if (Age>=-.05 && Age<.75)
            {
                // 外部入力は21チャンネル分だけ読み、途中で切れた場合は既定の表情を保つ。
                TUniquePtr<FArchive> CaptureStream(IFileManager::Get().CreateFileReader(*Input));
                if (CaptureStream && CaptureStream->TotalSize() == int64(sizeof(Values)))
                {
                    float Raw[21] = {};
                    CaptureStream->Serialize(Raw, sizeof(Raw));
                    Captured = !CaptureStream->IsError() && WardExpression::CaptureFrame(Raw,Values);
                }
            }
        }
        auto Set = [&](const FString &Key, float A) {
            if (auto Id = Controls.Find(FString(TEXT("CTRL_expressions.")) + Key))
                Instance->SetRawControl(*Id, WardRigGuard::Control(A));
        };
        Set(TEXT("jawOpen"), Values[0]);
        const TCHAR *Keys[] = {
            TEXT("eyeBlink"),           TEXT("browRaiseIn"),         TEXT("browDown"),    TEXT("mouthCornerPull"),
            TEXT("mouthCornerDepress"), TEXT("eyeSquintInner"),      TEXT("noseWrinkle"), TEXT("browRaiseOuter"),
            TEXT("eyeCheekRaise"),      TEXT("mouthLowerLipDepress")};
        for (int k = 0; k < 2; k++)
            for (int j = 0; j < 10; j++)
                Set(FString(Keys[j]) + (k ? TEXT("R") : TEXT("L")), Values[1 + k * 10 + j]);
        Context->RigLogic->Calculate(Instance.Get());
        auto D = Instance->GetJointOutputs();
        if (!D.IsValidIndex(9))
            return false;
        auto Blends=Instance->GetBlendShapeOutputs();
        Correction.Reset();Correction.AddZeroed(5999);
        double MorphPeak=0;
        for(const auto &Shape:Shapes){
            if(!Blends.IsValidIndex(Shape.Channel))continue;
            float A=Blends[Shape.Channel];
            if(!FMath::IsFinite(A))return false;
            if(FMath::Abs(A)<.0001f)continue;
            for(const auto &O:Shape.Offsets){
                Correction[O.Vertex]+=O.Delta*A;
                if(Correction[O.Vertex].ContainsNaN())return false;
            }
        }
        for (auto &B : Bones)
        {
            FTransform L = B.Local;
            if (B.Joint >= 0 && D.IsValidIndex(10 * B.Joint + 9))
            {
                auto A = D.GetData() + 10 * B.Joint;
                if (!WardRigGuard::ValidOutput(A))
                    return false;
                L.AddToTranslation(FVector(A[0], A[1], A[2]));
                FQuat Q(A[3], A[4], A[5], A[6]);
                if (Q.IsNormalized())
                    L.SetRotation((L.GetRotation() * Q).GetNormalized());
                L.SetScale3D(FVector(1 + A[7], 1 + A[8], 1 + A[9]));
            }
            B.World = B.Parent < 0 ? L : L * Bones[B.Parent].World;
            if (B.World.ContainsNaN())
                return false;
        }
        for (auto &B : Bones)
            B.World = B.Inverse * B.World;
        double Peak = 0;
        for (int n = 0; n < Pose.Num(); n++)
        {
            // 途中で異常が見つかったら、既に動かした頂点も戻して代替表情の二重適用を防ぐ。
            if (!Weights.IsValidIndex(F.BindIndices[n]))
            {
                Pose = F.Neutral;
                return false;
            }
            auto Ref = F.BindPose[n];
            FVector Offset = Correction.IsValidIndex(F.BindIndices[n])? FVector(Correction[F.BindIndices[n]]):FVector::ZeroVector;
            MorphPeak=FMath::Max(MorphPeak,Offset.Size());
            FVector Delta = FVector::ZeroVector;
            for (auto &L : Weights[F.BindIndices[n]])
                Delta += (Bones[L.Bone].World.TransformPosition(Ref+Offset) - Ref) * L.Weight;
            if (Delta.ContainsNaN())
            {
                Pose = F.Neutral;
                return false;
            }
            Peak = FMath::Max(Peak, Delta.Size());
            Pose[n] += FVector(Delta.Y, Delta.X, Delta.Z).GetClampedToMaxSize(4.) * F.FaceScale;
        }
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
