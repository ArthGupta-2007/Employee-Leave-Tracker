@echo off
echo =================================================================
echo   Employee Leave Tracker - Pure C++ Backend (Plain Text Database)
echo =================================================================
echo Server starting at http://localhost:8000/
echo Admin Login:    admin / admin123
echo Employee Login: john.doe@company.com / password123
echo.
echo Press Ctrl+C to stop the server at any time.
echo =================================================================
echo.
if exist "leave_tracker_server.exe" (
    leave_tracker_server.exe 8000
) else if exist "app_server.exe" (
    app_server.exe 8000
) else if exist "server.exe" (
    server.exe 8000
) else (
    echo [ERROR] Server executable not found. Please run build.bat first!
    pause
)
