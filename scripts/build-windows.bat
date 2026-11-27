@echo off
rem Release build of QVLauncher with MSVC, mirroring the official Windows-MSVC CI job.
rem Override any of these paths from the environment before running.
setlocal
if "%QV_VS%"=="" set "QV_VS=C:\Program Files\Microsoft Visual Studio\18\Community"
if "%Qt6_DIR%"=="" set "Qt6_DIR=%USERPROFILE%\qvbuild\Qt\6.11.2\msvc2022_64"
if "%QV_BUILD%"=="" set "QV_BUILD=%USERPROFILE%\qvbuild\build"
if "%QV_INSTALL%"=="" set "QV_INSTALL=%~dp0..\dist\QVLauncher"
if "%JAVA_HOME%"=="" set "JAVA_HOME=C:\Program Files\Eclipse Adoptium\jdk-17.0.20.101-hotspot"

call "%QV_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set "VCPKG_ROOT=%QV_VS%\VC\vcpkg"
set "PATH=%JAVA_HOME%\bin;%QV_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%QV_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"

cd /d "%~dp0.." || exit /b 1
cmake -S . -B "%QV_BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
    -DCMAKE_PREFIX_PATH="%Qt6_DIR%" ^
    -DLauncher_ENABLE_JAVA_DOWNLOADER=ON -DENABLE_LTO=ON -DLauncher_BUILD_PLATFORM=windows-msvc ^
    -DCMAKE_INSTALL_PREFIX="%QV_INSTALL%" || exit /b 1
cmake --build "%QV_BUILD%" --config Release || exit /b 1
if "%1"=="nobundle" exit /b 0
cmake --install "%QV_BUILD%" --config Release || exit /b 1
cmake --install "%QV_BUILD%" --config Release --component portable || exit /b 1
