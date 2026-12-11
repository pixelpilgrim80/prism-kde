#pragma once
#include "raster.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QCryptographicHash>
namespace r77 {
inline QJsonObject captured;
inline void capture(const monet::PreparedRaster& prepared){
 QJsonArray pixels;QByteArray raw;raw.reserve(int(prepared.raster.pixels().size()*4));
 for(auto c:prepared.raster.pixels()){
  auto v=c.value();pixels.append(QString("#%1").arg(v,8,16,QChar('0')));
  for(int shift:{24,16,8,0})raw.append(char((v>>shift)&255));
 }
 auto size=prepared.raster.size();captured={{"stage","R7.1 PreparedRaster, immediately before Celebi"},{"width",size.width},{"height",size.height},{"count",qint64(prepared.raster.pixels().size())},{"maximum_colors",prepared.maximum_colors},{"pixel_encoding","opaque ARGB32 sRGB; row-major; SHA256 over big-endian u32 words"},{"sha256",QString::fromLatin1(QCryptographicHash::hash(raw,QCryptographicHash::Sha256).toHex())},{"pixels",pixels}};
}
}
