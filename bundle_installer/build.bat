@echo off
call devcmd

cd /d "%~dp0"
cl /nologo /O2 /MT /EHsc /W3 pack.cpp cabinet.lib || exit /b 1
pack.exe ..\avif\AvifThumb.dll avif.bin || exit /b 1
pack.exe ..\heic\HEICThumb.dll heic.bin || exit /b 1
pack.exe ..\jxl\JxlThumb.dll jxl.bin || exit /b 1
pack.exe ..\webp\WebpThumb.dll webp.bin || exit /b 1
rc /nologo installer.rc || exit /b 1
cl /nologo /O2 /MT /EHsc /W3 /DUNICODE /D_UNICODE installer.cpp installer.res /Fe:ThumbnailersSetup.exe /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTUAC:"level='requireAdministrator' uiAccess='false'" advapi32.lib user32.lib shell32.lib cabinet.lib
