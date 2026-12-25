#include "DNA.h"
#include "RigInstance.h"
#include "SharedRigRuntimeContext.h"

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
    bool Tested = false;
    FWardRig()
    {
        FParse::Value(FCommandLine::Get(), TEXT("WardFace="), Input);
        auto DNA = LoadObject<UDNA>(nullptr, TEXT("/Game/Real/WardDNA.WardDNA"));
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
            if (auto J = Names.Find(FName(UTF8_TO_TCHAR(Name))))
            {
                B.Joint = *J;
                ++Mapped;
            }
            Bones.Add(B);
        }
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
    }
    bool Solve(FContender &F, TArray<FVector> &Pose, float Blink, float Brow, float Smile, float Jaw, float Hurt,
               bool Player)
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
        bool Captured = false;
        if (Player && !Input.IsEmpty())
        {
            TArray<uint8> Buf;
            if (FFileHelper::LoadFileToArray(Buf, *Input) && Buf.Num() == sizeof(Values))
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
            FVector Delta = FVector::ZeroVector;
            for (auto &L : Weights[F.BindIndices[n]])
                Delta += (Bones[L.Bone].World.TransformPosition(Ref) - Ref) * L.Weight;
            if (Delta.ContainsNaN())
                continue;
            Peak = FMath::Max(Peak, Delta.Size());
            Pose[n] += FVector(Delta.Y, Delta.X, Delta.Z).GetClampedToMaxSize(4.) * F.FaceScale;
        }
        if (!Tested && Player && FParse::Param(FCommandLine::Get(), TEXT("WardTest")) && Peak > .001 &&
            (Input.IsEmpty() || Captured))
        {
            FFileHelper::SaveStringToFile(FString::Printf(TEXT("Mapped=%d Controls=%d Capture=%d PeakCm=%f"), Mapped,
                                                          Controls.Num(), int(Captured), Peak),
                                          *(FPaths::ProjectSavedDir() / TEXT("RigTest.txt")));
            Tested = true;
        }
        return true;
    }
};
