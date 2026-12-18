#include "reader.h"
#include "document.h"
#include <QClipboard>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QtConcurrentRun>

using namespace mupdf;
static QByteArray json(QVariant v) {
    return QJsonDocument::fromVariant(v).toJson(QJsonDocument::Compact);
}
static QVariant parse(QVariant v) { return QJsonDocument::fromJson(v.toByteArray()).toVariant(); }

Pages::Pages() : QQuickImageProvider(Image, ForceAsynchronousImageLoading) {}
Pages::~Pages() = default;

QImage Pages::requestImage(const QString &id, QSize *size, const QSize &requested) {
    // Qt serializes asynchronous image requests for this provider. Keep its MuPDF
    // document independent of the UI thread's text selection and search state.
    QString source = id.section('/', 0, 0);
    const int page = id.section('/', 1, 1).toInt();
    DocumentMessages diagnostics;
    try {
        if (source != key) {
            auto options =
                parse(QByteArray::fromBase64(source.toLatin1(), QByteArray::Base64UrlEncoding))
                    .toMap();
            title = options["title"].toString();
            document = std::make_unique<Document>(options["path"].toString(), options);
            key = source;
        }
        auto image = document->render(page, requested.width());
        if (!diagnostics.messages.isEmpty())
            qWarning().noquote() << title << "— page" << page + 1 << "—"
                                 << diagnostics.messages.join(" · ");
        *size = image.size();
        return image;
    } catch (const std::exception &e) {
        qWarning().noquote() << title << "— page" << page + 1 << "—" << e.what();
        return {};
    }
}

Reader::Reader(Library &db) : db(db) {}
Reader::~Reader() {
    if (canceled)
        *canceled = true;
}
void Reader::run(std::function<void()> work) {
    DocumentMessages diagnostics;
    try {
        work();
        if (!diagnostics.messages.isEmpty())
            qWarning().noquote() << options["title"].toString() << "—"
                                 << diagnostics.messages.join(" · ");
    } catch (const std::exception &e) {
        emit error(QString::fromUtf8(e.what()));
    }
}
void Reader::close() {
    if (canceled)
        *canceled = true;
    document.reset();
    marks.clear();
    pins.clear();
    id.clear();
    db.refresh();
}
QVariantMap Reader::open(QString book, QVariantMap style) {
    QVariantMap info;
    run([&] {
        if (canceled)
            *canceled = true;
        auto path = db.path(book);
        if (!QFile::exists(path))
            throw std::runtime_error("Managed book file is missing");
        style["path"] = path;
        style["title"] = db.lookup(book)["title"];
        auto next = std::make_unique<Document>(path, style);
        QVariantList sizes, outline;
        for (int i = 0; i < next->count; ++i) {
            auto box = next->bounds(i);
            sizes << QSizeF(box.width(), box.height());
        }
        try {
            auto tree = next->doc.fz_load_outline();
            std::function<void(fz_outline *, int)> visit = [&](fz_outline *node, int depth) {
                for (; node; node = node->next) {
                    if (node->page.page >= 0) {
                        int page =
                            ll_fz_page_number_from_location(next->doc.m_internal, node->page);
                        outline << QVariantMap{{"title", QString::fromUtf8(node->title)},
                                               {"page", page},
                                               {"depth", depth}};
                    }
                    if (node->down && depth < 32)
                        visit(node->down, depth + 1);
                }
            };
            visit(tree.m_internal, 0);
        } catch (const std::exception &e) {
            qWarning() << e.what();
        }
        auto q = db.query("SELECT position FROM books WHERE id=?", {book});
        q.next();
        auto pos = parse(q.value(0)).toMap();
        int page = next->restore(pos);
        db.query("UPDATE books SET opened=?,status=CASE WHEN status='Unread' THEN 'Reading' ELSE "
                 "status END WHERE id=?",
                 {QDateTime::currentMSecsSinceEpoch(), book});
        id = book;
        options = style;
        document = std::move(next);
        loadMarks();
        auto key =
            json(options).toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
        info = {{"sizes", sizes},
                {"outline", outline},
                {"page", page},
                {"offset", pos["offset"].toDouble()},
                {"url", "image://pages/" + QString::fromLatin1(key) + "/"}};
    });
    return info;
}
void Reader::save(int page, double offset) {
    if (!document || page < 0 || page >= document->count)
        return;
    run([&] {
        auto pos = document->position(page);
        pos["offset"] = offset;
        db.query("UPDATE books SET position=?,progress=? WHERE id=?",
                 {json(pos), double(page + 1) / document->count, id});
    });
}
void Reader::loadMarks() {
    marks.clear();
    pins.clear();
    auto q = db.query("SELECT * FROM highlights WHERE book=? ORDER BY page,id", {id});
    while (q.next()) {
        QVariantMap h;
        for (auto name : {"id", "page", "quote", "color"})
            h[name] = q.value(name);
        h["segments"] = parse(q.value("geometry"));
        marks << h;
    }
    q = db.query("SELECT * FROM bookmarks WHERE book=?", {id});
    while (q.next())
        pins << QVariantMap{{"id", q.value("id")},
                            {"page", document->restore(parse(q.value("position")).toMap())}};
    emit marksChanged();
}
void Reader::bookmark(int page) {
    if (!document)
        return;
    run([&] {
        for (auto p : pins)
            if (p.toMap()["page"] == page) {
                db.query("DELETE FROM bookmarks WHERE id=?", {p.toMap()["id"]});
                loadMarks();
                return;
            }
        db.query("INSERT INTO bookmarks(book,position) VALUES(?,?)",
                 {id, json(document->position(page))});
        loadMarks();
    });
}
void Reader::copy(QString text) { QGuiApplication::clipboard()->setText(text); }
void Reader::highlight(QVariantMap selection, QString color) {
    if (!document || document->epub || selection["quote"].toString().isEmpty())
        return;
    run([&] {
        db.query("INSERT INTO highlights(book,page,quote,color,geometry) VALUES(?,?,?,?,?)",
                 {id, selection["page"], selection["quote"], color, json(selection["segments"])});
        loadMarks();
    });
}
void Reader::changeHighlight(int mark, QString color) {
    run([&] {
        if (color.isEmpty())
            db.query("DELETE FROM highlights WHERE book=? AND id=?", {id, mark});
        else
            db.query("UPDATE highlights SET color=? WHERE book=? AND id=?", {color, id, mark});
        loadMarks();
    });
}

// Express quads relative to the page origin in unscaled document units.
static QVariantMap segment(int page, const QRectF &rect, fz_quad *quads, int count) {
    QVariantList lines;
    for (int i = 0; i < count; ++i) {
        auto q = quads[i];
        QVariantList coords;
        for (auto p : {q.ul, q.ur, q.lr, q.ll})
            coords << p.x - rect.x() << p.y - rect.y();
        lines.append(QVariant(coords));
    }
    return {{"page", page}, {"lines", lines}};
}
QVariantMap Reader::select(int first, QPointF a, int last, QPointF b) {
    QVariantMap result;
    if (!document)
        return result;
    run([&] {
        if (first > last) {
            std::swap(first, last);
            std::swap(a, b);
        }
        QVariantList segments;
        QStringList quotes;
        for (int i = first; i <= last; ++i) {
            QRectF r = document->bounds(i);
            // A drag generates many pointer events over the same lines.
            if (!document->selectionPages.contains(i)) {
                FzStextOptions opts(0);
                document->selectionPages.insert(i, new FzStextPage(document->doc, i, opts));
            }
            auto text = document->selectionPages.object(i)->m_internal;
            fz_point start = i == first ? fz_point{float(a.x() + r.x()), float(a.y() + r.y())}
                                        : fz_point{float(r.left()), float(r.top())};
            fz_point end = i == last ? fz_point{float(b.x() + r.x()), float(b.y() + r.y())}
                                     : fz_point{float(r.right()), float(r.bottom())};
            auto quads = ll_fz_highlight_selection2(text, start, end, 8192);
            if (quads.empty())
                continue;
            char *s = ll_fz_copy_selection(text, start, end, 0);
            QString quote = QString::fromUtf8(s).trimmed();
            ll_fz_free(s);
            if (quote.isEmpty())
                continue;
            segments << segment(i, r, quads.data(), quads.size());
            quotes << quote;
        }
        if (!segments.isEmpty())
            result = {{"page", segments.first().toMap()["page"]},
                      {"quote", quotes.join("\n")},
                      {"segments", segments}};
    });
    return result;
}
void Reader::find(QString text) {
    if (canceled)
        *canceled = true;
    text = text.trimmed();
    if (!document || text.isEmpty()) {
        emit results({});
        return;
    }
    canceled = std::make_shared<std::atomic_bool>(false);
    auto watcher = new QFutureWatcher<QVariantList>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, stop = canceled] {
        watcher->deleteLater();
        if (!*stop)
            run([&] { emit results(watcher->result()); });
    });
    watcher->setFuture(QtConcurrent::run([style = options, text, stop = canceled] {
        DocumentMessages diagnostics;
        Document book(style["path"].toString(), style);
        struct Hits {
            QVariantList all;
            int page;
            QRectF box;
        } hits;
        for (int i = 0; i < book.count && !*stop; ++i) {
            hits.page = i;
            hits.box = book.bounds(i);
            FzPage(book.doc, i)
                .fz_search_page_cb(
                    text.toUtf8(),
                    [](fz_context *, void *data, int n, fz_quad *q) {
                        auto &h = *static_cast<Hits *>(data);
                        h.all << segment(h.page, h.box, q, n);
                        return 0;
                    },
                    &hits);
        }
        if (!diagnostics.messages.isEmpty())
            qWarning().noquote() << style["title"].toString() << "— search —"
                                 << diagnostics.messages.join(" · ");
        return hits.all;
    }));
}
