#include "plasma.h"
#include <Plasma/Theme>
#include <KPackage/PackageLoader>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QStandardPaths>
#include <QFileInfo>
#include <QDir>
#include <QPalette>
#include <QImageReader>
#include <cmath>
#include <limits>
namespace monet::wallpaper {
// Reconstructs the 6.8.2 default selection. Never attests MediaProxy's live state.
QJsonObject resolveDefault(const QSize& target, const QString& packagePath, const QString& fragment, int paletteDark) {
    KSharedConfig::openConfig("kdeglobals")->reparseConfiguration();
    KSharedConfig::openConfig("plasmarc")->reparseConfiguration();
    Plasma::Theme theme;
    auto loader=KPackage::PackageLoader::self();
    auto package=loader->loadPackage(QStringLiteral("Wallpaper/Images"));
    QJsonObject out{{"plasma_theme",theme.themeName()},{"default_wallpaper",theme.defaultWallpaperTheme()},
        {"source_status","AMBIGUOUS"},{"resolution_status","ambiguous"},{"runtime_verified",false},{"automatic_generation",false},
        {"information_origin","Plasma::Theme; KPackage; Plasma 6.8.2 selection reconstruction"},
        {"dynamic_mode_semantics","SingleImage uses URL fragment, not DynamicMode"}};
    auto locate=[&](const QString& name){return QStandardPaths::locate(QStandardPaths::GenericDataLocation,"wallpapers/"+name,QStandardPaths::LocateDirectory);};
    QString origin="explicit_package";
    if(!packagePath.isEmpty())package.setPath(packagePath);
    else {
        auto lnf=loader->loadPackage(QStringLiteral("Plasma/LookAndFeel"));
        KConfigGroup kde(KSharedConfig::openConfig("kdeglobals"),"KDE");
        auto name=kde.readEntry("LookAndFeelPackage",QString());if(!name.isEmpty())lnf.setPath(name);
        auto defaults=lnf.filePath("defaults");QString image;
        if(!defaults.isEmpty())image=KConfigGroup(KSharedConfig::openConfig(defaults),"Wallpaper").readEntry("Image",QString());
        out["look_and_feel"]=lnf.path();out["look_and_feel_wallpaper"]=image;
        if(!image.isEmpty()){auto path=locate(image);if(!path.isEmpty())package.setPath(path);}
        origin="look_and_feel_defaults";
        if(!package.isValid()){auto path=locate(theme.defaultWallpaperTheme());if(!path.isEmpty())package.setPath(path);origin="plasma_theme_default";}
        if(!package.isValid()){auto path=locate("Next");if(!path.isEmpty())package.setPath(path);origin="Next_fallback";}
    }
    out["package_origin"]=origin;out["resolved_package"]=package.path();
    if(!package.isValid()){out["resolution_status"]="missing";out["reason"]="no valid wallpaper package";return out;}
    QJsonArray candidates;
    QString light,dark;
    for(const auto& folder:{QByteArray("images"),QByteArray("images_dark")}) {
        double best=std::numeric_limits<double>::max();QString selected;
        for(const auto& entry:package.entryList(folder)) {
            auto base=QFileInfo(entry).baseName();int x=base.indexOf('x');
            QSize size(x<0?0:base.left(x).toInt(),x<0?0:base.mid(x+1).toInt());
            auto path=QDir::cleanPath(package.filePath(folder,entry));
            QJsonObject c{{"asset",path},{"variant",folder=="images"?"light":"dark"},{"width",size.width()},{"height",size.height()}};
            if(!size.isEmpty()&&!target.isEmpty()) {
                double delta=size.width()-target.width();if(delta<0)delta*=-2;
                double score=std::abs(double(size.width())/size.height()-double(target.width())/target.height())*25000+delta;
                c["distance"]=score;if(selected.isEmpty()||score<best){best=score;selected=path;}
            }
            candidates.append(c);
        }
        if(folder=="images")light=selected;else dark=selected;
    }
    out["candidates"]=candidates;out["target_width"]=target.width();out["target_height"]=target.height();
    auto palette=theme.palette();bool known=paletteDark>=0||palette!=QPalette();bool isDark=paletteDark>=0?paletteDark!=0:qGray(palette.window().color().rgb())<192;
    out["palette_origin"]="Plasma::Theme::palette, qGray(window)<192; application fallback untrusted";
    bool forced=fragment.contains("dark")||fragment.contains("light");
    if(fragment=="day-night"){out["reason"]="day/night live schedule state unavailable";return out;}
    if(target.isEmpty()){out["reason"]="physical MediaProxy target size unavailable; candidates retained";return out;}
    if(!known&&!forced&&!dark.isEmpty()){out["reason"]="application palette fallback cannot establish Plasma runtime variant";return out;}
    bool useDark=fragment.contains("dark")||(isDark&&!fragment.contains("light"));
    auto asset=useDark&&!dark.isEmpty()?dark:light;
    out["variant"]=useDark&&!dark.isEmpty()?"dark":"light";out["selected_asset"]=asset;
    if(asset.isEmpty()||!QImageReader(asset).canRead()){out["resolution_status"]="missing";out["reason"]="selected source missing or invalid";return out;}
    out["source_status"]="CONFIGURED_CANDIDATE";out["resolution_status"]="resolved_default_candidate";
    out["reason"]="configuration-derived candidate; MediaProxy source/initialization and runtime target not certified";
    return out;
}
}
