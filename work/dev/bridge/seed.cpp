#include "raster.h"
#include "color_selection.h"
#include <QBuffer>
#include <QColorSpace>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <iostream>

using namespace monet;
[[noreturn]] static void fail(const QString& s){throw std::runtime_error(s.toStdString());}
QByteArray snapshot(const QString& path){
    QFileInfo before(path);
    if(!before.isFile() || before.size()<=0 || before.size()>64LL*1024*1024)fail("image must be a readable regular file of 1..64 MiB: "+path);
    QFile f(path);if(!f.open(QIODevice::ReadOnly))fail(f.errorString());
    auto bytes=f.read(64LL*1024*1024+1);
    QFileInfo after(path);
    if(f.error()!=QFile::NoError || bytes.size()!=before.size() || after.size()!=before.size() || after.lastModified()!=before.lastModified())fail("image changed or incomplete during read");
    return bytes;
}

int main(int argc,char** argv) try {
    QCoreApplication app(argc,argv);
    if(app.arguments().size()!=2) return 2;
    const auto path=app.arguments().at(1);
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
    auto quantized=CelebiQuantizer::quantize(prepared.raster.pixels(),prepared.maximum_colors);
    PendingWallpaperColors pending(quantized);
    const auto digest=QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex();
    auto colors=MainColors::resolve(pending,ColorHints(4),{path.toStdString(),"host_pixel_center_nearest","r1",{{"sha256",digest.toStdString()},{"alpha","white_srgb_composite"}}},PopulationOrder::android_bitmap_put);
    auto seeds=SeedSelector::for_style(colors,SeedStyle::ordinary);
    if(seeds.colors.empty())fail("SeedSelector produced no seed");
    // Ruby WSMeans may stop before recomputing populations; Map.put may also
    // replace colliding swatches. The resulting mass need not equal the raster.
    if(colors.total_population()>prepared.raster.pixels().size())fail("population exceeds sampled pixels");

    QJsonObject result{{"sha256",QString::fromLatin1(digest)},
       {"seed",QString("%1").arg(seeds.colors.front().value(),8,16,QChar('0'))},
       {"used_fallback",seeds.used_fallback}};
    std::cout << QJsonDocument(result).toJson().constData();
    return 0;
} catch(const std::exception& e) {std::cerr << e.what() << '\n'; return 1;}
