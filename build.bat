@echo off
setlocal
set "ROOT=%~dp0"
set "BUILD_DIR=%ROOT%build"
if /i "%~1"=="--help" goto :help
if not "%~2"=="" goto :help_error
if not "%~1"=="" if /i not "%~1"=="clean" goto :help_error

rem Same default SDK and toolchain paths as PicoVGA. Environment overrides win.
if not defined PICO_SDK_PATH set "PICO_SDK_PATH=C:\pico-sdk-2.3.1"
if not defined PICO_TOOLCHAIN_PATH if exist "C:\arm-none-eabi\bin\arm-none-eabi-gcc.exe" set "PICO_TOOLCHAIN_PATH=C:\arm-none-eabi\bin"

if not exist "%PICO_SDK_PATH%\external\pico_sdk_import.cmake" (
    echo ERROR: Pico SDK not found: "%PICO_SDK_PATH%"
    echo Set PICO_SDK_PATH to your installed Pico SDK.
    exit /b 1
)
if defined PICO_TOOLCHAIN_PATH (
    if not exist "%PICO_TOOLCHAIN_PATH%\arm-none-eabi-gcc.exe" (
        echo ERROR: arm-none-eabi-gcc.exe not found in "%PICO_TOOLCHAIN_PATH%"
        exit /b 1
    )
    set "PATH=%PICO_TOOLCHAIN_PATH%;%PATH%"
)
where arm-none-eabi-gcc >nul 2>nul || (echo ERROR: ARM GCC not found. & exit /b 1)
where cmake >nul 2>nul || (echo ERROR: CMake not found. & exit /b 1)
where ninja >nul 2>nul || (echo ERROR: Ninja not found. & exit /b 1)

rem SDK builds native tools (pioasm / picotool) on Windows.
where cl >nul 2>nul
if errorlevel 1 call :init_vs
if errorlevel 1 exit /b 1

if /i "%~1"=="clean" if exist "%BUILD_DIR%" (
    rmdir /s /q "%BUILD_DIR%"
    if exist "%BUILD_DIR%" (
        echo ERROR: Could not remove "%BUILD_DIR%"
        exit /b 1
    )
)

echo Configuring RP2040-Zero...
cmake -S "%ROOT%Firmware" -B "%BUILD_DIR%" -G Ninja "-DPICO_SDK_PATH=%PICO_SDK_PATH%" -DPICO_BOARD=waveshare_rp2040_zero -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto :failed
cmake --build "%BUILD_DIR%"
if errorlevel 1 goto :failed
if not exist "%BUILD_DIR%\propeler.uf2" (
    echo ERROR: UF2 not generated.
    exit /b 1
)
echo.
echo Build successful: "%BUILD_DIR%\propeler.uf2"
exit /b 0

:init_vs
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing_vs
set "VSINSTALL="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
if not defined VSINSTALL goto :missing_vs
call "%VSINSTALL%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 goto :missing_vs
where cl >nul 2>nul
if errorlevel 1 goto :missing_vs
exit /b 0

:missing_vs
echo ERROR: Visual Studio C++ Build Tools not found.
echo Install the C++ build tools or use the Developer Command Prompt.
exit /b 1

:failed
echo ERROR: Firmware build failed.
exit /b 1

:help_error
echo Unknown argument.
echo Usage: build.bat [clean]
exit /b 1

:help
echo Usage: build.bat [clean]
echo Set PICO_SDK_PATH and optionally PICO_TOOLCHAIN_PATH to override defaults.
exit /b 0
