@echo off
rem Starts TOTALLED in a 1080p window. Alt+Enter switches to full screen.
set "UE=C:\Program Files\UE_5.8"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" set "UE=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" (
	echo Unreal Engine 5.8 was not found. Edit the UE line in this file to point at your copy.
	pause
	exit /b 1
)
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Totalled.uproject" -game -windowed -ResX=1920 -ResY=1080
