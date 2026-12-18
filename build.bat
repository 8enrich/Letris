@echo off
rem Builds Letris + AccelByte C++ SDK. SDK dependencies come from Conan, raylib from FetchContent.
rem Override the SDK location with AB_SDK_DIR (default: ..\sdk\cpp).
setlocal
set "HERE=%~dp0"
if not defined AB_SDK_DIR set "AB_SDK_DIR=%HERE%..\sdk\cpp"
set "VCVARS=D:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
call "%VCVARS%" || exit /b 1

set "PROFILE=%AB_SDK_DIR%\tools\conan_profiles\win_msvc_194_ninja"
conan install "%AB_SDK_DIR%" --output-folder="%HERE%build-conan" --build=missing --profile:host="%PROFILE%" --profile:build="%PROFILE%" -s build_type=Release || exit /b 1
cmake -S "%HERE%." -B "%HERE%build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DAB_SDK_DIR="%AB_SDK_DIR%" -DCMAKE_TOOLCHAIN_FILE="%HERE%build-conan\build\Release\generators\conan_toolchain.cmake" || exit /b 1
cmake --build "%HERE%build" --target letris || exit /b 1
echo built: %HERE%build\letris.exe
