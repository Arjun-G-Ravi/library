#include "calibre.h"
#include <QDir>
#include <QJsonDocument>
#include <QScopeGuard>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextDocumentFragment>
#include <QUuid>
#include <QXmlStreamReader>

static void put(QVariantMap &fields, QString key, QString value) {
    if (!value.trimmed().isEmpty())
        fields[key] = value.trimmed();
}

static void date(QVariantMap &fields, QString value) {
    // Calibre uses the year 0101 for unknown publication dates.
    if (value.left(4).toInt() > 101)
        fields["year"] = value.left(4);
}

// Also support Calibre's Save to disk exports without the original database.
static QVariantMap sidecar(const QFileInfo &file) {
    QFile opf(file.dir().filePath(file.completeBaseName() + ".opf"));
    if (!opf.exists())
        opf.setFileName(file.dir().filePath("metadata.opf"));
    if (!opf.open(QIODevice::ReadOnly) || opf.size() > 8 * 1024 * 1024)
        return {};
    QXmlStreamReader xml(&opf);
    QVariantMap fields;
    QStringList authors, tags, ids;
    while (!xml.atEnd()) {
        if (xml.readNext() != QXmlStreamReader::StartElement)
            continue;
        auto name = xml.name().toString();
        auto attr = xml.attributes();
        if (name == "meta") {
            auto key = attr.value("name").toString(), value = attr.value("content").toString();
            if (key == "calibre:rating" || key == "calibre:series" || key == "calibre:series_index")
                put(fields, key.mid(8), value);
            if (key.startsWith("calibre:user_metadata:#")) {
                auto custom = QJsonDocument::fromJson(value.toUtf8()).toVariant().toMap();
                auto v = custom["#value#"];
                put(fields, custom.value("name", key.section('#', 1)).toString(),
                    v.typeId() == QMetaType::QVariantList ? v.toStringList().join(", ")
                                                          : v.toString());
            }
        } else if (name == "creator") {
            authors << xml.readElementText().trimmed();
        } else if (name == "subject") {
            auto tag = xml.readElementText().trimmed();
            if (!tag.isEmpty() && !tags.contains(tag, Qt::CaseInsensitive))
                tags << tag;
        } else if (name == "identifier") {
            ids << xml.readElementText().trimmed();
        } else if (name == "date") {
            date(fields, xml.readElementText());
        } else if (name == "description") {
            put(fields, name,
                QTextDocumentFragment::fromHtml(
                    xml.readElementText(QXmlStreamReader::IncludeChildElements))
                    .toPlainText());
        } else if (name == "title" || name == "publisher" || name == "language") {
            put(fields, name, xml.readElementText());
        }
    }
    if (xml.hasError())
        return {};
    put(fields, "author", authors.join(", "));
    put(fields, "identifiers", ids.join(", "));
    if (!tags.isEmpty())
        fields["tags"] = tags;
    return fields;
}

QVariantMap calibreMetadata(const QFileInfo &file) {
    auto fields = sidecar(file);
    // A Calibre library stores each format under <author>/<title (id)>.
    QDir root = file.dir();
    if (!root.cdUp() || !root.cdUp() || !root.exists("metadata.db"))
        return fields;
    const QString name = QUuid::createUuid().toString();
    auto cleanup = qScopeGuard([&] { QSqlDatabase::removeDatabase(name); });
    auto source = QSqlDatabase::addDatabase("QSQLITE", name);
    source.setDatabaseName(root.filePath("metadata.db"));
    source.setConnectOptions("QSQLITE_OPEN_READONLY");
    if (!source.open())
        return fields;
    QSqlQuery q(source);
    q.prepare("SELECT b.id,b.title,b.pubdate FROM books b JOIN data d ON d.book=b.id "
              "WHERE b.path=? AND d.name=? AND d.format=? COLLATE NOCASE");
    q.addBindValue(root.relativeFilePath(file.absolutePath()));
    q.addBindValue(file.completeBaseName());
    q.addBindValue(file.suffix());
    if (!q.exec() || !q.next())
        return fields;
    auto book = q.value(0);
    put(fields, "title", q.value(1).toString());
    date(fields, q.value(2).toString());
    auto values = [&](QString key, QString sql) {
        QSqlQuery query(source);
        if (!query.prepare(sql))
            return;
        query.addBindValue(book);
        if (!query.exec())
            return;
        QStringList result;
        while (query.next()) {
            auto value = query.value(0).toString().trimmed();
            if (!value.isEmpty())
                result << value;
        }
        if (key == "tags")
            fields[key] = result;
        else
            put(fields, key, result.join(", "));
    };
    values("tags", "SELECT t.name FROM books_tags_link l JOIN tags t ON l.tag=t.id WHERE l.book=? "
                   "ORDER BY l.id");
    values("author", "SELECT replace(a.name,'|',',') FROM books_authors_link l JOIN authors a ON "
                     "l.author=a.id WHERE l.book=? ORDER BY l.id");
    values("publisher", "SELECT p.name FROM books_publishers_link l JOIN publishers p ON "
                        "p.id=l.publisher WHERE l.book=?");
    values("series",
           "SELECT s.name FROM books_series_link l JOIN series s ON s.id=l.series WHERE l.book=?");
    values(
        "rating",
        "SELECT r.rating FROM books_ratings_link l JOIN ratings r ON r.id=l.rating WHERE l.book=?");
    values("identifiers", "SELECT type || ' ' || val FROM identifiers WHERE book=?");
    values("language", "SELECT languages.lang_code FROM languages JOIN books_languages_link l ON "
                       "languages.id=l.lang_code WHERE l.book=? ORDER BY item_order");
    return fields;
}
