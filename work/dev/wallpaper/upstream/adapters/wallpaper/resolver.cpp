#include "resolver.h"
#include <KPackage/PackageLoader>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <cmath>
#include <limits>
namespace monet::wallpaper {
namespace {
bool contained(const QString& root, const QString& path) {
    const auto canonical=QFileInfo(path).canonicalFilePath();
    return !canonical.isEmpty() && canonical.startsWith(root+"/");
}
}
QJsonObject resolvePackage(const QString& configuredUri,const QSize& target,int dynamicMode,int paletteDark) {
    QJsonObject out{{"configured_image",configuredUri},{"original_uri",configuredUri},
        {"dynamic_mode",dynamicMode},{"source_status","UNSUPPORTED"},{"observability","unsupported"},
        {"resolution_status","unsupported"},{"runtime_verified",false},{"automatic_generation",false},
        {"information_origin","KPackage Wallpaper/Images; plasma-workspace v6.8.2 PackageFinder/MediaProxy; caller physical target and palette evidence"},
        {"rendering_limits","No live MediaProxy target, image readiness, StackView opacity or DayNightSnapshot observed; candidate files only"},
        {"target_width",target.width()},{"target_height",target.height()},
        {"palette_dark_evidence",paletteDark}};
    auto reject=[&](const QString& reason){out["reason"]=reason;return out;};
    const QUrl url(configuredUri,QUrl::TolerantMode);
    if(url.toLocalFile().contains(QChar(0)) || !url.isValid() || !url.isLocalFile() || !url.host().isEmpty() || url.hasQuery())return reject("requires an absolute local file URI without authority or query");
    const auto fragment=url.fragment();
    out["fragment"]=fragment;
    if(!fragment.isEmpty() && fragment!="light" && fragment!="dark" && fragment!="day-night")return reject("unsupported fragment");
    const QFileInfo rootInfo(url.toLocalFile());
    if(!rootInfo.isAbsolute() || !rootInfo.isDir() || !rootInfo.isReadable())return reject("package directory missing or unreadable");
    const auto root=rootInfo.canonicalFilePath();out["resolved_package"]=root;out["image"]=url.toLocalFile();
    const auto metadataPath=root+"/metadata.json";
    if(!QFileInfo(metadataPath).isFile() || !contained(root,metadataPath))return reject("metadata symlink escapes package or is missing");
    QFile metadata(metadataPath);
    if(!metadata.open(QIODevice::ReadOnly) || metadata.size()>1024*1024)return reject("metadata unreadable or exceeds 1 MiB");
    QJsonParseError error;auto doc=QJsonDocument::fromJson(metadata.read(1024*1024+1),&error);
    if(error.error!=QJsonParseError::NoError || !doc.isObject())return reject("malformed metadata.json");
    const auto plugin=doc.object()["KPlugin"].toObject();
    if(plugin["Id"].toString().isEmpty() || plugin["Name"].toString().isEmpty())return reject("metadata requires KPlugin.Id and KPlugin.Name");
    out["package_id"]=plugin["Id"];out["package_name"]=plugin["Name"];
    auto package=KPackage::PackageLoader::self()->loadPackage(QStringLiteral("Wallpaper/Images"));
    package.setPath(root);
    if(!package.isValid() || !package.metadata().isValid())return reject("invalid Wallpaper/Images package");
    out["requested_variant"]=fragment=="day-night"?"day-night":fragment.isEmpty()?"automatic":fragment;
    if(target.isEmpty() || target.width()>16384 || target.height()>16384)return reject("physical target absent or outside supported bounds; logical geometry is insufficient");
    QString light,dark;QJsonArray candidates;
    // Exactly the two KPackage directories; no recursive enumeration. Score/order
    // mirror v6.8.2 findPreferredImageInPackage, including first-on-tie.
    for(const auto& folder:{QByteArray("images"),QByteArray("images_dark")}) {
        const auto directory=package.filePath(folder);
        if(directory.isEmpty())continue;
        if(!contained(root,directory))return reject("image directory escapes package");
        double best=std::numeric_limits<double>::max();QString selected;
        const auto entries=package.entryList(folder);
        if(entries.size()>4096)return reject("too many package entries");
        for(const auto& entry:entries) {
            const auto base=QFileInfo(entry).baseName();const int x=base.indexOf('x');
            const QSize size(x<0?0:base.left(x).toInt(),x<0?0:base.mid(x+1).toInt());
            if(size.isEmpty())continue;
            const auto asset=package.filePath(folder,entry);
            if(!contained(root,asset))return reject("image symlink escapes package or image missing");
            double delta=double(size.width())-target.width();if(delta<0)delta=-delta*2;
            const double score=std::abs(double(size.width())/size.height()-double(target.width())/target.height())*25000+delta;
            candidates.append(QJsonObject{{"asset",asset},{"variant",folder=="images"?"light":"dark"},
                {"filename_width",size.width()},{"filename_height",size.height()},{"distance",score}});
            if(selected.isEmpty() || score<best){selected=asset;best=score;}
        }
        if(folder=="images")light=selected;else dark=selected;
    }
    out["candidates"]=candidates;
    auto inspect=[&](const QString& asset)->QJsonObject {
        QFileInfo info(asset);
        if(!info.isFile() || !info.isReadable() || !(info.permissions() & (QFileDevice::ReadOwner|QFileDevice::ReadGroup|QFileDevice::ReadOther)) || info.size()<=0 || info.size()>64LL*1024*1024)return {};
        QImageReader reader(asset);const auto size=reader.size();const auto format=reader.format().toLower();
        if(asset.isEmpty() || !info.isFile() || !info.isReadable() || !reader.canRead() || reader.supportsAnimation() ||
           (format!="png" && format!="jpeg" && format!="jpg") || size.isEmpty() || size.width()>16384 || size.height()>16384 ||
           qint64(size.width())*size.height()>32000000)return {};
        // Decode through the unchanged R7.1 pipeline when actually processing.
        return {{"asset",asset},{"width",size.width()},{"height",size.height()},{"format",QString::fromLatin1(format)}};
    };
    if(light.isEmpty())return reject("no KDE-selectable light raster");
    const auto lightInfo=inspect(light);if(lightInfo.isEmpty())return reject("selected light raster invalid or outside R7.1 limits");
    out["asset_validation"]="static PNG/JPEG header and dimensions; full snapshot/container/decode validation required by unchanged R7.1 pipeline before generation";
    out["light_candidate"]=lightInfo;
    if(!dark.isEmpty()) {
        const auto darkInfo=inspect(dark);if(darkInfo.isEmpty())return reject("selected dark raster invalid or outside R7.1 limits");
        out["dark_candidate"]=darkInfo;
    }
    if(fragment=="day-night")return reject("DayNightSnapshot bottom/top/blendFactor and live schedule unobservable; no single resolved raster");
    if(fragment.isEmpty() && paletteDark!=0 && paletteDark!=1 && !dark.isEmpty())return reject("automatic variant requires Plasma palette evidence; Monet mode is unrelated");
    const bool useDark=fragment=="dark" || (fragment.isEmpty() && paletteDark==1);
    if(useDark && dark.isEmpty())return reject("requested dark variant missing; KDE light fallback deliberately not silently substituted");
    const auto selected=useDark?dark:light;const auto info=useDark?out["dark_candidate"].toObject():lightInfo;
    out["selected_asset"]=selected;out["resolved_variant"]=useDark?"dark":"light";
    out["original_width"]=info["width"];out["original_height"]=info["height"];
    out["resolution_status"]="resolved_package_candidate";out["file_selection_verified"]=true;
    out["reason"]="KDE file selection reconstructed; live rendering is unobserved and automatic publication remains disabled";
    return out;
}
}
