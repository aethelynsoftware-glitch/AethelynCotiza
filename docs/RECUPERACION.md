# Respaldo y recuperación

## Dónde están los datos

**Respaldos** muestra la ruta exacta de la sesión. En Linux la ubicación predeterminada es `${XDG_DATA_HOME:-$HOME/.local/share}/aethelynCotiza/` con una subcarpeta `negocio` o `demo`. Cada una tiene su propio `cotiza.sqlite`. El archivo `cotiza.lock` evita que dos instancias utilicen la misma carpeta.

La opción `--data-dir /ruta/privada` cambia la raíz. Usa la misma ruta en cada apertura. No coloques datos de trabajo en `build/`, una carpeta sincronizada o un repositorio Git. La base y las copias contienen datos de clientes sin cifrar. Limita el acceso a la cuenta autorizada.

## Crear una copia

1. Guarda los cambios de los formularios.
2. Abre **Respaldos → Crear copia** y elige un nombre nuevo con la extensión `.cotiza`. Guarda otra copia en una unidad privada distinta.
3. El archivo contiene negocio, logos, clientes, cotizaciones, numeración y anticipos. Los PDF exportados se respaldan aparte. La copia es JSON versión 1 con importes en centavos y un máximo de 128 MiB.
4. Comprueba periódicamente la copia restaurándola en una carpeta temporal privada. Desde la raíz del repositorio puedes ejecutar

```bash
prueba=$(mktemp -d)
./build/aethelynCotiza --data-dir "$prueba"
```

En esa ventana abre **Respaldos → Restaurar copia** y revisa clientes, cotizaciones y saldos. Conserva la ruta de prueba solo mientras la necesites. Contiene una copia de datos privados.

## Restaurar

1. Abre el espacio de trabajo correcto y elige **Respaldos → Restaurar copia**. Selecciona únicamente una copia de confianza del mismo negocio.
2. La restauración reemplaza todos los registros. Antes de hacerlo, la aplicación guarda `antes-de-restaurar-*.cotiza` en la carpeta de datos. Si falla ese respaldo, se cancela la operación.
3. Se comprueban formato, identificadores, logos, fechas, importes y relaciones. Una copia inválida provoca la reversión de los cambios. Dentro de la misma base se conserva el número más alto emitido para que un documento nuevo no reutilice ese número.
4. Si elegiste una copia equivocada, restaura el archivo preventivo. Verifica los saldos contra tus comprobantes, en particular para pagos posteriores a la fecha respaldada.

## Si la base no abre

Cierra la aplicación y preserva la carpeta completa. Si la base está dañada o no permite generar la copia preventiva, inicia con una raíz privada nueva mediante `--data-dir`, restaura allí la última copia comprobada y continúa usando esa ruta. En una máquina nueva solo se conoce la numeración de la copia. Verifica los documentos emitidos después del último respaldo antes de continuar.

Ante un aviso de carpeta ocupada, comprueba que no haya otra ventana activa y que tengas permiso de escritura. Evita eliminar bloqueos manualmente mientras el programa esté abierto.
