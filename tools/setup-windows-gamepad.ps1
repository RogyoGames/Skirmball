param()
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path $PSScriptRoot) 'local/toolchains'
$version = '3.4.22'
$digest = '8e2abf2c6a0d91593b1cc9af6da5368f916da7fc8defae1bb1921247ba30954b'
$destination = Join-Path $root "SDL3-$version"
$receipt = Join-Path $destination '.verified'
function Test-InstalledSdk {
    return (Test-Path -LiteralPath $receipt) -and ([IO.File]::ReadAllText($receipt) -eq $digest)
}
if (Test-InstalledSdk) { return }
[void][IO.Directory]::CreateDirectory($root)
$work = Join-Path $root ('sdl-setup-' + [guid]::NewGuid().ToString())
[void][IO.Directory]::CreateDirectory($work)
try {
    $archive = Join-Path $work 'SDL3.zip'
    Invoke-WebRequest "https://github.com/libsdl-org/SDL/releases/download/release-$version/SDL3-devel-$version-VC.zip" -OutFile $archive
    if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne $digest) { throw 'SDL archive checksum mismatch.' }
    Expand-Archive -LiteralPath $archive -DestinationPath $work
    $sdk = Join-Path $work "SDL3-$version"
    foreach ($file in 'include/SDL3/SDL_gamepad.h','lib/x64/SDL3.lib','lib/x64/SDL3.dll','LICENSE.txt') {
        if (-not (Test-Path -LiteralPath (Join-Path $sdk $file))) { throw "SDL archive is missing $file." }
    }
    [IO.File]::WriteAllText((Join-Path $sdk '.verified'), $digest)
    try { [IO.Directory]::Move($sdk, $destination) }
    catch [IO.IOException] {
        # A concurrent build may have already installed this exact archive.
        if (-not (Test-InstalledSdk)) { throw }
    }
} finally {
    $resolvedWork = (Resolve-Path -LiteralPath $work).Path
    $resolvedRoot = (Resolve-Path -LiteralPath $root).Path
    if ((Split-Path $resolvedWork) -eq $resolvedRoot -and (Split-Path $resolvedWork -Leaf) -like 'sdl-setup-*') {
        Remove-Item -LiteralPath $resolvedWork -Recurse -Force
    }
}
