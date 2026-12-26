#include "DNA.h"
#include "RigValidation.h"
#include "RigInstance.h"
#include "SharedRigRuntimeContext.h"

// Sequential evaluation on the HUD game thread. All actors share the bind pose.
struct FWardRig
{
    struct FBone
    {
        int Parent = -1, Joint = -1;
        FTransform Local, World, Inverse;
        bool Teeth = false;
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
    bool SpeechPreview = false;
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
        FParse::Value(FCommandLine::Get(), TEXT("WardFace="), Input);
        SpeechPreview = FParse::Param(FCommandLine::Get(), TEXT("WardSpeechPreview"));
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
            if (Ar.IsError() || !WardRigValidation::ValidTransform(T))
                return;
            B.Local = FTransform(FQuat(T[3], T[4], T[5], T[6]).GetNormalized(), FVector(T[0], T[1], T[2]));
            B.World = B.Parent < 0 ? B.Local : B.Local * Bones[B.Parent].World;
            B.Inverse = B.World.Inverse();
            const FString BoneLabel(UTF8_TO_TCHAR(Name));
            B.Teeth = BoneLabel.EndsWith(TEXT("TeethUpper")) || BoneLabel.EndsWith(TEXT("TeethLower")) ||
                      BoneLabel.EndsWith(TEXT("UpperTeeth")) || BoneLabel.EndsWith(TEXT("LowerTeeth"));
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
            double Total = 0.;
            while (Size--)
            {
                FLink L{};
                Ar << L.Bone << L.Weight;
                if (Ar.IsError() || !WardRigValidation::ValidInfluence(L.Bone, Bones.Num(), L.Weight))
                    return;
                Total += L.Weight;
                W.Add(L);
            }
            // 重みの総和が1からずれると、首や顎の変形量に差が出る。
            if (!W.IsEmpty())
            {
                if (!WardRigValidation::Normalizable(Total))
                    return;
                for (auto &L : W) L.Weight = float(L.Weight / Total);
            }
        }
        if (Ar.IsError() || !Ar.AtEnd() || !Mapped)
            return;
        Instance = MakeUnique<FRigInstance>(Context->RigLogic.Get());
        Instance->SetLOD(0);
        if(Individual)LoadCorrections();
    }
    double EnamelWeight(int Index) const
    {
        if (!Instance || !Weights.IsValidIndex(Index)) return 0.;
        double Weight=0.;
        for(const auto &Link : Weights[Index])
            if(Bones[Link.Bone].Teeth) Weight+=Link.Weight;
        return WardFaceStudy::Enamel(Index,Weight);
    }
    bool Solve(FContender &F, TArray<FVector> &Pose, float Blink, float Brow, float Smile, float Jaw, float Hurt,
               bool Player, bool ApplyMorph=true)
    {
        if (!Instance || F.BindIndices.Num() != Pose.Num() || F.BindPose.Num() != Pose.Num())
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
            TArray<uint8> Buf;
            const int32 Bytes = SpeechPreview ? sizeof(float) : sizeof(Values);
            if (WardRigValidation::FreshCapture((FDateTime::UtcNow()-IFileManager::Get().GetTimeStamp(*Input)).GetTotalSeconds()) &&
                IFileManager::Get().FileSize(*Input) == Bytes && FFileHelper::LoadFileToArray(Buf, *Input) && Buf.Num() == Bytes)
            {
                if (SpeechPreview)
                {
                    float Open;
                    FMemory::Memcpy(&Open, Buf.GetData(), sizeof(Open));
                    Captured = WardRigValidation::ApplySpeech(Values, Open);
                }
                else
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
        }
        auto Set = [&](const FString &Key, float A) {
            if (auto Id = Controls.Find(FString(TEXT("CTRL_expressions.")) + Key))
                Instance->SetRawControl(*Id, FMath::Clamp(A, 0.f, 1.f));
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
                bool Valid = true;
                for (int K = 0; K < 10; ++K) Valid &= FMath::IsFinite(A[K]);
                if (Valid)
                {
                    L.AddToTranslation(FVector(A[0], A[1], A[2]));
                    FQuat Q(A[3], A[4], A[5], A[6]);
                    if (Q.IsNormalized())
                        L.SetRotation((L.GetRotation() * Q).GetNormalized());
                    L.SetScale3D(FVector(1 + A[7], 1 + A[8], 1 + A[9]));
                }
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
