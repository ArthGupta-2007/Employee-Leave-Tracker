@echo off
setlocal enabledelayedexpansion

echo =================================================================
echo   Employee Leave Tracker - C++ Backend and Plain Text Storage Build Script
echo =================================================================
echo.

:: Detect MinGW / g++ compiler
set GXX_CMD=g++

where g++ >nul 2>nul
if %errorlevel% equ 0 (
    echo [OK] Found g++ in system PATH.
    goto COMPILE
)

if exist "D:\MINGW\bin\g++.exe" (
    set GXX_CMD="D:\MINGW\bin\g++.exe"
    echo [OK] Found g++ at D:\MINGW\bin\g++.exe
    goto COMPILE
)

if exist "C:\MinGW\bin\g++.exe" (
    set GXX_CMD="C:\MinGW\bin\g++.exe"
    echo [OK] Found g++ at C:\MinGW\bin\g++.exe
    goto COMPILE
)

if exist "C:\msys64\mingw64\bin\g++.exe" (
    set GXX_CMD="C:\msys64\mingw64\bin\g++.exe"
    echo [OK] Found g++ at C:\msys64\mingw64\bin\g++.exe
    goto COMPILE
)

echo [ERROR] MinGW g++ compiler not found!
echo Please ensure MinGW is installed and g++ is added to your PATH.
pause
exit /b 1

:COMPILE
echo.
echo [1/3] Terminating any previous server instances...
taskkill /F /IM leave_tracker_server.exe >nul 2>nul
taskkill /F /IM app_server.exe >nul 2>nul
taskkill /F /IM server.exe >nul 2>nul

if not exist "data" mkdir data

echo [2/3] Compiling C++ backend (main.cpp, data_manager.cpp, auth.cpp, routes.cpp)...
%GXX_CMD% -std=c++11 -O2 backend/main.cpp backend/data_manager.cpp backend/auth.cpp backend/routes.cpp -Ibackend -o leave_tracker_server.exe -lws2_32

if %errorlevel% neq 0 (
    echo.
    echo [BUILD ERROR] Compilation failed! Please inspect the compiler output above.
    pause
    exit /b %errorlevel%
)

copy /y leave_tracker_server.exe server.exe >nul 2>nul

echo [3/3] Build succeeded! Created leave_tracker_server.exe.
echo.
echo =================================================================
echo   Employee Leave Tracker Server Ready!
echo   Open in your browser: http://localhost:8000/
echo   Default Admin:        admin / admin123
echo   Default Employee:     john.doe@company.com / password123
echo   Press Ctrl+C in this window to stop the server.
echo =================================================================
echo.

leave_tracker_server.exe 8000
pause
