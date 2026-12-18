#include "library.h"
#include "calibre.h"
#include "document.h"
#include <QCryptographicHash>
#include <QDirIterator>
#include <QImageReader>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlRecord>
#include <QTemporaryFile>
#include <QUuid>
#include <QXmlStreamReader>
#include <QtConcurrentRun>
#include <zip.h>

static QString uid() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }
static void check(bool ok, QSqlError error) {
    if (!ok)
        throw std::runtime_error(error.text().toStdString());
}
QSqlQuery Library::query(QString sql, QVariantList values) const {
    QSqlQuery q(db);
    if (!q.prepare(sql))
        check(false, q.lastError());
    for (auto &v : values)
        q.addBindValue(v);
    if (!q.exec())
        check(false, q.lastError());
    return q;
}

Library::Library(const QString &root, QObject *parent)
    : QAbstractListModel(parent), root(root), db(QSqlDatabase::addDatabase("QSQLITE", uid())) {
    for (auto folder : {"/books", "/covers"})
        if (!QDir().mkpath(root + folder))
            throw std::runtime_error("Cannot create library directory");
    db.setDatabaseName(root + "/library.db");
    if (!db.open())
        check(false, db.lastError());
    query("PRAGMA foreign_keys=ON");
    query("CREATE TABLE IF NOT EXISTS books(id TEXT PRIMARY KEY,hash TEXT UNIQUE,format TEXT,title "
          "TEXT,author TEXT,publisher TEXT,year TEXT,"
          "added INTEGER,opened INTEGER DEFAULT 0,status TEXT DEFAULT 'Unread',favorite INTEGER "
          "DEFAULT 0,progress REAL DEFAULT 0,position TEXT)");
    if (!db.record("books").contains("category"))
        query("ALTER TABLE books ADD COLUMN category TEXT NOT NULL DEFAULT ''");
    query("CREATE TABLE IF NOT EXISTS calibre(book TEXT PRIMARY KEY REFERENCES books ON DELETE "
          "CASCADE,metadata BLOB)");
    query("CREATE TABLE IF NOT EXISTS collections(name TEXT PRIMARY KEY COLLATE NOCASE)");
    query("CREATE TABLE IF NOT EXISTS memberships(book REFERENCES books ON DELETE CASCADE,name "
          "TEXT COLLATE NOCASE REFERENCES collections ON DELETE CASCADE ON UPDATE CASCADE,PRIMARY "
          "KEY(book,name))");
    query("CREATE TABLE IF NOT EXISTS tags(book REFERENCES books ON DELETE CASCADE,name TEXT "
          "COLLATE NOCASE,PRIMARY KEY(book,name))");
    query("CREATE TABLE IF NOT EXISTS highlights(id INTEGER PRIMARY KEY,book REFERENCES books ON "
          "DELETE CASCADE,page INTEGER,quote TEXT,color TEXT,geometry TEXT)");
    query("CREATE TABLE IF NOT EXISTS bookmarks(id INTEGER PRIMARY KEY,book REFERENCES books ON "
          "DELETE CASCADE,position TEXT)");
    refresh();
}
Library::~Library() {
    importJob.waitForFinished();
    auto name = db.connectionName();
    db = {};
    QSqlDatabase::removeDatabase(name);
}
void Library::transact(const std::function<void()> &work) {
    try {
        if (!db.transaction())
            check(false, db.lastError());
        work();
        if (!db.commit())
            check(false, db.lastError());
    } catch (const std::exception &e) {
        db.rollback();
        emit message(e.what());
        return;
    }
    refresh();
}

QVariant Library::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= visible.size() || role != Qt::UserRole)
        return {};
    return visible.at(index.row());
}
QVariantMap Library::lookup(QString id) const {
    for (const auto &b : books)
        if (b["id"] == id)
            return b;
    return {};
}
QString Library::path(QString id) const {
    auto b = lookup(id);
    if (b.isEmpty())
        return {};
    return root + "/books/" + id + "." + b["format"].toString();
}

void Library::refresh() {
    books.clear();
    quotes.clear();
    shelves.clear();
    keywords.clear();
    writers.clear();
    categoryNames.clear();
    QHash<QString, QStringList> members, tags;
    auto q = query("SELECT name FROM collections ORDER BY name");
    while (q.next())
        shelves << q.value(0).toString();
    q = query("SELECT * FROM memberships ORDER BY name");
    while (q.next())
        members[q.value(0).toString()] << q.value(1).toString();
    q = query("SELECT * FROM tags ORDER BY name");
    while (q.next()) {
        auto tag = q.value(1).toString();
        tags[q.value(0).toString()] << tag;
        if (!keywords.contains(tag, Qt::CaseInsensitive))
            keywords << tag;
    }
    QHash<QString, int> rows;
    q = query(
        "SELECT books.*,calibre.metadata FROM books LEFT JOIN calibre ON books.id=calibre.book");
    while (q.next()) {
        QString id = q.value("id").toString(), author = q.value("author").toString();
        QVariantMap b;
        for (auto key : {"id", "title", "author", "publisher", "year", "format", "status",
                         "category", "favorite", "progress", "added", "opened"})
            b[key] = q.value(key);
        b["collections"] = members.value(id);
        b["tags"] = tags.value(id);
        if (!q.value("metadata").isNull())
            b["calibre"] = QJsonDocument::fromJson(q.value("metadata").toByteArray()).toVariant();
        auto cover = root + "/covers/" + id + ".png";
        b["cover"] = QFile::exists(cover) ? QUrl::fromLocalFile(cover).toString() : QString();
        if (!author.isEmpty() && !writers.contains(author))
            writers << author;
        auto category = b["category"].toString();
        if (!category.isEmpty() && !categoryNames.contains(category, Qt::CaseInsensitive))
            categoryNames << category;
        rows[id] = books.size();
        books << b;
    }
    writers.sort(Qt::CaseInsensitive);
    categoryNames.sort(Qt::CaseInsensitive);
    QHash<QString, QStringList> passages;
    q = query("SELECT * FROM highlights ORDER BY id DESC");
    while (q.next()) {
        auto &b = books[rows.value(q.value("book").toString())];
        auto h = b;
        for (auto key : {"quote", "page", "color"})
            h[key] = q.value(key);
        h["markId"] = q.value("id");
        quotes << h;
        passages[q.value("book").toString()] << h["quote"].toString();
    }
    for (auto it = passages.cbegin(); it != passages.cend(); ++it) {
        books[rows.value(it.key())]["passages"] = it.value().join("\n");
    }
    applyFilter();
}

void Library::filter(QString section, QString group, QString search, QString sort,
                     bool descending) {
    this->section = section;
    this->group = group;
    this->search = search.trimmed();
    this->sort = sort;
    this->descending = descending;
    applyFilter();
}
void Library::applyFilter() {
    beginResetModel();
    visible.clear();
    for (const auto &b : section == "Highlights" ? quotes : books) {
        if (section == "Favorites" && !b["favorite"].toBool())
            continue;
        if ((section == "Unread" || section == "Reading" || section == "Finished") &&
            b["status"] != section)
            continue;
        if ((section == "collections" || section == "tags") &&
            !b[section].toStringList().contains(group, Qt::CaseInsensitive))
            continue;
        if (section == "authors" && b["author"] != group)
            continue;
        if (!search.isEmpty()) {
            QStringList fields = b["tags"].toStringList() + b["collections"].toStringList();
            for (auto key : {"title", "author", "publisher", "year", "category", "format", "status",
                             "quote", "passages"})
                fields << b[key].toString();
            if (!fields.join("\n").contains(search, Qt::CaseInsensitive))
                continue;
        }
        visible << b;
    }
    if (section != "Highlights")
        std::sort(visible.begin(), visible.end(), [this](const auto &a, const auto &b) {
            auto left = a[sort], right = b[sort];
            if (sort == "category") {
                auto l = left.toString().toCaseFolded(), r = right.toString().toCaseFolded();
                if (l.isEmpty() != r.isEmpty())
                    return !l.isEmpty();
                int cmp = QString::localeAwareCompare(l, r);
                if (cmp)
                    return descending ? cmp > 0 : cmp < 0;
                return QString::localeAwareCompare(a["title"].toString().toCaseFolded(),
                                                   b["title"].toString().toCaseFolded()) < 0;
            }
            int cmp =
                (sort == "title" || sort == "author")
                    ? QString::localeAwareCompare(left.toString().toLower(),
                                                  right.toString().toLower())
                    : (left.toDouble() > right.toDouble()) - (left.toDouble() < right.toDouble());
            if (!cmp)
                return a["id"].toString() < b["id"].toString();
            return descending ? cmp > 0 : cmp < 0;
        });
    endResetModel();
    emit changed();
}

QVariantList Library::shelfRows(int columns) const {
    QVariantList result;
    const bool grouped = sort == "category" && section == "All Books";
    for (int i = 0; i < visible.size();) {
        const QString category = visible.at(i)["category"].toString();
        int end = i + 1;
        while (end < visible.size() &&
               (!grouped ||
                category.compare(visible.at(end)["category"].toString(), Qt::CaseInsensitive) == 0))
            ++end;
        const int count = end - i;
        QString heading =
            grouped ? (category.isEmpty() ? tr("Uncategorized") : category) : QString();
        while (i < end) {
            QVariantList items;
            while (i < end && items.size() < qMax(1, columns))
                items << visible.at(i++);
            result << QVariantMap{{"heading", heading}, {"count", count}, {"items", items}};
            heading.clear();
        }
    }
    return result;
}

static void saveCover(QString path, QImage image) {
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) ||
        !image.scaled(520, 780, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&file, "PNG") ||
        !file.commit())
        throw std::runtime_error("Cannot save cover");
}
void Library::commitImport(const QString &file, QString hash, QString format, QVariantMap meta,
                           QImage cover) {
    auto existing = query("SELECT * FROM books WHERE hash=?", {hash});
    const bool duplicate = existing.next();
    auto calibre = meta.take("calibre").toMap();
    if (duplicate && calibre.isEmpty()) {
        ++duplicates;
        return;
    }
    auto id = duplicate ? existing.value("id").toString() : uid(),
         dest = root + "/books/" + id + "." + format, thumb = root + "/covers/" + id + ".png";
    if (!duplicate && !QFile::rename(file, dest))
        throw std::runtime_error("Cannot store book");
    try {
        if (!db.transaction())
            check(false, db.lastError());
        if (!duplicate) {
            if (!cover.isNull())
                saveCover(thumb, cover);
            query("INSERT INTO books(id,hash,format,title,author,publisher,year,added) "
                  "VALUES(?,?,?,?,?,?,?,?)",
                  {id, hash, format, meta["title"], meta["author"], meta["publisher"], meta["year"],
                   QDateTime::currentMSecsSinceEpoch()});
        }
        if (!calibre.isEmpty()) {
            const auto tags = calibre["tags"].toStringList();
            if (!tags.isEmpty() && (!duplicate || existing.value("category").toString().isEmpty()))
                query("UPDATE books SET category=? WHERE id=?", {tags.first(), id});
            for (auto &tag : tags)
                query("INSERT OR IGNORE INTO tags VALUES(?,?)", {id, tag});
            for (auto key : {"title", "author", "year", "publisher"}) {
                // Preserve local edits when enriching a previously imported file.
                if (duplicate && !existing.value(key).toString().isEmpty() &&
                    existing.value(key) != meta[key])
                    continue;
                if (!calibre.value(key).toString().isEmpty())
                    query(QString("UPDATE books SET %1=? WHERE id=?").arg(key), {calibre[key], id});
            }
            query("INSERT OR REPLACE INTO calibre VALUES(?,?)",
                  {id, QJsonDocument::fromVariant(calibre).toJson(QJsonDocument::Compact)});
        }
        existing.finish();
        if (!db.commit())
            check(false, db.lastError());
        if (!duplicate) {
            ++added;
            imported.insert(hash);
        } else if (imported.contains(hash) || matched.contains(hash)) {
            ++duplicates;
        } else {
            matched.insert(hash);
        }
    } catch (...) {
        db.rollback();
        if (!duplicate) {
            QFile::remove(dest);
            QFile::remove(thumb);
        }
        throw;
    }
}
// The EPUB package may declare a cover outside the spine and publication
// metadata that MuPDF doesn't expose through the document-info API.
static QImage epubCover(const QString &path, QVariantMap &metadata) {
    std::unique_ptr<zip_t, decltype(&zip_discard)> archive(
        zip_open(QFile::encodeName(path), ZIP_RDONLY, nullptr), zip_discard);
    if (!archive)
        return {};
    auto read = [&](QString entry, zip_uint64_t limit) {
        auto name = entry.toUtf8();
        zip_stat_t stat{};
        if (zip_stat(archive.get(), name, 0, &stat) != 0 || stat.size > limit)
            return QByteArray();
        std::unique_ptr<zip_file_t, decltype(&zip_fclose)> file(zip_fopen(archive.get(), name, 0),
                                                                zip_fclose);
        if (!file)
            return QByteArray();
        QByteArray data(stat.size, Qt::Uninitialized);
        if (zip_fread(file.get(), data.data(), stat.size) != data.size())
            return QByteArray();
        return data;
    };
    QXmlStreamReader container(read("META-INF/container.xml", 1024 * 1024));
    QString opf;
    while (!container.atEnd()) {
        if (container.readNext() == QXmlStreamReader::StartElement &&
            container.name() == u"rootfile") {
            opf = container.attributes().value("full-path").toString();
            break;
        }
    }
    if (opf.isEmpty())
        return {};
    QXmlStreamReader package(read(opf, 8 * 1024 * 1024));
    QString cover;
    QHash<QString, QString> images;
    while (!package.atEnd()) {
        if (package.readNext() != QXmlStreamReader::StartElement)
            continue;
        auto attr = package.attributes();
        if (package.name() == u"meta" && attr.value("name") == u"cover")
            cover = attr.value("content").toString();
        if (package.name() == u"item") {
            auto id = attr.value("id").toString();
            images[id] = attr.value("href").toString();
            if (attr.value("properties").toString().split(' ').contains("cover-image"))
                cover = id;
        }
        if (package.name() == u"publisher")
            metadata["publisher"] = package.readElementText().simplified();
        if (package.name() == u"date") {
            auto year = package.readElementText().trimmed().left(4);
            if (year.toInt() > 0)
                metadata["year"] = year;
        }
    }
    if (cover.isEmpty() || !images.contains(cover))
        return {};
    auto entry = QDir::cleanPath(QFileInfo(opf).path() + "/" +
                                 QUrl::fromPercentEncoding(images[cover].toUtf8()));
    return QImage::fromData(read(entry, 32 * 1024 * 1024));
}

void Library::importFiles(const QList<QUrl> &urls) {
    if (busy || urls.isEmpty())
        return;
    busy = true;
    emit busyChanged();
    added = duplicates = 0;
    matched.clear();
    imported.clear();
    failures.clear();
    warnings.clear();
    importJob = QtConcurrent::run([this, urls] {
        QStringList files;
        for (const auto &url : urls) {
            QString path = url.toLocalFile();
            if (path.isEmpty())
                continue;
            if (QFileInfo(path).isDir()) {
                QDirIterator it(path, {"*.pdf", "*.epub"}, QDir::Files,
                                QDirIterator::Subdirectories);
                while (it.hasNext())
                    files << it.next();
            } else
                files << path;
        }
        for (auto &path : files) {
            try {
                QFile source(path);
                QString fmt = QFileInfo(path).suffix().toLower();
                if (fmt != "pdf" && fmt != "epub")
                    throw std::runtime_error("Unsupported format");
                auto temp = std::make_shared<QTemporaryFile>(root + "/books/import-XXXXXX." + fmt);
                if (!source.open(QIODevice::ReadOnly) || !temp->open())
                    throw std::runtime_error("Cannot open file");
                QCryptographicHash hash(QCryptographicHash::Sha256);
                while (!source.atEnd()) {
                    auto block = source.read(1024 * 1024);
                    if (block.isEmpty() || temp->write(block) != block.size())
                        throw std::runtime_error("Copy failed");
                    hash.addData(block);
                }
                if (!temp->flush())
                    throw std::runtime_error("Copy failed");
                temp->close();
                auto digest = QString::fromLatin1(hash.result().toHex());
                DocumentMessages diagnostics;
                Document doc(temp->fileName());
                if (bool(doc.doc.fz_is_document_reflowable()) != (fmt == "epub"))
                    throw std::runtime_error("Unexpected document format");
                auto meta = doc.metadata();
                if (meta["title"].toString().isEmpty())
                    meta["title"] = QFileInfo(path).completeBaseName();
                QImage image;
                try {
                    image = doc.epub ? epubCover(temp->fileName(), meta) : doc.render(0, 460);
                } catch (const std::exception &e) {
                    diagnostics.messages << QString("Cover unavailable — %1").arg(e.what());
                }
                const QFileInfo info(path);
                auto calibre = calibreMetadata(info);
                if (!calibre.isEmpty()) {
                    meta["calibre"] = calibre;
                    auto jpg = info.dir().filePath(info.completeBaseName() + ".jpg");
                    if (!QFile::exists(jpg))
                        jpg = info.dir().filePath("cover.jpg");
                    QImageReader reader(jpg);
                    if (reader.canRead()) {
                        auto art = reader.read();
                        if (!art.isNull())
                            image = art;
                    }
                }
                temp->moveToThread(thread());
                QMetaObject::invokeMethod(this, [this, temp, digest, fmt, meta, image, path,
                                                 notes = diagnostics.messages] {
                    try {
                        commitImport(temp->fileName(), digest, fmt, meta, image);
                        if (!notes.isEmpty())
                            warnings << QFileInfo(path).fileName() + "\n" + notes.join("\n");
                    } catch (const std::exception &e) {
                        failures << QFileInfo(path).fileName() + " — " + e.what();
                    }
                });
            } catch (const std::exception &e) {
                QMetaObject::invokeMethod(this, [this, name = QFileInfo(path).fileName(),
                                                 error = QString::fromUtf8(e.what())] {
                    failures << name + " — " + error;
                });
            }
        }
        QMetaObject::invokeMethod(this, [this] {
            refresh();
            busy = false;
            auto summary = QString("Added %1 · %2 duplicates · %3 failed")
                               .arg(added)
                               .arg(duplicates)
                               .arg(failures.size());
            if (!matched.isEmpty())
                summary += QString(" · %1 matched Calibre books").arg(matched.size());
            if (!warnings.isEmpty())
                summary += QString(" · %1 with warnings").arg(warnings.size());
            report = summary;
            if (!failures.isEmpty())
                report += "\n\nFailed to import\n" + failures.join("\n");
            if (!warnings.isEmpty())
                report +=
                    "\n\nOpened with warnings\nMuPDF could open these books. Some text, fonts or "
                    "pages may display incorrectly. Original files were left untouched.\n\n" +
                    warnings.join("\n\n");
            if (!failures.isEmpty() || !warnings.isEmpty())
                summary += "\nSee Add books → Last import report";
            emit busyChanged();
            emit message(summary);
        });
    });
}

void Library::edit(QStringList ids, QVariantMap changes) {
    transact([&] {
        for (auto &id : ids) {
            for (auto key :
                 {"title", "author", "publisher", "year", "favorite", "status", "category"})
                if (changes.contains(key))
                    query(QString("UPDATE books SET %1=? WHERE id=?").arg(key), {changes[key], id});
            for (QString key :
                 {"tags", "collections", "addTags", "addCollections", "removeCollections"}) {
                if (!changes.contains(key))
                    continue;
                QString table = key.endsWith("tags", Qt::CaseInsensitive) ? "tags" : "memberships";
                if (key == "tags" || key == "collections")
                    query("DELETE FROM " + table + " WHERE book=?", {id});
                for (auto name : changes[key].toStringList()) {
                    name = name.trimmed();
                    if (name.isEmpty())
                        continue;
                    if (key == "removeCollections")
                        query("DELETE FROM memberships WHERE book=? AND name=?", {id, name});
                    else
                        query("INSERT OR IGNORE INTO " + table + " VALUES(?,?)", {id, name});
                }
            }
        }
    });
}
void Library::renameCollection(QString from, QString to) {
    to = to.trimmed();
    transact([&] {
        if (from.isEmpty())
            query("INSERT INTO collections VALUES(?)", {to});
        else if (to.isEmpty())
            query("DELETE FROM collections WHERE name=?", {from});
        else
            query("UPDATE collections SET name=? WHERE name=?", {to, from});
    });
}
void Library::replaceCover(QString id, QUrl url) {
    if (lookup(id).isEmpty())
        return;
    try {
        QImageReader reader(url.toLocalFile());
        reader.setAutoTransform(true);
        auto image = reader.read();
        if (image.isNull())
            throw std::runtime_error("Cannot load image");
        saveCover(root + "/covers/" + id + ".png", image);
        refresh();
    } catch (const std::exception &e) {
        emit message(e.what());
    }
}
void Library::remove(QStringList ids) {
    QStringList files;
    transact([&] {
        for (auto &id : ids)
            if (!lookup(id).isEmpty()) {
                files << path(id) << root + "/covers/" + id + ".png";
                query("DELETE FROM books WHERE id=?", {id});
            }
    });
    for (auto &id : ids)
        if (!lookup(id).isEmpty())
            return;
    for (auto &file : files)
        if (QFile::exists(file) && !QFile::remove(file))
            emit message("Could not remove " + file);
}
