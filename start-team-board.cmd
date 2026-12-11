@echo off
setlocal
cd /d "%~dp0"
for %%E in ("build-qt\desktop\team-board-qt.exe" "build-qt\Release\team-board-qt.exe" "build-qt\team-board-qt.exe" "build\Release\team-board-qt.exe" "build\team-board-qt.exe") do (
    if exist "%%~E" (
        start "" "%%~E" %*
        exit /b
    )
)
echo Team Board was not found. Build the Qt desktop target using README.md.
pause
exit /b 1
