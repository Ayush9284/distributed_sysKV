@echo off
setlocal enabledelayedexpansion
REM Distributed KV Store Cluster Startup Script for Windows
REM Usage: start_cluster.bat [num_nodes] [base_port]

set NUM_NODES=%1
set BASE_PORT=%2

if "%NUM_NODES%"=="" set NUM_NODES=3
if "%BASE_PORT%"=="" set BASE_PORT=8000

set /a END_PORT=%BASE_PORT%+%NUM_NODES%-1
echo Starting %NUM_NODES% node cluster on ports %BASE_PORT%-%END_PORT%

REM Clean up any existing processes
echo Cleaning up existing processes...
taskkill /f /im node.exe >nul 2>&1

REM Clean up old WAL files if requested
set /p CLEAN_WAL="Clean old WAL files? (y/N): "
if /i "%CLEAN_WAL%"=="y" (
    del wal_*.log >nul 2>&1
    echo Cleaned WAL files
)

REM Build the project if needed
set NODE_EXE=build\node.exe
if not exist "build\Release\node.exe" if not exist "build\Debug\node.exe" if not exist "build\node.exe" (
    echo Building project...
    if exist "CMakeLists.txt" (
        if not exist "build" mkdir build
        cd build
        cmake ..
        cmake --build . --config Release
        cd ..
    ) else (
        echo Error: CMakeLists.txt not found. Please build the project first.
        pause
        exit /b 1
    )
)

REM Find the correct executable path
if exist "build\Release\node.exe" (
    set NODE_EXE=build\Release\node.exe
    set CLIENT_EXE=build\Release\client.exe
) else if exist "build\Debug\node.exe" (
    set NODE_EXE=build\Debug\node.exe
    set CLIENT_EXE=build\Debug\client.exe
) else if exist "build\node.exe" (
    set NODE_EXE=build\node.exe
    set CLIENT_EXE=build\client.exe
) else (
    echo Error: node.exe not found after build
    pause
    exit /b 1
)

REM Start nodes in background
echo Starting nodes...
echo Using executable: !NODE_EXE!
for /l %%i in (0,1,%NUM_NODES%) do (
    if %%i lss %NUM_NODES% (
        set /a PORT=%BASE_PORT%+%%i
        if %%i==0 (
            echo Starting LEADER on port !PORT!
            start /b "" !NODE_EXE! !PORT! leader > node_!PORT!.log 2>&1
        ) else (
            echo Starting FOLLOWER on port !PORT!
            start /b "" !NODE_EXE! !PORT! follower 127.0.0.1 %BASE_PORT% > node_!PORT!.log 2>&1
        )
        timeout /t 2 /nobreak >nul
    )
)

echo.
echo Cluster started successfully!
echo Nodes running on ports: %BASE_PORT%-%END_PORT%
echo Leader should be elected on port %BASE_PORT% (lowest port)
echo.
echo Log files: node_*.log
echo WAL files: wal_*.log
echo.
echo To stop cluster: taskkill /f /im node.exe
echo To test: !CLIENT_EXE! 127.0.0.1 8000 "SET A 100"
echo          !CLIENT_EXE! 127.0.0.1 8000 "GET A"
echo.

REM Wait a moment for nodes to start
timeout /t 3 /nobreak >nul

REM Show if nodes are running
echo Checking if nodes started...
tasklist | findstr node.exe
if errorlevel 1 (
    echo Warning: No node processes found running
    echo Check the log files for errors
) else (
    echo Nodes appear to be running
)

echo.
echo Press any key to exit...
pause >nul