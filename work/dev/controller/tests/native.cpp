#include <KColorScheme>
#include <KSharedConfig>
#include <QCoreApplication>
#include <QPalette>
#include <QColor>
#include <iostream>
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc != 3) return 2;
    for (int i = 1; i < argc; ++i) {
        auto config = KSharedConfig::openConfig(QString::fromLocal8Bit(argv[i]), KConfig::SimpleConfig);
        for (auto set : {KColorScheme::View, KColorScheme::Window, KColorScheme::Button,
                         KColorScheme::Selection, KColorScheme::Tooltip, KColorScheme::Complementary, KColorScheme::Header}) {
            for (auto state : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
                KColorScheme colors(state, set, config);
                if (!colors.background().color().isValid() || !colors.foreground().color().isValid()) return 1;
            }
        }
        KColorScheme window(QPalette::Active, KColorScheme::Window, config);
        auto bg=window.background().color(); auto fg=window.foreground().color();
        auto value=[](QColor c) { return 299*c.red()+587*c.green()+114*c.blue(); };
        if ((value(bg)>value(fg)) != (i==1)) return 1;
    }
    std::cout << "KF6 read-only palette validation PASS\n";
}
