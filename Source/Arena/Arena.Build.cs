using UnrealBuildTool;
public class Arena : ModuleRules {
    public Arena(ReadOnlyTargetRules target) : base(target) {
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription", "MeshConversion", "AssetRegistry" });
        PrivateDependencyModuleNames.AddRange(new[] { "UMG", "Slate", "SlateCore", "Json", "AnimationCore" });
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule", "NavigationSystem", "GameplayTasks", "ProceduralMeshComponent"
        });
    }
}
