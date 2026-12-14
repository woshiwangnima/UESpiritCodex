using UnrealBuildTool;
public class SCTitleEditor : ModuleRules {
 public SCTitleEditor(ReadOnlyTargetRules Target) : base(Target) {
  PrivateDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","SlateCore","UMG","UMGEditor","UnrealEd","KismetCompiler"});
 }
}
