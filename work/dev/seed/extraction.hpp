// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace prism::seed {
struct Extraction {
    QImage preview;
    QString source;
    QString sha256;
    QJsonArray candidates;
    bool used_fallback;
    bool zero_population_branch;
    int separation_degrees;
};

Extraction extract(const QString& path, bool with_preview = true);
QJsonObject result_json(const Extraction& extraction, int index);
void save_json(const Extraction& extraction, int index, const QString& path);
}
