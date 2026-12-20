@echo off
setlocal
cd /d "%~dp0"
set "PATH=F:\Dev-Cpp\MinGW64\bin;%PATH%"
set "CXX=F:\Dev-Cpp\MinGW64\bin\g++.exe"
set "WINDRES=F:\Dev-Cpp\MinGW64\bin\windres.exe"
python tools\bump_build.py
if errorlevel 1 exit /b 1
set "OBJ_DIR=build_obj"
if not exist "%OBJ_DIR%" mkdir "%OBJ_DIR%"
set "CXXFLAGS=-std=c++20 -O2 -Iinclude -I. -fmax-include-depth=1000"

for %%S in (
    main.cpp
    src/i18n/i18n.cpp
    src/i18n/lang_zh.cpp
    src/i18n/lang_ja.cpp
    src/i18n/lang_fr.cpp
    src/i18n/lang_ui_extra.cpp
    src/i18n/lang_bulk.cpp
    src/i18n/lang_todo_ach.cpp
    src/i18n/lang_todo_early.cpp
    src/i18n/lang_todo_late.cpp
    src/i18n/lang_todo_ui.cpp
    src/platform/backend_win32_dx11.cpp
    imgui.cpp
    imgui_draw.cpp
    imgui_tables.cpp
    imgui_widgets.cpp
    backends/imgui_impl_win32.cpp
    backends/imgui_impl_dx11.cpp
) do (
    echo Compiling %%S
    "%CXX%" -c "%%S" -o "%OBJ_DIR%\%%~nS.o" %CXXFLAGS%
    if errorlevel 1 exit /b 1
)

"%WINDRES%" -i Project_Simulation_private.rc --input-format=rc -o "%OBJ_DIR%\Project_Simulation_private.res" -O coff
if errorlevel 1 exit /b 1

echo Linking "Project Simulation - The Ephemeral Assurance.exe"
"%CXX%" %OBJ_DIR%\*.o %OBJ_DIR%\Project_Simulation_private.res -o "Project Simulation - The Ephemeral Assurance.exe" -static-libgcc -lole32 -ld3dcompiler_47 -ldwmapi -ld3d11 -ldxgi -lwindowscodecs -luser32 -lgdi32 -limm32 -lwinmm -lcomdlg32 -loleaut32 -mwindows
if errorlevel 1 exit /b 1
echo PASS: "Project Simulation - The Ephemeral Assurance.exe"
endlocal
