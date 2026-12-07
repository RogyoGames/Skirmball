param([Parameter(Mandatory=$true)][string]$Work, [string]$QuickJsSource)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$workRoot = [IO.Path]::GetFullPath($Work)
$skia = Join-Path $workRoot 'skia'
$headers = Join-Path $skia 'include/c'
$build = Join-Path $workRoot 'compiled'
$plugins = Join-Path $root 'unreal/ThirdParty/ChallengerDrawing/Win64'
$notices = Join-Path $root 'unreal/Content/StadiumMedia/Notices'
New-Item -ItemType Directory -Force -Path $headers,$plugins,$notices | Out-Null
$package = Join-Path $workRoot 'skiasharp-win32-2.88.9.zip'
if (!(Test-Path -LiteralPath $package)) {
    Invoke-WebRequest 'https://api.nuget.org/v3-flatcontainer/skiasharp.nativeassets.win32/2.88.9/skiasharp.nativeassets.win32.2.88.9.nupkg' -OutFile $package
}
if ((Get-FileHash $package).Hash -ne '90fe573391a0c0719f3497dee13db23b934866d885ef50dda74a5dd6f1b957fe') { throw 'Unexpected SkiaSharp package' }
$unpacked = Join-Path $workRoot 'unpacked-skia'
Expand-Archive -LiteralPath $package -DestinationPath $unpacked -Force
$library = Join-Path $unpacked 'runtimes/win-x64/native/libSkiaSharp.dll'
foreach ($file in @('sk_types','sk_canvas','sk_path','sk_paint','sk_surface')) {
    $target = Join-Path $headers ($file+'.h')
    if (!(Test-Path -LiteralPath $target)) {
        Invoke-WebRequest ('https://raw.githubusercontent.com/mono/skia/4bed689c9c9eb77a120c6a9d54af6a572c85d1c2/include/c/'+$file+'.h') -OutFile $target
    }
}
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$compiler = (Get-ChildItem (Join-Path $vs 'VC/Tools/MSVC/*/bin/Hostx64/x64/lib.exe') | Sort-Object FullName -Descending | Select-Object -First 1).DirectoryName
$exports = & (Join-Path $compiler 'dumpbin.exe') /exports $library
$symbols = foreach ($line in $exports) { if ($line -match '^\s*\d+\s+[A-F0-9]+\s+[A-F0-9]+\s+(sk_\w+)\s*$') { $Matches[1] } }
if ($symbols -notcontains 'sk_path_parse_svg_string') { throw 'Missing Skia SVG path parser' }
@('LIBRARY libSkiaSharp.dll','EXPORTS') + $symbols | Set-Content -Encoding ascii (Join-Path $skia 'Skia.def')
& (Join-Path $compiler 'lib.exe') /nologo /machine:x64 ('/def:'+(Join-Path $skia 'Skia.def')) ('/out:'+(Join-Path $skia 'Skia.lib'))
if ($LASTEXITCODE) { throw 'Skia import library failed' }
$options = @('-S',$PSScriptRoot,'-B',$build,'-G','Visual Studio 17 2022','-A','x64',('-DSKIA_ROOT='+$skia))
if ($QuickJsSource) {
    $resolved = (Resolve-Path -LiteralPath $QuickJsSource).Path
    if ((git -C $resolved rev-parse HEAD) -ne '6a9fe9af5ca0bf7c49ae697edef44864272317d1') { throw 'Unexpected QuickJS revision' }
    $options += '-DFETCHCONTENT_SOURCE_DIR_QUICKJS='+$resolved
}
& cmake @options
if ($LASTEXITCODE) { throw 'Native configure failed' }
& cmake --build $build --config Release --target ChallengerDrawing StadiumShow --parallel 6
if ($LASTEXITCODE) { throw 'Native build failed' }
Copy-Item -LiteralPath (Join-Path $build 'Release/ChallengerDrawing.dll'),(Join-Path $build 'Release/StadiumShow.dll'),$library -Destination $plugins
$quickRoot = if ($QuickJsSource) { $resolved } else { Join-Path $build '_deps/quickjs-src' }
Copy-Item -LiteralPath (Join-Path $quickRoot 'LICENSE') -Destination (Join-Path $notices 'QuickJS.txt')
Copy-Item -LiteralPath (Join-Path $unpacked 'LICENSE.txt') -Destination (Join-Path $notices 'SkiaSharp.txt')
Invoke-WebRequest 'https://raw.githubusercontent.com/mono/skia/4bed689c9c9eb77a120c6a9d54af6a572c85d1c2/LICENSE' -OutFile (Join-Path $notices 'Skia.txt')
