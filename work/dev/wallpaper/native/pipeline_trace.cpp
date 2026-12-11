#include "trace.h"
#include "pipeline.h"
#include "color_selection.h"
#include <QBuffer>
#include <QColorSpace>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QSaveFile>
#include <QTemporaryDir>
#include <cmath>
#include <numeric>
namespace monet::wallpaper {
namespace {
[[noreturn]] void fail(const QString& s){throw std::runtime_error(s.toStdString());}
QString hex(std::uint32_t c){return QString("#%1").arg(c,8,16,QChar('0'));}
int year(engine::Spec s){return s==engine::Spec::v2021?2021:s==engine::Spec::v2025?2025:2026;}
QByteArray json(const QJsonObject& j){return QJsonDocument(j).toJson(QJsonDocument::Indented);}
}
const QStringList& variants(){static const QStringList names={"monochrome","neutral","tonal_spot","vibrant","expressive","fidelity","content","rainbow","fruit_salad","cmf"};return names;}
QByteArray snapshot(const QString& path){
    QFileInfo before(path);
    if(!before.isFile() || before.size()<=0 || before.size()>64LL*1024*1024)fail("image must be a readable regular file of 1..64 MiB: "+path);
    QFile f(path);if(!f.open(QIODevice::ReadOnly))fail(f.errorString());
    auto bytes=f.read(64LL*1024*1024+1);
    QFileInfo after(path);
    if(f.error()!=QFile::NoError || bytes.size()!=before.size() || after.size()!=before.size() || after.lastModified()!=before.lastModified())fail("image changed or incomplete during read");
    return bytes;
}
Result process(const QString& path,const Options& o) try {
    if(!std::isfinite(o.contrast)||o.contrast < -1 || o.contrast>1)fail("contrast must be finite in [-1,1]");
    if(o.spec!=engine::Spec::v2021 && o.spec!=engine::Spec::v2025)fail("spec must be 2021 or 2025");
    const auto v=static_cast<int>(o.variant);if(v<0||v>=variants().size())fail("invalid variant");
    if(o.variant==engine::Variant::content || o.variant==engine::Variant::cmf)fail("Content/CMF unavailable in existing Monet Engine");
    auto bytes=snapshot(path);QBuffer buffer(&bytes);buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);reader.setAutoTransform(true);
    auto format=reader.format().toLower();
    if(format!="png" && format!="jpeg" && format!="jpg")fail("unsupported format: PNG and JPEG only");
    // Reject partial containers even when a permissive decoder could return pixels.
    if(format=="jpeg" || format=="jpg"){
        if(!bytes.endsWith(QByteArray::fromHex("ffd9")))fail("incomplete JPEG: missing final EOI");
    }else{
        qsizetype offset=8;bool ended=false;
        while(offset+12<=bytes.size()){
            auto b=reinterpret_cast<const unsigned char*>(bytes.constData()+offset);
            quint64 length=(quint64(b[0])<<24)|(quint64(b[1])<<16)|(quint64(b[2])<<8)|b[3];
            if(length>quint64(bytes.size()-offset-12))fail("incomplete PNG chunk");
            auto type=bytes.mid(offset+4,4);if(type=="acTL")fail("animated PNG unsupported");
            offset+=qsizetype(length)+12;
            if(type=="IEND"){if(length!=0 || offset!=bytes.size())fail("invalid PNG end");ended=true;break;}
        }
        if(!ended)fail("incomplete PNG: missing IEND");
    }
    auto size=reader.size();
    auto valid=[](QSize s){return s.width()>0 && s.height()>0 && s.width()<=16384 && s.height()<=16384 && qint64(s.width())*s.height()<=32000000;};
    if(!valid(size))fail("dimensions exceed 16384 per edge or 32000000 pixels, or invalid header");
    if(reader.supportsAnimation() || reader.imageCount()>1)fail("animated/multiple images unsupported");
    auto image=reader.read();if(image.isNull())fail("decode failed: "+reader.errorString());
    if(!valid(image.size()))fail("decoded image dimensions exceed limits");
    bool profile=image.colorSpace().isValid();
    if(profile){image=image.convertedToColorSpace(QColorSpace::SRgb);if(image.isNull())fail("ICC conversion failed");}
    image=image.convertToFormat(QImage::Format_ARGB32);
    if(image.isNull())fail("ARGB32 conversion failed");
    // Select exactly the same pixel centers as prepare_raster's first pass,
    // without allocating an ARGB vector proportional to the decoded image.
    const RasterSize original{image.width(),image.height()};
    const auto first=wallpaper_size(original);
    std::vector<Argb> pixels;pixels.reserve(std::size_t(first.width)*first.height);
    for(int y=0;y<first.height;++y){
        const auto sy=std::min<qint64>(original.height-1,((2LL*y+1)*original.height)/(2LL*first.height));
        auto row=reinterpret_cast<const QRgb*>(image.constScanLine(int(sy)));
        for(int x=0;x<first.width;++x){
            const auto sx=std::min<qint64>(original.width-1,((2LL*x+1)*original.width)/(2LL*first.width));
            auto p=row[sx];auto a=qAlpha(p);
            auto composite=[a](int c){return (c*a+255*(255-a)+127)/255;};
            pixels.emplace_back(qRgba(composite(qRed(p)),composite(qGreen(p)),composite(qBlue(p)),255));}}
    Raster sampled(first.width,first.height,std::move(pixels));
    const auto second=palette_size(first);
    if(second!=first)sampled=sample_nearest(sampled,second);
    PreparedRaster prepared{std::move(sampled),first,int(std::max<qint64>(5,std::min<qint64>(128,qint64(original.width)*original.height/16)))};
    r77::capture(prepared); // lab observation only; no modification of raster
    auto quantized=CelebiQuantizer::quantize(prepared.raster.pixels(),prepared.maximum_colors);
    PendingWallpaperColors pending(quantized);
    const auto digest=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex();
    auto colors=MainColors::resolve(pending,ColorHints(4),{path.toStdString(),"host_pixel_center_nearest","r1",{{"sha256",digest.toStdString()},{"alpha","white_srgb_composite"}}},PopulationOrder::android_bitmap_put);
    auto seeds=SeedSelector::for_style(colors,o.variant==engine::Variant::content?SeedStyle::content:SeedStyle::ordinary);
    if(seeds.colors.empty())fail("SeedSelector produced no seed");
    // Ruby WSMeans may stop before recomputing populations; Map.put may also
    // replace colliding swatches. The resulting mass need not equal the raster.
    if(colors.total_population()>prepared.raster.pixels().size())fail("population exceeds sampled pixels");
    engine::Config cfg{seeds.colors.front().value(),o.variant,false,o.contrast,o.spec,engine::Catalog::ruby};
    Result result;QJsonArray populations,main,selections;
    for(const auto& p:colors.all_colors())populations.append(QJsonObject{{"argb",hex(p.color.value())},{"population",qint64(p.population)}});
    for(auto c:colors.main_colors())main.append(hex(c.value()));
    for(auto c:seeds.colors)selections.append(hex(c.value()));
    QJsonObject semantic;int effective=0;
    for(bool dark:{false,true}){cfg.dark=dark;auto source=kde::acquire(cfg);auto doc=kde::map(source);auto serialized=QByteArray::fromStdString(kde::serialize(doc));
        if(dark)result.dark=serialized;else result.light=serialized;
        QJsonObject roles;for(auto role:source.main.roles())if(role.status==engine::RoleStatus::supported)roles[QString::fromUtf8(role.name.data(),qsizetype(role.name.size()))]=hex(source.main.color(role.name).argb);
        semantic[dark?"dark":"light"]=roles;effective=year(doc.effective_spec);}
    result.metadata={{"module","monet-dynamic-wallpaper-r1"},{"source",QFileInfo(path).absoluteFilePath()},{"source_sha256",QString::fromLatin1(digest)},
        {"format",QString::fromLatin1(format)},{"width",image.width()},{"height",image.height()},{"profile",profile?"converted_to_srgb":"assumed_srgb"},
        {"alpha","composite_on_white_encoded_srgb"},{"orientation","Qt_autoTransform"},{"sampling","host_pixel_center_nearest; native Skia parity OPEN"},
        {"pixels_processed",qint64(prepared.raster.pixels().size())},{"maximum_colors",prepared.maximum_colors},{"populations",populations},{"main_colors",main},{"seed_candidates",selections},
        {"seed",hex(cfg.seed_argb)},{"seed_fallback",seeds.used_fallback},{"variant",variants()[v]},{"requested_spec",year(o.spec)},{"effective_spec",effective},{"contrast",o.contrast},
        {"semantic",semantic},{"stages",QJsonObject{{"decode","PASS"},{"raster","PASS"},{"Celebi_Wu_WSMeans","PASS"},{"MainColors","PASS"},{"SeedSelector","PASS"},{"MonetEngine","PASS"},{"KDEAdapter","PASS"}}}};
    result.identity=QString::fromLatin1(QCryptographicHash::hash(json(result.metadata)+result.light+result.dark,QCryptographicHash::Sha256).toHex());
    return result;
}
catch(const std::bad_alloc&){fail("image pipeline memory allocation failed");}
void atomicWrite(const QString& path,const QByteArray& bytes){QSaveFile f(path);f.setDirectWriteFallback(false);if(!f.open(QIODevice::WriteOnly)||f.write(bytes)!=bytes.size()||!f.commit())fail("atomic write failed: "+path);}
QJsonObject publish(const Result& r,const QString& output){
    QDir dir(QFileInfo(output).absoluteFilePath());if(!dir.mkpath("."))fail("cannot create output directory");
    QLockFile lock(dir.filePath(".writer.lock"));if(!lock.tryLock(0))fail("output directory locked by another writer");
    auto destination=dir.filePath(r.identity);auto metadata=r.metadata;
    auto stages=metadata["stages"].toObject();stages["export"]="PASS";metadata["stages"]=stages;
    metadata["generation"]=r.identity;metadata["light_path"]=destination+"/MonetKDELight.colors";metadata["dark_path"]=destination+"/MonetKDEDark.colors";
    auto hash=[](const QByteArray& b){return QString::fromLatin1(QCryptographicHash::hash(b,QCryptographicHash::Sha256).toHex());};
    QJsonObject receipt{{"version",2},{"generation",r.identity},{"complete",true},
        {"source_sha256",metadata["source_sha256"]},{"source_status",metadata.value("source_status").isUndefined()?QJsonValue("snapshot_verified"):metadata["source_status"]},
        {"generation_event",metadata["generation_event"]},{"requested_spec",metadata["requested_spec"]},
        {"effective_spec",metadata["effective_spec"]},{"variant",metadata["variant"]},{"seed",metadata["seed"]},
        {"light_file","MonetKDELight.colors"},{"dark_file","MonetKDEDark.colors"},
        {"light_sha256",hash(r.light)},{"dark_sha256",hash(r.dark)},{"metadata_sha256",hash(json(metadata))}};
    for(const auto& key:{"screen","activity","containment"})if(metadata.contains(key))receipt[key]=metadata[key];
    if(!receipt["generation_event"].isObject())receipt["generation_event"]=QJsonObject{{"origin","explicit_image"}};
    if(!QFileInfo::exists(destination)){
        QTemporaryDir staging(dir.filePath(".generation-XXXXXX"));if(!staging.isValid())fail("cannot stage output");
        atomicWrite(staging.filePath("MonetKDELight.colors"),r.light);atomicWrite(staging.filePath("MonetKDEDark.colors"),r.dark);atomicWrite(staging.filePath("metadata.json"),json(metadata));atomicWrite(staging.filePath("receipt.json"),json(receipt));
        if(!dir.rename(staging.path(),destination))fail("cannot commit generation directory");
    } else {
        for(const auto& name:{QString("MonetKDELight.colors"),QString("MonetKDEDark.colors"),QString("metadata.json"),QString("receipt.json")}){
            QFile f(destination+"/"+name);if(!f.open(QIODevice::ReadOnly)||f.readAll()!=(name=="receipt.json"?json(receipt):name=="metadata.json"?json(metadata):name.contains("Light")?r.light:r.dark))fail("existing generation corrupted");}
    }
    auto manifest=json(metadata);QFile old(dir.filePath("current.json"));if(!old.open(QIODevice::ReadOnly)||old.readAll()!=manifest)atomicWrite(dir.filePath("current.json"),manifest);
    return metadata;
}
}
