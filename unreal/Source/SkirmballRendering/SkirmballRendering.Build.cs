using UnrealBuildTool;

public class SkirmballRendering : ModuleRules
{
    public SkirmballRendering(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.Add("Core");
        PrivateDependencyModuleNames.AddRange(new[] { "CoreUObject", "Engine", "RenderCore", "RHI" });
    }
}
