using UnrealBuildTool;

public class SkirmballTarget : TargetRules
{
    public SkirmballTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("Skirmball");
    }
}
