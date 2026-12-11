@echo off
rem starts Deceptus in Commander Keen 4's first level.
rem the game must be built first; see data/keen4/README.md.
setlocal
cd /d "%~dp0"

if not exist build\deceptus.exe (
   echo build\deceptus.exe is missing, build the game first.
   exit /b 1
)

set "GAME_LAUNCH_CONFIGURATION=%CD%\data\keen4\launch.json"
start "" build\deceptus.exe
