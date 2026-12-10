using UnrealBuildTool;
using System.IO;

public class Skirmball : ModuleRules
{
    public Skirmball(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivatePCHHeaderFile = "Private/SkirmballPch.h";
        // The referee and the predicting client must preserve the order of the sport's float operations.
        FPSemantics = FPSemanticsMode.Precise;
        PrivateDependencyModuleNames.AddRange(new[] { "RHI", "Json" });
        string vm = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../ThirdParty/QuickJS"));
        PublicSystemIncludePaths.Add(Path.Combine(vm, "Include"));
        string archive = Target.Platform.IsInGroup(UnrealPlatformGroup.Windows) ? "qjs.lib" : "libqjs.a";
        PublicAdditionalLibraries.Add(Path.Combine(vm, Target.Platform.ToString(), archive));
        RuntimeDependencies.Add("$(ProjectDir)/Content/StadiumRules/ChallengerGeometry.js", StagedFileType.UFS);
        RuntimeDependencies.Add("$(TargetOutputDir)/SkirmballLicenses/QuickJS.txt", Path.Combine(vm, "LICENSE"));
        if (Target.Type == TargetType.Server && Target.Platform == UnrealTargetPlatform.Linux)
        {
            string geometry = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../ThirdParty/RefereeGeometry/Linux"));
            string manifest = Path.Combine(geometry, "runtime-files.txt");
            bool useV8 = File.Exists(manifest);
            PrivateDefinitions.Add("SKIRMBALL_PREFER_V8=" + (useV8 ? "1" : "0"));
            if (useV8)
            {
                ExternalDependencies.Add(manifest);
                foreach (string file in File.ReadAllLines(manifest))
                {
                    RuntimeDependencies.Add("$(TargetOutputDir)/SkirmballGeometry/" + file, Path.Combine(geometry, file), StagedFileType.NonUFS);
                }
            }
        }
        if (Target.Type != TargetType.Server)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "Slate", "SlateCore", "CommonInput", "ApplicationCore", "RenderCore", "SkirmballRendering" });
        }
        if (Target.Platform == UnrealTargetPlatform.Win64 && Target.Type != TargetType.Server)
        {
            PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "../../ThirdParty/ChallengerDrawing/Include"));
            string folder = Path.Combine(ModuleDirectory, "../../ThirdParty/ChallengerDrawing/Win64");
            foreach (string library in new[] { "ChallengerDrawing.dll", "libSkiaSharp.dll", "StadiumShow.dll" })
            {
                RuntimeDependencies.Add("$(TargetOutputDir)/SkirmballDrawing/" + library, Path.Combine(folder, library));
            }
        }
        PrivateDependencyModuleNames.Add("ImageCore");
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
    }
}
