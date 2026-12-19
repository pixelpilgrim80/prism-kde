#pragma once

#include <QSize>
#include <QtMath>

#include <cmath>

namespace PrismObserver {

inline bool roundedLogicalDimension(int logical, int physical, qreal scale)
{
    const auto exact = physical / scale;
    return logical == qFloor(exact) || logical == qCeil(exact);
}

inline bool fractionalWaylandGeometry(const QSize &physical, const QSize &qtLogical,
                                      const QSize &kscreenLogical, qreal scale, qreal qtDpr)
{
    if (!std::isfinite(scale) || scale < 1 || !std::isfinite(qtDpr))
        return false;
    const auto outputScale = std::ceil(scale);
    if (std::abs(scale - outputScale) <= 1e-6 || std::abs(qtDpr - outputScale) > 1e-6)
        return false;
    return !physical.isEmpty() && !qtLogical.isEmpty() && !kscreenLogical.isEmpty()
        && roundedLogicalDimension(qtLogical.width(), physical.width(), scale)
        && roundedLogicalDimension(qtLogical.height(), physical.height(), scale)
        && roundedLogicalDimension(kscreenLogical.width(), physical.width(), scale)
        && roundedLogicalDimension(kscreenLogical.height(), physical.height(), scale);
}

}
