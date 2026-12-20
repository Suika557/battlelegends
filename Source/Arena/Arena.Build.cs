using UnrealBuildTool;
public class Arena : ModuleRules {
    public Arena(ReadOnlyTargetRules target) : base(target) {
        PrivateDependencyModuleNames.AddRange(new[] { "UMG", "Slate", "SlateCore", "Json" });
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "NavigationSystem", "GameplayTasks", "ProceduralMeshComponent"
        });
    }
}
