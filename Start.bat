@echo off
setlocal EnableExtensions DisableDelayedExpansion
pushd "%~dp0" || exit /b 1
title NVDrive 0.5 - UE 5.6
if not exist "Saved" mkdir "Saved"
if not exist "NVDrive.uproject" goto missing
set "PROJECT=%CD%\NVDrive.uproject"
if not exist "Content\DriveData\Lenina.bin" goto missing
if not exist "Import\prepare.py" goto missing
set "UE=%UE56_ROOT%"
if not defined UE for /f "tokens=2,*" %%a in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.6" /v InstalledDirectory 2^>nul') do set "UE=%%b"
if not defined UE if exist "%USERPROFILE%\Epic Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor.exe" set "UE=%USERPROFILE%\Epic Games\UE_5.6"
if not defined UE set "UE=%ProgramFiles%\Epic Games\UE_5.6"
if exist "C:\Games\NVDrive\UE_PATH.txt" set /p UE=<"C:\Games\NVDrive\UE_PATH.txt"
if exist "C:\Games\NVDrive03\UE_PATH.txt" set /p UE=<"C:\Games\NVDrive03\UE_PATH.txt"
if exist "C:\Games\NVDrive031\UE_PATH.txt" set /p UE=<"C:\Games\NVDrive031\UE_PATH.txt"
if exist "C:\Games\NVDrive04\UE_PATH.txt" set /p UE=<"C:\Games\NVDrive04\UE_PATH.txt"
if exist "UE_PATH.txt" set /p UE=<"UE_PATH.txt"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" if exist "%USERPROFILE%\Epic Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor.exe" set "UE=%USERPROFILE%\Epic Games\UE_5.6"
if not exist "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" goto noengine
echo [1/3] Building the editor module. This may take a while...
call "%UE%\Engine\Build\BatchFiles\Build.bat" NVDriveEditor Win64 Development -Project="%PROJECT%" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=3 >"Saved\Build.txt" 2>&1
if errorlevel 1 goto builderror
if not exist "Saved\assets05.ok" goto import
if not exist "Content\Drive\M_City.uasset" goto import
if not exist "Content\Drive\M_Cut.uasset" goto import
if not exist "Content\Drive\M_Glass.uasset" goto import
if not exist "Content\Drive\M_Leather.uasset" goto import
if not exist "Content\Drive\M_Frost.uasset" goto import
if not exist "Content\Drive\M_Display.uasset" goto import
for %%M in (M_Paint M_Tyres M_VehicleGlass M_Contact M_Halo M_Sky M_Windows M_Road0 M_Road1 M_Road2 M_Road3 M_Road4 T220 T221) do if not exist "Content\Drive\%%M.uasset" goto import
if not exist "Content\Drive\T_Spindrift.uasset" goto import
if exist "Content\Drive\M_Spindrift.uasset" goto launch
:import
echo [2/3] Importing sounds, textures and materials...
if exist "Saved\assets05.ok" del /q "Saved\assets05.ok"
if exist "Saved\import_error.txt" del /q "Saved\import_error.txt"
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" -run=pythonscript -script="%CD%\Import\prepare.py" -unattended -nop4 -nosplash -stdout -FullStdOutLogOutput -dx11 >"Saved\Import.txt" 2>&1
if not exist "Saved\assets05.ok" goto asseterror
:launch
echo [3/3] Starting Lenina. The first shader build takes extra time.
"%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%PROJECT%" /Engine/Maps/Entry?game=/Script/NVDrive.NVMode -game -highdpi -ForceRes -fullscreen -ResX=1920 -ResY=1080 -NoTextureStreaming -dx11 -nosplash -NoP4 -log
if errorlevel 1 goto gameerror
popd
exit /b 0
:missing
echo Please extract the entire project folder and run Start.bat again.
goto fail
:noengine
echo Unreal Engine 5.6 not found. See README_RU.txt and UE_PATH.txt instructions.
goto fail
:builderror
type "Saved\Build.txt"
echo Build failed. See Saved\Build.txt
goto fail
:asseterror
if exist "Saved\import_error.txt" type "Saved\import_error.txt"
echo Import failed. See Saved\Import.txt
goto fail
:gameerror
echo Check Saved\Logs\NVDrive.log
:fail
pause
popd
exit /b 1
