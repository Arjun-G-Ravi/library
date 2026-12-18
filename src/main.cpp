#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QIcon>

int main(int argc, char **argv) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("library");
    app.setApplicationDisplayName("Library");
    app.setWindowIcon(QIcon(":/packaging/library.svg"));
    QQuickStyle::setStyle("Basic");
    QQmlApplicationEngine engine;
    engine.load(QUrl("qrc:/ui/Main.qml"));
    if (engine.rootObjects().isEmpty()) return 1;
    return app.exec();
}
