// SPDX-License-Identifier: GPL-3.0-or-later
#include "window.hpp"
#include "extraction.hpp"

#include <QColor>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <optional>
#include <stdexcept>

namespace prism::seed {
namespace {
class SeedWindow final : public QWidget {
public:
    SeedWindow() {
        // QFileDialog persists its last location via Qt settings. Keep it private
        // to this instance and avoid native desktop dialog integration.
        if (!dialog_state.isValid())
            throw std::runtime_error(dialog_state.errorString().toStdString());
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, dialog_state.path());
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dialog_state.path());
        setWindowTitle(QStringLiteral("PRISM Seed 5.x"));
        resize(820, 560);
        auto* layout = new QVBoxLayout(this);
        auto* toolbar = new QHBoxLayout;
        layout->addLayout(toolbar);
        auto* open = new QPushButton(QStringLiteral("Apri immagine"), this);
        open->setObjectName("openImage");
        toolbar->addWidget(open);
        toolbar->addStretch();
        save = new QPushButton(QStringLiteral("Esporta JSON"), this);
        save->setObjectName("exportSeed");
        save->setEnabled(false);
        toolbar->addWidget(save);

        auto* content = new QHBoxLayout;
        layout->addLayout(content, 1);
        preview = new QLabel(QStringLiteral("Apri un’immagine PNG o JPEG"), this);
        preview->setObjectName("imagePreview");
        preview->setAlignment(Qt::AlignCenter);
        preview->setMinimumSize(360, 280);
        preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        content->addWidget(preview, 3);

        candidates = new QListWidget(this);
        candidates->setObjectName("seedCandidates");
        candidates->setAccessibleName(QStringLiteral("Candidati seed"));
        candidates->setIconSize(QSize(32, 24));
        content->addWidget(candidates, 1);
        status = new QLabel(this);
        status->setTextFormat(Qt::PlainText);
        layout->addWidget(status);

        connect(open, &QPushButton::clicked, this, [this] { open_image(); });
        connect(save, &QPushButton::clicked, this, [this] { export_seed(); });
        connect(candidates, &QListWidget::currentRowChanged, this, [this](int row) {
            save->setEnabled(row >= 0);
        });
    }

private:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        refresh_preview();
    }

    void refresh_preview() {
        if (extraction)
            preview->setPixmap(QPixmap::fromImage(extraction->preview)
                .scaled(preview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    void open_image() {
        const auto path = QFileDialog::getOpenFileName(
            this, QStringLiteral("Apri immagine"), {}, QStringLiteral("Immagini (*.png *.jpg *.jpeg)"),
            nullptr, QFileDialog::DontUseNativeDialog);
        if (path.isEmpty()) return;
        try {
            extraction = extract(path);
            candidates->clear();
            for (const auto& value : extraction->candidates) {
                const auto entry = value.toObject();
                const auto hex = entry["hex"].toString();
                QPixmap swatch(candidates->iconSize());
                swatch.fill(QColor(hex));
                auto* item = new QListWidgetItem(QIcon(swatch),
                    QStringLiteral("%1   %2").arg(entry["position"].toInt()).arg(hex), candidates);
                QStringList details;
                if (entry.contains("population"))
                    details << QStringLiteral("Popolazione: %1").arg(entry["population"].toInteger());
                if (entry.contains("score"))
                    details << QStringLiteral("Score: %1 · Hue: %2 · Chroma: %3 · Proporzione: %4")
                        .arg(entry["score"].toDouble()).arg(entry["hue"].toDouble())
                        .arg(entry["chroma"].toDouble()).arg(entry["excited_proportion"].toDouble());
                item->setToolTip(details.join('\n'));
            }
            candidates->setCurrentRow(0);
            refresh_preview();
            status->setText(extraction->source +
                (extraction->used_fallback ? QStringLiteral(" · seed di fallback") : QString{}));
        } catch (const std::exception& error) {
            QMessageBox::warning(this, QStringLiteral("Immagine non caricata"), QString::fromUtf8(error.what()));
        }
    }

    void export_seed() {
        const auto path = QFileDialog::getSaveFileName(
            this, QStringLiteral("Esporta seed"), QStringLiteral("prism-seed.json"),
            QStringLiteral("JSON (*.json)"), nullptr, QFileDialog::DontUseNativeDialog);
        if (path.isEmpty()) return;
        try {
            save_json(*extraction, candidates->currentRow(), path);
            status->setText(QStringLiteral("Seed esportato in %1").arg(path));
        } catch (const std::exception& error) {
            QMessageBox::warning(this, QStringLiteral("Esportazione fallita"), QString::fromUtf8(error.what()));
        }
    }

    QTemporaryDir dialog_state{QStringLiteral("prism-seed-dialog-XXXXXX").prepend(QDir::tempPath() + "/")};
    std::optional<Extraction> extraction;
    QListWidget* candidates{};
    QLabel* preview{};
    QLabel* status{};
    QPushButton* save{};
};
}

QWidget* create_window() { return new SeedWindow; }
}
