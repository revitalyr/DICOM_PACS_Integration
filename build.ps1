# build.ps1
$vsdevcmd = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat"

# Активируем VS environment и запускаем cmake
cmd /c "`"$vsdevcmd`" -startdir=none -arch=x64 -host_arch=x64 && cmake $args"