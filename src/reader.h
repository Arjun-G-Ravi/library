#pragma once
#include "library.h"
#include <QFutureWatcher>
#include <QQuickImageProvider>
#include <memory>

class Document;

class Pages : public QQuickImageProvider {
  public:
    Pages();
    ~Pages() override;
    QImage requestImage(const QString &id, QSize *size, const QSize &requested) override;

  private:
    QString key, title;
    std::unique_ptr<Document> document;
};

class Reader : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList highlights READ highlights NOTIFY marksChanged)
    Q_PROPERTY(QVariantList bookmarks READ bookmarks NOTIFY marksChanged)
  public:
    explicit Reader(Library &db);
    ~Reader() override;
    Q_INVOKABLE QVariantMap open(QString id, QVariantMap style);
    Q_INVOKABLE void close();
    Q_INVOKABLE QVariantMap select(int first, QPointF a, int last, QPointF b);
    Q_INVOKABLE void highlight(QVariantMap selection, QString color);
    Q_INVOKABLE void changeHighlight(int id, QString color);
    Q_INVOKABLE void save(int page, double offset);
    Q_INVOKABLE void bookmark(int page);
    Q_INVOKABLE void find(QString text);
    Q_INVOKABLE void copy(QString text);
    QVariantList highlights() const { return marks; }
    QVariantList bookmarks() const { return pins; }
  signals:
    void marksChanged();
    void results(QVariantList hits);
    void error(QString text);

  private:
    Library &db;
    QString id;
    QVariantMap options;
    QVariantList marks, pins;
    std::unique_ptr<Document> document;
    std::shared_ptr<std::atomic_bool> canceled;
    void loadMarks();
    void run(std::function<void()> work);
};
