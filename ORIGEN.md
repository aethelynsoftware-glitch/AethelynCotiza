# Procedencia

Aethelyn Cotiza es una aplicación de escritorio propia. La referencia es
[Krayin Laravel CRM](https://github.com/krayin/laravel-crm), rama 2.2, revisión
`d8f56150214ac5f89f3f6f5fc10e9254e84ec567` del clon de Nando.

La función `Item::amount` y la acumulación de `Quote::total` en
`src/domain.cpp` adaptan a C++ el cálculo de base por cantidad y precio,
descuentos de línea y suma de conceptos de
[create.blade.php, líneas 686–777](https://github.com/krayin/laravel-crm/blob/d8f56150214ac5f89f3f6f5fc10e9254e84ec567/packages/Webkul/Admin/src/Resources/views/quotes/create.blade.php#L686-L777).
Se sustituyó el análisis permisivo de números flotantes por centavos enteros
y validación, y se omitieron impuestos y ajustes. La relación entre cliente,
cotización y conceptos toma como referencia el modelo Webkul Quote.
Se conserva el [aviso MIT de Webkul](licenses/Krayin-MIT.txt).

La aplicación no integra Laravel, Vue, el servidor de Krayin ni sus extensiones.
Se utiliza Qt 6 dinámico del sistema y SQLite local. Antes de redistribuir,
revisar los módulos y avisos de la compilación concreta. El aviso MIT de
Krayin se refiere al material de ese proyecto.
