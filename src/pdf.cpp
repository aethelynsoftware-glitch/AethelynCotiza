#include "pdf.h"

#include <QPainter>
#include <QPdfWriter>
#include <QSaveFile>
#include <QTextOption>
#include <cmath>

namespace cotiza {
namespace {
const QColor ink("#16243b");
const QColor teal("#087768");
const QColor secondary("#43566b");
const QColor rule("#d6e1e6");
const QColor tint("#eef7f5");

// All dimensions are in half points at 144 dpi.
class Document {
    QPdfWriter &pdf;
    const Quote &quote;
    QPainter p;
    QImage logo;
    int width;
    int y = 0;
    int page = 0;
    QTextOption wrap;

    void font(int pixels, bool bold, QColor color) {
        QFont f("Noto Sans");
        f.setPixelSize(pixels);
        // Mantener el texto latino del documento localizable al extraerlo del PDF.
        f.setStyleStrategy(QFont::PreferNoShaping);
        f.setBold(bold);
        p.setFont(f);
        p.setPen(color);
    }

    void label(int x, int top, int w, int h, const QString &s, bool right = false) {
        auto f = p.font();
        while (p.fontMetrics().horizontalAdvance(s) > w && f.pixelSize() > 12) {
            f.setPixelSize(f.pixelSize() - 1);
            p.setFont(f);
        }
        p.drawText(QRect(x, top, w, h), Qt::AlignVCenter | (right ? Qt::AlignRight : Qt::AlignLeft),
                   s);
    }

    int height(const QString &s, int w) {
        return qCeil(p.boundingRect(QRectF(0, 0, w, pdf.height()), s, wrap).height()) + 4;
    }

    void paragraph(int x, int w, const QString &s) {
        if (s.isEmpty())
            return;
        const int h = height(s, w);
        p.drawText(QRectF(x, y, w, h), s, wrap);
        y += h;
    }

    void header() {
        if (page && !pdf.newPage())
            throw Error("No se pudo agregar una página al PDF.");
        ++page;
        y = 0;

        const int x = logo.isNull() ? 0 : 132;
        if (x) {
            QSize size = logo.size().scaled(112, 108, Qt::KeepAspectRatio);
            p.drawImage(QRect(QPoint(0, 0), size), logo);
        }
        font(29, true, ink);
        paragraph(x, width - x - 315, quote.business.name);
        font(18, false, secondary);
        paragraph(x, width - x - 315, quote.business.contact);
        font(31, true, teal);
        label(width - 300, 0, 300, 45, "COTIZACIÓN", true);
        font(21, true, ink);
        label(width - 300, 48, 300, 32, quote.number(), true);
        font(18, false, secondary);
        label(width - 300, 83, 300, 28, quote.date.toString("dd/MM/yyyy"), true);

        y = qMax(118, y) + 20;
        p.fillRect(0, y, width, 2, teal);
        y += 24;
        font(16, true, teal);
        label(0, y, 200, 26, "CLIENTE");
        font(17, false, secondary);
        label(width - 320, y, 320, 26, "Importes en bolivianos (Bs)", true);
        y += 30;
        font(22, true, ink);
        paragraph(0, width, quote.customer.name);
        font(18, false, secondary);
        paragraph(0, width, quote.customer.contact);
        y += 28;

        p.fillRect(0, y, width, 54, ink);
        font(17, true, Qt::white);
        label(16, y, width - 686, 54, "Concepto");
        numbers("Cant.", "Precio unit.", "Descuento", "Importe", Qt::white, true);
        y += 54;

        const int footer = pdf.height() - 54;
        p.fillRect(0, footer, width, 2, rule);
        font(17, true, ink);
        label(0, footer + 6, width - 175, 42, "COTIZACIÓN · No constituye una factura fiscal");
        font(17, false, secondary);
        label(width - 165, footer + 6, 165, 42, QString("Página %1").arg(page), true);
    }

    void numbers(const QString &qty, const QString &price, const QString &discount,
                 const QString &amount, QColor color, bool bold) {
        font(17, bold, color);
        label(width - 655, y, 90, 54, qty, true);
        font(17, bold, color);
        label(width - 550, y, 165, 54, price, true);
        label(width - 370, y, 165, 54, discount, true);
        font(17, true, color);
        label(width - 190, y, 174, 54, amount, true);
    }

    void row(const Item &item, bool last) {
        font(18, false, ink);
        const int descriptionWidth = width - 686;
        const int h = qMax(56, height(item.description, descriptionWidth) + 24);
        // Keep the last item and its totals together.
        const int reserve = last ? (quote.accepted ? 202 : 100) : 0;
        if (y + h + reserve > pdf.height() - 80)
            header();
        font(18, false, ink);
        p.drawText(QRectF(16, y + 14, descriptionWidth, h - 20), item.description, wrap);
        numbers(QString::number(item.quantity), decimal(item.price), decimal(item.discount),
                decimal(item.amount()), ink, false);
        y += h;
        p.fillRect(0, y - 1, width, 1, rule);
    }

    void summary(const QString &title, Cents amount, bool highlight) {
        constexpr int box = 490;
        const int h = highlight ? 66 : 50;
        if (highlight)
            p.fillRect(width - box, y, box, h, tint);
        font(highlight ? 21 : 18, highlight, highlight ? teal : secondary);
        label(width - box + 16, y, 190, h, title);
        font(highlight ? 24 : 19, true, highlight ? teal : ink);
        label(width - box + 210, y, box - 226, h, money(amount), true);
        y += h;
    }

  public:
    Document(QPdfWriter &writer, const Quote &source)
        : pdf(writer), quote(source), width(pdf.width()) {
        wrap.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        if (!quote.business.logo.isEmpty() && !logo.loadFromData(quote.business.logo, "PNG"))
            throw Error("No se pudo leer el logo del negocio.");
    }

    void draw() {
        if (!p.begin(&pdf))
            throw Error("No se pudo iniciar la generación del PDF.");
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        header();
        for (int i = 0; i < quote.items.size(); ++i)
            row(quote.items[i], i + 1 == quote.items.size());
        y += 30;
        font(18, true, secondary);
        label(0, y, width - 510, 50, "Estado: " + quote.status());
        summary("Total", quote.total(), !quote.accepted);
        if (quote.accepted) {
            summary("Anticipos", quote.paid(), false);
            summary("Saldo pendiente", quote.balance(), true);
        }
        if (!p.end())
            throw Error("No se pudo completar el PDF.");
    }
};
} // namespace

void exportPdf(const Quote &quote, const QString &path) {
    quote.validate();
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly))
        throw Error("No se pudo abrir el PDF para escritura. " + output.errorString());
    {
        QPdfWriter pdf(&output);
        pdf.setTitle("Cotización " + quote.number());
        pdf.setCreator("Aethelyn Cotiza");
        pdf.setResolution(144);
        pdf.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Portrait,
                                      QMarginsF(36, 36, 36, 36), QPageLayout::Point));
        Document(pdf, quote).draw();
    }
    if (!output.commit())
        throw Error("No se pudo guardar el PDF. " + output.errorString());
}
} // namespace cotiza
