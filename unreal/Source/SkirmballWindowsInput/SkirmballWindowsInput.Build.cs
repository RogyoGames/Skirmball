using System.IO;
using UnrealBuildTool;

public class SkirmballWindowsInput : ModuleRules
{
    public SkirmballWindowsInput(ReadOnlyTargetRules Target) : base(Target)
    {
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "ApplicationCore", "InputDevice" });
        string sdk = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../local/toolchains/SDL3-3.4.22"));
        if (!File.Exists(Path.Combine(sdk, ".verified")))
        {
            throw new BuildException("Run tools/setup-windows-gamepad.ps1 to prepare the Windows controller SDK.");
        }
        PrivateIncludePaths.Add(Path.Combine(sdk, "include"));
        PublicAdditionalLibraries.Add(Path.Combine(sdk, "lib/x64/SDL3.lib"));
        RuntimeDependencies.Add("$(ProjectDir)/Binaries/Win64/SDL3.dll", Path.Combine(sdk, "lib/x64/SDL3.dll"));
        RuntimeDependencies.Add("$(ProjectDir)/Binaries/Win64/SDL3-LICENSE.txt", Path.Combine(sdk, "LICENSE.txt"));
    }
}
