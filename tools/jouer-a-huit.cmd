@echo off
setlocal
cd /d "%~dp0.."
set "match_client=%CD%\unreal\Saved\StagedBuilds\Windows\Skirmball\Binaries\Win64\Skirmball.exe"
set "match_referee=/home/user/.cache/skirmball-build/server-project/Saved/StagedBuilds/LinuxServer/Skirmball/Binaries/Linux/SkirmballServer"
if not exist "%match_client%" (
    echo Le client de test Skirmball est absent de ce poste.
    exit /b 1
)
set "SKIRMBALL_WSL_LOOPBACK=1"
set "SKIRMBALL_V8_RIG=1"
set "SKIRMBALL_LINK_SEED=7463"
node "%CD%\tools\verification\local-network.mjs" "%match_client%" linux-dedicated "%match_referee%" accepted-eight 0/0/0/0/1/1/1/1 play-continuous
exit /b %errorlevel%
