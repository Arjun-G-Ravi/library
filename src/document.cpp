#include "document.h"
#include <QFile>
#include <QRegularExpression>
#include <stdexcept>

using namespace mupdf;

Document::Document(const QString &path) : doc(QFile::encodeName(path).constData()) {
    if (doc.fz_needs_password())
        throw std::runtime_error("Password-protected document");
    if (doc.fz_is_document_reflowable())
        doc.fz_layout_document(480, 720, 17);
    count = doc.fz_count_pages();
    if (!count)
        throw std::runtime_error("Empty document");
}

QVariantMap Document::metadata() const {
    auto get = [&](const char *key) {
        char text[4096]{};
        if (doc.fz_lookup_metadata(key, text, sizeof text) < 0)
            return QString();
        return QString::fromUtf8(text).simplified();
    };
    QRegularExpression year("[12][0-9]{3}");
    return {{"title", get(FZ_META_INFO_TITLE)},
            {"author", get(FZ_META_INFO_AUTHOR)},
            {"publisher", get("info:Publisher")},
            {"year", year.match(get(FZ_META_INFO_CREATIONDATE)).captured()}};
}

QImage Document::render(int page, int width) const {
    FzPage p(doc, page);
    auto r = p.fz_bound_page();
    float w = r.x1 - r.x0, h = r.y1 - r.y0;
    if (!(w > 0 && h > 0))
        throw std::runtime_error("Invalid page size");
    float scale = std::min({width / w, 8192.f / h, 4096.f / w, std::sqrt(16000000.f / (w * h))});
    FzPixmap pix(p, FzMatrix::fz_scale(scale, scale), FzColorspace(FzColorspace::Fixed_RGB), 0);
    return QImage(pix.fz_pixmap_samples(), pix.fz_pixmap_width(), pix.fz_pixmap_height(),
                  pix.fz_pixmap_stride(), QImage::Format_RGB888)
        .copy();
}
