#include "domain.h"
#include <QBuffer>
#include <QFile>
#include <QImageReader>
#include <QRegularExpression>

namespace cotiza {
Cents parseMoney(const QString &input) {
    const auto text = input.trimmed();
    static const QRegularExpression format(R"(^([0-9]{1,9})(?:[.,]([0-9]{1,2}))?$)");
    auto match = format.match(text);
    if (!match.hasMatch())
        throw Error("Importe inválido. Usa hasta 9 dígitos y dos decimales, por ejemplo 125,50.");
    return match.captured(1).toLongLong() * 100 + match.captured(2).leftJustified(2, '0').toInt();
}

QString decimal(Cents value) {
    return QString("%1,%2").arg(value / 100).arg(value % 100, 2, 10, QChar('0'));
}

QString money(Cents value) {
    auto formatted = decimal(value);
    for (int i = formatted.size() - 6; i > 0; i -= 3)
        formatted.insert(i, '.');
    return "Bs " + formatted;
}

// Adaptación del cálculo de líneas y descuentos de Krayin (ver ORIGEN.md).
// Limitar antes de multiplicar evita desbordamientos incluso con copias dañadas.
Cents Item::amount() const {
    if (quantity < 1 || quantity > 999999)
        throw Error("La cantidad debe ser un entero entre 1 y 999999.");
    if (price < 0 || price > MaxTotal / quantity)
        throw Error("El importe de la línea está fuera del límite permitido.");
    const Cents base = price * quantity;
    if (discount < 0 || discount > base)
        throw Error("El descuento no puede superar el importe de la línea.");
    return base - discount;
}

Cents Quote::total() const {
    Cents sum = 0;
    for (const auto &item : items) {
        const auto subtotal = item.amount();
        if (sum > MaxTotal - subtotal)
            throw Error("El total supera el límite de Bs 999.999.999,99.");
        sum += subtotal;
    }
    return sum;
}

Cents Quote::paid() const {
    auto limit = total();
    Cents sum = 0;
    for (const auto &payment : payments) {
        if (payment.amount <= 0 || payment.amount > limit - sum)
            throw Error("El anticipo debe ser positivo y no superar el saldo pendiente.");
        sum += payment.amount;
    }
    return sum;
}

QString Quote::number() const {
    return QString("C-%1").arg(id, 5, 10, QChar('0'));
}
QString Quote::status() const {
    if (!accepted)
        return "Pendiente";
    return balance() == 0 ? "Pagada" : "Aceptada";
}

static void checkText(const QString &value, int maxLength, const QString &field,
                      bool required = true) {
    static const QRegularExpression controls(R"([\x00-\x1f\x7f\x{2028}\x{2029}])");
    if ((required && value.trimmed().isEmpty()) || value.size() > maxLength ||
        value.contains(controls))
        throw Error(
            QString("Revisa el campo «%1» (máximo %2 caracteres).").arg(field).arg(maxLength));
}

static QImage decodeLogo(const QByteArray &bytes, bool pngOnly) {
    QBuffer input;
    input.setData(bytes);
    input.open(QIODevice::ReadOnly);
    QImageReader reader(&input);
    const auto format = reader.format();
    const auto size = reader.size();
    const int max = pngOnly ? 512 : 4096;
    if ((format != "png" && (pngOnly || format != "jpeg")) || !size.isValid() ||
        size.width() > max || size.height() > max)
        throw Error("Elige una imagen PNG o JPEG de hasta 4096 × 4096 píxeles.");
    reader.setAutoTransform(true);
    auto image = reader.read();
    if (image.isNull())
        throw Error("No se pudo leer la imagen del negocio.");
    return image;
}

QByteArray readLogo(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 8 * 1024 * 1024)
        throw Error("No se pudo abrir el logo o supera 8 MB.");
    auto image = decodeLogo(file.readAll(), false);
    if (image.width() > 512 || image.height() > 512)
        image = image.scaled(512, 512, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QBuffer output;
    output.open(QIODevice::WriteOnly);
    if (!image.save(&output, "PNG"))
        throw Error("No se pudo convertir el logo.");
    return output.data();
}

void validateBusiness(const Business &business) {
    checkText(business.name, 80, "Nombre del negocio");
    checkText(business.contact, 140, "Contacto del negocio", false);
    if (business.logo.size() > 2 * 1024 * 1024)
        throw Error("El logo procesado supera 2 MB.");
    // La misma marca aparece en cada documento del historial.
    static thread_local QByteArray lastValidated;
    if (!business.logo.isEmpty() && business.logo != lastValidated) {
        decodeLogo(business.logo, true);
        lastValidated = business.logo;
    }
}

void validateCustomer(const Customer &customer) {
    checkText(customer.name, 80, "Nombre del cliente");
    checkText(customer.contact, 140, "Contacto del cliente", false);
}

void Quote::validate() const {
    validateBusiness(business);
    validateCustomer(customer);
    if (!date.isValid() || customer.id < 1)
        throw Error("Fecha o cliente de la cotización inválido.");
    if (items.isEmpty() || items.size() > 100)
        throw Error("Incluye entre 1 y 100 conceptos.");
    for (const auto &item : items)
        checkText(item.description, 160, "Concepto");
    if (!total())
        throw Error("El total debe ser mayor que cero.");
    if (!accepted && !payments.isEmpty())
        throw Error("Primero debes aceptar la cotización.");
    for (const auto &payment : payments)
        if (!payment.date.isValid() || payment.date < date)
            throw Error("La fecha del anticipo es inválida o anterior a la cotización.");
    paid();
}
} // namespace cotiza
