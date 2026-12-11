// Offscreen test client: observe KDE platform theme notification in an open app.
#include <QApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPalette>
#include <QTimer>
#include <iostream>

void report(const char *event, const QPalette &palette)
{
    QJsonObject result{{"event", event}, {"window", palette.color(QPalette::Window).name()},
                       {"text", palette.color(QPalette::WindowText).name()}};
    std::cout << QJsonDocument(result).toJson(QJsonDocument::Compact).constData() << std::endl;
}
int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QObject::connect(&app, &QGuiApplication::paletteChanged, &app,
                     [](const QPalette &palette) { report("palette-changed", palette); });
    // Allow platform theme's deferred D-Bus subscription to finish before ready.
    QTimer::singleShot(150, &app, [] { report("ready", QApplication::palette()); });
    QTimer::singleShot(30000, &app, &QCoreApplication::quit);
    return app.exec();
}
