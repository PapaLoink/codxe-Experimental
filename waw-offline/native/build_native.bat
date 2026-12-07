@echo off
setlocal
if not defined WAW_TU7_IMAGE set "WAW_TU7_IMAGE=%~f1"
if not exist "%WAW_TU7_IMAGE%" exit /b 1
if not defined XDK set "XDK=%ProgramFiles(x86)%\Microsoft Xbox 360 SDK"
if not defined WAW_BUILD_PYTHON set "WAW_BUILD_PYTHON=python"
set "PATH=%XDK%\bin\win32;%PATH%"
set "INCLUDE=%XDK%\include\xbox;%INCLUDE%"
cd /d "%~dp0"
set "FLAGS=/nologo /c /Ox /GS- /Gy /Zl /TP /EHs- /GR- /Oi- /I compat"
del /q *.obj 2>nul
cl %FLAGS% nat_core.cpp nat_gsc.cpp nat_bots.cpp nat_brain.cpp nat_math.cpp nat_ui.cpp
if errorlevel 1 exit /b 1
"%WAW_BUILD_PYTHON%" make_millicode.py "%WAW_TU7_IMAGE%"
if errorlevel 1 exit /b 1
"%WAW_BUILD_PYTHON%" make_pad.py
if errorlevel 1 exit /b 1
rem Keep the CodeView record length fixed so the code layout fits the original cave.
link /nologo /SUBSYSTEM:XBOX /NODEFAULTLIB /ENTRY:hook_UI_Refresh /BASE:0x82460000 /FIXED /ALIGN:4096 /MERGE:.rdata=.text /MERGE:.data=.text /MERGE:.bss=.text /OPT:REF /PDBALTPATH:codxe-experimental-native-release-symbols.pdb /INCLUDE:hook_UI_Refresh /INCLUDE:hook_Scr_AddSourceBuffer /INCLUDE:hook_Scr_GetFunction /INCLUDE:hook_Player_GetMethod /INCLUDE:hook_Scr_ShutdownSystem /INCLUDE:hook_Com_InitDvars /INCLUDE:hook_G_SelectWeaponIndex /INCLUDE:hook_SV_BotUserMove /INCLUDE:hook_Menus_OpenByName /INCLUDE:hook_UI_RunMenuScript /INCLUDE:hook_SignedOut /MAP:waw_native.map /OUT:waw_native.exe pad.obj nat_core.obj nat_gsc.obj nat_bots.obj nat_brain.obj nat_math.obj nat_ui.obj millicode.obj
if errorlevel 1 exit /b 2
"%WAW_BUILD_PYTHON%" extract_xex.py waw_native.exe waw_native_image.bin
