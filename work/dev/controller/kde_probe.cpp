// Read-only KF6 session inspection. Application belongs to plasma-apply-colorscheme.
#include <KColorScheme>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <iostream>

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("monet-kde-session-probe"));
    if (argc != 1) return 2;
    auto config = KSharedConfig::openConfig(QStringLiteral("kdeglobals"), KConfig::FullConfig);
    KConfigGroup general(config, QStringLiteral("General"));
    KColorScheme window(QPalette::Active, KColorScheme::Window, config);
    const auto bg = window.background().color();
    const auto fg = window.foreground().color();
    const int delta = 299*(bg.red()-fg.red()) + 587*(bg.green()-fg.green()) + 114*(bg.blue()-fg.blue());
    QJsonObject sets;
    const std::pair<const char *, KColorScheme::ColorSet> names[] = {
        {"View", KColorScheme::View}, {"Window", KColorScheme::Window},
        {"Button", KColorScheme::Button}, {"Selection", KColorScheme::Selection},
        {"Tooltip", KColorScheme::Tooltip}, {"Complementary", KColorScheme::Complementary},
        {"Header", KColorScheme::Header}};
    for (auto [name, set] : names) {
        KColorScheme colors(QPalette::Active, set, config);
        sets.insert(QString::fromLatin1(name), QJsonObject{
            {"background", colors.background().color().name()},
            {"foreground", colors.foreground().color().name()}});
    }
    QJsonObject result{
        {"scheme", general.readEntry("ColorScheme", QString())},
        {"scheme_hash", general.readEntry("ColorSchemeHash", QString())},
        {"scheme_immutable", general.isEntryImmutable("ColorScheme")},
        {"accent", general.readEntry("AccentColor", QString())},
        {"mode", delta >= 10000 ? "light" : delta <= -10000 ? "dark" : "ambiguous"},
        {"data_home", QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)},
        {"sets", sets}};
    std::cout << QJsonDocument(result).toJson(QJsonDocument::Compact).constData() << std::endl;
    return 0;
}
