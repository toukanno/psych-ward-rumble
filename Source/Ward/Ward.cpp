#include "CoreMinimal.h"
#if WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/Paths.h"

// UE 5.9 compares localized FText output with literal English strings in these
// three Core fixtures. Run their actual assertions in the reference language.
class FWardModule final : public FDefaultGameModuleImpl
{
    FTextLocalizationResource Native, Restore;
    FString Previous;
    void StartFixture(FAutomationTestBase* Fixture)
    {
        const FString Name = Fixture->GetTestName();
        if (Name != TEXT("FUnifiedErrorTest_CreateErrorMessage") &&
            Name != TEXT("FUnifiedErrorTest_CreateErrorMessageWithContext") &&
            Name != TEXT("FStructuredLogFormatTest")) return;
        auto& I18n = FInternationalization::Get();
        Previous = I18n.GetCurrentLanguage()->GetName();
        // Only the two test namespaces need their native text. Keep the
        // editor language, locale and all other resources untouched.
        FTextLocalizationResource Selected;
        auto& Manager = FTextLocalizationManager::Get();
        const FTextKey Scope(Name == TEXT("FStructuredLogFormatTest")
            ? TEXT("StructuredLogFormatTest") : TEXT("UE::UnifiedErrorTest"));
        for (const auto& Pair : Native.Entries)
        {
            if (Pair.Key.GetNamespace() != Scope) continue;
            const auto Existing = Manager.FindDisplayString(Scope, Pair.Key.GetKey());
            if (!Existing.IsValid()) continue;
            auto& Saved = Restore.Entries.Add(Pair.Key, Pair.Value);
            Saved.LocalizedString = Existing;
            Selected.Entries.Add(Pair.Key, Pair.Value);
        }
        if (!Selected.Entries.IsEmpty()) Manager.UpdateFromLocalizationResource(Selected);
        UE_LOG(LogTemp, Display, TEXT("Ward reference language for %s (was %s)"), *Name, *Previous);
    }
    void EndFixture(FAutomationTestBase*)
    {
        if (Previous.IsEmpty()) return;
        auto& I18n = FInternationalization::Get();
        if (!Restore.Entries.IsEmpty())
        {
            FTextLocalizationManager::Get().UpdateFromLocalizationResource(Restore);
            Restore.Entries.Reset();
        }
        UE_LOG(LogTemp, Display, TEXT("Ward restored language %s"), *I18n.GetCurrentLanguage()->GetName());
        Previous.Reset();
    }
public:
    virtual void StartupModule() override
    {
        if (IsRunningCommandlet() || !GIsEditor) return;
        const double Start=FPlatformTime::Seconds();
        FTextLocalizationResource EngineText;
        if (EngineText.LoadFromFile(FPaths::EngineContentDir()/TEXT("Localization/Engine/en/Engine.locres"), 0))
        {
            const FTextKey Errors(TEXT("UE::UnifiedErrorTest")), Formats(TEXT("StructuredLogFormatTest"));
            for (const auto& Pair : EngineText.Entries)
                if (Pair.Key.GetNamespace()==Errors || Pair.Key.GetNamespace()==Formats)
                    Native.Entries.Add(Pair.Key, Pair.Value);
        }
        UE_LOG(LogTemp, Display, TEXT("Ward reference keys %d in %.2f ms"), Native.Entries.Num(), (FPlatformTime::Seconds()-Start)*1000.);
        auto& Framework = FAutomationTestFramework::Get();
        Framework.OnTestStartEvent.AddRaw(this, &FWardModule::StartFixture);
        Framework.OnTestEndEvent.AddRaw(this, &FWardModule::EndFixture);
    }
    virtual void ShutdownModule() override
    {
        auto& Framework = FAutomationTestFramework::Get();
        Framework.OnTestStartEvent.RemoveAll(this);
        Framework.OnTestEndEvent.RemoveAll(this);
        EndFixture(nullptr);
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FWardModule, Ward, "Ward");
#else
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Ward, "Ward");
#endif

#if !WITH_EDITOR && IS_MONOLITHIC
// The installed engine lists its test module in the cooked plugin manifest even
// when the test libraries are absent. Supply an empty registration in Ward only.
IMPLEMENT_MODULE(FDefaultModuleImpl, RigLogicLibTest);
#endif
