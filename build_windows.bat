@echo off
echo ======================================================
echo   OSCILLO-GRAIN // COMPILADOR AUTOMATICO VST3 (WIN64)
echo ======================================================
where cmake >nul 2>nul
if %errorlevel% neq 0 (
    echo [ERROR] CMake no esta instalado. Descargalo en https://cmake.org/download/
    pause
    exit /b 1
)
cmake -B build -A x64
if %errorlevel% neq 0 (
    echo [ERROR] Fallo en configuracion CMake. Asegurate de tener Visual Studio 2022 (Desktop C++).
    pause
    exit /b 1
)
cmake --build build --config Release --target OscilloGrain_VST3 OscilloGrain_Standalone -j
if %errorlevel% neq 0 (
    echo [ERROR] Fallo durante la compilacion.
    pause
    exit /b 1
)
echo.
echo [LISTO!] Tu plugin .vst3 esta en:
echo   build\OscilloGrain_artefacts\Release\VST3\OSCILLO-GRAIN.vst3
echo Copialo a: C:\Program Files\Common Files\VST3\
pause
