// SPDX-License-Identifier: GPL-3.0-or-later
// PRISM Monet wallpaper observer, generator and desktop controller.
#include "desktop.h"
#include "local_wallpaper_uri.h"
#include <algorithm>
#include <csignal>
#include <fcntl.h>
#include <memory>
#include <stdexcept>
#include <utility>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include <QCoreApplication>
#include <QColor>
#include <QCommandLineParser>
#include <QDateTime>
#include <QCryptographicHash>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSocketNotifier>
#include <QElapsedTimer>
#include <QHash>
#include <QUuid>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <KDarkLightSchedule>
#include <KDarkLightScheduleProvider>

#ifndef PRISM_MONET_RELEASE
#define PRISM_MONET_RELEASE "5.x"
#endif

namespace {
constexpr auto *kRelease = PRISM_MONET_RELEASE;
constexpr auto *kService = "org.kde.plasmashell";
constexpr auto *kPath = "/PlasmaShell";
constexpr auto *kIface = "org.kde.PlasmaShell";

int gSignalFd[2] = {-1, -1};

void handlePosixSignal(int signum)
{
    if (gSignalFd[0] >= 0) {
        const char sig = static_cast<char>(signum & 0x7f);
        const ssize_t ignored = ::write(gSignalFd[0], &sig, 1);
        (void)ignored;
    }
}

QString galleryFingerprint(const QStringList &extraDirs = {})
{
    QStringList dirs;
    const auto explicitDir = qEnvironmentVariable("PRISM_MONET_PREWARM_GALLERY_DIR");
    if (!explicitDir.isEmpty()) {
        dirs << explicitDir;
    } else {
        for (const auto &root : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
            dirs << (root + QStringLiteral("/wallpapers"));
    }
    for (const auto &extra : extraDirs) {
        if (!extra.isEmpty() && !dirs.contains(extra))
            dirs << extra;
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const auto &dirPath : dirs) {
        QDir dir(dirPath);
        if (!dir.exists()) continue;
        struct stat st{};
        if (::stat(QFile::encodeName(dirPath).constData(), &st) == 0) {
            hash.addData(QFile::encodeName(dirPath));
            hash.addData(QByteArray::number(qint64(st.st_mtim.tv_sec)) + ':'
                         + QByteArray::number(qint64(st.st_mtim.tv_nsec)) + '\n');
        }
        const auto entries = dir.entryInfoList(QDir::NoDotAndDotDot | QDir::Dirs | QDir::Files, QDir::Name);
        for (const auto &entry : entries) {
            if (entry.fileName().startsWith('.')) continue;
            hash.addData(QFile::encodeName(entry.fileName()));
            hash.addData(QByteArray::number(entry.lastModified().toMSecsSinceEpoch()) + '\n');
        }
    }
    return QString::fromLatin1(hash.result().toHex());
}

using Desktop::stateDir;
using Desktop::readFile;

bool exec(const QString &command, const QStringList &args, int timeoutMs,
          QByteArray &out, QString &error) {
    const auto helpers = qEnvironmentVariable("PRISM_MONET_HELPERS");
    if (command != helpers + "/observer" && command != helpers + "/resolver") {
        error = "Helper non autorizzato nel laboratorio";
        return false;
    }
    qInfo().noquote() << "HELPER_EXEC" << command << args.join(' ');
    QProcess p;
    p.setProgram(command);
    p.setArguments(args);
    p.start();
    if (!p.waitForStarted(5000)) { error = command + ": cannot start: " + p.errorString(); return false; }
    if (!p.waitForFinished(timeoutMs)) {
        p.kill();
        p.waitForFinished(2000);
        error = command + ": timed out";
        return false;
    }
    out = p.readAllStandardOutput();
    if (p.exitStatus() != QProcess::NormalExit || p.exitCode() != 0) {
        error = command + " exit=" + QString::number(p.exitCode()) + ": "
             + QString::fromUtf8(p.readAllStandardError()).trimmed();
        return false;
    }
    return true;
}

struct WallpaperSource {
    QString path;
    QJsonObject binding;
    QString unavailable;
    QString targetSize;
    QDateTime nextDayNightSwitchUtc;
    QStringList slideshowDirs;
    bool operator==(const WallpaperSource &other) const {
        return path == other.path && binding == other.binding
            && unavailable == other.unavailable && targetSize == other.targetSize;
    }
};

struct DayNightDecision {
    bool valid = false;
    bool isDark = false;
    QDateTime nextSwitchUtc;
    QString source;
};

QDateTime transitionMidpointUtc(const KDarkLightTransition &t) {
    const auto start = t.startDateTime().toUTC();
    const auto end = t.endDateTime().toUTC();
    const qint64 span = std::max<qint64>(0, start.msecsTo(end));
    return start.addMSecs(span / 2);
}

DayNightDecision evaluateDayNightSchedule(const KDarkLightSchedule &schedule,
                                          const QDateTime &nowLocal,
                                          const QString &sourceName) {
    if (schedule.cycles().isEmpty()) return {};
    const auto prev = schedule.previousTransition(nowLocal);
    const auto next = schedule.nextTransition(nowLocal);
    DayNightDecision out;
    out.valid = true;
    out.source = sourceName;
    if (prev.has_value()) {
        if (prev->test(nowLocal) == KDarkLightTransition::InProgress) {
            const qreal prog = prev->progress(nowLocal);
            const QDateTime mid = transitionMidpointUtc(*prev);
            if (prev->type() == KDarkLightTransition::Morning) {
                if (prog < 0.5) {
                    out.isDark = true;
                    out.nextSwitchUtc = mid;
                } else {
                    out.isDark = false;
                    out.nextSwitchUtc = next ? transitionMidpointUtc(*next) : QDateTime();
                }
            } else {
                if (prog < 0.5) {
                    out.isDark = false;
                    out.nextSwitchUtc = mid;
                } else {
                    out.isDark = true;
                    out.nextSwitchUtc = next ? transitionMidpointUtc(*next) : QDateTime();
                }
            }
        } else {
            out.isDark = (prev->type() == KDarkLightTransition::Evening);
            out.nextSwitchUtc = next ? transitionMidpointUtc(*next) : QDateTime();
        }
        return out;
    }
    if (next.has_value()) {
        out.isDark = (next->type() == KDarkLightTransition::Morning);
        out.nextSwitchUtc = transitionMidpointUtc(*next);
        return out;
    }
    return {};
}

DayNightDecision resolveDayNightPhase(const KDarkLightSchedule *liveSchedule,
                                      const QString &wallpaperStateStr,
                                      const QDateTime &nowLocal) {
    if (liveSchedule && !liveSchedule->cycles().isEmpty()) {
        const auto d = evaluateDayNightSchedule(*liveSchedule, nowLocal, QStringLiteral("knighttime-live"));
        if (d.valid) return d;
    }
    if (!wallpaperStateStr.isEmpty()) {
        if (const auto parsed = KDarkLightSchedule::fromState(wallpaperStateStr)) {
            const auto d = evaluateDayNightSchedule(*parsed, nowLocal, QStringLiteral("wallpaper-state"));
            if (d.valid) return d;
        }
    }
    // Standard KDarkLightSchedule default (06:00-06:30 morning, 18:00-18:30 evening) until knighttimed responds.
    const auto fallback = KDarkLightSchedule::forecast(nowLocal);
    return evaluateDayNightSchedule(fallback, nowLocal, QStringLiteral("knighttime-default"));
}

bool parseSolidColorArgb(const QJsonValue &val, quint32 &outArgb) {
    if (val.isUndefined() || val.isNull()) {
        // Default Plasma org.kde.color value from contents/config/main.xml
        outArgb = 0xFF1D99F3u;
        return true;
    }
    if (val.isObject()) {
        const auto obj = val.toObject();
        if (!obj.contains("argb") || !obj.value("argb").isDouble()) return false;
        const double raw = obj.value("argb").toDouble(-1.0);
        if (raw < 0.0 || raw > 4294967295.0) return false;
        outArgb = (static_cast<quint32>(raw) & 0x00FFFFFFu) | 0xFF000000u;
        return true;
    }
    if (val.isString()) {
        const auto s = val.toString().trimmed();
        if (s.isEmpty()) {
            outArgb = 0xFF1D99F3u;
            return true;
        }
        const QColor c = QColor::fromString(s);
        if (c.isValid()) {
            outArgb = (static_cast<quint32>(c.rgb()) & 0x00FFFFFFu) | 0xFF000000u;
            return true;
        }
    }
    return false;
}

QString materializeColorDescriptor(quint32 argb) {
    const auto hex = QString("%1").arg(argb, 8, 16, QChar('0')).toUpper();
    const QByteArray payload = "PRISM-COLOR:0x" + hex.toLatin1() + "\n";
    const QString dirPath = stateDir() + "/synthetic";
    if (!QDir().mkpath(dirPath)) return {};
    ::chmod(QFile::encodeName(dirPath).constData(), 0700);
    const QString dest = dirPath + "/color-" + hex + ".prism-color";
    QFile existing(dest);
    if (existing.exists() && !QFileInfo(dest).isSymLink() && existing.open(QIODevice::ReadOnly)) {
        if (existing.readAll() == payload) return QFileInfo(dest).canonicalFilePath();
    }
    const QString tmp = dest + "." + QString::number(getpid()) + ".tmp";
    QFile out(tmp);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
    if (out.write(payload) != payload.size() || !out.flush()) {
        out.remove();
        return {};
    }
    ::fsync(out.handle());
    out.close();
    if (::rename(QFile::encodeName(tmp).constData(), QFile::encodeName(dest).constData()) != 0) {
        QFile::remove(tmp);
        return {};
    }
    return QFileInfo(dest).canonicalFilePath();
}

QString cacheHomeDir() {
    const auto xdg = qEnvironmentVariable("XDG_CACHE_HOME");
    return QDir::isAbsolutePath(xdg) ? QDir::cleanPath(xdg) : QDir::homePath() + "/.cache";
}

QString resolvePotdCacheFile(const QString &providerRaw, int pxW, int pxH) {
    const QString provider = providerRaw.trimmed().isEmpty() ? QStringLiteral("apod") : providerRaw.trimmed();
    if (provider.contains('/') || provider.contains('\\') || provider.contains("..")) return {};
    const QDir dir(cacheHomeDir() + QStringLiteral("/plasma_engine_potd"));
    if (!dir.exists()) return {};

    auto isReadablePotdImage = [](const QString &candidatePath) -> bool {
        const QFileInfo info(candidatePath);
        if (!info.isFile() || info.isSymLink() || info.size() <= 0) return false;
        const auto fmt = QImageReader::imageFormat(candidatePath);
        return fmt == "jpeg" || fmt == "jpg" || fmt == "png";
    };

    QStringList exactCandidates;
    if (provider == QLatin1String("bing")) {
        if (pxH > pxW && pxW > 0 && pxH > 0) exactCandidates << QStringLiteral("bing:1080x1920");
        else if (pxW > 1920 || pxH > 1080) exactCandidates << QStringLiteral("bing:3840x2160");
        else exactCandidates << QStringLiteral("bing:1920x1080");
        exactCandidates << QStringLiteral("bing:3840x2160")
                        << QStringLiteral("bing:1920x1080")
                        << QStringLiteral("bing:1080x1920")
                        << QStringLiteral("bing");
    } else {
        exactCandidates << provider;
    }
    for (const auto &name : exactCandidates) {
        const QString p = dir.filePath(name);
        if (isReadablePotdImage(p)) return QFileInfo(p).canonicalFilePath();
    }

    // Fallback: dated/parameterized entries saved by plasma_engine_potd (e.g. "<provider>:YYYY-MM-DD" or "<provider>:...")
    const QString prefix = provider + ':';
    const auto entries = dir.entryInfoList(QDir::Files | QDir::NoSymLinks, QDir::Time);
    for (const auto &info : entries) {
        if (!info.fileName().startsWith(prefix)) continue;
        if (info.fileName().endsWith(QLatin1String(".json"), Qt::CaseInsensitive)) continue;
        if (isReadablePotdImage(info.absoluteFilePath()))
            return info.canonicalFilePath();
    }
    return {};
}

bool isPrismColorDescriptorFile(const QString &path) {
    QFileInfo info(path);
    if (!info.isFile() || info.isSymLink() || info.size() != 23) return false;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray data = f.read(23);
    static const QRegularExpression rx("^PRISM-COLOR:0x[Ff]{2}[0-9A-Fa-f]{6}\n$");
    return data.size() == 23 && rx.match(QString::fromLatin1(data)).hasMatch();
}

QStringList extractLocalSlideDirs(const QJsonValue &slidePathsVal) {
    QStringList out;
    const auto addOne = [&](const QString &raw) {
        const auto trimmed = raw.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1String("preferred://"))) return;
        const auto local = PrismWallpaper::localSource(trimmed);
        const QString p = local.path.isEmpty() ? trimmed : local.path;
        const QFileInfo info(p);
        if (info.isAbsolute() && info.isDir()) {
            const QString canon = info.canonicalFilePath();
            if (!canon.isEmpty() && !out.contains(canon)) out << canon;
        }
    };
    if (slidePathsVal.isArray()) {
        for (const auto &v : slidePathsVal.toArray())
            if (v.isString()) addOne(v.toString());
    } else if (slidePathsVal.isString()) {
        for (const auto &part : slidePathsVal.toString().split(',', Qt::SkipEmptyParts))
            addOne(part);
    }
    out.sort();
    return out;
}

bool isSupportedStaticAssetFile(const QString &path) {
    if (isPrismColorDescriptorFile(path)) return true;
    QImageReader reader(path);
    const auto format = reader.format().toLower();
    if (format == "png" || format == "jpeg" || format == "jpg" || format == "svg" || format == "svgz")
        return true;
    if (format == "webp")
        return !reader.supportsAnimation() && reader.imageCount() <= 1;
    return false;
}

WallpaperSource wallpaper(const QString &connector,
                          const KDarkLightSchedule *liveSchedule = nullptr) {
    QByteArray output;
    QString error;
    if (!exec(qEnvironmentVariable("PRISM_MONET_HELPERS") + "/observer", {"-platform", "wayland", "--snapshot"}, 13000, output, error)) {
        const auto info = QJsonDocument::fromJson(output).object();
        const auto detail = info["error"].toString();
        throw std::runtime_error(("Osservatore Plasma: " + (detail.isEmpty() ? error : detail)).toStdString());
    }
    const auto frame = QJsonDocument::fromJson(output).object();
    if (!frame["coherent"].toBool()) return {};
    QJsonObject screen;
    for (const auto &row : frame["topology"].toObject()["screens"].toArray()) {
        const auto candidate = row.toObject();
        if (connector.isEmpty() ? candidate["primary"].toBool()
                                : candidate["connector"].toString() == connector) {
            if (!screen.isEmpty()) return {};
            screen = candidate;
        }
    }
    if (screen.isEmpty()) return {};
    QJsonObject desktop;
    const QJsonValue activity = frame.value("identity_after").toObject().value("current_activity");
    for (const auto &row : frame["records"].toArray()) {
        const auto candidate = row.toObject();
        if (candidate["kind"] == "desktop" && candidate["active"].toBool()
            && candidate["activity"] == activity && candidate["screen"] == screen["plasma_index"]
            && candidate["connector"] == screen["connector"]
            && candidate["geometry"] == screen["logical_geometry"]) {
            if (!desktop.isEmpty()) return {};
            desktop = candidate;
        }
    }
    const auto p = desktop["parameters"].toObject();
    const auto plugin = desktop["plugin"].toString();
    if (!desktop["parameters_match_plugin"].toBool() || !desktop["parameters_stable_twice"].toBool())
        return {};

    QString targetSize;
    const auto screenPx = screen["qt_pixel_extent"].toArray();
    if (screenPx.size() == 2 && screenPx[0].toInt() > 0 && screenPx[1].toInt() > 0)
        targetSize = QString::number(screenPx[0].toInt()) + 'x' + QString::number(screenPx[1].toInt());

    if (plugin == "org.kde.color") {
        quint32 argb = 0;
        if (!parseSolidColorArgb(p.value("Color"), argb))
            return {{}, {}, QStringLiteral("org.kde.color: valore colore non valido"), targetSize};
        const QString canonical = materializeColorDescriptor(argb);
        if (canonical.isEmpty())
            return {{}, {}, QStringLiteral("org.kde.color: impossibile salvare il descrittore colore"), targetSize};
        const QString hex = QString("#%1").arg(argb & 0x00FFFFFFu, 6, 16, QChar('0')).toUpper();
        QJsonObject binding{{"owner", frame["owner"]}, {"activity", activity}, {"connector", screen["connector"]},
            {"containment", desktop["containment"]}, {"screen", screen["plasma_index"]},
            {"plugin", plugin}, {"color", hex}};
        return {canonical, binding, {}, targetSize};
    }

    if (plugin == "org.kde.potd") {
        const QString provider = p.value("Provider").toString().trimmed().isEmpty()
            ? QStringLiteral("apod") : p.value("Provider").toString().trimmed();
        const int pxW = screenPx.size() == 2 ? screenPx[0].toInt() : 0;
        const int pxH = screenPx.size() == 2 ? screenPx[1].toInt() : 0;
        const QString canonical = resolvePotdCacheFile(provider, pxW, pxH);
        if (canonical.isEmpty())
            return {{}, {}, QStringLiteral("org.kde.potd: immagine in cache non ancora disponibile per ") + provider, targetSize};
        QJsonObject binding{{"owner", frame["owner"]}, {"activity", activity}, {"connector", screen["connector"]},
            {"containment", desktop["containment"]}, {"screen", screen["plasma_index"]},
            {"plugin", plugin}, {"provider", provider}, {"image", canonical}};
        return {canonical, binding, {}, targetSize};
    }

    if (plugin == "org.kde.haenau") {
        const QString located = QStandardPaths::locate(
            QStandardPaths::GenericDataLocation,
            QStringLiteral("plasma/wallpapers/org.kde.haenau/contents/ui/wallpaper.svgz"));
        const QString canonical = located.isEmpty() ? QString() : QFileInfo(located).canonicalFilePath();
        if (canonical.isEmpty())
            return {{}, {}, QStringLiteral("org.kde.haenau: risorsa wallpaper.svgz non trovata"), targetSize};
        QJsonObject binding{{"owner", frame["owner"]}, {"activity", activity}, {"connector", screen["connector"]},
            {"containment", desktop["containment"]}, {"screen", screen["plasma_index"]},
            {"plugin", plugin}, {"image", canonical}};
        return {canonical, binding, {}, targetSize};
    }

    if ((plugin != "org.kde.image" && plugin != "org.kde.slideshow" && plugin != "org.kde.tiled")
        || (plugin == "org.kde.image" && p["PreviewImage"] != "null")
        || p["ForceImageAnimation"].toBool())
        return {};
    const auto image = p["Image"].toString();
    const auto unavailable = [&](const QString &reason) -> WallpaperSource {
        return {{}, {}, reason + ": " + image};
    };
    const bool implicitDefault = plugin == "org.kde.image"
        && p.value("Image").isString() && image.isEmpty();
    const auto local = PrismWallpaper::localSource(image);
    if (!implicitDefault && local.path.isEmpty())
        return unavailable("URI o percorso wallpaper locale non supportato");
    QString path = local.path;
    const auto &variant = local.variant;
    QString packageEntry;
    DayNightDecision dayNight;
    if (plugin == "org.kde.tiled") {
        if (!variant.isEmpty())
            return unavailable("org.kde.tiled: frammento non supportato");
        if (QFileInfo(path).isDir())
            return unavailable("org.kde.tiled: atteso file immagine statico");
    } else if (implicitDefault || QFileInfo(path).isDir()) {
        const auto size = screen["qt_pixel_extent"].toArray();
        if (size.size() != 2 || size[0].toInt() <= 0 || size[1].toInt() <= 0)
            return unavailable("KPackage: risoluzione fisica dell'output non disponibile");
        auto packageUri = QUrl::fromLocalFile(path);
        QStringList args{"--target", QString::number(size[0].toInt()) + 'x' + QString::number(size[1].toInt())};
        if (variant == "day-night") {
            dayNight = resolveDayNightPhase(
                liveSchedule, p.value("DarkLightScheduleState").toString(), QDateTime::currentDateTime());
            if (!dayNight.valid)
                return unavailable("KPackage: impossibile determinare la fase giorno/notte");
            // Strip #day-night so resolver selects the active phase image cleanly (light or dark).
            if (implicitDefault) args << "--plasma-default";
            else args << "--uri" << packageUri.toString(QUrl::FullyEncoded);
            args << "--mode" << (dayNight.isDark ? "dark" : "light");
        } else {
            if (!variant.isEmpty()) packageUri.setFragment(variant);
            if (implicitDefault) args << "--plasma-default";
            else args << "--uri" << packageUri.toString(QUrl::FullyEncoded);
            // DynamicMode controls how KDE constructs the URI; MediaProxy uses
            // the URI fragment and the Plasma palette when it resolves the package.
            if (variant.isEmpty() && frame.value("plasma_dark").isBool())
                args << "--mode" << (frame["plasma_dark"].toBool() ? "dark" : "light");
        }
        if (!exec(qEnvironmentVariable("PRISM_MONET_HELPERS") + "/resolver", args, 12000, output, error))
            return unavailable("KPackage: errore del resolver (" + error + ')');

        const auto resolved = QJsonDocument::fromJson(output).object();
        const auto paths = resolved["resolved_paths"].toArray();
        const auto selected = resolved["kde_selected_paths"].toArray();
        if (resolved["source_status"] != "SOURCE_RESOLVED" || paths.size() != 1) {
            const auto errors = resolved["errors"].toArray();
            if (resolved["source_status"] == "SOURCE_AMBIGUOUS")
                return unavailable("KPackage: la variante attiva non è determinabile");
            return unavailable("KPackage: " + (errors.isEmpty()
                ? QString("nessuna immagine selezionata e verificata") : errors.first().toString()));
        }

        if (implicitDefault) {
            path = resolved["local_path"].toString();
            if (resolved["source_origin"] != "plasma_default_wallpaper_package"
                || !QFileInfo(path).isAbsolute() || !QFileInfo(path).isDir())
                return unavailable("KPackage: default Plasma privo di provenienza verificabile");
        }
        const auto root = QFileInfo(path).canonicalFilePath();
        const QFileInfo package(resolved["package_path"].toString());
        const auto canonical = paths.first().toString();
        if (root.isEmpty() || package.canonicalFilePath() != root || selected.isEmpty()
            || !QFileInfo(canonical).isFile())
            return unavailable("KPackage: provenienza della selezione non verificabile");

        // Check the package entry before dereferencing it. Wallpaper/Images
        // can explicitly allow package entries to link to external assets.
        const QDir packageDir(package.absoluteFilePath());
        for (const auto &entry : selected) {
            const auto raw = entry.toString();
            const auto relative = packageDir.relativeFilePath(QDir::cleanPath(raw));
            const QFileInfo info(raw);
            const auto folder = QFileInfo(relative).path();
            if (!info.isAbsolute() || (folder != "contents/images" && folder != "contents/images_dark")
                || info.canonicalFilePath() != canonical)
                return unavailable("KPackage: voce selezionata non verificabile nel pacchetto");
            if (!canonical.startsWith(root + '/') && !resolved["allow_external_paths"].toBool())
                return unavailable("KPackage: il pacchetto non consente la destinazione esterna");
        }
        packageEntry = selected.first().toString();
        path = canonical;
    } else if (!variant.isEmpty()) {
        return unavailable("Frammento non supportato per un file wallpaper diretto");
    }
    const auto canonical = QFileInfo(path).canonicalFilePath();
    if (canonical.isEmpty())
        return unavailable("Immagine wallpaper locale non accessibile");
    QJsonObject binding{{"owner", frame["owner"]}, {"activity", activity}, {"connector", screen["connector"]},
        {"containment", desktop["containment"]}, {"screen", screen["plasma_index"]},
        {"plugin", plugin}, {"image", image}};
    if (!packageEntry.isEmpty()) binding["package_entry"] = packageEntry;
    if (implicitDefault) binding["source_origin"] = "plasma_default_wallpaper_package";
    if (dayNight.valid) {
        binding["day_night_phase"] = dayNight.isDark ? QStringLiteral("dark") : QStringLiteral("light");
        binding["day_night_source"] = dayNight.source;
    }
    const QStringList slideDirs = (plugin == "org.kde.slideshow")
        ? extractLocalSlideDirs(p.value("SlidePaths")) : QStringList{};
    return {canonical, binding, {}, targetSize, dayNight.nextSwitchUtc, slideDirs};
}

bool validSeed(const QString &argb) {
    static const QRegularExpression rx("^(0[xX])?[Ff]{2}[0-9A-Fa-f]{6}$");
    return rx.match(argb).hasMatch();
}

QString digestFile(const QString &path) {
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const QFileInfo info(path);
    if (!info.isFile() || info.size() <= 0 || info.size() > 64LL * 1024 * 1024
        || !file.open(QIODevice::ReadOnly) || !hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}

bool validScheme(const QByteArray &data, const QByteArray &name) {
    QByteArray group;
    QSet<QByteArray> keys;
    int colors = 0;
    int settings = 0;
    bool correctName = false;
    static const QRegularExpression rgb(R"(^(\d{1,3}),(\d{1,3}),(\d{1,3})$)");
    for (const auto &raw : data.split('\n')) {
        const auto line = raw.trimmed();
        if (line.isEmpty()) continue;
        if (line.startsWith('[') && line.endsWith(']')) {
            group = line;
            continue;
        }
        const int delimiter = line.indexOf('=');
        if (group.isEmpty() || delimiter <= 0) return false;
        const auto key = line.left(delimiter);
        const auto value = line.mid(delimiter + 1);
        const auto identity = group + '\n' + key;
        if (keys.contains(identity)) return false;
        keys.insert(identity);
        if (group.startsWith("[Colors:") || group == "[WM]") {
            const auto match = rgb.match(QString::fromLatin1(value));
            if (!match.hasMatch()) return false;
            for (int channel = 1; channel <= 3; ++channel)
                if (match.captured(channel).toInt() > 255) return false;
            ++colors;
        } else {
            if (group == "[General]" && key == "Name") correctName = value == name;
            ++settings;
        }
    }
    return correctName && colors == 172 && settings == 10;
}
void require(bool ok, const char *reason)
{
    if (!ok) throw std::runtime_error(reason);
}

QJsonObject readObject(const QString &path)
{
    QFile file(path);
    require(QFileInfo(path).isFile() && file.open(QIODevice::ReadOnly), "FILE_UNAVAILABLE");
    const auto bytes = file.read(1048577);
    require(bytes.size() <= 1048576 && file.error() == QFileDevice::NoError, "FILE_SIZE_OR_READ");
    const auto parsed = QJsonDocument::fromJson(bytes);
    require(parsed.isObject(), "JSON_INVALID");
    return parsed.object();
}

struct Schemes {
    QByteArray light, dark;
};

QByteArray prepareScheme(QByteArray data, const QByteArray &mode)
{
    require(validScheme(data, "Monet KDE " + mode), "LIVE_VALIDATOR_REJECTED");
    data.replace("Name=Monet KDE " + mode + '\n', "Name=PRISM Monet " + mode + '\n');
    return data;
}

void syncDirBestEffort(const QString &dirPath)
{
    const auto encoded = QFile::encodeName(dirPath);
    const int fd = ::open(encoded.constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd >= 0) {
        ::fsync(fd);
        ::close(fd);
    }
}

void quarantineCorruptEntry(const QString &catalog, const QString &fingerprint,
                            const QString &path, const char *reason)
{
    struct stat info{};
    if (::lstat(QFile::encodeName(path).constData(), &info) != 0 || !S_ISREG(info.st_mode))
        return;
    const auto qdir = catalog + "/.quarantine";
    if (!QDir().mkpath(qdir)) return;
    const auto stamp = QDateTime::currentDateTimeUtc().toString("yyyyMMddTHHmmssZ");
    const auto dest = qdir + '/' + fingerprint + '-' + stamp + '-'
        + QString::number(getpid()) + '-' + QString::fromLatin1(reason) + ".json";
    if (::rename(QFile::encodeName(path).constData(), QFile::encodeName(dest).constData()) == 0) {
        syncDirBestEffort(qdir);
        syncDirBestEffort(catalog);
        qWarning().noquote() << "CATALOG_QUARANTINED" << fingerprint << reason << dest;
    }
}

Schemes lookup(const QString &catalog, QJsonObject recipe, const QString &fingerprint)
{
    require(QRegularExpression("^[0-9a-f]{64}$").match(fingerprint).hasMatch(), "DIGEST_INVALID");
    const auto path = catalog + '/' + fingerprint + ".json";
    require(QFileInfo::exists(path), "MISSING");
    require(!QFileInfo(path).isSymLink(), "ENTRY_SYMLINK");
    try {
        const auto record = readObject(path);
        recipe.insert("source_sha256", fingerprint);
        if (record.value("recipe").toObject() != recipe) {
            const auto recObj = record.value("recipe").toObject();
            if (recObj.value("schema").toInt() == 1 && !recObj.value("generation").toString().isEmpty())
                throw std::runtime_error("RECIPE_MISMATCH");
            throw std::runtime_error("CORRUPT_RECIPE");
        }
        const auto seed = record.value("seed").toObject();
        const auto argb = seed.value("argb").toString();
        require(validSeed(argb) && seed.value("sha256").toString() == fingerprint
                && seed.value("policy") == recipe.value("policy")
                && seed.value("used_fallback").isBool(), "SEED_MISMATCH");
        auto hex = argb;
        hex.remove(QRegularExpression("^0x", QRegularExpression::CaseInsensitiveOption));
        const auto metadata = record.value("translator").toObject();
        require(metadata.value("seed_argb").toDouble(-1) == hex.toUInt(nullptr, 16),
                "TRANSLATOR_SEED_MISMATCH");
        const auto profile = recipe.value("profile").toObject();
        for (auto it = profile.begin(); it != profile.end(); ++it)
            require(it.value() == metadata.value(it.key()), "TRANSLATOR_PROFILE_MISMATCH");
        const auto pair = record.value("schemes").toObject();
        require(pair.size() == 2, "PAIR_INCOMPLETE");
        const auto payload = [&](const QByteArray &mode) {
            const auto scheme = pair.value(QString::fromLatin1(mode)).toObject();
            auto data = scheme.value("text").toString().toUtf8();
            require(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex()
                       == scheme.value("sha256").toString().toLatin1(), "PAYLOAD_HASH_MISMATCH");
            return prepareScheme(data, mode);
        };
        return {payload("Light"), payload("Dark")};
    } catch (const std::runtime_error &error) {
        const QByteArray msg(error.what());
        if (msg == "RECIPE_MISMATCH" || msg == "ENTRY_SYMLINK" || msg == "DIGEST_INVALID" || msg == "MISSING")
            throw;
        // Corrupt or truncated regular catalog entry: quarantine for forensics and regenerate cleanly.
        quarantineCorruptEntry(catalog, fingerprint, path, msg.constData());
        throw std::runtime_error("MISSING");
    }
}


QByteArray requestEvidence(const QString &request)
{
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const auto queue = QFileInfo(request).dir();
    const auto receipt = queue.filePath("esiti/" + QFileInfo(request).fileName());
    for (const auto &path : {request, receipt, qEnvironmentVariable("PRISM_MONET_RECIPE")}) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            hash.addData(QByteArrayLiteral("unreadable"));
            continue;
        }
        hash.addData(QByteArray::number(file.size()));
        hash.addData(file.read(1048576));
    }
    const QDir build(qEnvironmentVariable("PRISM_MONET_BUILD"));
    for (const auto *name : {"seed/prism-seed-5.x", "m3e/libprism_m3e.a",
                             "rmcc/libprism_rmcc.a", "translator/prism-monet-translator"}) {
        const auto path = QFile::encodeName(build.filePath(QString::fromLatin1(name)));
        struct stat info{};
        if (::stat(path.constData(), &info) == 0) {
            for (const auto value : {qint64(info.st_ino), qint64(info.st_size),
                                     qint64(info.st_ctim.tv_sec), qint64(info.st_ctim.tv_nsec)})
                hash.addData(QByteArray::number(value) + '/');
        } else {
            hash.addData(QByteArrayLiteral("unavailable/"));
        }
    }
    return hash.result();
}

QJsonObject catalogPolicy()
{
    const auto recipe = readObject(qEnvironmentVariable("PRISM_MONET_RECIPE"));
    const auto generation = recipe.value("generation").toString();
    require(recipe.value("schema").toInt() == 1 && !generation.isEmpty()
            && !recipe.contains("source_sha256"), "RECIPE_POLICY_INVALID");
    require(generation == qEnvironmentVariable("PRISM_MONET_GENERATION"),
            "RECIPE_GENERATION_CHANGED_RESTART_REQUIRED");
    return recipe;
}

QString recipeIdentity(const QJsonObject &recipe)
{
    const auto canonical = QJsonDocument(recipe).toJson(QJsonDocument::Compact);
    return QString::fromLatin1(QCryptographicHash::hash(canonical, QCryptographicHash::Sha256).toHex());
}

Schemes catalogSchemes(const QString &fingerprint, const QJsonObject &recipe)
{
    return lookup(qEnvironmentVariable("PRISM_MONET_CATALOG"), recipe, fingerprint);
}

QString configHomeDir()
{
    const auto xdg = qEnvironmentVariable("XDG_CONFIG_HOME");
    return QDir::isAbsolutePath(xdg) ? QDir::cleanPath(xdg) : QDir::homePath() + "/.config";
}

QByteArray kdeglobalsDigest(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() || info.isSymLink() || !info.isFile() || info.size() > 2 * 1024 * 1024)
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
}

int configuredIdlePollMs()
{
    bool ok = false;
    const int value = qEnvironmentVariable("PRISM_MONET_POLL_MS").toInt(&ok);
    if (!ok) return 30000;
    return std::clamp(value, 1000, 300000);
}

bool isStableOutcome(const QString &outcome)
{
    return outcome == "APPLIED" || outcome == "SLOTS_PUBLISHED" || outcome == "UNCHANGED"
        || outcome == "UNCHANGED_COLORS" || outcome == "MANUAL_CHANGE_PRESERVED"
        || outcome == "SELECTION_UNKNOWN" || outcome == "SOURCE_UNSUPPORTED"
        || outcome == "SOURCE_UNAVAILABLE";
}

} // namespace

class LiveController final : public QObject {
    Q_OBJECT
public:
    LiveController(QString connector, bool watch)
        : connector_(std::move(connector)), watch_(watch) {
        debounce_.setSingleShot(true);
        debounce_.setInterval(350);
        connect(&debounce_, &QTimer::timeout, this, [this] { scan("debounce"); });
        connect(&timer_, &QTimer::timeout, this, [this] { scan("poll"); });
        dayNightTimer_.setSingleShot(true);
        connect(&dayNightTimer_, &QTimer::timeout, this, [this] {
            if (!stopping_ && watch_) {
                qInfo().noquote() << "DAYNIGHT_TRANSITION_TIMER";
                debounce_.start();
            }
        });
        slideshowProbeTimer_.setInterval(1000);
        connect(&slideshowProbeTimer_, &QTimer::timeout, this, [this] { probeSlideshowSlide(); });
        if (watch_) {
            idlePollMs_ = configuredIdlePollMs();
            activePollMs_ = std::min(idlePollMs_, 5000);
            dbusConnected_ = QDBusConnection::sessionBus().connect(kService, kPath, kIface,
                    "wallpaperChanged", this, SLOT(onWallpaperChanged(uint)));
            if (dbusConnected_) {
                dayNightProvider_ = std::make_unique<KDarkLightScheduleProvider>();
                connect(dayNightProvider_.get(), &KDarkLightScheduleProvider::scheduleChanged, this, [this] {
                    dayNightLiveReady_ = true;
                    if (!stopping_ && watch_) {
                        qInfo().noquote() << "DAYNIGHT_SCHEDULE_CHANGED";
                        debounce_.start();
                    }
                });
            }
            setupConfigWatcher();
            timer_.start(activePollMs_);
        }
        clock_.start();
        connect(&producer_, &QProcess::started, this, [this] {
            qInfo().noquote() << "PRODUCER_STARTED" << active_.digest << producer_.processId() << active_.id;
        });
        connect(&producer_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            finishProducer(code, status);
        });
        connect(&producer_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) finishProducer(-1, QProcess::NormalExit);
        });
        connect(&prewarm_, &QProcess::started, this, [this] {
            qInfo().noquote() << "PREWARM_STARTED" << prewarmGeneration_ << prewarm_.processId();
        });
        connect(&prewarm_, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            finishPrewarm(code, status);
        });
        connect(&prewarm_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart) finishPrewarm(-1, QProcess::NormalExit);
        });
        QTimer::singleShot(0, this, [this] { scan("startup"); });
    }

    void stop() {
        if (stopping_) return;
        stopping_ = true;
        timer_.stop();
        debounce_.stop();
        preemptPrewarm("controller_stop");
        if (producer_.state() == QProcess::NotRunning && prewarm_.state() == QProcess::NotRunning) {
            QCoreApplication::quit();
            return;
        }
        // Stay comfortably within systemd TimeoutStopSec=15s if a producer is mid-flight.
        QTimer::singleShot(8000, this, [this] {
            if (producer_.state() != QProcess::NotRunning) {
                producer_.terminate();
                if (!producer_.waitForFinished(1500) && producer_.state() != QProcess::NotRunning) {
                    producer_.kill();
                    producer_.waitForFinished(500);
                }
            }
            QCoreApplication::quit();
        });
    }
public slots:
    void onWallpaperChanged(uint) { if (!stopping_) debounce_.start(); }
private:
    void record(const QString &status, const QString &detail = {}) {
        if (status == lastStatus_ && detail == lastDetail_) return;
        lastStatus_ = status;
        lastDetail_ = detail;
        qInfo().noquote() << status << detail;
        try {
            const QJsonObject row{{"release", kRelease}, {"status", status}, {"detail", detail},
                {"at", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)}};
            Desktop::writeFile(stateDir() + "/status.json", QJsonDocument(row).toJson());
        } catch (const std::exception &error) {
            qWarning("%s", error.what());
        }
    }
    void scan(const char *origin) {
        if (!active_.id.isEmpty() && !active_.timedOut && clock_.elapsed() >= active_.deadline
                && producer_.state() != QProcess::NotRunning) {
            active_.timedOut = true;
            producer_.kill();
        }
        const auto id = ++scanId_;
        qInfo().noquote() << "SCAN" << id << origin;
        int result = 0;
        QString outcome;
        try {
            if (Desktop::recoverPending()) {
                selection_ = {};
                selectionRevision_.clear();
                outcome = "RECONCILED";
                qInfo().noquote() << "SCAN_RESULT" << id << outcome;
                record(outcome);
                if (!watch_) {
                    QCoreApplication::exit(0);
                    return;
                }
                refreshConfigWatchState();
                updatePollInterval(false);
                return;
            }
            const KDarkLightSchedule liveSched =
                (dayNightProvider_ && dayNightLiveReady_) ? dayNightProvider_->schedule() : KDarkLightSchedule();
            const auto *schedPtr = liveSched.cycles().isEmpty() ? nullptr : &liveSched;
            const auto source = wallpaper(connector_, schedPtr);
            armDayNightTimer(source.nextDayNightSwitchUtc);
            updateSlideshowProbe(source);
            const auto fingerprint = digestFile(source.path);
            qInfo().noquote() << "SCAN_ASSET" << id << fingerprint;
            if (fingerprint.isEmpty()) {
                selection_ = {};
                selectionRevision_.clear();
                outcome = "SOURCE_UNAVAILABLE";
                qInfo().noquote() << "SCAN_RESULT" << id << outcome;
                record(outcome, source.unavailable.isEmpty()
                    ? QString("Nessun wallpaper locale leggibile e determinabile per l'output")
                    : source.unavailable);
                result = 10;
            } else {
                const auto recipe = catalogPolicy();
                const auto recipeId = recipeIdentity(recipe);
                const auto observed = Desktop::observeSelection();
                if (observed.id != selection_.id) {
                    selectionRevision_ = !selection_.id.isEmpty() && !observed.id.isEmpty()
                        ? observed.revision : QString();
                } else if (observed.path != selection_.path || observed.revision != selection_.revision) {
                    selectionRevision_.clear();
                }
                selection_ = observed;
                if (!isSupportedStaticAssetFile(source.path)) {
                    outcome = "SOURCE_UNSUPPORTED";
                    qInfo().noquote() << "SCAN_RESULT" << id << outcome;
                    record(outcome, source.path);
                    result = 10;
                } else {
                    const auto applied = generate(source, fingerprint, observed, recipe, recipeId);
                    outcome = applied;
                    qInfo().noquote() << "SCAN_RESULT" << id << applied << fingerprint;
                    if (applied != "UNCHANGED") record(applied, source.path);
                }
            }
        } catch (const std::exception &error) {
            selection_ = {};
            selectionRevision_.clear();
            outcome = "ERROR";
            qInfo().noquote() << "SCAN_RESULT" << id << outcome;
            record(outcome, QString::fromUtf8(error.what()));
            result = 20;
        }
        if (!watch_) {
            QCoreApplication::exit(result);
            return;
        }
        refreshConfigWatchState();
        lastOutcomeStable_ = isStableOutcome(outcome);
        updatePollInterval(lastOutcomeStable_);
    }
    struct Retry {
        QString asset;
        QString status;
        int series = 0;
        qint64 due = 0;
        QByteArray evidence;
    };
    struct Attempt {
        QString id, key, digest, generation, asset, request;
        qint64 deadline = 0;
        bool timedOut = false;
    };

    static qint64 delay(const QString &status, int series) {
        if (status == "TEMPORARY") {
            constexpr qint64 delays[] = {5000, 15000, 30000, 60000};
            return delays[std::clamp(series, 1, 4) - 1];
        }
        return 5000;
    }

    void finishProducer(int code, QProcess::ExitStatus exitStatus) {
        if (active_.id.isEmpty()) return;
        const auto attempt = std::exchange(active_, {});
        const auto output = producer_.readAllStandardOutput();
        const auto errors = producer_.readAllStandardError();
        const auto row = QJsonDocument::fromJson(output).object();
        auto status = row.value("status").toString();
        QString reason = row.value("reason").toString();
        const bool related = row.value("attempt_id").toString() == attempt.id
            && row.value("source_sha256").toString() == attempt.digest
            && row.value("generation").toString() == attempt.generation
            && row.value("asset").toString() == attempt.asset;
        if (attempt.timedOut || code == -1) {
            status = "TEMPORARY";
            reason = attempt.timedOut ? "launcher_timeout" : "failed_to_start";
        } else if (!related || exitStatus != QProcess::NormalExit
                   || !((code == 0 && (status == "READY" || status == "BUSY"))
                        || (code == 2 && (status == "TEMPORARY" || status == "INVALID" || status == "UNKNOWN")))) {
            status = "UNKNOWN";
            reason = "invalid_launcher_outcome";
        }
        if (status == "READY") {
            try {
                catalogSchemes(attempt.digest, catalogPolicy());
            } catch (const std::runtime_error &error) {
                status = QByteArray(error.what()) == "MISSING" ? "UNKNOWN" : "INVALID";
                reason = "ready_lookup_rejected";
            }
        }
        auto &retry = retries_[attempt.key];
        if (status != "BUSY") {
            const int consecutive = retry.status == status ? retry.series + 1 : 1;
            const int persisted = related && row.value("status").toString() == status
                ? row.value("series").toInt() : 0;
            retry.status = status;
            retry.series = std::min(1000000, std::max(consecutive, persisted));
            if (status == "INVALID") retry.evidence = requestEvidence(attempt.request);
        }
        retry.due = clock_.elapsed() + delay(status, retry.series);
        qInfo().noquote() << "PRODUCER_OUTCOME" << attempt.digest << attempt.generation
                          << attempt.id << status << reason << retry.series << retry.due << code;
        if (!output.isEmpty()) qInfo().noquote() << output.trimmed().left(8192);
        if (!errors.isEmpty()) qWarning().noquote() << errors.trimmed().left(4096);
        if (stopping_ && prewarm_.state() == QProcess::NotRunning) {
            QCoreApplication::quit();
            return;
        }
        if (!stopping_ && watch_ && status == "READY")
            debounce_.start();
    }

    void preemptPrewarm(const char *reason) {
        if (prewarm_.state() == QProcess::NotRunning) return;
        qInfo().noquote() << "PREWARM_PREEMPT" << reason << prewarm_.processId();
        prewarm_.terminate();
        if (!prewarm_.waitForFinished(2000) && prewarm_.state() != QProcess::NotRunning) {
            prewarm_.kill();
            prewarm_.waitForFinished(1000);
        }
    }

    void finishPrewarm(int code, QProcess::ExitStatus exitStatus) {
        const auto output = prewarm_.readAllStandardOutput();
        const auto errors = prewarm_.readAllStandardError();
        const auto row = QJsonDocument::fromJson(output).object();
        const auto status = row.value("status").toString(code == 3 ? "PREEMPTED" : (code == 0 ? "COMPLETED" : "ERROR"));
        qInfo().noquote() << "PREWARM_OUTCOME" << prewarmGeneration_ << status << code
                          << "produced=" + QString::number(row.value("produced").toInt())
                          << "reused=" + QString::number(row.value("reused_ready").toInt())
                          << "remaining=" + QString::number(row.value("remaining").toInt());
        if (!errors.isEmpty()) qWarning().noquote() << errors.trimmed().left(4096);
        if (exitStatus == QProcess::NormalExit && code == 0 && status == "COMPLETED") {
            prewarmCompletedKey_ = prewarmActiveKey_;
        } else {
            // Allow resuming on a later READY scan after preemption or transient failure.
            prewarmNextDue_ = clock_.elapsed() + (status == "PREEMPTED" ? 5000 : 30000);
        }
        prewarmGeneration_.clear();
        prewarmActiveKey_.clear();
        if (stopping_ && producer_.state() == QProcess::NotRunning) {
            QCoreApplication::quit();
            return;
        }
        if (!stopping_ && watch_)
            updatePollInterval(lastOutcomeStable_);
    }

    void maybeStartPrewarm(const QString &generation, const QString &targetSize,
                           const QStringList &extraDirs = {}) {
        if (stopping_ || !watch_) return;
        if (qEnvironmentVariable("PRISM_MONET_PREWARM_ENABLED") == "0") return;
        if (!active_.id.isEmpty() || producer_.state() != QProcess::NotRunning) return;
        if (prewarm_.state() != QProcess::NotRunning) return;
        const auto effectiveTarget = targetSize.isEmpty() ? QStringLiteral("2560x1600") : targetSize;
        const auto key = generation + '|' + effectiveTarget + '|' + galleryFingerprint(extraDirs);
        if (prewarmCompletedKey_ == key) return;
        if (clock_.elapsed() < prewarmNextDue_) return;
        const auto prewarmBin = qEnvironmentVariable("PRISM_MONET_PREWARM");
        if (prewarmBin.isEmpty() || !QDir::isAbsolutePath(prewarmBin) || !QFileInfo(prewarmBin).isExecutable())
            return;
        const auto queue = qEnvironmentVariable("PRISM_MONET_QUEUE");
        if (!QDir::isAbsolutePath(queue) || !QDir().mkpath(queue)) return;
        QStringList args{
            "--catalog", qEnvironmentVariable("PRISM_MONET_CATALOG"),
            "--queue", queue,
            "--policy", qEnvironmentVariable("PRISM_MONET_RECIPE"),
            "--build", qEnvironmentVariable("PRISM_MONET_BUILD"),
            "--resolver", qEnvironmentVariable("PRISM_MONET_HELPERS") + "/resolver",
            "--launcher", qEnvironmentVariable("PRISM_MONET_LAUNCHER"),
            "--worker", qEnvironmentVariable("PRISM_MONET_WORKER"),
            "--target", effectiveTarget,
            "--low-priority"
        };
        const auto galleryDir = qEnvironmentVariable("PRISM_MONET_PREWARM_GALLERY_DIR");
        if (!galleryDir.isEmpty()) args << "--gallery-dir" << galleryDir;
        else {
            for (const auto &extra : extraDirs)
                args << "--extra-gallery-dir" << extra;
        }
        prewarmGeneration_ = generation;
        prewarmActiveKey_ = key;
        prewarm_.setProgram(prewarmBin);
        prewarm_.setArguments(args);
        qInfo().noquote() << "PREWARM_LAUNCH" << generation << effectiveTarget;
        prewarm_.start();
    }

    QString considerProduction(const WallpaperSource &source, const QString &fingerprint,
                               const QString &generation) {
        if (stopping_ || !active_.id.isEmpty() || producer_.state() != QProcess::NotRunning)
            return "CATALOG_RUNNING";
        // Strict INTERACTIVE > PREWARM priority: preempt background prewarm immediately.
        preemptPrewarm("interactive_requested");
        const auto queue = qEnvironmentVariable("PRISM_MONET_QUEUE");
        require(QDir::isAbsolutePath(queue), "QUEUE_PATH_INVALID");
        require(QDir().mkpath(queue), "QUEUE_UNAVAILABLE");
        const auto request = QDir(queue).filePath(fingerprint + ".json");
        const auto key = generation + '/' + fingerprint;
        const auto now = clock_.elapsed();
        if (!retries_.contains(key)) {
            Retry initial;
            initial.asset = source.path;
            const auto receipt = QDir(queue).filePath("esiti/" + fingerprint + ".json");
            if (QFileInfo::exists(receipt) && !QFileInfo(receipt).isSymLink()) {
                // A malformed receipt is classified by the launcher under its lock.
                try {
                    const auto previous = readObject(receipt);
                    const auto status = previous.value("status").toString();
                    if (previous.value("asset").toString() == source.path
                        && previous.value("generation").toString() == generation
                        && previous.value("source_sha256").toString() == fingerprint
                        && (status == "TEMPORARY" || status == "UNKNOWN")) {
                        initial.status = status;
                        initial.series = std::clamp(previous.value("series").toInt(), 1, 1000000);
                        initial.due = now + delay(status, initial.series);
                    }
                } catch (const std::runtime_error &) {}
            }
            retries_.insert(key, initial);
        }
        auto &retry = retries_[key];
        const bool changed = retry.asset != source.path || (
            retry.status == "INVALID" && retry.evidence != requestEvidence(request));
        if (changed) {
            retry = Retry{};
            retry.asset = source.path;
        }
        if (retry.status == "INVALID" || (retry.status == "UNKNOWN" && retry.series >= 3))
            return "CATALOG_BLOCKED";
        if (now < retry.due) return "CATALOG_WAIT";
        const auto launcher = qEnvironmentVariable("PRISM_MONET_LAUNCHER");
        require(QDir::isAbsolutePath(launcher), "LAUNCHER_PATH_INVALID");
        active_ = {QUuid::createUuid().toString(QUuid::WithoutBraces), key, fingerprint,
                   generation, source.path, request, now + 140000};
        producer_.setProgram(launcher);
        producer_.setArguments({request, qEnvironmentVariable("PRISM_MONET_CATALOG"),
                                qEnvironmentVariable("PRISM_MONET_RECIPE"),
                                qEnvironmentVariable("PRISM_MONET_BUILD"),
                                "--worker", qEnvironmentVariable("PRISM_MONET_WORKER"),
                                "--asset", source.path, "--generation", generation,
                                "--attempt-id", active_.id});
        qInfo().noquote() << "PRODUCER_LAUNCH" << fingerprint << generation
                          << active_.id << now << source.path;
        producer_.start();
        return "CATALOG_PENDING";
    }

    QString generate(const WallpaperSource &source, const QString &fingerprint,
                     const Desktop::SelectionObservation &observed, const QJsonObject &recipe, const QString &recipeId) {
        const auto stillCurrent = [&] {
            const KDarkLightSchedule liveSched =
                (dayNightProvider_ && dayNightLiveReady_) ? dayNightProvider_->schedule() : KDarkLightSchedule();
            const auto *schedPtr = liveSched.cycles().isEmpty() ? nullptr : &liveSched;
            const auto current = wallpaper(connector_, schedPtr);
            return current == source && digestFile(current.path) == fingerprint
                && catalogPolicy() == recipe;
        };
        Schemes schemes;
        try {
            schemes = catalogSchemes(fingerprint, recipe);
        } catch (const std::runtime_error &error) {
            if (QByteArray(error.what()) != "MISSING") throw;
            require(stillCurrent(), "STALE_BEFORE_REQUEST");
            return considerProduction(source, fingerprint, recipe.value("generation").toString());
        }
        // Current wallpaper is confirmed READY in the catalog: safe to schedule low-priority prewarm.
        maybeStartPrewarm(recipe.value("generation").toString(), source.targetSize, source.slideshowDirs);
        // The catalog can become READY without a trustworthy KDE selection.
        if (observed.id.isEmpty()) return "SELECTION_UNKNOWN";
        const auto result = Desktop::apply(fingerprint, recipeId, observed, selectionRevision_,
                                           schemes.light, schemes.dark, stillCurrent);
        selectionRevision_.clear();
        if (result == "SELECTION_CHANGED" || result == "SELECTION_UNKNOWN" || result == "RECONCILED")
            selection_ = {};
        return result;
    }
    void setupConfigWatcher() {
        configDir_ = configHomeDir();
        kdeglobalsPath_ = QDir(configDir_).filePath("kdeglobals");
        potdDir_ = cacheHomeDir() + QStringLiteral("/plasma_engine_potd");
        if (QDir(configDir_).exists())
            configWatcher_.addPath(configDir_);
        if (QFileInfo::exists(kdeglobalsPath_) && !QFileInfo(kdeglobalsPath_).isSymLink())
            configWatcher_.addPath(kdeglobalsPath_);
        lastKdeglobalsDigest_ = kdeglobalsDigest(kdeglobalsPath_);
        connect(&configWatcher_, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
            onConfigActivity();
        });
        connect(&configWatcher_, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
            onConfigActivity();
        });
        if (QDir(potdDir_).exists())
            potdWatcher_.addPath(potdDir_);
        connect(&potdWatcher_, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
            if (!stopping_ && watch_) {
                qInfo().noquote() << "POTD_CACHE_CHANGED" << potdDir_;
                debounce_.start();
            }
        });
    }

    void refreshConfigWatchState() {
        if (!watch_) return;
        if (!configDir_.isEmpty() && QDir(configDir_).exists()
            && !configWatcher_.directories().contains(configDir_)) {
            configWatcher_.addPath(configDir_);
        }
        if (!kdeglobalsPath_.isEmpty() && QFileInfo::exists(kdeglobalsPath_)
            && !QFileInfo(kdeglobalsPath_).isSymLink()
            && !configWatcher_.files().contains(kdeglobalsPath_)) {
            configWatcher_.addPath(kdeglobalsPath_);
        }
        if (!potdDir_.isEmpty() && QDir(potdDir_).exists()
            && !potdWatcher_.directories().contains(potdDir_)) {
            potdWatcher_.addPath(potdDir_);
        }
        lastKdeglobalsDigest_ = kdeglobalsDigest(kdeglobalsPath_);
    }

    void onConfigActivity() {
        if (stopping_ || !watch_) return;
        if (QFileInfo::exists(kdeglobalsPath_) && !QFileInfo(kdeglobalsPath_).isSymLink()
            && !configWatcher_.files().contains(kdeglobalsPath_)) {
            configWatcher_.addPath(kdeglobalsPath_);
        }
        const auto current = kdeglobalsDigest(kdeglobalsPath_);
        if (current == lastKdeglobalsDigest_) return;
        lastKdeglobalsDigest_ = current;
        qInfo().noquote() << "CONFIG_CHANGED kdeglobals";
        debounce_.start();
    }

    void updateSlideshowProbe(const WallpaperSource &source) {
        const bool isSlideshow = watch_ && !stopping_ && dbusConnected_
            && source.binding.value("plugin").toString() == QLatin1String("org.kde.slideshow")
            && source.binding.contains("screen") && !source.binding.value("owner").toString().isEmpty();
        if (!isSlideshow) {
            slideshowActive_ = false;
            slideshowProbeTimer_.stop();
            return;
        }
        slideshowActive_ = true;
        slideshowOwner_ = source.binding.value("owner").toString();
        slideshowScreen_ = static_cast<uint>(source.binding.value("screen").toInt(0));
        slideshowLastImage_ = source.binding.value("image").toString();
        if (!slideshowProbeTimer_.isActive())
            slideshowProbeTimer_.start();
    }

    void probeSlideshowSlide() {
        if (!watch_ || stopping_ || !dbusConnected_ || !slideshowActive_ || slideshowProbeInFlight_)
            return;
        if (debounce_.isActive() || producer_.state() != QProcess::NotRunning)
            return;
        auto msg = QDBusMessage::createMethodCall(
            slideshowOwner_, QStringLiteral("/PlasmaShell"),
            QStringLiteral("org.kde.PlasmaShell"), QStringLiteral("wallpaper"));
        msg.setArguments({slideshowScreen_});
        msg.setAutoStartService(false);
        msg.setInteractiveAuthorizationAllowed(false);
        slideshowProbeInFlight_ = true;
        auto pending = QDBusConnection::sessionBus().asyncCall(msg, 1000);
        auto *watcher = new QDBusPendingCallWatcher(pending, this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            slideshowProbeInFlight_ = false;
            const auto reply = w->reply();
            w->deleteLater();
            if (!watch_ || stopping_ || !slideshowActive_) return;
            if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().size() != 1) {
                // Owner may have restarted; fall back to full scan to rebind cleanly.
                debounce_.start();
                return;
            }
            const QVariant v = reply.arguments().front();
            QVariantMap map;
            if (v.metaType() == QMetaType::fromType<QDBusArgument>())
                map = qdbus_cast<QVariantMap>(v.value<QDBusArgument>());
            else
                map = v.toMap();
            const QString plugin = map.value(QStringLiteral("wallpaperPlugin")).toString();
            const QString image = map.value(QStringLiteral("Image")).toString();
            if (plugin != QLatin1String("org.kde.slideshow") || image != slideshowLastImage_) {
                slideshowLastImage_ = image;
                qInfo().noquote() << "SLIDESHOW_CHANGED" << plugin << image;
                scan("slideshow");
            }
        });
    }

    void armDayNightTimer(const QDateTime &nextSwitchUtc) {
        if (!watch_ || stopping_ || !nextSwitchUtc.isValid()) {
            dayNightTimer_.stop();
            return;
        }
        const qint64 deltaMs = QDateTime::currentDateTimeUtc().msecsTo(nextSwitchUtc) + 500;
        // Cap single-shot sleep to 1 hour so suspend/resume and DST changes are always caught promptly.
        const int waitMs = static_cast<int>(std::clamp<qint64>(deltaMs, 1000, 3600LL * 1000LL));
        dayNightTimer_.start(waitMs);
    }

    void updatePollInterval(bool stable) {
        if (!watch_ || stopping_) return;
        const bool canUseIdle = (dbusConnected_ || !qEnvironmentVariableIsEmpty("PRISM_MONET_POLL_MS"))
            && stable
            && producer_.state() == QProcess::NotRunning
            && prewarm_.state() == QProcess::NotRunning;
        const int target = canUseIdle ? idlePollMs_ : activePollMs_;
        if (timer_.interval() != target) {
            timer_.setInterval(target);
            qInfo().noquote() << "POLL_INTERVAL" << target;
        }
    }

    Desktop::SelectionObservation selection_;
    QString selectionRevision_;
    QProcess producer_;
    QProcess prewarm_;
    QString prewarmGeneration_;
    QString prewarmActiveKey_;
    QString prewarmCompletedKey_;
    qint64 prewarmNextDue_ = 0;
    QElapsedTimer clock_;
    QHash<QString, Retry> retries_;
    Attempt active_;
    bool stopping_ = false;
    bool dbusConnected_ = false;
    bool lastOutcomeStable_ = false;
    int idlePollMs_ = 30000;
    int activePollMs_ = 5000;
    quint64 scanId_ = 0;
    QString connector_;
    bool watch_;
    QString lastStatus_;
    QString lastDetail_;
    QFileSystemWatcher configWatcher_;
    QFileSystemWatcher potdWatcher_;
    std::unique_ptr<KDarkLightScheduleProvider> dayNightProvider_;
    bool dayNightLiveReady_ = false;
    QString configDir_;
    QString potdDir_;
    QString kdeglobalsPath_;
    QByteArray lastKdeglobalsDigest_;
    QTimer debounce_;
    QTimer dayNightTimer_;
    QTimer slideshowProbeTimer_;
    QTimer timer_;
    bool slideshowActive_ = false;
    bool slideshowProbeInFlight_ = false;
    QString slideshowOwner_;
    uint slideshowScreen_ = 0;
    QString slideshowLastImage_;
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    app.setApplicationName("prism-monet");
    app.setApplicationVersion(kRelease);
    QCommandLineParser options;
    options.setApplicationDescription("PRISM Monet · Plasma Wayland");
    options.addHelpOption();
    options.addVersionOption();
    options.addOptions({
        {"watch", "Follow the current wallpaper in the dedicated user service"},
        {"restore", "Restore the colors recorded by PRISM Monet after stopping its service"},
        {"prewarm", "Pre-catalog missing static gallery wallpapers at low priority (on-demand)"},
        {"dry-run", "With --prewarm, report declarative diff without producing records"},
        {"target", "With --prewarm, target display resolution WxH (default 2560x1600)", "WxH", "2560x1600"},
        {"gallery-dir", "With --prewarm, explicit wallpaper gallery directory (repeatable)", "dir"}
    });
    options.process(app);
    const bool watch = options.isSet("watch");
    const bool restore = options.isSet("restore");
    const bool prewarm = options.isSet("prewarm");
    if ((int(watch) + int(restore) + int(prewarm)) != 1 || !options.positionalArguments().isEmpty())
        options.showHelp(2);
    umask(0077);
    try {
        require(getuid() != 0, "Eseguire come utente Plasma");
        if (prewarm) {
            const auto prewarmBin = qEnvironmentVariable("PRISM_MONET_PREWARM");
            require(QDir::isAbsolutePath(prewarmBin) && QFileInfo(prewarmBin).isExecutable(),
                    "Helper prewarm non disponibile");
            QStringList args{
                "--catalog", qEnvironmentVariable("PRISM_MONET_CATALOG"),
                "--queue", qEnvironmentVariable("PRISM_MONET_QUEUE"),
                "--policy", qEnvironmentVariable("PRISM_MONET_RECIPE"),
                "--build", qEnvironmentVariable("PRISM_MONET_BUILD"),
                "--resolver", qEnvironmentVariable("PRISM_MONET_HELPERS") + "/resolver",
                "--launcher", qEnvironmentVariable("PRISM_MONET_LAUNCHER"),
                "--worker", qEnvironmentVariable("PRISM_MONET_WORKER"),
                "--target", options.value("target"),
                "--low-priority"
            };
            if (options.isSet("dry-run")) args << "--dry-run";
            for (const auto &dir : options.values("gallery-dir"))
                args << "--gallery-dir" << dir;
            QProcess proc;
            proc.setProcessChannelMode(QProcess::ForwardedChannels);
            proc.start(prewarmBin, args);
            require(proc.waitForStarted(5000), "Avvio prewarm fallito");
            proc.waitForFinished(-1);
            return proc.exitStatus() == QProcess::NormalExit ? proc.exitCode() : 2;
        }
        require(QDir().mkpath(stateDir()), "Directory di stato non disponibile");
        QLockFile singleton(stateDir() + "/controller.lock");
        require(singleton.tryLock(0), "PRISM Monet già in esecuzione");
        if (restore) {
            qInfo().noquote() << Desktop::restore();
            return 0;
        }
        require(qEnvironmentVariableIsSet("INVOCATION_ID"), "Avviare l'unità utente prism-monet.service");
        require(!qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
             && QDBusConnection::sessionBus().isConnected(), "Sessione Wayland/D-Bus non disponibile");
        const auto settings = stateDir() + "/settings.json";
        const auto configured = QFileInfo::exists(settings)
            ? readObject(settings).value("output").toString() : QString();
        LiveController controller(configured, true);
        std::unique_ptr<QSocketNotifier> signalNotifier;
        if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, gSignalFd) == 0) {
            struct sigaction sa{};
            sa.sa_handler = handlePosixSignal;
            sigemptyset(&sa.sa_mask);
            sa.sa_flags = SA_RESTART;
            ::sigaction(SIGTERM, &sa, nullptr);
            ::sigaction(SIGINT, &sa, nullptr);
            signalNotifier = std::make_unique<QSocketNotifier>(gSignalFd[1], QSocketNotifier::Read);
            QObject::connect(signalNotifier.get(), &QSocketNotifier::activated, &controller, [&controller] {
                char buf[16];
                const ssize_t n = ::read(gSignalFd[1], buf, sizeof(buf));
                if (n > 0) {
                    qInfo().noquote() << "SIGNAL_STOP" << int(buf[0]);
                    controller.stop();
                }
            });
        }
        const int rc = app.exec();
        if (gSignalFd[0] >= 0) { ::close(gSignalFd[0]); gSignalFd[0] = -1; }
        if (gSignalFd[1] >= 0) { ::close(gSignalFd[1]); gSignalFd[1] = -1; }
        return rc;
    } catch (const std::exception &error) {
        qCritical("%s", error.what());
        return 1;
    }
}

#include "prism-monet-live.moc"
