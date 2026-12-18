@echo off
rem Runs the console smoke test three times: guest login, resume from the saved token, resume with two forced 503s.
rem Usage: tools\smoke.bat <folder with accelbyte_sdk_config.json and accelbyte_sdk_oauth.json>
rem Build first: cmake -S . -B build-debug -DLETRIS_SMOKE=ON && cmake --build build-debug --target letris_smoke
setlocal
set "HERE=%~dp0.."
if "%~1"=="" (echo usage: smoke.bat ^<config folder^> & exit /b 1)
if not defined CURL_CA_BUNDLE (
    for /f "delims=" %%f in ('dir /s /b "%USERPROFILE%\.conan2\cacert.pem" 2^>nul') do if not defined CURL_CA_BUNDLE set "CURL_CA_BUNDLE=%%f"
)
set "AB_LETRIS_TOKEN_FILE=%TEMP%\letris-smoke-token.json"
if exist "%AB_LETRIS_TOKEN_FILE%" del "%AB_LETRIS_TOKEN_FILE%"
cd /d "%~1"
echo ===== RUN 1: no saved token, guest login
"%HERE%\build-debug\letris_smoke.exe"
echo.
echo ===== RUN 2: saved token, resume
"%HERE%\build-debug\letris_smoke.exe"
echo.
echo ===== RUN 3: saved token, first 2 leaderboard requests answered with 503
set "AB_LETRIS_FLAKY=2"
"%HERE%\build-debug\letris_smoke.exe"
echo.
echo ===== token file (refresh token is obfuscated, not encrypted)
powershell -NoProfile -Command "(Get-Content $env:AB_LETRIS_TOKEN_FILE -Raw) -replace '(\"refresh_token\": \"[^\"]{8})[^\"]*','$1...'"
del "%AB_LETRIS_TOKEN_FILE%"
