#include "document.h"
#include "library.h"
#include <QPainter>
#include <QPdfWriter>
#include <QtTest>
#include <zip.h>

static void makePdf(const QString &path, QString title = "The Forest") {
    QPdfWriter pdf(path);
    pdf.setResolution(72);
    pdf.setTitle(title);
    QPainter p(&pdf);
    p.setFont(QFont("Liberation Serif", 20));
    for (int i = 0; i < 3; ++i) {
        if (i)
            pdf.newPage();
        p.drawText(40, 75, title + " " + QString::number(i + 1));
        p.drawText(40, 110, "A quiet passage about trees.");
    }
}
static void makeEpub(const QString &path) {
    auto archive = zip_open(QFile::encodeName(path), ZIP_CREATE | ZIP_TRUNCATE, nullptr);
    QVERIFY(archive);
    const QMap<QByteArray, QByteArray> files = {
        {"mimetype", "application/epub+zip"},
        {"META-INF/container.xml",
         R"(<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>)"},
        {"book.opf",
         R"(<package version="2.0" xmlns="http://www.idpf.org/2007/opf"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Night Sky</dc:title><dc:creator>Ada Gray</dc:creator></metadata><manifest><item id="ch" href="chapter.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="ch"/></spine></package>)"},
        {"chapter.xhtml",
         QByteArray("<html xmlns=\"http://www.w3.org/1999/xhtml\"><body><h1>Night Sky</h1>") +
             QByteArray("<p>Clouds gave way to the stars above.</p>").repeated(120) +
             "</body></html>"}};
    for (auto it = files.cbegin(); it != files.cend(); ++it) {
        auto source = zip_source_buffer(archive, it.value().data(), it.value().size(), 0);
        QVERIFY(zip_file_add(archive, it.key(), source, 0) >= 0);
    }
    QCOMPARE(zip_close(archive), 0);
}

class Tests : public QObject {
    Q_OBJECT
  private slots:
    void imports() {
        QTemporaryDir temp;
        QString pdf = temp.filePath("a.pdf"), root = temp.filePath("managed");
        makePdf(pdf);
        makeEpub(temp.filePath("sky.epub"));
        QFile invalid(temp.filePath("broken.pdf"));
        QVERIFY(invalid.open(QIODevice::WriteOnly));
        invalid.write("invalid");
        invalid.close();
        QString id, copy;
        {
            Library db(root);
            QSignalSpy report(&db, &Library::message);
            db.importFiles({QUrl::fromLocalFile(temp.path()), QUrl::fromLocalFile(pdf)});
            QTRY_VERIFY_WITH_TIMEOUT(!report.isEmpty(), 15000);
            qInfo() << report.first();
            QCOMPARE(db.total(), 2);
            QCOMPARE(QDir(root + "/books").entryList(QDir::Files).size(), 2);
            db.filter("All Books", "", "forest", "title", false);
            QCOMPARE(db.rowCount(), 1);
            id = db.data(db.index(0), Qt::UserRole).toMap()["id"].toString();
            copy = db.path(id);
            QVERIFY(QFile::exists(copy));
            db.renameCollection("", "Nature");
            db.edit({id}, {{"tags", QStringList{"Wild", "Art"}},
                           {"collections", QStringList{"Nature"}},
                           {"favorite", true}});
            db.renameCollection("Nature", "Science");
        }
        Library db(root);
        db.filter("collections", "Science", "wild", "added", true);
        QCOMPARE(db.rowCount(), 1);
        db.filter("Favorites", "", "", "added", true);
        QCOMPARE(db.rowCount(), 1);
        db.renameCollection("Science", "");
        QCOMPARE(db.total(), 2);
        db.remove({id});
        QVERIFY(!QFile::exists(copy));
        QVERIFY(QFile::exists(pdf));
        QCOMPARE(db.total(), 1);
    }
};
QTEST_MAIN(Tests)
#include "tests.moc"
