#include "library.h"
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStandardPaths>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("library");
    app.setApplicationDisplayName("Library");
    app.setWindowIcon(QIcon(":/packaging/library.svg"));
    QQuickStyle::setStyle("Basic");
    Library library(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("catalog", &library);
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
