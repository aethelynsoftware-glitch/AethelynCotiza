# Fase posterior para Windows

No se ha compilado ni probado Windows. La primera entrega se valida en Linux.

1. Preparar una máquina Windows x64 con CMake, Ninja, un compilador C++17 y Qt 6 compatible con ese compilador. Registrar las versiones, Widgets, Sql, Test, QSQLITE y el complemento de JPEG.
2. Configurar CMake con el prefijo del kit Qt. Compilar en Release. En PowerShell, con el kit y las herramientas en PATH, el punto de partida es

```powershell
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-win --parallel 4
ctest --test-dir build-win --output-on-failure
cmake --install build-win --prefix "$PWD/dist-win"
windeployqt --release "$PWD/dist-win/bin/aethelynCotiza.exe"
```

3. Portar el lanzador de pruebas `tests/flow.sh` a PowerShell y habilitar el objetivo de prueba gráfica para Windows en CMake. El objetivo actual se construye solo en Unix. Revisar rutas con espacios y acentos, escalado, diálogos, bloqueo de archivos y permisos de la carpeta local.
4. Verificar en una instalación limpia de Windows que estén las bibliotecas, complementos y traducciones necesarios. Importar una copia ficticia Linux, emitir PDF, registrar un anticipo, reiniciar y probar el viaje inverso del respaldo.
5. Revisar avisos de licencia y requisitos de redistribución de Qt y del compilador antes de preparar un instalador. Tratar la firma y publicación por separado.
