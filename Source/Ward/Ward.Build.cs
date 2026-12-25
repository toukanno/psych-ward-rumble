using UnrealBuildTool;
public class Ward : ModuleRules {
 public Ward(ReadOnlyTargetRules Target) : base(Target) {
 PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
 PublicDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","InputCore","HairStrandsCore","MeshDescription","AssetRegistry","RigLogicModule","ProceduralMeshComponent"});
 }
}
