#pragma once
#include <monet/kde_colors.h>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
namespace monet::wallpaper {
struct Options {
    engine::Variant variant=engine::Variant::tonal_spot;
    engine::Spec spec=engine::Spec::v2025;
    double contrast=0;
};
struct Result { QJsonObject metadata; QByteArray light,dark; QString identity; };
const QStringList& variants();
QByteArray snapshot(const QString& path);
Result process(const QString& path, const Options& options={});
// Immutable generation directory + atomic current.json is the transaction boundary.
QJsonObject publish(const Result&,const QString& output);
void atomicWrite(const QString&,const QByteArray&);
}
