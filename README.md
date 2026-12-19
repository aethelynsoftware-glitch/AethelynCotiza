# Aethelyn Cotiza 0.1.0

Aplicación de escritorio para preparar cotizaciones en bolivianos y registrar los anticipos que el negocio ya recibió. Funciona en una computadora Linux, sin servidor ni conexión a Internet. No emite facturas fiscales ni procesa pagos.

## Probar con datos ficticios

En una terminal de la sesión gráfica, desde la raíz del repositorio, ejecuta

```bash
./iniciar-linux.sh --demo
```

El lanzador configura y compila el ejecutable en `build/` y lo abre. La primera vez genera la imprenta ficticia Tinta Azul, tres clientes y cuatro cotizaciones. Las siguientes aperturas conservan tus cambios en la demostración. El espacio habitual del negocio está separado.

1. Abre la cotización C-00004 de Café Arrayán. Comprueba el total de Bs 821,25, el anticipo de Bs 300,00 y el saldo de Bs 521,25.
2. Pulsa **Guardar PDF**. Elige una carpeta de escritura y conserva la extensión `.pdf`.
3. Pulsa **Reutilizar**, modifica una cantidad y guarda. Obtendrás otro número, sin aceptación ni anticipos heredados.
4. Confirma la aceptación y registra un anticipo inferior al saldo. Cierra y vuelve a abrir con `--demo`.
5. Prueba **Respaldos** en la demostración antes de trabajar con documentos reales.

## Iniciar el negocio

```bash
./iniciar-linux.sh
```

1. En **Mi negocio**, guarda el nombre, contacto y un logo PNG o JPEG opcional de hasta 8 MiB y 4096 × 4096 píxeles. Se conserva una versión PNG de hasta 512 × 512.
2. En **Clientes**, registra el nombre y los datos de contacto. Busca por cualquiera de los dos. Selecciona la fila y pulsa **Editar cliente** para actualizarla.
3. En **Cotizaciones**, pulsa **Nueva cotización**. Puedes registrar el cliente desde el mismo formulario. Escribe entre 1 y 100 conceptos. Cada cantidad debe ser un entero de 1 a 999999.
4. Usa importes sin separador de miles, con coma o punto y hasta dos decimales. El descuento es un importe fijo en Bs por línea. Por ejemplo, 2 × 150,25 menos 20,00 da 280,50. El total debe ser positivo y no superar Bs 999.999.999,99.
5. Guarda y revisa la cotización antes de compartirla. **Guardar PDF** genera un archivo A4. Puedes adjuntarlo manualmente al medio que uses.
6. Pulsa **Marcar como aceptada** cuando el cliente lo confirme. En **Registrar anticipo**, escribe únicamente el importe recibido. Una vez cubierto el saldo, el estado cambia a **Pagada**. Vuelve a generar el PDF si necesitas reflejar los importes actuales.

Las cotizaciones guardadas conservan los conceptos y los datos del cliente y del negocio de la fecha de emisión. Para cambiar detalles usa **Reutilizar** y crea un documento nuevo con los datos actuales. La aceptación y los anticipos quedan registrados sin edición ni anulación individual. Verifica el importe antes de confirmar. La aplicación usa la fecha local de Linux.

## Requisitos y construcción manual

Se requieren Bash, CMake 3.21 o posterior, Ninja, compilador C++17 y bibliotecas de desarrollo Qt 6.5 o superior con Widgets, Gui, Sql y Test. Para ejecutar se necesitan las bibliotecas dinámicas correspondientes, el controlador Qt QSQLITE, una fuente con caracteres latinos y el complemento gráfico de Qt para el escritorio. Para logos JPEG se necesita el complemento de imagen JPEG. La traducción de los diálogos estándar usa `qtbase_es.qm` si está disponible. Las pruebas de contenido de PDF usan `pdftotext` de Poppler.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/aethelynCotiza --demo
```

Para una instalación opcional dentro del repositorio, sin privilegios

```bash
cmake --install build --prefix "$PWD/build/install"
./build/install/bin/aethelynCotiza
```

La instalación conserva el aviso de Krayin. Requiere Qt del sistema. No se incluyen en Git ejecutables, bases de datos ni documentos de clientes.

## Datos y documentación

- [Respaldo y recuperación](docs/RECUPERACION.md)
- [Pruebas, entorno y límites de la verificación](docs/PRUEBAS.md)
- [Procedencia del cálculo y licencias](ORIGEN.md)
- [Preparación de Windows](docs/WINDOWS.md)
