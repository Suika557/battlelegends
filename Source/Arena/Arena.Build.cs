using UnrealBuildTool;
public class Arena : ModuleRules {
    public Arena(ReadOnlyTargetRules target) : base(target) {
        PrivateDependencyModuleNames.AddRange(new[] { "UMG", "Slate", "SlateCore" });
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "NavigationSystem", "GameplayTasks", "ProceduralMeshComponent"
        });
    }
}
