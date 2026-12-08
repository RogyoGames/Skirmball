using UnrealBuildTool;
using System.IO;

public class Skirmball : ModuleRules
{
    public Skirmball(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.Add("RHI");
        if (Target.Type != TargetType.Server)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "CommonInput", "ApplicationCore", "RenderCore" });
        }
        if (Target.Platform == UnrealTargetPlatform.Win64 && Target.Type != TargetType.Server)
        {
            string folder = Path.Combine(ModuleDirectory, "../../ThirdParty/ChallengerDrawing/Win64");
            foreach (string library in new[] { "ChallengerDrawing.dll", "libSkiaSharp.dll", "StadiumShow.dll" })
            {
                RuntimeDependencies.Add("$(TargetOutputDir)/SkirmballDrawing/" + library, Path.Combine(folder, library));
            }
        }
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
    }
}
