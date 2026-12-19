#include "window.hpp"
#include <QApplication>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <iostream>
#include <memory>

static void choose_file(QString path) {
    QTimer::singleShot(0, qApp, [path] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QFileDialog*>(widget);
            if (!dialog || !dialog->isVisible()) continue;
            dialog->selectFile(path);
            QMetaObject::invokeMethod(dialog, "accept");
            return;
        }
        std::abort();
    });
}

int main(int argc, char** argv) {
    if (argc != 3) return 1;
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    const std::unique_ptr<QWidget> window(prism::seed::create_window());
    window->show();
    app.processEvents();
    auto* open = window->findChild<QPushButton*>("openImage");
    auto* preview = window->findChild<QLabel*>("imagePreview");
    auto* candidates = window->findChild<QListWidget*>("seedCandidates");
    auto* save = window->findChild<QPushButton*>("exportSeed");
    if (!open || !preview || !candidates || !save || save->isEnabled()) return 2;
    choose_file(QString::fromLocal8Bit(argv[1]));
    open->click();
    if (preview->pixmap().isNull() || candidates->count() < 2 || !save->isEnabled()) return 3;
    candidates->setCurrentRow(1);
    const auto* item = candidates->currentItem();
    const auto hex = item->text().section(' ', -1);
    const auto swatch = item->icon().pixmap(candidates->iconSize()).toImage();
    if (swatch.isNull() || swatch.pixelColor(4,4) != QColor(hex)) return 4;
    choose_file(QString::fromLocal8Bit(argv[2]));
    save->click();
    QFile json(QString::fromLocal8Bit(argv[2]));
    if (!json.open(QIODevice::ReadOnly)) return 5;
    const auto result = QJsonDocument::fromJson(json.readAll()).object();
    const auto selected = result["selected_seed"].toObject();
    if (selected["position"].toInt() != 2 || selected["hex"].toString() != hex ||
        result["candidates"].toArray().at(1).toObject() != selected) return 6;
    std::cout << "Offscreen GUI: open, preview, swatch, selection 2 and JSON export PASS\n";
}
