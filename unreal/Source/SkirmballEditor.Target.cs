using UnrealBuildTool;

public class SkirmballEditorTarget : TargetRules
{
    public SkirmballEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("Skirmball");
        if (Target.Platform == UnrealTargetPlatform.Win64) { ExtraModuleNames.Add("SkirmballWindowsInput"); }
    }
}
