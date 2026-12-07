@echo off
setlocal
set "WEB=C:\xampp\sensitizer-local"
set "PRIVATE=C:\xampp\sensitizer-private"
set "PHP=C:\SensitizerServer\php\php.exe"
set "KEY=%PRIVATE%\complete-device-key.txt"
if not exist "%WEB%\config.php" goto fail
if not exist "%PRIVATE%\secrets.php" goto fail
if not exist "%PHP%" goto fail
if not exist "%KEY%" (
  "%PHP%" -r "echo bin2hex(random_bytes(32));" > "%KEY%"
  if errorlevel 1 goto fail
)
"%PHP%" -r "exit(preg_match('/^[a-f0-9]{64}$/D',trim(file_get_contents($argv[1]))) ? 0 : 1);" "%KEY%"
if errorlevel 1 goto fail
icacls "%KEY%" /grant:r "NT SERVICE\SensitizerApacheV2:R"
if errorlevel 1 goto fail
"%PHP%" -l "%~dp0server\complete.php"
if errorlevel 1 goto fail
"%PHP%" -l "%~dp0server\api\complete.php"
if errorlevel 1 goto fail
copy /Y "%~dp0server\complete.php" "%WEB%\complete.php"
if errorlevel 1 goto fail
copy /Y "%~dp0server\api\complete.php" "%WEB%\api\complete.php"
if errorlevel 1 goto fail
if exist "%WEB%\index.php" if not exist "%PRIVATE%\index-before-complete.php.bak" copy /Y "%WEB%\index.php" "%PRIVATE%\index-before-complete.php.bak"
copy /Y "%~dp0server\index.php" "%WEB%\index.php"
if errorlevel 1 goto fail
echo Installed complete-system dashboard and API files and configured dedicated key.
echo Import server\complete_schema.sql as root before opening the main dashboard.
echo To copy the device key privately, open: %KEY%
echo Main dashboard updated. Existing config.php and secrets.php were not replaced.
pause
exit /b 0
:fail
echo Installation failed. Run as Administrator and check the error above. Do not share credentials.
pause
exit /b 1
