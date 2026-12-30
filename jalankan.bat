@echo off
rem Klik dua kali: siapkan (sekali saja), nyalakan server, buka designer.
title Bastronika LVGL Designer
cd /d "%~dp0"
where python >nul 2>nul || (echo Python tidak ditemukan. Pasang Python 3 dulu. & pause & exit /b 1)
where node >nul 2>nul || (echo Node.js tidak ditemukan. Pasang Node.js dulu. & pause & exit /b 1)
if not exist "sim\build\wasm-v9\liblvgl.a" goto siapkan
if not exist "sim\build\wasm-v8\liblvgl.a" goto siapkan
goto mulai
:siapkan
echo Penyiapan pertama: mengunduh dan membangun simulator. Tunggu sampai selesai.
python web\siapkan.py || (echo Penyiapan gagal. & pause & exit /b 1)
:mulai
start "" /b powershell -NoProfile -WindowStyle Hidden -Command "for($i=0;$i -lt 40;$i++){try{$null=Invoke-WebRequest -UseBasicParsing http://localhost:8850/api/status;Start-Process http://localhost:8850/;break}catch{Start-Sleep -Milliseconds 500}}"
echo Designer: http://localhost:8850  -  tutup jendela ini untuk berhenti.
python web\server.py
pause
