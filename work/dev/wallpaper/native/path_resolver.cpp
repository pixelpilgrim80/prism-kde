/*
 * Experimental adapter of KDE Plasma v6.8.2 PackageFinder rules.
 * SPDX-FileCopyrightText: 2007 Paolo Capriotti <p.capriotti@gmail.com>
 * SPDX-FileCopyrightText: 2022 Fushan Wen <qydwhotmail@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Standalone code, never included by Monet. See LICENSES.txt.
 */
#include "local_wallpaper_uri.h"
#ifdef PRISM_LIVE_DEFAULT
#include "plasma_default_wallpaper.h"
#endif
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QCryptographicHash>
#include <QDateTime>
#include <QUrl>
#include <KPackage/PackageLoader>
#include <KPackage/Package>
#include <KPluginMetaData>
#include <limits>
#include <cmath>
#include <iostream>
static QJsonObject asset(const QString&p){
 QFileInfo before(p);QJsonObject o{{"path",p},{"canonical_path",before.canonicalFilePath()},{"exists",!p.isEmpty()&&before.exists()},{"is_file",!p.isEmpty()&&before.isFile()},{"is_symlink",before.isSymLink()},{"validated",false}};
 if(p.isEmpty()||!before.isFile()){o["error"]="not a regular file";return o;}
 QFile f(p);if(!f.open(QIODevice::ReadOnly)){o["error"]=f.errorString();return o;}
 QCryptographicHash hash(QCryptographicHash::Sha256);bool hashed=hash.addData(&f);o["sha256"]=hashed?QString::fromLatin1(hash.result().toHex()):QString();o["size_bytes"]=double(f.size());
 QImageReader reader(p);const auto size=reader.size();o["width"]=size.width();o["height"]=size.height();QString base=before.baseName();int x=base.indexOf('x');if(x>=0){QSize named(QStringView(base).left(x).toInt(),QStringView(base).mid(x+1).toInt());if(!named.isEmpty()){o["filename_size"]=QJsonArray{named.width(),named.height()};o["filename_size_matches_header"]=named==size;}}o["format"]=QString::fromLatin1(reader.format());o["animation"]=reader.supportsAnimation();o["header_readable"]=reader.canRead();reader.setAutoTransform(true);auto image=reader.read();o["decode_ok"]=!image.isNull();o["decoded_width"]=image.width();o["decoded_height"]=image.height();if(image.isNull())o["error"]=reader.errorString();
 QFileInfo after(p);bool stable=before.size()==after.size()&&before.lastModified()==after.lastModified()&&before.canonicalFilePath()==after.canonicalFilePath();o["stable_stat"]=stable;
 o["validated"]=hashed&&stable&&!image.isNull();return o;
}
static void adaptPreferred(KPackage::Package &pkg,const QSize&requested){
 // Independent transcription of v6.8.2; oracle compiles the untouched source.
 if(!pkg.isValid())return;
 QSize target=requested.isEmpty()?QSize(1920,1080):requested;
 auto select=[&](const QByteArray&folder){QString chosen;double best=std::numeric_limits<double>::max();
  for(const auto&entry:pkg.entryList(folder)){
   QString base=QFileInfo(entry).baseName();int split=base.indexOf(QLatin1Char('x'));
   QSize candidate=split<0?QSize():QSize(QStringView(base).left(split).toInt(),QStringView(base).mid(split+1).toInt());if(candidate.isEmpty())continue;
   double difference=candidate.width()-target.width();if(difference<0)difference*=-2;
   double distance=std::abs(double(candidate.width())/candidate.height()-double(target.width())/target.height())*25000+difference;
   if(chosen.isEmpty()||distance<best){chosen=entry;best=distance;}
  }return chosen;};
 QString light=select("images"),dark=select("images_dark");pkg.removeDefinition("preferred");pkg.addFileDefinition("preferred",QStringLiteral("images/%1").arg(light));
 if(!dark.isEmpty()){pkg.removeDefinition("preferredDark");pkg.addFileDefinition("preferredDark",QStringLiteral("images_dark/%1").arg(dark));}
}
static QJsonObject resolve(const QJsonObject&r){
 QString configured=r["uri"].toString();QJsonObject out{{"configured_uri",configured},{"source_status","SOURCE_UNSUPPORTED"},{"path_status","SOURCE_UNSUPPORTED"},{"displayed_status","DISPLAYED_UNKNOWN"},{"active_variant_attested",false},{"errors",QJsonArray()},{"limits",QJsonArray{"No renderer access or displayed attestation","File read/decode/hash at inspection time; not renderer texture","Public KPackage plus isolated GPL adaptation of internal v6.8.2 selection rules"}}};
 auto reject=[&](const QString&s){out["errors"]=QJsonArray{s};return out;};
 const auto local=PrismWallpaper::localSource(configured);
#ifdef PRISM_LIVE_DEFAULT
 if (r.value("plasma_default").toBool()) {
  if (!configured.isEmpty()) return reject("configured source and Plasma default are mutually exclusive");
  const auto package = DefaultWallpaper::defaultWallpaperPackage();
  if (!package.isValid() || !QFileInfo(package.path()).isAbsolute() || !QFileInfo(package.path()).isDir())
   return reject("Plasma default package unavailable");
  auto request = r;
  request.remove("plasma_default");
  request["uri"] = QUrl::fromLocalFile(package.path()).toString(QUrl::FullyEncoded);
  auto result = resolve(request);
  result["configured_uri"] = configured;
  result["source_origin"] = "plasma_default_wallpaper_package";
  return result;
 }
#endif
 if(local.path.isEmpty())return reject("not a supported local URI/path; nothing fetched");
 QUrl url=QUrl::fromLocalFile(local.path);
 if(!local.variant.isEmpty())url.setFragment(local.variant);
 out["parsed_uri"]=url.toString();out["fragment"]=local.variant;
 const auto &path=local.path;out["local_path"]=path;
 QFileInfo info(path);if(!info.exists())return reject("local source missing");
 QJsonArray supplied=r["target"].toArray();QSize target;bool targetSet=r.contains("target");
 if(targetSet){if(supplied.size()!=2||!supplied[0].isDouble()||!supplied[1].isDouble()||supplied[0].toDouble()!=supplied[0].toInt()||supplied[1].toDouble()!=supplied[1].toInt())return reject("target requires two representable integers");target=QSize(supplied[0].toInt(),supplied[1].toInt());}
 double scale=r.value("scale").toDouble(1);if(!std::isfinite(scale)||scale<=0)return reject("scale must be finite and positive");
 if(targetSet&&!target.isEmpty()){
  if(double(target.width())*scale>std::numeric_limits<int>::max()-.5||double(target.height())*scale>std::numeric_limits<int>::max()-.5)return reject("scaled QSize overflow");
  target=(QSizeF(target)*scale).toSize();
 }
 QSize effective=target.isEmpty()?QSize(1920,1080):target;out["target"]=QJsonArray{target.width(),target.height()};out["effective_target"]=QJsonArray{effective.width(),effective.height()};out["scale"]=scale;out["target_origin"]=target.isEmpty()?"KDE PackageFinder empty-size default 1920x1080; not observed screen":"caller target transformed by explicit scale; no default primary-screen guess";
 if(info.isFile()){
  if(!local.variant.isEmpty())return reject("variant fragment requires a wallpaper package");
  out["source_type"]="local-file";auto file=asset(path);out["file"]=file;
  out["preferred"]=path;out["preferredDark"]=QString();out["resolved_paths"]=QJsonArray{file["canonical_path"]};
  const auto status=file["validated"].toBool()?"SOURCE_RESOLVED":"SOURCE_UNSUPPORTED";
  out["path_status"]=status;out["source_status"]=status;out["selection_kind"]="direct-local-source";return out;
 }
 if(!info.isDir())return reject("unsupported local object");out["source_type"]="wallpaper-package";
 auto pkg=KPackage::PackageLoader::self()->loadPackage("Wallpaper/Images");pkg.setPath(path);
 out["package_path"]=pkg.path();out["package_valid"]=pkg.isValid();out["metadata_valid"]=pkg.metadata().isValid();out["package_id"]=pkg.metadata().pluginId();out["package_name"]=pkg.metadata().name();out["metadata"]=pkg.metadata().rawData();out["allow_external_paths"]=pkg.allowExternalPaths();
 QJsonObject entries;for(const auto&folder:{QByteArray("images"),QByteArray("images_dark")})entries[QString::fromLatin1(folder)]=QJsonArray::fromStringList(pkg.entryList(folder));out["entry_lists"]=entries;
 adaptPreferred(pkg,target);QString light=pkg.filePath("preferred"),dark=pkg.filePath("preferredDark");out["preferred"]=light;out["preferredDark"]=dark;out["preferred_url"]=pkg.fileUrl("preferred").toString();out["preferredDark_url"]=pkg.fileUrl("preferredDark").toString();
 const QJsonObject lightAsset=asset(light);
 const QJsonObject darkAsset=asset(dark);
 const QJsonObject &effectiveDarkAsset=dark.isEmpty()?lightAsset:darkAsset;
 const QString effectiveDark=dark.isEmpty()?light:dark;
 out["light"]=lightAsset;
 out["dark"]=darkAsset;
 out["effective_dark_path"]=effectiveDark;
 out["dark_fallback_to_light"]=dark.isEmpty()&&!light.isEmpty();
 out["effective_dark"]=effectiveDarkAsset;
 if(!pkg.isValid())return reject("KPackage Wallpaper/Images invalid");
 QString fragment=url.fragment();QString palette=r["palette"].toString();if(!palette.isEmpty()&&palette!="light"&&palette!="dark")return reject("palette context must be light or dark when provided");
 QJsonArray selected;QString kind;
 if(fragment=="day-night"){selected={light,effectiveDark};kind="day-night-endpoints";}
 else if(fragment.contains("dark")||(!fragment.contains("light")&&palette=="dark")){selected={effectiveDark};kind="dark-or-fallback";}
 else if(fragment.contains("light")||palette=="light"||effectiveDark==light){selected={light};kind="light-or-variant-independent";}
 else {selected={light,effectiveDark};kind="palette-unknown-alternatives";}
 out["selection_kind"]=kind;QJsonArray canonical;bool valid=true;for(const auto&v:selected){auto p=v.toString();const auto &f=p==light?lightAsset:effectiveDarkAsset;if(!f["validated"].toBool())valid=false;auto cp=f["canonical_path"];if(!canonical.contains(cp))canonical.append(cp);}
 out["resolved_paths"]=canonical;out["kde_selected_paths"]=selected;out["path_status"]=valid?"SOURCE_RESOLVED":"SOURCE_UNSUPPORTED";out["source_status"]=valid?(canonical.size()>1?"SOURCE_AMBIGUOUS":"SOURCE_RESOLVED"):"SOURCE_UNSUPPORTED";out["validation_scope"]="full Qt decode of selected endpoints; no color extraction";
 if(!valid)out["errors"]=QJsonArray{"KDE-selected path(s) missing, non-file, unstable or not decodable; raw paths preserved"};return out;
}
int main(int argc,char**argv){QCoreApplication app(argc,argv);QCommandLineParser p;p.addHelpOption();p.addOptions({{"uri","Configured wallpaper URI or path","uri"},{"target","Target WxH; omitted/empty uses KDE function default","size"},{"scale","Optional factor applied to positive target before QSize rounding","factor","1"},{{"mode","palette"},"Plasma palette context light|dark; URI fragment takes precedence","mode"},{"batch-json","Read a JSON array of requests from stdin"}}); 
#ifdef PRISM_LIVE_DEFAULT
 p.addOption({"plasma-default", "Resolve the implicit org.kde.image wallpaper"});
#endif
 p.process(app);
 try{QJsonDocument doc;if(p.isSet("batch-json")){QFile f;if(!f.open(stdin,QIODevice::ReadOnly))return 2;QJsonParseError err;auto in=QJsonDocument::fromJson(f.readAll(),&err);if(err.error!=QJsonParseError::NoError||!in.isArray())return 2;QJsonArray rows;for(const auto&r:in.array())rows.append(resolve(r.toObject()));doc=QJsonDocument(rows);}else{const bool plasmaDefault=p.optionNames().contains("plasma-default");
 if(!p.isSet("uri")&&!plasmaDefault)p.showHelp(2);
 if(p.isSet("uri")&&plasmaDefault)p.showHelp(2);
 QJsonObject r{{"uri",p.value("uri")},{"plasma_default",plasmaDefault}};bool ok=false;double scale=p.value("scale").toDouble(&ok);if(!ok)return 2;r["scale"]=scale;if(p.isSet("target")){auto parts=p.value("target").split('x');if(parts.size()!=2)return 2;bool a,b;int w=parts[0].toInt(&a),h=parts[1].toInt(&b);if(!a||!b)return 2;r["target"]=QJsonArray{w,h};}if(p.isSet("palette"))r["palette"]=p.value("palette");doc=QJsonDocument(resolve(r));}std::cout<<doc.toJson().constData();return 0;}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
