#pragma once
#include <QAbstractListModel>
#include <QFuture>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QUrl>

class Library : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QStringList collections READ collections NOTIFY changed)
    Q_PROPERTY(QStringList tags READ tags NOTIFY changed)
    Q_PROPERTY(QStringList authors READ authors NOTIFY changed)
    Q_PROPERTY(QStringList categories READ categories NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int count READ rowCount NOTIFY changed)
    Q_PROPERTY(bool importing MEMBER busy NOTIFY busyChanged)
    Q_PROPERTY(QString importReport MEMBER report NOTIFY busyChanged)
  public:
    explicit Library(const QString &root, QObject *parent = nullptr);
    ~Library() override;
    int rowCount(const QModelIndex &parent = {}) const override {
        return parent.isValid() ? 0 : visible.size();
    }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Qt::UserRole, "book"}}; }
    QStringList collections() const { return shelves; }
    QStringList tags() const { return keywords; }
    QStringList authors() const { return writers; }
    QStringList categories() const { return categoryNames; }
    Q_INVOKABLE QVariantList shelfRows(int columns) const;
    int total() const { return books.size(); }
    Q_INVOKABLE void importFiles(const QList<QUrl> &urls);
    Q_INVOKABLE void filter(QString section, QString group, QString search, QString sort,
                            bool descending);
    Q_INVOKABLE QVariantMap lookup(QString id) const;
    Q_INVOKABLE void edit(QStringList ids, QVariantMap changes);
    Q_INVOKABLE void renameCollection(QString from, QString to);
    Q_INVOKABLE void remove(QStringList ids);
    Q_INVOKABLE void replaceCover(QString id, QUrl url);
    QString path(QString id) const;
    QSqlQuery query(QString sql, QVariantList values = {}) const;
    void refresh();
  signals:
    void changed();
    void busyChanged();
    void message(QString text);

  private:
    void applyFilter();
    void commitImport(const QString &file, QString hash, QString format, QVariantMap meta,
                      QImage cover);
    void transact(const std::function<void()> &work);
    QString root;
    QSqlDatabase db;
    QList<QVariantMap> books, visible, quotes;
    QStringList shelves, keywords, writers, categoryNames;
    QString section = "All Books", group, search, sort = "category";
    bool descending = false, busy = false;
    QFuture<void> importJob;
    int added = 0, duplicates = 0;
    QSet<QString> matched, imported;
    QStringList failures, warnings;
    QString report;
};
