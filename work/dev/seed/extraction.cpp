#include "extraction.hpp"

#include "color_selection.h"
#include "raster.h"
#include <QBuffer>
#include <QColorSpace>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QSaveFile>
#include <algorithm>
#include <stdexcept>

namespace prism::seed {
namespace {
using namespace monet;
constexpr auto max_bytes = 64LL * 1024 * 1024;

[[noreturn]] void fail(const QString& message) {
    throw std::runtime_error(message.toStdString());
}

QByteArray snapshot(const QString& path) {
    const QFileInfo before(path);
    if (!before.isFile() || before.size() <= 0 || before.size() > max_bytes)
        fail(QStringLiteral("Serve un file immagine regolare, non vuoto, di massimo 64 MiB."));
    const auto size = before.size();
    const auto mtime = before.lastModified();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) fail(file.errorString());
    auto bytes = file.read(max_bytes + 1);
    const QFileInfo after(path);
    if (file.error() != QFileDevice::NoError || bytes.size() != size ||
        after.size() != size || after.lastModified() != mtime)
        fail(QStringLiteral("L'immagine è cambiata durante la lettura o la lettura è incompleta."));
    return bytes;
}

void check_container(const QByteArray& bytes, const QByteArray& format) {
    if (format == "jpeg" || format == "jpg") {
        if (!bytes.endsWith(QByteArray::fromHex("ffd9")))
            fail(QStringLiteral("JPEG incompleto: manca EOI."));
        return;
    }
    if (format != "png") fail(QStringLiteral("Formato non supportato: usare PNG o JPEG."));
    qsizetype offset = 8;
    while (offset + 12 <= bytes.size()) {
        const auto* b = reinterpret_cast<const unsigned char*>(bytes.constData() + offset);
        const quint64 length = (quint64(b[0]) << 24) | (quint64(b[1]) << 16) |
                               (quint64(b[2]) << 8) | b[3];
        if (length > quint64(bytes.size() - offset - 12))
            fail(QStringLiteral("Chunk PNG incompleto."));
        const auto type = bytes.mid(offset + 4, 4);
        if (type == "acTL") fail(QStringLiteral("PNG animato non supportato."));
        offset += qsizetype(length) + 12;
        if (type == "IEND") {
            if (length != 0 || offset != bytes.size()) fail(QStringLiteral("Fine PNG non valida."));
            return;
        }
    }
    fail(QStringLiteral("PNG incompleto: manca IEND."));
}

bool valid_size(QSize size) {
    return size.width() > 0 && size.height() > 0 &&
           size.width() <= 16384 && size.height() <= 16384 &&
           qint64(size.width()) * size.height() <= 32000000;
}

QImage decode(QByteArray& bytes) {
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    check_container(bytes, reader.format().toLower());
    if (!valid_size(reader.size()))
        fail(QStringLiteral("Intestazione o dimensioni non valide (16.384 per lato, 32 MP)."));
    if (reader.supportsAnimation() || reader.imageCount() > 1)
        fail(QStringLiteral("Immagini animate o multiple non supportate."));
    auto image = reader.read();
    if (image.isNull()) fail(reader.errorString());
    if (!valid_size(image.size())) fail(QStringLiteral("Dimensioni decodificate oltre i limiti."));
    if (image.colorSpace().isValid()) image = image.convertedToColorSpace(QColorSpace::SRgb);
    if (image.isNull()) fail(QStringLiteral("Conversione ICC fallita."));
    image = image.convertToFormat(QImage::Format_ARGB32);
    if (image.isNull()) fail(QStringLiteral("Conversione ARGB32 fallita."));
    return image;
}

PreparedRaster prepare(const QImage& image) {
    const RasterSize original{image.width(), image.height()};
    const auto first = wallpaper_size(original);
    // Same host pixel centers and white encoded-sRGB compositing as bridge/seed.
    // Sample the QImage directly so no second full-resolution ARGB buffer is needed.
    const auto center = [](int i, int source, int dest) {
        return int(std::min<qint64>(source - 1, ((2LL * i + 1) * source) / (2LL * dest)));
    };
    std::vector<Argb> pixels;
    pixels.reserve(std::size_t(first.width) * first.height);
    for (int y = 0; y < first.height; ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(
            image.constScanLine(center(y, original.height, first.height)));
        for (int x = 0; x < first.width; ++x) {
            const QRgb p = row[center(x, original.width, first.width)];
            const auto alpha = qAlpha(p);
            const auto composite = [alpha](int channel) {
                return (channel * alpha + 255 * (255 - alpha) + 127) / 255;
            };
            pixels.emplace_back(qRgb(composite(qRed(p)), composite(qGreen(p)), composite(qBlue(p))));
        }
    }
    Raster sampled(first.width, first.height, std::move(pixels));
    const auto second = palette_size(first);
    if (second != first) sampled = sample_nearest(sampled, second);
    return {std::move(sampled), first,
            int(std::clamp<qint64>(qint64(original.width) * original.height / 16, 5, 128))};
}
}

Extraction extract(const QString& path) {
    using namespace monet;
    const auto source = QFileInfo(path).absoluteFilePath();
    auto bytes = snapshot(source);
    const auto digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    auto image = decode(bytes);
    const auto prepared = prepare(image);
    const auto quantized = CelebiQuantizer::quantize(prepared.raster.pixels(), prepared.maximum_colors);
    const PendingWallpaperColors pending(quantized);
    const auto colors = MainColors::resolve(
        pending, ColorHints(4), {source.toStdString(), "host_pixel_center_nearest", "r1",
                               {{"sha256", digest.toStdString()}, {"alpha", "white_srgb_composite"}}},
        PopulationOrder::android_bitmap_put);
    const auto seeds = SeedSelector::for_style(colors, SeedStyle::ordinary);
    if (seeds.colors.empty()) fail(QStringLiteral("Nessun seed restituito da Classic."));
    if (colors.total_population() > prepared.raster.pixels().size())
        fail(QStringLiteral("La popolazione supera il numero di pixel campionati."));

    QJsonArray candidates;
    for (const auto seed : seeds.colors) {
        const auto argb = seed.value();
        if ((argb >> 24) != 255) fail(QStringLiteral("Il seed selezionabile deve essere opaco."));
        QJsonObject entry{{"position", candidates.size() + 1},
                          {"argb_uint32", qint64(argb)},
                          {"argb", "0x" + QString("%1").arg(argb, 8, 16, QChar('0')).toUpper()},
                          {"hex", "#" + QString("%1").arg(argb & 0xffffffu, 6, 16, QChar('0')).toUpper()}};
        const auto& populations = colors.all_colors();
        const auto population = std::ranges::find(populations, seed, &ColorPopulation::color);
        if (population != populations.end() && !seeds.used_fallback)
            entry["population"] = qint64(population->population);
        const auto ranked = std::ranges::find(seeds.ranking, seed, &RankedColor::color);
        if (ranked != seeds.ranking.end() && !seeds.used_fallback) {
            entry["hue"] = ranked->hue;
            entry["chroma"] = ranked->chroma;
            entry["excited_proportion"] = ranked->proportion;
            entry["score"] = ranked->score;
        }
        candidates.append(entry);
    }
    return {image.scaled(900, 600, Qt::KeepAspectRatio, Qt::SmoothTransformation),
            source, QString::fromLatin1(digest), candidates, seeds.used_fallback,
            seeds.zero_population_branch, seeds.separation_degrees};
}

QJsonObject result_json(const Extraction& extraction, int index) {
    if (index < 0 || index >= extraction.candidates.size())
        fail(QStringLiteral("Posizione del candidato fuori intervallo."));
    return {{"source", extraction.source}, {"sha256", extraction.sha256},
            {"policy", "monet-classic-ordinary"}, {"used_fallback", extraction.used_fallback},
            {"zero_population_branch", extraction.zero_population_branch},
            {"separation_degrees", extraction.separation_degrees},
            {"candidates", extraction.candidates}, {"selected_seed", extraction.candidates[index]}};
}

void save_json(const Extraction& extraction, int index, const QString& path) {
    const auto bytes = QJsonDocument(result_json(extraction, index)).toJson();
    const auto destination = QFileInfo(path);
    if (destination.absoluteFilePath() == extraction.source ||
        (destination.exists() && destination.canonicalFilePath() ==
                                     QFileInfo(extraction.source).canonicalFilePath()))
        fail(QStringLiteral("Scegli un file di destinazione diverso dall’immagine."));
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        fail(file.errorString());
}
}
