using UnrealBuildTool;
public class Arena : ModuleRules {
    public Arena(ReadOnlyTargetRules target) : base(target) {
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "NavigationSystem", "GameplayTasks", "ProceduralMeshComponent"
        });
    }
}
