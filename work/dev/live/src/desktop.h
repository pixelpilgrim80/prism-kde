// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <functional>

namespace Desktop {
QString stateDir();
QByteArray readFile(const QString &path);
void writeFile(const QString &path, const QByteArray &data);
struct SelectionObservation {
    QString id;
    QString path;
    QString revision;
};
SelectionObservation observeSelection();
QString apply(const QString &wallpaperDigest, const QString &recipeId, const SelectionObservation &expected,
           const QString &selectionRevision, const QByteArray &light, const QByteArray &dark,
           const std::function<bool()> &stillCurrent);
QString restore();
bool recoverPending();
void checkAuthority();
}
