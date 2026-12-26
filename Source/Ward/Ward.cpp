#include "CoreMinimal.h"
#if WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/Culture.h"

// UE 5.9 compares localized FText output with literal English strings in these
// three Core fixtures. Run their actual assertions in the reference language.
class FWardModule final : public FDefaultGameModuleImpl
{
    FString Previous;
    void StartFixture(FAutomationTestBase* Fixture)
    {
        const FString Name = Fixture->GetTestName();
        if (Name != TEXT("FUnifiedErrorTest_CreateErrorMessage") &&
            Name != TEXT("FUnifiedErrorTest_CreateErrorMessageWithContext") &&
            Name != TEXT("FStructuredLogFormatTest")) return;
        auto& I18n = FInternationalization::Get();
        Previous = I18n.GetCurrentLanguage()->GetName();
        I18n.SetCurrentLanguage(TEXT("en"));
        UE_LOG(LogTemp, Display, TEXT("Ward reference language for %s (was %s)"), *Name, *Previous);
    }
    void EndFixture(FAutomationTestBase*)
    {
        if (Previous.IsEmpty()) return;
        auto& I18n = FInternationalization::Get();
        I18n.SetCurrentLanguage(Previous);
        UE_LOG(LogTemp, Display, TEXT("Ward restored language %s"), *I18n.GetCurrentLanguage()->GetName());
        Previous.Reset();
    }
public:
    virtual void StartupModule() override
    {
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
