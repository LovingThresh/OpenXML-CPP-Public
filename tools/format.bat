@echo off
REM Format all C++ source files with clang-format

setlocal

set CLANG_FORMAT="C:\Program Files\Microsoft Visual Studio\18\Insiders\VC\Tools\Llvm\bin\clang-format.exe"

echo Formatting C++ files with clang-format...
echo.

REM Format include directory
echo Formatting include/...
for /r include %%f in (*.cpp *.hpp) do (
    %CLANG_FORMAT% -i "%%f"
)

REM Format src directory
echo Formatting src/...
for /r src %%f in (*.cpp *.hpp) do (
    %CLANG_FORMAT% -i "%%f"
)

REM Format samples directory
echo Formatting samples/...
for /r samples %%f in (*.cpp *.hpp) do (
    %CLANG_FORMAT% -i "%%f"
)

REM Format tests directory
echo Formatting tests/...
for /r tests %%f in (*.cpp *.hpp) do (
    %CLANG_FORMAT% -i "%%f"
)

echo.
echo Done! All files have been formatted.
pause
