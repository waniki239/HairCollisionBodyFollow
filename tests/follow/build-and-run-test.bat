@echo off
rem Offline test of the follow calculations. Run from a "x64 Native Tools Command Prompt for VS".
cl /nologo /utf-8 /std:c++latest /EHsc /O2 /fsanitize=address /Fe:test_follow.exe test_follow.cpp || exit /b 1
test_follow.exe
