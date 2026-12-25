@echo off
rem Builds ytdlp-interface-host.exe (console subsystem: Chrome starts it without a window).
rem Run from a Visual Studio developer prompt, from this folder.
cl /std:c++20 /EHsc /O2 /W3 /I.. /Fe:ytdlp-interface-host.exe native_host_main.cpp
