using UnrealBuildTool;

public class SkirmballServerTarget : TargetRules
{
    public SkirmballServerTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Server;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("Skirmball");
    }
}
