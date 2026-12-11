#pragma once
#include <QJsonObject>
#include <QSize>
#include <QString>
namespace monet::wallpaper {
// physicalTarget is the MediaProxy target (logical wallpaper size * DPR).
// paletteDark is evidence supplied by the caller, never Monet's scheme mode.
// The result attests file selection only, never a live Plasma frame.
QJsonObject resolvePackage(const QString& configuredUri, const QSize& physicalTarget = {},
                           int dynamicMode = -1, int paletteDark = -1);
}
