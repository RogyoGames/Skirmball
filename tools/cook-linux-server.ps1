param([string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.8', [string]$Toolchain)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (!$Toolchain) { $Toolchain = Join-Path $root 'local/toolchains/v26_clang-20.1.8-rockylinux8' }
if (!(Test-Path (Join-Path $Toolchain 'x86_64-unknown-linux-gnu/bin/clang++.exe'))) { throw 'Install the Epic v26 cross toolchain or supply -Toolchain.' }
$env:LINUX_MULTIARCH_ROOT = $Toolchain
$editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$log = Join-Path $root 'local/validation/linux-cook-editor.log'
[IO.Directory]::CreateDirectory((Split-Path $log)) | Out-Null
& $editor (Join-Path $root 'unreal/Skirmball.uproject') -run=Cook -TargetPlatform=LinuxServer -Map=/Engine/Maps/Entry -unversioned -SkipZenStore -unattended -nullrhi -NoSound -stdout "-abslog=$log" '-ini:Input:[/Script/CommonUI.CommonUIInputSettings]:DefaultVirtualPointerClass=None' '-ini:Game:[/Script/UnrealEd.ProjectPackagingSettings]:DirectoriesToNeverCook=(Path="/CommonUI")'
exit $LASTEXITCODE
