@echo off
rem Runs Letris. Usage: run.bat [build|build-debug]   (default: build-debug if present, else build)
rem The SDK reads accelbyte_sdk_config.json + accelbyte_sdk_oauth.json from the working directory or ~/.accelbyte;
rem set AB_CONFIG_DIR to run from the folder that holds them.
rem Windows has no OS certificate store for the SDK's HTTP client: point CURL_CA_BUNDLE at a cacert.pem.
setlocal
set "HERE=%~dp0"
set "CFG=%1"
if not defined CFG (if exist "%HERE%build-debug\letris.exe" (set "CFG=build-debug") else (set "CFG=build"))
if not defined CURL_CA_BUNDLE (
    for /f "delims=" %%f in ('dir /s /b "%USERPROFILE%\.conan2\cacert.pem" 2^>nul') do if not defined CURL_CA_BUNDLE set "CURL_CA_BUNDLE=%%f"
)
if not defined CURL_CA_BUNDLE echo warning: no cacert.pem found; login will fail with "SSL peer certificate or SSH remote key was not OK"
if defined AB_CONFIG_DIR cd /d "%AB_CONFIG_DIR%"
"%HERE%%CFG%\letris.exe"
