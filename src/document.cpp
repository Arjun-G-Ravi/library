#include "document.h"
#include <QFile>
#include <QRegularExpression>
#include <stdexcept>

using namespace mupdf;

DocumentMessages::DocumentMessages() {
    ll_fz_flush_warnings();
    error = ll_fz_error_callback(&oldErrors);
    warning = ll_fz_warning_callback(&oldWarnings);
    auto collect = [](void *data, const char *message) {
        auto &list = *static_cast<QStringList *>(data);
        const QString text = QString::fromUtf8(message);
        if (!text.startsWith("... repeated ") && !list.contains(text) && list.size() < 12)
            list << text;
    };
    ll_fz_set_error_callback(collect, &messages);
    ll_fz_set_warning_callback(collect, &messages);
}
DocumentMessages::~DocumentMessages() {
    ll_fz_flush_warnings();
    ll_fz_set_warning_callback(warning, oldWarnings);
    ll_fz_set_error_callback(error, oldErrors);
}

Document::Document(const QString &path, QVariantMap style)
    : doc(QFile::encodeName(path).constData()) {
    if (doc.fz_needs_password())
        throw std::runtime_error("Password-protected document");
    epub = doc.fz_is_document_reflowable();
    if (epub) {
        theme = style.value("theme", 0).toInt();
        auto css =
            QString(
                "@page { margin: %1pt; } body {font-family: %2;} p,body,li { line-height: %3; }")
                .arg(style.value("margin", 32).toInt())
                .arg(style.value("sans", false).toBool() ? "sans-serif" : "serif")
                .arg(style.value("spacing", 1.5).toDouble());
        doc.fz_style_document(0, css.toUtf8());
        doc.fz_layout_document(style.value("width", 480).toInt(),
                               style.value("height", 720).toInt(),
                               style.value("fontSize", 17).toInt());
    }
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
    auto image = QImage(pix.fz_pixmap_samples(), pix.fz_pixmap_width(), pix.fz_pixmap_height(),
                        pix.fz_pixmap_stride(), QImage::Format_RGB888)
                     .copy();
    if (theme) {
        QColor paper(theme == 1 ? "#f3e7cb" : "#222724"), ink(theme == 1 ? "#442e1d" : "#e5e6db");
        for (int y = 0; y < image.height(); ++y) {
            auto p = image.scanLine(y);
            for (int x = 0; x < image.width(); ++x, p += 3) {
                if (p[0] != p[1] || p[1] != p[2])
                    continue;
                int w = p[0];
                p[0] = (w * paper.red() + (255 - w) * ink.red()) / 255;
                p[1] = (w * paper.green() + (255 - w) * ink.green()) / 255;
                p[2] = (w * paper.blue() + (255 - w) * ink.blue()) / 255;
            }
        }
    }
    return image;
}

QRectF Document::bounds(int page) const {
    auto r = FzPage(doc, page).fz_bound_page();
    return QRectF(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
}

int Document::characters(int page) {
    if (!lengths.contains(page)) {
        FzStextOptions opts(0);
        auto buffer = FzStextPage(doc, page, opts).fz_new_buffer_from_stext_page();
        unsigned char *bytes = nullptr;
        auto size = buffer.fz_buffer_storage(&bytes);
        QString text = QString::fromUtf8(reinterpret_cast<char *>(bytes), size);
        lengths[page] = text.removeIf([](QChar c) { return c.isSpace() || c == '-'; }).size();
    }
    return lengths.value(page);
}

QVariantMap Document::position(int page) {
    QVariantMap pos{{"page", page}};
    if (epub) {
        auto loc = doc.fz_location_from_page_number(page);
        int offset = 0;
        for (int i = page - loc.page; i < page; ++i)
            offset += characters(i);
        pos["chapter"] = loc.chapter;
        pos["character"] = offset;
        pos["chapterPage"] = loc.page;
    }
    return pos;
}
int Document::restore(QVariantMap pos) {
    if (!epub || !pos.contains("chapter"))
        return qBound(0, pos["page"].toInt(), count - 1);
    int chapter = pos["chapter"].toInt(), offset = pos["character"].toInt();
    int start = doc.fz_page_number_from_location(FzLocation(chapter, 0));
    int end = start + doc.fz_count_chapter_pages(chapter);
    for (int i = start; i < end - 1; ++i) {
        int length = characters(i);
        if (offset < length || (!offset && i - start >= pos["chapterPage"].toInt()))
            return i;
        offset -= length;
    }
    return end - 1;
}
