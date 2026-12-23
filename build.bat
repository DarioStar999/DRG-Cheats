@echo off
rem Serve Visual Studio 2022 (o Build Tools) con "Sviluppo di applicazioni desktop con C++".
cmake -S "%~dp0." -B "%~dp0build" -A x64 || goto :err
cmake --build "%~dp0build" --config Release || goto :err
echo.
echo OK: "%~dp0build\Release\DGR-Cheats.exe"
exit /b 0
:err
echo Build non riuscita.
exit /b 1
