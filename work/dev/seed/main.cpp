// SPDX-License-Identifier: GPL-3.0-or-later
#include "extraction.hpp"
#include "window.hpp"

#include <QApplication>
#include <QCommandLineParser>
#include <QJsonDocument>
#include <iostream>
#include <memory>

#ifndef PRISM_MONET_RELEASE
#define PRISM_MONET_RELEASE "5.x"
#endif

int main(int argc, char** argv) try {
    using namespace prism::seed;
    if (argc == 1) {
        QApplication app(argc, argv);
        const std::unique_ptr<QWidget> window(create_window());
        window->show();
        return app.exec();
    }

    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("PRISM Seed"));
    QCoreApplication::setApplicationVersion(QStringLiteral(PRISM_MONET_RELEASE));
    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "PRISM Seed " PRISM_MONET_RELEASE
        ": estrazione locale PNG/JPEG. Avviare senza argomenti per la GUI."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption image("image", "File immagine locale.", "file");
    const QCommandLineOption output("output", "Destinazione JSON. Se omessa, usa stdout.", "file");
    const QCommandLineOption select("select", "Posizione del seed candidata a partire da 1.", "numero", "1");
    parser.addOptions({image, output, select});
    parser.process(app);
    bool valid = false;
    const auto position = parser.value(select).toInt(&valid);
    if (!parser.isSet(image) || !valid || position < 1 || !parser.positionalArguments().isEmpty()) {
        std::cerr << "Usare --image FILE [--output FILE] [--select NUMERO].\n";
        return 2;
    }

    const auto computed = extract(parser.value(image), /*with_preview=*/false);
    if (parser.isSet(output)) save_json(computed, position - 1, parser.value(output));
    else std::cout << QJsonDocument(result_json(computed, position - 1)).toJson().toStdString();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
