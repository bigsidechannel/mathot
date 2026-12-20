@echo off
setlocal
pushd "%~dp0" || exit /b 2
echo mathot Windows x64 GPU Release > gpu-result.txt
type VERSION >> gpu-result.txt
type COMMIT >> gpu-result.txt
type COMPILER >> gpu-result.txt
ver >> gpu-result.txt
echo GPU testleri calisiyor. Pencereleri kapatmayin.
bin\ctest.exe --no-tests=error -V -j 1 > gpu-details.txt 2>&1
set "result=%errorlevel%"
findstr /L /C:"SDL: " /C:"GPU: " /C:"Driver: " /C:"Vulkan: " /C:" Test  #" /C:" Test #" /C:" tests passed," gpu-details.txt >> gpu-result.txt
echo CTest exit code %result% >> gpu-result.txt
type gpu-result.txt
echo Rapor: gpu-result.txt
if not "%result%"=="0" echo Ayrintilar: gpu-details.txt
popd
if /i not "%~1"=="--batch" pause
exit /b %result%
