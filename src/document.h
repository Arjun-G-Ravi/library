#pragma once
#include <QImage>
#include <QVariantMap>
#include <mupdf/classes.h>

class Document {
  public:
    explicit Document(const QString &path);
    QVariantMap metadata() const;
    QImage render(int page, int width) const;
    mupdf::FzDocument doc;
    int count;
};
