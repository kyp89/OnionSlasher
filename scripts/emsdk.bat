@echo off
rem Uruchamia polecenie w srodowisku Emscripten (emsdk), np.:
rem   scripts\emsdk.bat emcmake cmake -S . -B build-web
rem Sciezka do emsdk: zmienna EMSDK albo domyslnie D:\tools\emsdk
if not defined EMSDK set "EMSDK=D:\tools\emsdk"
if not exist "%EMSDK%\emsdk_env.bat" (
    echo Nie znaleziono emsdk w "%EMSDK%" - ustaw zmienna srodowiskowa EMSDK
    exit /b 1
)
set EMSDK_QUIET=1
call "%EMSDK%\emsdk_env.bat" >nul
%*
