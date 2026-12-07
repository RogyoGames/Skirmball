param([switch]$Remove, [switch]$Run)
$ErrorActionPreference = 'Stop'
$viewerRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$viewerRunKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
if ($Remove) {
    Remove-ItemProperty -LiteralPath $viewerRunKey -Name 'SkirmballViewer' -ErrorAction SilentlyContinue
    Write-Output 'Skirmball viewer autostart removed.'
    return
}
if (!$Run) {
    $viewerPython = (Get-Command python.exe -ErrorAction Stop).Source
    $viewerCommand = 'powershell.exe -NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File "' + $PSCommandPath + '" -Run'
    $viewerSettings = Join-Path $viewerRoot 'local/viewer/runtime/autostart-python.txt'
    New-Item -ItemType Directory -Path (Split-Path $viewerSettings -Parent) -Force | Out-Null
    [IO.File]::WriteAllText($viewerSettings, $viewerPython, [Text.UTF8Encoding]::new($false))
    New-ItemProperty -LiteralPath $viewerRunKey -Name 'SkirmballViewer' -PropertyType String -Value $viewerCommand -Force | Out-Null
    Write-Output 'Skirmball viewer autostart enabled at Windows sign-in.'
    return
}
$viewerPython = [IO.File]::ReadAllText((Join-Path $viewerRoot 'local/viewer/runtime/autostart-python.txt'))
$viewerReceipt = Join-Path $viewerRoot 'local/viewer/runtime/autostart.json'
$viewerState = @{ startedAt = [DateTime]::UtcNow.ToString('o'); state = 'starting'; attempt = 0 }
Push-Location $viewerRoot
try {
    for ($viewerAttempt = 1; $viewerAttempt -le 6; $viewerAttempt++) {
        $viewerState.attempt = $viewerAttempt
        [IO.File]::WriteAllText($viewerReceipt, ($viewerState | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
        try {
            $viewerOutput = & $viewerPython -B (Join-Path $PSScriptRoot 'viewer-service.py') start
            $viewerExit = $LASTEXITCODE
            $viewerResult = ($viewerOutput -join "`n") | ConvertFrom-Json
            if ($viewerExit -ne 0 -or !$viewerResult.ok -or !$viewerResult.running) {
                throw 'Skirmball viewer startup not confirmed; inspect the private runtime logs.'
            }
            $viewerState.state = 'ready'
            $viewerState.checkedAt = [DateTime]::UtcNow.ToString('o')
            [IO.File]::WriteAllText($viewerReceipt, ($viewerState | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
            return
        } catch {
            $viewerState.state = 'retrying'
            if ($viewerAttempt -lt 6) { Start-Sleep -Seconds 15 }
        }
    }
    $viewerState.state = 'failed'
    $viewerState.checkedAt = [DateTime]::UtcNow.ToString('o')
    [IO.File]::WriteAllText($viewerReceipt, ($viewerState | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
    throw 'Skirmball viewer autostart failed; inspect local/viewer/runtime.'
} finally { Pop-Location }
