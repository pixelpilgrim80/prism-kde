// SPDX-License-Identifier: GPL-3.0-or-later
#include "extraction.hpp"

#include "prism_m3e/seed.hpp"
#include <QBuffer>
#include <QColor>
#include <QColorSpace>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonDocument>
#include <QSaveFile>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

namespace prism::seed {
namespace {

constexpr auto max_bytes = 64LL * 1024 * 1024;
constexpr int kExtractionArea = 12544;

struct RasterSize {
    int width = 0;
    int height = 0;
    bool operator==(const RasterSize&) const = default;
};

struct PreparedRaster {
    std::vector<prism::m3e::Argb> pixels;
    RasterSize size;
    std::size_t max_colors = 128;
};

[[noreturn]] void fail(const QString& message) {
    throw std::runtime_error(message.toStdString());
}

RasterSize scaled_size(RasterSize s, bool use_ceil) {
    const std::int64_t area = std::int64_t{s.width} * s.height;
    if (area <= kExtractionArea) return s;
    const double scale = std::sqrt(static_cast<double>(kExtractionArea) / static_cast<double>(area));
    const auto dim = [=](int d) {
        const double v = static_cast<double>(d) * scale;
        return std::max(1, static_cast<int>(use_ceil ? std::ceil(v) : v));
    };
    return {dim(s.width), dim(s.height)};
}

std::vector<prism::m3e::Argb> sample_nearest(const std::vector<prism::m3e::Argb>& src,
                                             RasterSize from,
                                             RasterSize to) {
    std::vector<prism::m3e::Argb> out;
    out.reserve(static_cast<std::size_t>(to.width) * static_cast<std::size_t>(to.height));
    for (int y = 0; y < to.height; ++y) {
        const auto sy = std::min<std::int64_t>(from.height - 1, ((2LL * y + 1) * from.height) / (2LL * to.height));
        for (int x = 0; x < to.width; ++x) {
            const auto sx = std::min<std::int64_t>(from.width - 1, ((2LL * x + 1) * from.width) / (2LL * to.width));
            out.push_back(src[static_cast<std::size_t>(sy * from.width + sx)]);
        }
    }
    return out;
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
    if (format == "svg") {
        if (!bytes.contains("<svg"))
            fail(QStringLiteral("SVG non valido: manca elemento <svg>."));
        return;
    }
    if (format == "svgz") {
        if (bytes.size() < 10 || static_cast<unsigned char>(bytes[0]) != 0x1fu ||
            static_cast<unsigned char>(bytes[1]) != 0x8bu)
            fail(QStringLiteral("SVGZ non valido: intestazione gzip assente."));
        return;
    }
    if (format == "webp") {
        if (bytes.size() < 12 || !bytes.startsWith("RIFF") || bytes.mid(8, 4) != "WEBP")
            fail(QStringLiteral("WebP non valido: intestazione RIFF/WEBP assente."));
        return;
    }
    if (format != "png") fail(QStringLiteral("Formato non supportato: usare PNG, JPEG, WebP statico o SVG/SVGZ."));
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
    const auto first = scaled_size(original, false);
    const auto center = [](int i, int source, int dest) {
        return int(std::min<qint64>(source - 1, ((2LL * i + 1) * source) / (2LL * dest)));
    };
    std::vector<prism::m3e::Argb> pixels;
    pixels.reserve(static_cast<std::size_t>(first.width) * static_cast<std::size_t>(first.height));
    for (int y = 0; y < first.height; ++y) {
        const auto* row = reinterpret_cast<const QRgb*>(
            image.constScanLine(center(y, original.height, first.height)));
        for (int x = 0; x < first.width; ++x) {
            const QRgb p = row[center(x, original.width, first.width)];
            const auto alpha = qAlpha(p);
            const auto composite = [alpha](int channel) {
                return (channel * alpha + 255 * (255 - alpha) + 127) / 255;
            };
            pixels.push_back(static_cast<prism::m3e::Argb>(
                qRgb(composite(qRed(p)), composite(qGreen(p)), composite(qBlue(p)))));
        }
    }
    const auto second = scaled_size(first, true);
    if (second != first) pixels = sample_nearest(pixels, first, second);
    const auto max_colors = static_cast<std::size_t>(
        std::clamp<qint64>(qint64(original.width) * original.height / 16, 5, 128));
    return {std::move(pixels), second, max_colors};
}

}  // namespace

std::optional<prism::m3e::Argb> parse_prism_color_descriptor(const QByteArray& bytes) {
    // Exact immutable synthetic descriptor for org.kde.color: "PRISM-COLOR:0xFFRRGGBB\n"
    if (bytes.size() != 23 || !bytes.startsWith("PRISM-COLOR:0x") || bytes[22] != '\n')
        return std::nullopt;
    std::uint32_t value = 0;
    const char* begin = bytes.constData() + 14;
    const char* end = begin + 8;
    const auto res = std::from_chars(begin, end, value, 16);
    if (res.ec != std::errc{} || res.ptr != end || (value >> 24) != 0xFFu)
        return std::nullopt;
    return static_cast<prism::m3e::Argb>(value);
}

Extraction extract(const QString& path, bool with_preview) {
    const auto source = QFileInfo(path).absoluteFilePath();
    auto bytes = snapshot(source);
    const auto digest = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
    if (const auto solid_argb = parse_prism_color_descriptor(bytes)) {
        const auto argb = *solid_argb;
        const auto hct = prism::m3e::hct_from_argb(argb);
        QJsonArray candidates;
        candidates.append(QJsonObject{
            {"position", 1},
            {"argb_uint32", qint64(argb)},
            {"argb", "0x" + QString("%1").arg(argb, 8, 16, QChar('0')).toUpper()},
            {"hex", "#" + QString("%1").arg(argb & 0xffffffu, 6, 16, QChar('0')).toUpper()},
            {"hue", hct.hue},
            {"chroma", hct.chroma},
            {"tone", hct.tone},
        });
        QImage preview;
        if (with_preview) {
            preview = QImage(320, 200, QImage::Format_ARGB32);
            preview.fill(QColor::fromRgba(argb));
        }
        return {std::move(preview), source, QString::fromLatin1(digest),
                candidates, false, false, 0};
    }
    auto image = decode(bytes);
    const auto prepared = prepare(image);

    const auto quantized =
        prism::m3e::celebi::quantize(prepared.pixels, static_cast<unsigned>(prepared.max_colors));
    prism::m3e::score::Options opts;
    opts.desired = 4;
    opts.filter = true;
    opts.fallback = 0xff4285f4u;
    const auto ranked = prism::m3e::score::rank(quantized.colors, opts);
    if (ranked.selected.empty()) fail(QStringLiteral("Nessun seed restituito da prism-m3e P06."));

    const bool used_fallback = ranked.used_fallback;
    const bool zero_population = quantized.colors.empty();

    QJsonArray candidates;
    for (const auto argb : ranked.selected) {
        if ((argb >> 24) != 255) fail(QStringLiteral("Il seed selezionabile deve essere opaco."));
        const auto hct = prism::m3e::hct_from_argb(argb);
        QJsonObject entry{{"position", static_cast<int>(candidates.size() + 1)},
                          {"argb_uint32", qint64(argb)},
                          {"argb", "0x" + QString("%1").arg(argb, 8, 16, QChar('0')).toUpper()},
                          {"hex", "#" + QString("%1").arg(argb & 0xffffffu, 6, 16, QChar('0')).toUpper()},
                          {"hue", hct.hue},
                          {"chroma", hct.chroma},
                          {"tone", hct.tone}};
        if (!used_fallback) {
            if (const auto it = quantized.colors.find(argb); it != quantized.colors.end())
                entry["population"] = qint64(it->second);
            const auto cand = std::ranges::find(ranked.ranking, argb, &prism::m3e::score::Candidate::color);
            if (cand != ranked.ranking.end()) {
                entry["excited_proportion"] = cand->excited_proportion;
                entry["score"] = cand->score;
            }
        }
        candidates.append(entry);
    }

    int separation = 0;
    if (ranked.selected.size() >= 2) {
        const auto h0 = prism::m3e::hct_from_argb(ranked.selected[0]).hue;
        const auto h1 = prism::m3e::hct_from_argb(ranked.selected[1]).hue;
        const double d = 180.0 - std::abs(std::abs(h0 - h1) - 180.0);
        separation = static_cast<int>(std::round(d));
    }

    QImage preview = with_preview
                         ? image.scaled(900, 600, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                         : QImage();
    return {std::move(preview), source, QString::fromLatin1(digest), candidates, used_fallback,
            zero_population, separation};
}

QJsonObject result_json(const Extraction& extraction, int index) {
    if (index < 0 || index >= extraction.candidates.size())
        fail(QStringLiteral("Posizione del candidato fuori intervallo."));
    QJsonObject out{{"source", extraction.source},
                    {"sha256", extraction.sha256},
                    {"policy", "prism-m3e-p06"},
                    {"used_fallback", extraction.used_fallback},
                    {"zero_population_branch", extraction.zero_population_branch},
                    {"separation_degrees", extraction.separation_degrees},
                    {"candidates", extraction.candidates},
                    {"selected_seed", extraction.candidates[index]}};
    if (extraction.candidates.size() > 1) {
        out["secondary_seed"] = extraction.candidates[index == 0 ? 1 : 0];
    }
    return out;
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

}  // namespace prism::seed
