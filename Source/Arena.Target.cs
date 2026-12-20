using UnrealBuildTool;
public class ArenaTarget : TargetRules {
 public ArenaTarget(TargetInfo target):base(target){
 Type=TargetType.Game;
 DefaultBuildSettings=BuildSettingsVersion.Latest;
 ExtraModuleNames.Add("Arena");
 }
}
