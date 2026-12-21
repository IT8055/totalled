@echo off
rem Starts TOTALLED in a 1080p window. Alt+Enter switches to full screen.
start "" "C:\Program Files\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Totalled.uproject" -game -windowed -ResX=1920 -ResY=1080 -nosplash
