@echo off
echo ==========================================================
echo           BUILDING SOVEREIGN SWARM C++ EXECUTABLE         
echo ==========================================================

where g++ >nul 2>nul
if %ERRORLEVEL% neq 0 goto no_gpp

echo [Build] Found G++ compiler. Compiling...
g++ -std=c++17 -Iinclude src/SovereignSwarmEnv.cpp src/CryptoPoH.cpp src/BlockchainBridge.cpp src/Orchestrator.cpp src/WebServer.cpp src/main.cpp -o sovereign.exe -lws2_32
if %ERRORLEVEL% equ 0 (
    echo [Success] Compilation succeeded! Run 'sovereign.exe' to launch.
    exit /b 0
) else (
    echo [Error] G++ Compilation failed.
    exit /b 1
)

:no_gpp
where cl >nul 2>nul
if %ERRORLEVEL% neq 0 goto no_compiler

echo [Build] Found MSVC Compiler (cl). Compiling...
cl /EHsc /Iinclude src\SovereignSwarmEnv.cpp src\CryptoPoH.cpp src\BlockchainBridge.cpp src\Orchestrator.cpp src\WebServer.cpp src\main.cpp /Fesovereign.exe ws2_32.lib
if %ERRORLEVEL% equ 0 (
    echo [Success] Compilation succeeded! Run 'sovereign.exe' to launch.
    del *.obj >nul 2>nul
    exit /b 0
) else (
    echo [Error] MSVC Compilation failed.
    exit /b 1
)

:no_compiler
echo [Error] No C++ compiler found (g++ or cl is not in your PATH).
echo.
echo Please do one of the following:
echo 1. Install MinGW (GCC) and ensure 'g++' is added to your PATH environment variable.
echo 2. Open "Developer Command Prompt for VS" (if Visual Studio is installed) and run build.bat.
echo 3. Build using CMake:
echo    mkdir build
echo    cd build
echo    cmake ..
echo    cmake --build .
echo.
exit /b 1
