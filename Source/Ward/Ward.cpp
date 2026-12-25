#include "CoreMinimal.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Ward, "Ward");

#if !WITH_EDITOR && IS_MONOLITHIC
// The installed engine lists its test module in the cooked plugin manifest even
// when the test libraries are absent. Supply an empty registration in Ward only.
IMPLEMENT_MODULE(FDefaultModuleImpl, RigLogicLibTest);
#endif
