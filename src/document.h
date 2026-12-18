#pragma once
#include <QCache>
#include <QImage>
#include <QVariantMap>
#include <mupdf/classes.h>

class Document {
  public:
    explicit Document(const QString &path, QVariantMap style = {});
    QRectF bounds(int page) const;
    QVariantMap position(int page);
    int restore(QVariantMap position);
    bool epub;
    int theme = 0;
    QHash<int, int> lengths;
    int characters(int page);
    QVariantMap metadata() const;
    QImage render(int page, int width) const;
    mupdf::FzDocument doc;
    QCache<int, mupdf::FzStextPage> selectionPages{4};
    int count;
};
