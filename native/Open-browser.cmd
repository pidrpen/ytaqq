@echo off
if not exist "%~dp0CursorPad.exe" (
  echo CursorPad.exe is missing. Extract the entire ZIP into one folder.
  pause
  exit /b 1
)
start "" "%~dp0CursorPad.exe" --browser
