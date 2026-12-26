using UnrealBuildTool;
public class WardTarget : TargetRules {
 public WardTarget(TargetInfo Target) : base(Target) {
  Type = TargetType.Game;
  DefaultBuildSettings = BuildSettingsVersion.Latest;
  IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
  // Some UE 5.8 installations omit the precompiled test suite. Only the runtime modules ship.
  foreach (var plugin in UnrealBuildTool.Plugins.ReadEnginePlugins(UnrealBuildBase.Unreal.EngineDirectory))
   if (plugin.Name == "RigLogic" && plugin.Descriptor.Modules != null)
    foreach (var module in plugin.Descriptor.Modules)
     if (module.Name == "RigLogicLibTest")
      module.GameTargetDenyList = new string[] { "Ward" };
  ExtraModuleNames.Add("Ward");
 }
}
