param(
    [ValidateSet('windows-local','windows-steam','windows-epic','linux-server','ps5','xbox-series')]
    [string]$Profile = 'windows-local',
    [ValidateSet('Development','Shipping')][string]$Configuration = 'Development',
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8',
    [string]$BuildId = 'local',
    [string]$ConsolePlatform,
    [switch]$StageOnly,
    [switch]$ReuseCook
)
$ErrorActionPreference = 'Stop'
if ($BuildId -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]{0,80}$') { throw 'Invalid build identifier.' }
if ($ReuseCook -and !$StageOnly) { throw 'ReuseCook requires an existing local Development stage.' }
if ($StageOnly -and ($Profile -ne 'windows-local' -or $Configuration -ne 'Development')) {
    throw 'StageOnly is available for local Windows Development tests.'
}
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$project = Join-Path $projectRoot 'unreal/Skirmball.uproject'
if ($Profile -like 'windows-*') { & (Join-Path $PSScriptRoot 'setup-windows-gamepad.ps1') }
$uat = Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat'
$folders = @{
    'windows-local'='game/windows/local'; 'windows-steam'='game/windows/steam'; 'windows-epic'='game/windows/epic'
    'ps5'='game/ps5'; 'xbox-series'='game/xbox-series'; 'linux-server'='server/linux-x64'
}
$destination = Join-Path $projectRoot ('builds/' + $folders[$Profile] + '/' + $Configuration + '/' + $BuildId)
$arguments = @('BuildCookRun', "-project=$project", '-build', '-cook', '-stage', '-pak', '-unattended', '-nop4', '-utf8output')
if ($Profile -like 'windows-*' -and $Configuration -eq 'Shipping') {
    # Release packaging can run alongside the installed Development client used for local network verification.
    $shippingStage = Join-Path $projectRoot 'unreal/Saved/StagedBuilds/Shipping'
    $shippingCook = Join-Path $projectRoot 'unreal/Saved/Cooked/Shipping/Windows'
    # Each cook also needs its own Zen operation log. The directory alone isolates only the filesystem metadata.
    $arguments += @("-stagingdirectory=$shippingStage", "-CookOutputDir=$shippingCook",
        '-AdditionalCookerOptions=-ZenStorePlatform=Windows_Shipping', '-StartZenServerForStage')
}
if ($StageOnly) {
    $destination = Join-Path $projectRoot 'unreal/Saved/StagedBuilds/Windows'
    if ($ReuseCook) {
        $cooked = Join-Path $projectRoot 'unreal/Saved/Cooked/Windows'
        foreach ($artifact in 'ue.projectstore', 'Skirmball/Metadata/CookMetadata.ucookmeta', 'Skirmball/Metadata/DevelopmentAssetRegistry.bin') {
            $source = Get-Item -LiteralPath (Join-Path $cooked $artifact) -ErrorAction SilentlyContinue
            if (!$source -or $source.Length -le 0) { throw "Missing Windows cook artifact: $artifact" }
        }
        # The matching developer symbols remain next to the build output for local debugging.
        $arguments += @('-skipcook', '-skipbuildeditor', '-nodebuginfo', '-StartZenServerForStage')
    }
} else {
    $arguments += @('-archive', "-archivedirectory=$destination")
}
if ($Configuration -eq 'Development') { $arguments += '-iterate' }
if ($Profile -eq 'linux-server') {
    $arguments += @('-server','-noclient','-serverplatform=Linux', "-serverconfig=$Configuration")
} elseif ($Profile -in @('ps5','xbox-series')) {
    if (!$ConsolePlatform) { throw 'Supply the installed partner SDK platform name.' }
    $arguments += @("-platform=$ConsolePlatform", "-clientconfig=$Configuration")
} else {
    $arguments += @('-platform=Win64', "-clientconfig=$Configuration")
}
$revision = & git -C $projectRoot rev-parse --verify HEAD
$changes = & git -C $projectRoot status --porcelain --untracked-files=normal
$dirty = [bool]$changes
& $uat @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$version = Get-Content -LiteralPath (Join-Path $EngineRoot 'Engine/Build/Build.version') -Raw | ConvertFrom-Json
$stamp = @{ profile=$Profile; configuration=$Configuration; build=$BuildId; commit=$revision; workingTreeDirty=$dirty; engine="$($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion)"; packagedUtc=[DateTime]::UtcNow.ToString('o') }
if ($ReuseCook) { $stamp.cookReused = $true }
[IO.File]::WriteAllText((Join-Path $destination 'skirmball-build.json'), ($stamp | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
