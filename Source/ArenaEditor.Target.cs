using UnrealBuildTool;
public class ArenaEditorTarget : TargetRules {
 public ArenaEditorTarget(TargetInfo target):base(target){
 Type=TargetType.Editor;
 DefaultBuildSettings=BuildSettingsVersion.Latest;
 ExtraModuleNames.Add("Arena");
 }
}
