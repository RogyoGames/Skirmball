param(
    [Parameter(Mandatory)][int]$GamePid,
    [Parameter(Mandatory)][string]$GamePath,
    [Parameter(Mandatory)][string]$OutputCsv
)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$monitor = Join-Path $root 'local/validation/PresentMon-2.6.1-x64.exe'
$signature = Get-AuthenticodeSignature -LiteralPath $monitor
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Intel Corporation,') {
    throw 'The verified Intel PresentMon executable is required.'
}
$game = Get-Process -Id $GamePid
if ($game.Path -ne [IO.Path]::GetFullPath($GamePath) -or $game.ProcessName -ne 'Skirmball') {
    throw 'The target is not the expected packaged client.'
}
$target = [IO.Path]::GetFullPath($OutputCsv)
$evidence = [IO.Path]::GetFullPath((Join-Path $root 'local/validation/')) + [IO.Path]::DirectorySeparatorChar
if (!$target.StartsWith($evidence.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase) -or (Test-Path -LiteralPath $target)) {
    throw 'Use a new trace in the local validation folder.'
}
$session = 'Skirmball-' + $GamePid + '-' + [Guid]::NewGuid().ToString('N').Substring(0,8)
$arguments = @('--process_id', $GamePid, '--session_name', $session, '--timed', '45', '--terminate_after_timed', '--no_console_stats', '--output_file', ('"' + $target + '"'))
$trace = Start-Process -FilePath $monitor -Verb RunAs -ArgumentList $arguments -WindowStyle Hidden -PassThru -Wait
if ($trace.ExitCode -ne 0 -or !(Test-Path -LiteralPath $target)) { throw "PresentMon did not complete successfully. Exit code $($trace.ExitCode)." }
Write-Output $target
