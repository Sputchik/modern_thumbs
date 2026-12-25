@echo off

call devcmd

cd avif
call clean.bat
call update.bat
cd..

cd heic
call clean.bat
call update.bat
cd..

cd jxl
call clean.bat
call update.bat
cd..

call bundle_installer\build.bat