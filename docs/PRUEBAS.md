# Verificación en Linux

El 19 de diciembre de 2026 se probó la versión 0.1.0 con los fuentes de `ecd07f8` en CachyOS x86-64. Se utilizaron GCC 16.2.1, CMake 4.5.1, Ninja 1.13.2, Qt 6.12.1, QSQLITE con SQLite 3.55.0 y pdftotext 26.12.0. Los datos fueron ficticios.

## Repetir las pruebas

Desde la raíz del repositorio, con los requisitos del [README](../README.md), ejecuta

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --repeat until-fail:3 --output-on-failure
cmake --install build --prefix "$PWD/build/install"
QT_QPA_PLATFORM=offscreen ./build/install/bin/aethelynCotiza --version
COTIZA_ARTIFACTS="$PWD/build" bash tests/flow.sh "$PWD/build/flow_test"
```

Las cuatro suites pasaron tres veces seguidas. El último comando conserva capturas, PDF y una copia de prueba en el directorio `build/run-*` que imprime al inicio. Sin la variable de artefactos, la prueba limpia su directorio temporal al salir. Instala Poppler para comprobar el texto del PDF en otras máquinas. Sin `pdftotext`, Qt Test omite esas comprobaciones.

| Suite | Comprobación realizada | Resultado |
| --- | --- | --- |
| domain_test | Importes en centavos, descuentos, límites y anticipos | Pasó |
| pdf_test | Logo, texto, saldo, 100 conceptos en varias páginas, aviso fiscal en cada página y errores de escritura | Pasó |
| store_test | Persistencia, logos históricos, numeración, recuperación y rechazo de copias inválidas sin perder la base activa | Pasó |
| flow_test | Interacción con los controles y diálogos reales de Qt en tres procesos separados | Pasó |

## Recorrido gráfico

1. Se configuró Gráfica Coral con logo, se creó una clienta, se buscó y se editó su nombre. Se rechazó `150abc` y se corrigió el precio. Dos unidades de Bs 150,25, un descuento de Bs 20,00, una línea gratuita y un diseño de Bs 80,01 sumaron **Bs 360,51**.
2. Se exportó el PDF y se aceptó la cotización. El formulario rechazó Bs 360,52. Se registraron Bs 150,30 y se comprobó un saldo de **Bs 210,21**. Se creó una copia y se cerró la ventana.
3. Un proceso nuevo abrió la misma base y mostró ese saldo. Se reutilizó la cotización, se buscó la original, se restauró la copia y se pagó el saldo. El filtro de pagadas mostró el documento con **Bs 0,00** pendientes.
4. Un tercer proceso abrió la demostración separada, encontró cuatro cotizaciones y exportó el PDF. Se revisaron capturas de la ventana normal y reducida y el documento generado. En C-00004 se comprobó el texto mediante `pdftotext -layout`, incluidos el aviso no fiscal y el saldo de Bs 521,25.

El objetivo `flow_test` comparte el punto de entrada y la interfaz de la aplicación. Solo la prueba incorpora el controlador de Qt Test. Además, se iniciaron el lanzador y el binario instalado con `--demo --data-dir` en carpetas de prueba distintas y con la plataforma `offscreen`. Ambos crearon tres clientes y cuatro documentos. Una segunda instancia sobre cada carpeta devolvió el código 1 y el aviso de carpeta ocupada. Esos procesos de comprobación se terminaron por señal tras verificar el bloqueo. El cierre normal y la reapertura se probaron en `flow_test`.

## Construcción limpia

También se extrajeron solo los archivos de Git a un directorio nuevo dentro del repositorio. Pasaron las cuatro suites y el ejecutable instalado informó `aethelynCotiza 0.1.0`. Para repetirlo sin reutilizar compilaciones anteriores, desde la raíz ejecuta

```bash
destino=$(mktemp -d "$PWD/build-limpio-XXXXXXXX")
git archive HEAD | tar -xf - -C "$destino"
cmake -S "$destino" -B "$destino/build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$destino/build" -j4
ctest --test-dir "$destino/build" --output-on-failure
cmake --install "$destino/build" --prefix "$destino/local"
QT_QPA_PLATFORM=offscreen "$destino/local/bin/aethelynCotiza" --version
```

## Alcance de la comprobación

El entorno restringido impidió conectar la ventana visible a Wayland (`Failed to create wl_display`, operación no permitida) y a X11 (`could not connect to display :0`). Se utilizó la plataforma gráfica de Qt `offscreen`. Falta comprobar la integración visual con el escritorio físico. Para hacerlo, abre una terminal en la sesión gráfica habitual, ejecuta `./iniciar-linux.sh --demo`, sigue la demostración del README y abre el PDF guardado en el visor del escritorio.
