@echo off
rem Offline test for the NIF rest-shape reader. Run from a "x64 Native Tools Command Prompt for VS".
rem Usage: build-and-run-test.bat path\to\a.nif [more.nif ...]
if "%~1"=="" (
  echo usage: %~nx0 file.nif [more.nif ...]
  exit /b 2
)
cl /nologo /std:c++latest /EHsc /O2 /fsanitize=address /Fe:test_nif_rest_reader.exe test_nif_rest_reader.cpp || exit /b 1
test_nif_rest_reader.exe %*
