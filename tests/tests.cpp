#include "document.h"
#include "library.h"
#include "reader.h"
#include <QPainter>
#include <QPdfWriter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStyleHints>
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
    QImage art(80, 120, QImage::Format_RGB32);
    art.fill(Qt::darkBlue);
    QBuffer png;
    png.open(QIODevice::WriteOnly);
    QVERIFY(art.save(&png, "PNG"));
    const QMap<QByteArray, QByteArray> files = {
        {"mimetype", "application/epub+zip"},
        {"images/art.png", png.data()},
        {"META-INF/container.xml",
         R"(<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="book.opf" media-type="application/oebps-package+xml"/></rootfiles></container>)"},
        {"book.opf",
         R"(<package version="2.0" xmlns="http://www.idpf.org/2007/opf"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Night Sky</dc:title><dc:creator>Ada Gray</dc:creator><dc:publisher>Blue Press</dc:publisher><dc:date>2020-09-01</dc:date><meta name="cover" content="art"/></metadata><manifest><item id="art" href="images/art.png" media-type="image/png"/><item id="ch" href="chapter.xhtml" media-type="application/xhtml+xml"/></manifest><spine><itemref idref="ch"/></spine></package>)"},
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
    void desktop() {
        QTemporaryDir temp;
        qputenv("XDG_CONFIG_HOME", temp.path().toUtf8());
        QQuickStyle::setStyle("Basic");
        Library db(temp.filePath("managed"));
        Reader reader(db);
        QSignalSpy report(&db, &Library::message);
        for (int i = 0; i < 22; ++i)
            makePdf(temp.filePath(QString("%1.pdf").arg(i)), QString("Forest %1").arg(i));
        makeEpub(temp.filePath("sky.epub"));
        db.importFiles({QUrl::fromLocalFile(temp.path())});
        QTRY_VERIFY_WITH_TIMEOUT(!report.isEmpty(), 15000);
        QCOMPARE(db.total(), 23);
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("catalog", &db);
        engine.rootContext()->setContextProperty("reader", &reader);
        engine.addImageProvider("pages", new Pages);
        engine.load(QUrl("qrc:/ui/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(w);
        QVERIFY(QTest::qWaitForWindowExposed(w));
        auto grid = w->findChild<QQuickItem *>("books");
        QVERIFY(grid);
        db.filter("All Books", "", "forest", "title", false);
        QTRY_COMPARE(db.rowCount(), 22);
        QTest::qWait(250);
        grid->setProperty("contentY", 120);
        QTest::mouseClick(w, Qt::LeftButton, {}, grid->mapToScene({80, 90}).toPoint());
        auto scroll = w->findChild<QQuickItem *>("readerScroll");
        QVERIFY(scroll);
        QTest::qWait(350);
        auto wheel = [&](int pixels, int angle) {
            auto pos = scroll->mapToScene({120, 120});
            QWheelEvent event(pos, w->mapToGlobal(pos), {0, pixels}, {0, angle}, Qt::NoButton,
                              Qt::NoModifier, Qt::NoScrollPhase, false);
            QGuiApplication::sendEvent(w, &event);
        };
        wheel(0, -120);
        QTRY_COMPARE_WITH_TIMEOUT(scroll->property("contentY").toInt(),
                                  48 * QGuiApplication::styleHints()->wheelScrollLines(), 500);
        scroll->setProperty("contentY", 0);
        wheel(-35, 0);
        QCOMPARE(scroll->property("contentY").toInt(), 70);
        scroll->setProperty("contentY", 0);
        auto point = [&](int x) {
            return scroll
                ->mapToScene({24 + x * (scroll->width() - 48) / 595,
                              16 + 117 * (scroll->width() - 48) / 595})
                .toPoint();
        };
        QTest::mousePress(w, Qt::LeftButton, {}, point(45));
        QTest::mouseMove(w, point(310), 50);
        QTest::mouseRelease(w, Qt::LeftButton, {}, point(310));
        QTest::keyClick(w, Qt::Key_H, Qt::ControlModifier);
        QTRY_COMPARE(reader.highlights().size(), 1);
        QVERIFY(reader.highlights().first().toMap()["quote"].toString().contains("quiet passage"));
        QTest::keyClick(w, Qt::Key_B, Qt::ControlModifier);
        QTRY_COMPARE(reader.bookmarks().size(), 1);
        QTest::keyClick(w, Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(grid->isVisible());
        QTRY_COMPARE(grid->property("contentY").toInt(), 120);
        QTest::keyClick(w, Qt::Key_F, Qt::ControlModifier);
        for (auto key : {Qt::Key_S, Qt::Key_K, Qt::Key_Y})
            QTest::keyClick(w, key);
        QTRY_COMPARE(db.rowCount(), 1);
        QTest::mouseClick(w, Qt::LeftButton, {}, grid->mapToScene({80, 100}).toPoint());
        QTRY_VERIFY(!grid->isVisible());
        QTest::qWait(250);
        QTest::keyClick(w, Qt::Key_Right);
        QTest::keyClick(w, Qt::Key_B, Qt::ControlModifier);
        QTRY_COMPARE(reader.bookmarks().size(), 1);
        QCOMPARE(reader.bookmarks().first().toMap()["page"].toInt(), 1);
        QTest::keyClick(w, Qt::Key_L, Qt::ControlModifier);
        QTRY_VERIFY(grid->isVisible());
    }
    void diagnostics() {
        DocumentMessages capture;
        void *data = nullptr;
        auto callback = mupdf::ll_fz_warning_callback(&data);
        callback(data, "invalid font");
        callback(data, "invalid font");
        QCOMPARE(capture.messages, QStringList{"invalid font"});
    }
    void reading() {
        QTemporaryDir temp;
        QString pdf = temp.filePath("book.pdf"), root = temp.filePath("managed");
        makePdf(pdf);
        QString id;
        {
            Library db(root);
            QSignalSpy report(&db, &Library::message);
            db.importFiles({QUrl::fromLocalFile(pdf)});
            QTRY_VERIFY(!report.isEmpty());
            id = db.data(db.index(0), Qt::UserRole).toMap()["id"].toString();
            Reader reader(db);
            auto info = reader.open(id, {});
            QCOMPARE(info["sizes"].toList().size(), 3);
            auto selected = reader.select(0, {45, 75}, 1, {440, 119});
            QVERIFY(selected["quote"].toString().contains("quiet passage"));
            QCOMPARE(selected["segments"].toList().size(), 2);
            reader.highlight(selected, "#ffcc00");
            reader.save(1, 0.35);
            reader.bookmark(2);
            QSignalSpy results(&reader, &Reader::results);
            reader.find("quiet");
            QTRY_VERIFY(!results.isEmpty());
            QCOMPARE(results.first().first().toList().size(), 3);
            reader.close();
        }
        Library db(root);
        db.filter("Highlights", "", "quiet", "added", true);
        QCOMPARE(db.rowCount(), 1);
        Reader reader(db);
        auto info = reader.open(id, {});
        QCOMPARE(info["page"].toInt(), 1);
        QCOMPARE(info["offset"].toDouble(), 0.35);
        QCOMPARE(reader.bookmarks().size(), 1);
        QCOMPARE(reader.highlights().size(), 1);
        int mark = reader.highlights().first().toMap()["id"].toInt();
        reader.changeHighlight(mark, "blue");
        QCOMPARE(reader.highlights().first().toMap()["color"].toString(), "blue");
        reader.changeHighlight(mark, "");
        QVERIFY(reader.highlights().isEmpty());
        reader.highlight(reader.select(0, {44, 77}, 0, {320, 77}), "yellow");
        reader.highlight(reader.select(0, {44, 115}, 0, {325, 115}), "green");
        db.refresh();
        QCOMPARE(reader.highlights().size(), 2);
        QCOMPARE(db.rowCount(), 1);
        reader.bookmark(2);
        QVERIFY(reader.bookmarks().isEmpty());
    }
    void epub() {
        QTemporaryDir temp;
        auto path = temp.filePath("book.epub");
        makeEpub(path);
        Document original(path);
        QVERIFY(original.count > 2);
        auto pos = original.position(2);
        QCOMPARE(original.restore(pos), 2);
        Document larger(path, {{"fontSize", 27}, {"theme", 2}});
        QVERIFY(larger.count > original.count);
        int page = larger.restore(pos);
        QVERIFY(page > 2);
        QVERIFY(larger.position(page)["character"].toInt() <= pos["character"].toInt());
        QVERIFY(larger.position(page + 1)["character"].toInt() > pos["character"].toInt());
        QVERIFY(larger.render(0, 420).pixelColor(0, 0).lightness() < 60);
    }
    void calibreImport() {
        QTemporaryDir temp;
        QDir source(temp.filePath("Calibre"));
        QVERIFY(source.mkpath("Writer/Book (1)"));
        QString path = source.filePath("Writer/Book (1)/Book.pdf");
        makePdf(path);
        QFile opf(source.filePath("Writer/Book (1)/metadata.opf"));
        QVERIFY(opf.open(QIODevice::WriteOnly));
        opf.write(R"(<package xmlns:dc="urn:dc"><metadata>
          <dc:title>Calibre title</dc:title><dc:creator>Author</dc:creator><dc:subject>Nature</dc:subject>
          <dc:subject>Forests</dc:subject><meta name="calibre:rating" content="8"/>
          </metadata></package>)");
        opf.close();
        Library db(temp.filePath("managed"));
        QSignalSpy report(&db, &Library::message);
        db.importFiles({QUrl::fromLocalFile(source.path())});
        QTRY_COMPARE(report.size(), 1);
        QCOMPARE(db.total(), 1);
        auto book = db.data(db.index(0), Qt::UserRole).toMap();
        QCOMPARE(book["title"].toString(), "Calibre title");
        QCOMPARE(book["author"].toString(), "Author");
        QCOMPARE(book["category"].toString(), "Nature");
        QCOMPARE(book["calibre"].toMap()["rating"].toString(), "8");
        QCOMPARE(db.tags(), QStringList({"Forests", "Nature"}));
        QString id = book["id"].toString();
        db.edit({id}, {{"title", "My local title"},
                       {"category", "Botany"},
                       {"addTags", QStringList{"Mine"}}});
        {
            auto c = QSqlDatabase::addDatabase("QSQLITE", "calibreFixture");
            c.setDatabaseName(source.filePath("metadata.db"));
            QVERIFY(c.open());
            QSqlQuery q(c);
            QVERIFY(q.exec("CREATE TABLE books AS SELECT 1 id,'New title' title,'2023-01-01' "
                           "pubdate,'Writer/Book (1)' path"));
            QVERIFY(q.exec("CREATE TABLE data AS SELECT 1 book,'Book' name,'PDF' format"));
            QVERIFY(q.exec("CREATE TABLE tags AS SELECT 1 id,'Science' name"));
            QVERIFY(q.exec("CREATE TABLE books_tags_link AS SELECT 1 id,1 book,1 tag"));
        }
        QSqlDatabase::removeDatabase("calibreFixture");
        db.importFiles({QUrl::fromLocalFile(path)});
        QTRY_COMPARE(report.size(), 2);
        QCOMPARE(db.total(), 1);
        QCOMPARE(db.lookup(id)["category"].toString(), "Botany");
        QCOMPARE(db.lookup(id)["title"].toString(), "My local title");
        QCOMPARE(db.tags(), QStringList({"Forests", "Mine", "Nature", "Science"}));
    }
    void categories() {
        QTemporaryDir temp;
        Library db(temp.path());
        for (int i = 1; i <= 5; ++i)
            db.query("INSERT INTO books(id,title) VALUES(?,?)",
                     {QString::number(i), QString::number(6 - i)});
        db.edit({"1", "2", "3"}, {{"category", "History"}});
        db.edit({"4"}, {{"category", "Art"}});
        auto rows = db.shelfRows(2);
        QCOMPARE(rows.size(), 4);
        QCOMPARE(rows[0].toMap()["heading"].toString(), "Art");
        QCOMPARE(rows[1].toMap()["heading"].toString(), "History");
        QCOMPARE(rows[1].toMap()["count"].toInt(), 3);
        QCOMPARE(rows[1].toMap()["items"].toList().first().toMap()["title"].toString(), "3");
        QVERIFY(rows[2].toMap()["heading"].toString().isEmpty());
        QCOMPARE(rows[3].toMap()["heading"].toString(), "Uncategorized");
        db.filter("All Books", "", "history", "category", false);
        QCOMPARE(db.rowCount(), 3);
        db.filter("All Books", "", "", "title", false);
        QVERIFY(db.shelfRows(1).first().toMap()["heading"].toString().isEmpty());
    }
    void folderImport() {
        QTemporaryDir temp;
        QDir source(temp.filePath("My Books"));
        QVERIFY(source.mkpath("fiction/novels"));
        makePdf(source.filePath("one.pdf"), "First");
        makePdf(source.filePath("fiction/two.PDF"), "Second");
        makeEpub(source.filePath("fiction/novels/three.ePub"));
        QVERIFY(QFile::copy(source.filePath("one.pdf"), source.filePath("fiction/copy.pdf")));
        QFile notes(source.filePath("fiction/notes.txt"));
        QVERIFY(notes.open(QIODevice::WriteOnly));
        notes.close();

        Library db(temp.filePath("managed"));
        QSignalSpy report(&db, &Library::message);
        db.importFiles({QUrl::fromLocalFile(source.path())});
        QTRY_VERIFY(!report.isEmpty());
        QCOMPARE(report.first().first().toString(), "Added 3 · 1 duplicates · 0 failed");
        QCOMPARE(db.total(), 3);
        db.filter("All Books", "", "epub", "title", false);
        QCOMPARE(db.rowCount(), 1);
        QVERIFY(source.exists("fiction/novels/three.ePub"));
    }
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
            QVERIFY(db.property("importReport").toString().contains("broken.pdf"));
            QVERIFY(db.property("importReport").toString().contains("1 failed"));
            QCOMPARE(db.total(), 2);
            QCOMPARE(QDir(root + "/books").entryList(QDir::Files).size(), 2);
            db.filter("All Books", "", "Blue Press", "added", false);
            QCOMPARE(db.rowCount(), 1);
            auto sky = db.data(db.index(0), Qt::UserRole).toMap();
            QCOMPARE(sky["year"].toString(), "2020");
            QVERIFY(!sky["cover"].toString().isEmpty());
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
