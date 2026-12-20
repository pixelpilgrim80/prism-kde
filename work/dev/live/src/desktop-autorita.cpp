// SPDX-License-Identifier: GPL-3.0-or-later
#include "desktop.h"

#include <KConfig>
#include <KConfigGroup>
#include <kconfig_version.h>
#include <QColor>
#include <QCryptographicHash>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>

#include <cerrno>
#include <fcntl.h>
#include <memory>
#include <vector>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdexcept>

namespace Desktop {
namespace {
void require(bool ok, const QString &message)
{
    if (!ok) throw std::runtime_error(message.toStdString());
}

QString stateHome()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
}

QString configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/kdeglobals";
}

QString catalogPath(const QString &id)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
           + "/color-schemes/" + id + ".colors";
}

class Flock {
public:
    explicit Flock(const QString &path)
    {
        const auto name = QFile::encodeName(path);
        fd_ = open(name.constData(), O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK, 0600);
        struct stat opened{}, named{};
        if (fd_ >= 0 && fstat(fd_, &opened) == 0 && S_ISREG(opened.st_mode)
            && opened.st_uid == getuid() && opened.st_nlink == 1
            && (opened.st_mode & 0777) == 0600 && flock(fd_, LOCK_EX | LOCK_NB) == 0
            && lstat(name.constData(), &named) == 0
            && opened.st_dev == named.st_dev && opened.st_ino == named.st_ino)
            return;
        if (fd_ >= 0) close(fd_);
        require(false, "Autorità occupata o lock non valido: " + path);
    }
    Flock(const Flock &) = delete;
    Flock &operator=(const Flock &) = delete;
    ~Flock() { close(fd_); }
private:
    int fd_ = -1;
};

void privateDirectory(const QString &path)
{
    require(QDir().mkpath(path), "Impossibile creare " + path);
    const auto name = QFile::encodeName(path);
    struct stat info{};
    require(lstat(name.constData(), &info) == 0 && S_ISDIR(info.st_mode)
            && info.st_uid == getuid() && (info.st_mode & 0777) == 0700
            && QFileInfo(path).canonicalFilePath() == path,
            "Directory di autorità non valida: " + path);
}

QJsonObject object(const QString &path)
{
    const auto bytes = readFile(path);
    if (bytes.isNull()) return {};
    const auto document = QJsonDocument::fromJson(bytes);
    require(document.isObject() && !document.object().isEmpty(), "Journal non valido: " + path);
    return document.object();
}

void legacyUnits()
{
    QProcess process;
    process.start("/usr/bin/systemctl", {"--user", "list-units", "--all", "--plain",
                  "--no-legend", "--no-pager", "monet-kde@*.service",
                  "monet-kde-static-follow.service", "prism-kde-auto-follow.service",
                  "prism-monet-live.service", "prism-monet-alpha.service"});
    require(process.waitForFinished(4000) && process.exitStatus() == QProcess::NormalExit
            && process.exitCode() == 0, "Verifica delle unità writer precedenti fallita");
    for (const auto &line : process.readAllStandardOutput().split('\n')) {
        const auto fields = line.simplified().split(' ');
        require(fields.size() < 3 || fields.at(2) == "inactive" || fields.at(2) == "failed",
                "Writer precedente attivo: " + QString::fromUtf8(fields.front()));
    }
}

bool existsEntry(const QString &path)
{
    struct stat info{};
    if (lstat(QFile::encodeName(path).constData(), &info) == 0) return true;
    require(errno == ENOENT, "Impossibile verificare: " + path);
    return false;
}

QStringList entries(const QString &path, const QStringList &filters = {"*"})
{
    QDir directory(path);
    require(directory.isReadable(), "Directory non leggibile: " + path);
    return directory.entryList(filters, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
}

QByteArray readLegacyFile(const QString &path, mode_t forbidden, qint64 limit)
{
    struct stat info{};
    require(lstat(QFile::encodeName(path).constData(), &info) == 0 &&
            S_ISREG(info.st_mode) && info.st_uid == getuid() && info.st_nlink == 1 &&
            !(info.st_mode & forbidden) && info.st_size <= limit,
            "File legacy non regolare, non privato o troppo grande: " + path);
    return readFile(path);
}

bool sha256String(const QJsonValue &value)
{
    static const QRegularExpression digest("^[0-9a-f]{64}$");
    return digest.match(value.toString()).hasMatch();
}

void legacyProcesses()
{
    const QSet<QByteArray> writers{
        "prism-kde-auto-follow", "autofollow.py", "monet-kde-static-follow",
        "monet-kde-static-follow-cleanup", "monet-kde-theme-controller",
        "prism-kde-wallpaper-bridge", "plasma-apply-colorscheme"};
    for (const auto &pid : entries("/proc")) {
        bool numeric = false;
        pid.toUInt(&numeric);
        if (!numeric) continue;
        const QString process = "/proc/" + pid;
        if (QFileInfo(process).ownerId() != getuid()) continue;
        QFile command(process + "/cmdline");
        if (!command.open(QIODevice::ReadOnly)) {
            require(!existsEntry(process), "Impossibile verificare il processo utente PID " + pid);
            continue;
        }
        const auto args = command.read(8192).split('\0');
        for (const auto &arg : args.mid(0, 3)) {
            const auto name = arg.mid(arg.lastIndexOf('/') + 1);
            require(!writers.contains(name), "Writer concorrente " + QString::fromUtf8(name) + " PID " + pid);
        }
    }
}

void checkLegacyArtifacts(const QString &directory)
{
    static const QRegularExpression archive("^suspended-[0-9a-f]{64}\\.json$");
    for (const auto &name : entries(directory)) {
        require(name == "state.json" || name == "service.lock" || archive.match(name).hasMatch(),
                "Artefatto Auto Follow da riconciliare: " + directory + '/' + name);
    }
    const auto catalog = QFileInfo(catalogPath("PRISM-Auto-Light-A")).absolutePath();
    if (existsEntry(catalog)) {
        const auto staging = entries(catalog, {".prism-auto-*"});
        require(staging.isEmpty(), "Pubblicazione Auto Follow interrotta: " + catalog + '/' + staging.value(0));
    }
}

void migrateSuspended(const QString &path, const QByteArray &original, QJsonObject legacy)
{
    const QSet<QString> schema{"version", "phase", "owned", "mode", "screen", "bus",
        "binding", "digest", "last", "previous", "expected"};
    for (const auto &key : legacy.keys())
        require(schema.contains(key), "Campo Auto Follow v1 da riconciliare: " + key);

    const QString liveJournal = stateHome() + "/prism-monet/desktop.json";
    const auto live = object(liveJournal);
    require(live.isEmpty() || (live["version"].toInt() == 1 && !live.contains("pending")),
            "Journal Live da riconciliare: " + liveJournal);

    const auto expected = legacy["expected"].toObject();
    require(legacy["owned"].isObject() && expected.size() == 2 &&
            expected["scheme"].isString() && !expected["scheme"].toString().isEmpty() &&
            sha256String(expected["config"]),
            "Schema Auto Follow v1 incompleto: controllare owned ed expected in " + path);
    const auto owned = legacy["owned"].toObject();
    const QStringList legacySlots{"PRISM-Auto-Light-A", "PRISM-Auto-Light-B", "PRISM-Auto-Dark-A", "PRISM-Auto-Dark-B"};
    for (const auto &name : owned.keys())
        require(legacySlots.contains(name) && sha256String(owned[name]), "Slot Auto Follow non valido nel journal: " + name);

    QLockFile configLock(configPath() + ".lock");
    require(configLock.tryLock(0), "kdeglobals occupato durante la migrazione Auto Follow");
    const auto configBytes = readLegacyFile(configPath(), 0022, 8 * 1024 * 1024);
    KConfig current("kdeglobals", KConfig::NoGlobals);
    const auto general = current.group("General");
    const QString selected = general.readEntry("ColorScheme", QString());
    static const QRegularExpression schemeId(R"(^[\w .-]+$)");
    require(schemeId.match(selected).hasMatch() && selected.trimmed() == selected &&
            selected != "." && selected != "..", "ColorScheme KDE non identificabile: " + selected);

    int retained = 0;
    for (const auto &name : legacySlots) {
        const auto file = catalogPath(name);
        if (existsEntry(file)) {
            require(owned.contains(name), "Slot Auto Follow senza registrazione: " + file);
            const auto bytes = readLegacyFile(file, 0022, 1024 * 1024);
            require(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex() ==
                    owned[name].toString().toLatin1(), "SHA-256 dello slot Auto Follow divergente: " + file);
            ++retained;
        }
        const auto relative = "color-schemes/" + name + ".colors";
        for (const auto &candidate : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, relative))
            require(candidate == file, "Slot Auto Follow presente in un altro catalogo: " + candidate);
    }

    const bool legacySelected = selected.startsWith("PRISM-Auto-", Qt::CaseInsensitive);
    const bool matchesExpected = selected == expected["scheme"].toString() &&
        QCryptographicHash::hash(configBytes, QCryptographicHash::Sha256).toHex() ==
            expected["config"].toString().toLatin1();
    if (legacySelected || retained != 0) {
        require(retained == owned.size(), "Catalogo Auto Follow parziale: mancano slot registrati");
        require(matchesExpected, "Slot Auto Follow ancora presenti con ColorScheme o kdeglobals divergente dal journal");
        require(!legacySelected || owned.contains(selected), "ColorScheme legacy selezionato senza slot registrato: " + selected);
    }
    const auto selectedFile = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                     "color-schemes/" + selected + ".colors");
    require(!selectedFile.isEmpty(), "Schema KDE selezionato assente dal catalogo: " + selected);
    // Installed schemes may be symlinks. Hash the resolved file KDE will read.
    const auto selectedBytes = readFile(QFileInfo(selectedFile).canonicalFilePath());
    require(!selectedBytes.isNull() && QCryptographicHash::hash(selectedBytes, QCryptographicHash::Sha1).toHex() ==
            general.readEntry("ColorSchemeHash", QString()).toLatin1(),
            "ColorSchemeHash KDE non coincide con lo schema selezionato: " + selected);

    require(readFile(configPath()) == configBytes, "kdeglobals cambiato durante la migrazione Auto Follow");
    const QString archive = QFileInfo(path).absolutePath() + "/suspended-" +
        QString::fromLatin1(QCryptographicHash::hash(original, QCryptographicHash::Sha256).toHex()) + ".json";
    if (!existsEntry(archive)) Desktop::writeFile(archive, original);
    require(readLegacyFile(archive, 0077, 65536) == original,
            "Copia storica Auto Follow divergente: " + archive);
    require(readLegacyFile(path, 0077, 65536) == original,
            "state.json Auto Follow cambiato durante la migrazione");
    legacy["phase"] = "DISARMED";
    Desktop::writeFile(path, QJsonDocument(legacy).toJson());
    require(object(path) == legacy, "Readback DISARMED Auto Follow fallito: " + path);
    qInfo().noquote() << "AUTO_FOLLOW_MIGRATED" << archive;
}

// Same lock order as Auto Follow: service, persistent authority, runtime bridge.
class Authority {
public:
    explicit Authority(bool migrate = false)
        : root_(stateHome() + "/prism-kde-authority"),
          runtime_(qEnvironmentVariable("XDG_RUNTIME_DIR")),
          service_((privateDirectory(root_), privateDirectory(root_ + "/auto-follow"),
                    root_ + "/auto-follow/service.lock")),
          authority_(root_ + "/authority.lock"),
          bridge_((privateDirectory(runtime_), runtime_ + "/prism-kde-wallpaper-bridge.lock"))
    {
        require(!runtime_.isEmpty(), "XDG_RUNTIME_DIR assente");
        const auto pending = runtime_ + "/prism-kde-writer.pending";
        require(!existsEntry(pending), "Intento writer precedente da riconciliare: " + pending);
        const auto staging = entries(root_, {".journal-*"});
        require(staging.isEmpty(), "Journal di autorità interrotto: " + root_ + '/' + staging.value(0));
        const auto exportPath = root_ + "/journal.json";
        const auto exportState = object(exportPath);
        const auto phase = exportState["state"].toString();
        const auto exports = entries(root_, {"export-*"});
        require(!exportState.isEmpty() || exports.isEmpty(),
                "Export di autorità senza journal: " + root_ + '/' + exports.value(0));
        require(exportState.isEmpty() || (exportState["version"].toInt() == 1 &&
                (phase == "REVOKED" || phase == "APPLIED")),
                "Journal dell'autorità da riconciliare: " + exportPath + " (fase " + phase + ')');
        const auto directory = root_ + "/auto-follow";
        checkLegacyArtifacts(directory);
        const auto path = directory + "/state.json";
        legacyUnits();
        if (!existsEntry(path)) return;
        const auto original = readLegacyFile(path, 0077, 65536);
        const auto legacy = QJsonDocument::fromJson(original).object();
        require(legacy["version"].toInt() == 1, "Versione o formato di state.json Auto Follow non valido: " + path);
        const auto legacyPhase = legacy["phase"].toString();
        if (legacyPhase == "DISARMED") return;
        require(migrate && legacyPhase == "SUSPENDED",
                "Auto Follow " + legacyPhase + " da riconciliare in " + path);
        legacyProcesses();
        migrateSuspended(path, original, legacy);
    }
private:
    QString root_;
    QString runtime_;
    Flock service_;
    Flock authority_;
    Flock bridge_;
};

QString journalPath() { return stateDir() + "/desktop.json"; }

const QStringList catalogIds{"PrismMonetLight", "PrismMonetDark"};

constexpr int alternateCount = 32;

QString slotId(const QString &nominal, int index)
{
    return index == 0 ? nominal : nominal + '-' + QString::number(index);
}

bool validSlot(const QString &id)
{
    static const QRegularExpression pattern(
        "^PrismMonet(?:Light|Dark)(?:-(?:[1-9]|[12][0-9]|3[0-2]))?$");
    return pattern.match(id).hasMatch();
}

bool availableSlot(const QString &id)
{
    const auto relative = QStringLiteral("color-schemes/") + id + ".colors";
    for (const auto &directory : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        if (existsEntry(QDir(directory).filePath(relative))) return false;
    }
    return true;
}

QString selectSlot(const QString &nominal, const QJsonObject &files)
{
    for (int index = 0; index <= alternateCount; ++index) {
        const auto id = slotId(nominal, index);
        if (files.contains(id)) return id;
    }
    for (int index = 0; index <= alternateCount; ++index) {
        const auto id = slotId(nominal, index);
        if (availableSlot(id)) return id;
    }
    throw std::runtime_error(("Nessuno slot KDE disponibile: " + nominal).toStdString());
}

QString fileIdentity(const QString &path)
{
    struct stat info{};
    if (lstat(QFile::encodeName(path).constData(), &info) == 0 && S_ISREG(info.st_mode))
        return QString::number(qulonglong(info.st_dev)) + ':' + QString::number(qulonglong(info.st_ino));
    return {};
}

bool isUserScheme(const QString &path)
{
    struct stat status{};
    return lstat(QFile::encodeName(path).constData(), &status) == 0
        && S_ISREG(status.st_mode) && status.st_uid == getuid();
}

QJsonObject pendingTransaction(const QJsonObject &state)
{
    const auto value = state.value("pending");
    // 5.2.3 could persist a null inserted by a read. It contains no undo data.
    if (value.isUndefined() || value.isNull()) return {};

    const auto pending = value.toObject();
    const auto operation = pending.value("operation").toString();
    require(operation == "APPLIED" || operation == "SLOTS_PUBLISHED" || operation == "MANUAL_CHANGE_PRESERVED"
                || operation == "RESTORED" || operation == "RESTORED_SELECTIVELY",
            "Operazione PENDING non valida");
    const auto validatePair = [&](const char *before, const char *after, bool catalog) {
        const auto lhs = pending.value(QLatin1String(before));
        const auto rhs = pending.value(QLatin1String(after));
        const auto from = lhs.toObject();
        const auto to = rhs.toObject();
        require(lhs.isObject() && rhs.isObject() && from.keys() == to.keys(),
                "Mappe PENDING non valide");
        for (const auto &key : from.keys()) {
            require(catalog ? validSlot(key) : key.indexOf('/') > 0 && !key.endsWith('/'),
                    "Chiave PENDING non valida");
            for (const auto &entry : {from.value(key), to.value(key)}) {
                require(entry.isNull() || entry.isString(), "Valore PENDING non valido");
                if (catalog && entry.isString()) {
                    require(static_cast<bool>(QByteArray::fromBase64Encoding(entry.toString().toLatin1(),
                                QByteArray::AbortOnBase64DecodingErrors)),
                            "Payload schema PENDING non valido");
                }
            }
        }
        return !from.isEmpty();
    };
    const bool keys = validatePair("from", "to", false);
    const bool files = validatePair("filesFrom", "filesTo", true);
    require(keys || files, "Transazione PENDING vuota");
    const auto selection = pending.value("selection");
    if (!selection.isUndefined()) {
        require(selection.isObject() && selection.toObject().value("id").isString()
            && selection.toObject().value("path").isString()
            && sha256String(pending.value("before_revision"))
            && sha256String(pending.value("after_revision")), "Contesto PENDING non valido");
    }
    const auto creation = pending.value("creation");
    if (!creation.isUndefined()) {
        require(creation.isObject(), "Provenienza schema PENDING non valida");
        const auto from = pending.value("filesFrom").toObject();
        const auto to = pending.value("filesTo").toObject();
        static const QRegularExpression identity("^[0-9]+:[0-9]+$");
        static const QRegularExpression filename("^\\.prism-monet-owned-[A-Za-z0-9]{6}$");
        const auto entries = creation.toObject();
        for (auto it = entries.begin(); it != entries.end(); ++it) {
            const auto entry = it.value().toObject();
            require(from.value(it.key()).isNull() && to.value(it.key()).isString()
                && identity.match(entry.value("identity").toString()).hasMatch()
                && filename.match(entry.value("staged").toString()).hasMatch(),
                "Provenienza schema PENDING non valida");
        }
        for (const auto &id : from.keys()) {
            require(!from.value(id).isNull() || !to.value(id).isString() || entries.contains(id),
                    "Provenienza schema PENDING assente");
        }
    }
    return pending;
}

QJsonObject journal()
{
    const auto row = object(journalPath());
    require(row.isEmpty() || row["version"].toInt() == 1, "Versione journal sconosciuta");
    const auto files = row.value("catalog").toObject();
    for (const auto &id : files.keys())
        require(validSlot(id) && files.value(id).isString(), "Slot journal non valido: " + id);
    return row;
}

void save(QJsonObject state)
{
    if (pendingTransaction(state).isEmpty()) {
        state.remove("pending");
        state["persistence"] = QStringLiteral("confirmed");
    } else {
        state["persistence"] = QStringLiteral("pending");
    }
    state["version"] = 1;
    writeFile(journalPath(), QJsonDocument(state).toJson());
}

using Values = QJsonObject;
KConfigGroup group(KConfig &config, const QString &path)
{
    const auto parts = path.split('/');
    auto result = config.group(parts.front());
    for (qsizetype i = 1; i < parts.size(); ++i)
        result = result.group(parts.at(i));
    return result;
}

KConfigGroup keyGroup(KConfig &config, const QString &id)
{
    return group(config, id.section('/', 0, -2));
}

QString keyName(const QString &id) { return id.section('/', -1); }

QJsonValue value(KConfig &config, const QString &id)
{
    const auto section = keyGroup(config, id);
    const auto key = keyName(id);
    return section.hasKey(key) ? QJsonValue(section.readEntry(key, QString())) : QJsonValue();
}

Values snapshot(KConfig &config, const Values &keys)
{
    Values result;
    for (const auto &id : keys.keys())
        result[id] = value(config, id);
    return result;
}

QString hash(const QByteArray &data, QCryptographicHash::Algorithm algorithm = QCryptographicHash::Sha256)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, algorithm).toHex());
}

bool notifyChanges(const Values &edits, bool paletteChanged)
{
    auto bus = QDBusConnection::sessionBus();
    auto change = QDBusMessage::createSignal("/KGlobalSettings", "org.kde.KGlobalSettings", "notifyChange");
    change.setArguments({0, 0}); // PaletteChanged
    // ColorsSettings watches KConfig notifications for the wallpaper accent switch.
    auto config = QDBusMessage::createSignal("/kdeglobals", "org.kde.kconfig.notify", "ConfigChanged");
    QHash<QString, QByteArrayList> groups;
    for (const auto &id : edits.keys()) {
        auto groupName = id.section('/', 0, -2);
        groupName.replace('/', QChar(0x1d));
        groups[groupName].append(keyName(id).toUtf8());
    }
    qDBusRegisterMetaType<QByteArrayList>();
    qDBusRegisterMetaType<QHash<QString, QByteArrayList>>();
    config.setArguments({QVariant::fromValue(groups)});
    const bool settingsSent = groups.isEmpty() || bus.send(config);
    const bool paletteSent = !paletteChanged || bus.send(change);
    return settingsSent && paletteSent;
}

Values schemeValues(const QByteArray &bytes, const QString &id)
{
    Values values;
    QString current;
    for (const auto &line : bytes.split('\n')) {
        if (line.startsWith('[')) {
            current = QString::fromUtf8(line.mid(1, line.size() - 2)).replace("][", "/");
            continue;
        }
        const auto eq = line.indexOf('=');
        if (eq > 0 && (current.startsWith("Colors:") || current == "WM"
                      || current == "KDE" || current.startsWith("ColorEffects:")))
            values[current + '/' + QString::fromUtf8(line.left(eq))] = QString::fromUtf8(line.mid(eq + 1));
    }
    values["General/ColorScheme"] = id;
    values["General/ColorSchemeHash"] = hash(bytes, QCryptographicHash::Sha1);
    values["General/accentColorFromWallpaper"] = "false";
    values["General/AccentColor"] = "0,0,0,0";
    values["KDE/frameContrast"] = "0.2";
    values["WM/activeBlend"] = values["WM/activeBackground"];
    values["WM/inactiveBlend"] = values["WM/inactiveBackground"];
    for (const auto &section : {"ColorEffects:Inactive", "ColorEffects:Disabled"}) {
        for (const auto &key : {"Enable", "ChangeSelectionColor", "IntensityEffect", "IntensityAmount",
                                "ColorEffect", "ColorAmount", "Color", "ContrastEffect", "ContrastAmount"}) {
            const QString name = QString::fromLatin1(section) + '/' + key;
            if (!values.contains(name)) values[name] = "";
        }
    }
    return values;
}

Values nativeHeaderProjection(Values desired)
{
    for (const auto &key : {"BackgroundAlternate", "BackgroundNormal", "ForegroundNormal"})
        desired[QString("Colors:Header/Inactive/") + key] = desired.value(QString("Colors:Window/") + key);
    return desired;
}

Values desktopTarget(KConfig &effective, const QByteArray &bytes, const QString &id)
{
    auto target = schemeValues(bytes, id);
    // Plasma may omit both defaults from colorssettings.kcfg: false and transparent.
    // Retain omitted defaults so the apply path doesn't write equivalent settings.
    const QString wallpaperAccentKey = QStringLiteral("General/accentColorFromWallpaper");
    const auto wallpaperAccent = value(effective, wallpaperAccentKey);
    if (wallpaperAccent.isNull())
        target[wallpaperAccentKey] = wallpaperAccent;
    if (wallpaperAccent == target.value(wallpaperAccentKey) && value(effective, "General/AccentColor").isNull())
        target["General/AccentColor"] = QJsonValue();
    return target;
}

QByteArray payload(const QJsonValue &encoded)
{
    return encoded.isNull() ? QByteArray() : QByteArray::fromBase64(encoded.toString().toLatin1());
}

QJsonValue encoded(const QByteArray &data)
{
    return data.isNull() ? QJsonValue() : QJsonValue(QString::fromLatin1(data.toBase64()));
}

void syncDirectory(const QString &path)
{
    const auto directory = QFile::encodeName(path);
    const int fd = open(directory.constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    const bool synced = fd >= 0 && fsync(fd) == 0;
    if (fd >= 0) close(fd);
    require(synced, "Sincronizzazione directory fallita: " + path);
}

void putCatalog(const QString &id, const QByteArray &data, const QJsonValue &expected,
                const QString &prepared = {})
{
    const auto path = catalogPath(id);
    const auto parent = QFileInfo(path).absolutePath();
    require(QDir().mkpath(parent), "Catalogo colori non scrivibile");
    QLockFile lock(path + ".lock");
    require(lock.tryLock(0), "Schema occupato: " + id);
    require((expected.isNull() || isUserScheme(path)) && encoded(readFile(path)) == expected,
            "Schema modificato o non attribuibile: " + id);
    if (data.isNull()) {
        require(QFile::remove(path), "Eliminazione schema fallita: " + path);
        syncDirectory(parent);
    } else if (expected.isNull()) {
        require(availableSlot(id), "Slot KDE non più disponibile: " + id);
        // link refuses to overwrite an entry that appears after the check.
        if (!prepared.isEmpty()) {
            const auto staged = QFile::encodeName(prepared);
            const auto destination = QFile::encodeName(path);
            require(link(staged.constData(), destination.constData()) == 0,
                    "Pubblicazione schema fallita: " + id);
            syncDirectory(parent);
            require(fileIdentity(path) == fileIdentity(prepared)
                    && readFile(path) == data, "Readback schema fallito: " + path);
            return;
        }
        QTemporaryFile temporary(parent + "/.prism-monet-XXXXXX");
        require(temporary.open() && temporary.write(data) == data.size() && temporary.flush()
                && fsync(temporary.handle()) == 0, "Staging schema fallito: " + id);
        const auto staged = QFile::encodeName(temporary.fileName());
        const auto destination = QFile::encodeName(path);
        require(link(staged.constData(), destination.constData()) == 0, "Pubblicazione schema fallita: " + id);
        syncDirectory(parent);
    } else {
        writeFile(path, data);
    }
    require(encoded(readFile(path)) == encoded(data), "Readback schema fallito: " + path);
}

QJsonObject observedSelection(KConfig &effective)
{
    // ColorsSettings uses BreezeLight when the effective key is absent.
    const auto id = effective.group("General").readEntry("ColorScheme", QStringLiteral("BreezeLight"));
    static const QRegularExpression validId(R"(^[\w .-]+$)");
    if (id.isEmpty() || id.trimmed() != id || id == "." || id == ".." || !validId.match(id).hasMatch())
        return {};
    const auto path = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                             "color-schemes/" + id + ".colors");
    if (path.isEmpty() || !QFileInfo(path).isFile()) return {};
    return {{"id", id}, {"path", path}};
}

bool ownsSelectedFile(const QJsonObject &selection, const Values &files)
{
    const auto id = selection.value("id").toString();
    if (!files.contains(id) || selection.value("path") != catalogPath(id)) return false;
    return isUserScheme(catalogPath(id)) && encoded(readFile(catalogPath(id))) == files.value(id);
}

void verifyPublishedFiles(const Values &files)
{
    for (const auto &id : files.keys()) {
        const auto relative = "color-schemes/" + id + ".colors";
        require(QStandardPaths::locate(QStandardPaths::GenericDataLocation, relative) == catalogPath(id)
            && isUserScheme(catalogPath(id)) && encoded(readFile(catalogPath(id))) == files.value(id),
            "Readback coppia pubblicata divergente: " + id);
    }
}

QJsonObject configContext(const QByteArray &bytes)
{
    const auto path = QFile::encodeName(configPath());
    const auto identity = [&](struct stat &info) {
        if (lstat(path.constData(), &info) != 0 || !S_ISREG(info.st_mode) || info.st_uid != getuid())
            return QString();
        return QString("%1:%2:%3:%4:%5:%6:%7")
            .arg(qulonglong(info.st_dev)).arg(qulonglong(info.st_ino)).arg(info.st_size)
            .arg(info.st_mtim.tv_sec).arg(info.st_mtim.tv_nsec)
            .arg(info.st_ctim.tv_sec).arg(info.st_ctim.tv_nsec);
    };
    struct stat info{};
    const auto before = identity(info);
    if (before.isEmpty() || encoded(readFile(configPath())) != encoded(bytes) || before != identity(info)) return {};
    return {{"revision", hash(bytes)}, {"identity", before}};
}

void retireConfigOwnership(QJsonObject &state)
{
    state.remove("config_context");
    state.remove("config_selection");
    state.remove("config_scheme_hash");
    state.remove("owned");
    state.remove("baseline");
}

bool sameConfigScope(const QJsonObject &state, const QJsonObject &selection, KConfig &effective,
                     const QByteArray &before)
{
    const auto context = state.value("config_context").toObject();
    return !selection.isEmpty() && state.value("config_selection") == selection
        && state.value("config_scheme_hash").isString()
        && state.value("config_scheme_hash") == value(effective, "General/ColorSchemeHash")
        && !context.isEmpty() && context == configContext(before);
}

QByteArray prepareConfig(const QByteArray &before, const Values &edits)
{
    if (edits.isEmpty()) return before;
    QTemporaryDir directory(stateDir() + "/config-XXXXXX");
    require(directory.isValid(), "Staging kdeglobals non disponibile");
    const auto staged = directory.filePath("kdeglobals");
    writeFile(staged, before);
    KConfig config(staged, KConfig::SimpleConfig);
    for (const auto &id : edits.keys()) {
        auto section = keyGroup(config, id);
        const auto key = keyName(id);
        require(!section.isEntryImmutable(key), "Chiave KDE immutabile: " + id);
        if (edits[id].isNull()) section.deleteEntry(key);
        else section.writeEntry(key, edits[id].toString());
    }
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    require(config.syncNow(), "Salvataggio staging KDE fallito");
#else
    require(config.sync(), "Salvataggio staging KDE fallito");
#endif
    KConfig verify(staged, KConfig::SimpleConfig);
    require(snapshot(verify, edits) == edits, "Readback staging KDE fallito");
    return readFile(staged);
}

void commitConfig(const QByteArray &before, const QByteArray &replacement, const Values &edits)
{
    require(encoded(readFile(configPath())) == encoded(before), "Precondizione kdeglobals cambiata");
    if (edits.isEmpty()) return;
    writeFile(configPath(), replacement);
    require(encoded(readFile(configPath())) == encoded(replacement), "Readback byte kdeglobals divergente");
    KConfig actual(configPath(), KConfig::SimpleConfig);
    require(snapshot(actual, edits) == edits, "Readback kdeglobals fallito");
}

bool changedPalette(Values before, Values after)
{
    before.remove("General/ColorSchemeHash");
    after.remove("General/ColorSchemeHash");
    return before != after;
}

// A pending config write belongs to a reproducible snapshot of one selection.
void recover(QJsonObject &state)
{
    const auto pending = pendingTransaction(state);
    qInfo().noquote() << "LAB_RECOVER_ENTER" << (pending.isEmpty() ? "clean" : "pending");
    if (pending.isEmpty()) {
        state.remove("pending");
        return;
    }

    const auto before = readFile(configPath());
    KConfig effective("kdeglobals", KConfig::NoGlobals);
    const auto selection = observedSelection(effective);
    const auto selectedId = selection.value("id").toString();
    const auto revision = hash(before);
    const bool sameSelection = !selection.isEmpty() && pending.value("selection") == selection;
    const bool sameRevision = pending.value("before_revision") == revision || pending.value("after_revision") == revision;
    const bool sameContext = sameSelection && sameRevision;
    const auto from = pending.value("from").toObject();
    const auto to = pending.value("to").toObject();
    Values undo;
    QJsonArray preserved;
    KConfig actual(configPath(), KConfig::SimpleConfig);
    for (const auto &id : to.keys()) {
        const auto observed = value(actual, id);
        if (observed == from[id]) continue;
        if (sameContext && observed == to[id]) undo[id] = from[id];
        else preserved.append(id);
    }
    const auto effectiveBefore = snapshot(effective, undo);
    if (!undo.isEmpty()) {
        const auto replacement = prepareConfig(before, undo);
        commitConfig(before, replacement, undo);
        // Keep ownership only if this undo reproduces the previously witnessed
        // configuration and the transaction started with that same witness.
        const auto previous = state.value("config_context").toObject();
        const auto restored = configContext(replacement);
        if (!previous.isEmpty() && previous == pending.value("before_context")
            && !restored.isEmpty() && restored.value("revision") == previous.value("revision"))
            state["config_context"] = restored;
        else
            retireConfigOwnership(state);
    } else if (!sameContext) {
        retireConfigOwnership(state);
    }

    const auto filesFrom = pending.value("filesFrom").toObject();
    const auto filesTo = pending.value("filesTo").toObject();
    const auto creation = pending.value("creation").toObject();
    auto files = state.value("catalog").toObject();
    for (const auto &id : filesTo.keys()) {
        const auto attribution = creation.value(id).toObject();
        const auto path = catalogPath(id);
        const auto staged = QFileInfo(path).dir().filePath(attribution.value("staged").toString());
        const auto identity = attribution.value("identity").toString();
        if (existsEntry(path) && !isUserScheme(path)) {
            preserved.append(id);
        } else if (!identity.isEmpty() && fileIdentity(path) != identity) {
            if (existsEntry(path)) preserved.append(id);
        } else {
            const auto observed = encoded(readFile(path));
            const bool referenced = selection.isEmpty()
                || (selectedId == id && selection.value("path") == path);
            if (observed == filesTo[id] && referenced && !sameContext
                && !(observed.isNull())) {
                // A successfully linked staging inode or a previously attributed
                // file can remain registered when KDE now references it.
                if (!identity.isEmpty() || files.value(id) == filesFrom.value(id))
                    files[id] = observed;
                preserved.append(id);
            } else if (observed == filesTo[id]) {
                putCatalog(id, payload(filesFrom[id]), observed);
            } else if (observed != filesFrom[id]) {
                preserved.append(id);
            }
        }
        if (!identity.isEmpty() && fileIdentity(staged) == identity) {
            require(QFile::remove(staged), "Pulizia staging interrotto fallita: " + id);
            syncDirectory(QFileInfo(path).absolutePath());
        }
    }
    KConfig effectiveAfter("kdeglobals", KConfig::NoGlobals);
    require(undo.isEmpty() || notifyChanges(undo, changedPalette(effectiveBefore, snapshot(effectiveAfter, undo))),
            "Notifica KDE dopo riconciliazione fallita");
    state["catalog"] = files;
    if (!preserved.isEmpty()) state.remove("published");
    state.remove("pending");
    state.remove("rollback_error");
    state["recovered_preserved"] = preserved;
    save(state);
    qInfo("LAB_RECOVER_COMPLETE");
}

void transact(QJsonObject state, QJsonObject next, const QByteArray &before,
              const Values &from, const Values &to, const Values &filesFrom, const Values &filesTo,
              const QJsonObject &selection, const std::function<bool()> &stillCurrent,
              const Values &effectiveTarget = {}, const Values &publishedFiles = {})
{
    const auto recheckSelection = [&] {
        KConfig current("kdeglobals", KConfig::NoGlobals);
        return observedSelection(current) == selection;
    };
    require(stillCurrent() && recheckSelection()
        && encoded(readFile(configPath())) == encoded(before), "Precondizione applicazione cambiata");
    KConfig effectiveBefore("kdeglobals", KConfig::NoGlobals);
    const auto paletteBefore = snapshot(effectiveBefore, to);
    const auto beforeContext = configContext(before);
    const auto replacement = prepareConfig(before, to);
    QJsonObject creation;
    std::vector<std::unique_ptr<QTemporaryFile>> stagedFiles;
    QMap<QString, QString> prepared;
    for (const auto &id : filesTo.keys()) {
        if (!filesFrom.value(id).isNull() || !filesTo.value(id).isString()) continue;
        const auto directory = QFileInfo(catalogPath(id)).absolutePath();
        require(QDir().mkpath(directory), "Catalogo colori non scrivibile");
        auto staged = std::make_unique<QTemporaryFile>(directory + "/.prism-monet-owned-XXXXXX");
        const auto data = payload(filesTo.value(id));
        require(staged->open() && staged->write(data) == data.size() && staged->flush()
                && fsync(staged->handle()) == 0, "Staging schema fallito: " + id);
        const auto identity = fileIdentity(staged->fileName());
        require(!identity.isEmpty(), "Identità staging schema assente: " + id);
        syncDirectory(directory);
        creation[id] = QJsonObject{{"identity", identity}, {"staged", QFileInfo(staged->fileName()).fileName()}};
        prepared[id] = staged->fileName();
        stagedFiles.push_back(std::move(staged));
    }
    state["pending"] = QJsonObject{{"from", from}, {"to", to}, {"filesFrom", filesFrom},
                                   {"filesTo", filesTo}, {"operation", next["result"]},
                                   {"creation", creation}, {"selection", selection},
                                   {"before_revision", hash(before)}, {"after_revision", hash(replacement)},
                                   {"before_context", beforeContext}};
    save(state);
    try {
        for (const auto &id : filesTo.keys()) {
            require(recheckSelection() && encoded(readFile(configPath())) == encoded(before),
                    "Selezione cambiata durante la pubblicazione");
            putCatalog(id, payload(filesTo[id]), filesFrom[id], prepared.value(id));
        }
        if (!to.isEmpty()) require(stillCurrent() && recheckSelection(), "Selezione cambiata prima del commit");
        commitConfig(before, replacement, to);
        const auto writtenContext = !to.isEmpty() && next.contains("config_selection")
            ? configContext(replacement) : QJsonObject();
        require(stillCurrent() && recheckSelection()
            && encoded(readFile(configPath())) == encoded(replacement), "Precondizione cambiata durante la pubblicazione");
        if (!to.isEmpty() && next.contains("config_selection")) {
            require(!writtenContext.isEmpty() && writtenContext == configContext(replacement),
                    "Testimone configurazione cambiato durante la pubblicazione");
            next["config_context"] = writtenContext;
        }
        KConfig effective("kdeglobals", KConfig::NoGlobals);
        require(snapshot(effective, effectiveTarget) == effectiveTarget, "Readback KDE effettivo divergente");
        verifyPublishedFiles(publishedFiles);
        require(to.isEmpty() || notifyChanges(to, changedPalette(paletteBefore, snapshot(effective, to))),
                "Invio notifica KDE fallito");
        save(next);
    } catch (const std::exception &error) {
        state["last_error"] = QString::fromUtf8(error.what());
        qInfo().noquote() << "LAB_CATCH" << error.what();
        // A terminal record can already be visible after a write reports failure.
        // Never reintroduce PENDING or compensate a recognized terminal record.
        try {
            auto persisted = journal();
            const auto undoRecord = state.value("pending");
            auto terminal = next;
            terminal["version"] = 1;
            terminal["persistence"] = QStringLiteral("confirmed");
            terminal.remove("pending");
            if (persisted == terminal)
                throw std::runtime_error("Ricevuta terminale osservabile: verifica richiesta");
            require(persisted.value("pending") == undoRecord, "Record persistente non attribuibile");
            try {
                save(state);
            } catch (const std::exception &recordError) {
                qCritical("Registrazione errore primario: %s", recordError.what());
            }
            persisted = journal();
            require(persisted.value("pending") == undoRecord, "Record persistente cambiato nel catch");
            persisted["last_error"] = QString::fromUtf8(error.what());
            recover(persisted);
        } catch (const std::exception &rollbackError) {
            qCritical("Riconciliazione non conclusa: %s", rollbackError.what());
        }
        throw;
    }
}

}

QString stateDir() { return stateHome() + "/prism-monet"; }

QByteArray readFile(const QString &path)
{
    QFileInfo info(path);
    require(!info.isSymLink(), "Link non ammesso: " + path);
    if (!info.exists()) return {};
    require(info.isFile(), "File non regolare: " + path);
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Lettura fallita: " + path);
    auto bytes = file.readAll();
    require(file.error() == QFile::NoError, "Lettura incompleta: " + path);
    if (bytes.isNull()) bytes = QByteArray("");
    return bytes;
}

void writeFile(const QString &path, const QByteArray &data)
{
    QSaveFile file(path);
    require(file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit(),
            "Scrittura fallita: " + path + " (" + file.errorString() + ")");
    syncDirectory(QFileInfo(path).absolutePath());
}

SelectionObservation observeSelection()
{
    try {
        const auto before = readFile(configPath());
        KConfig effective("kdeglobals", KConfig::NoGlobals);
        const auto selection = observedSelection(effective);
        const auto after = readFile(configPath());
        if (selection.isEmpty() || encoded(before) != encoded(after)) return {};
        return {selection.value("id").toString(), selection.value("path").toString(), hash(before)};
    } catch (const std::runtime_error &error) {
        // This is an observation only. Recovery and the guarded writer still
        // treat an unreadable configuration as an error.
        qInfo().noquote() << "SELECTION_UNAVAILABLE" << error.what();
        return {};
    }
}

void checkAuthority() { Authority authority(true); }

bool recoverPending()
{
    // Fast path only. The decision to undo must use a read under authority.
    if (pendingTransaction(journal()).isEmpty()) return false;
    Authority authority;
    QLockFile lock(configPath() + ".lock");
    require(lock.tryLock(0), "kdeglobals occupato");
    auto state = journal();
    if (pendingTransaction(state).isEmpty()) return false;
    recover(state);
    return true;
}

QString apply(const QString &wallpaperDigest, const QString &recipeId, const SelectionObservation &expected,
           const QString &selectionRevision, const QByteArray &light, const QByteArray &dark,
           const std::function<bool()> &stillCurrent)
{
    Authority authority;
    QLockFile lock(configPath() + ".lock");
    require(lock.tryLock(0), "kdeglobals occupato");
    auto state = journal();
    if (!pendingTransaction(state).isEmpty()) {
        recover(state);
        return "RECONCILED";
    }
    const auto before = readFile(configPath());
    if (hash(before) != expected.revision) return "SELECTION_CHANGED";
    KConfig local(configPath(), KConfig::SimpleConfig);
    KConfig effective("kdeglobals", KConfig::NoGlobals);
    const auto selection = observedSelection(effective);
    if (selection.isEmpty()) return "SELECTION_UNKNOWN";
    if (selection.value("id") != expected.id || selection.value("path") != expected.path) return "SELECTION_CHANGED";

    const auto selectedId = selection.value("id").toString();
    auto files = state.value("catalog").toObject();
    const bool selectedOwned = ownsSelectedFile(selection, files);
    if (!selectedOwned && files.contains(selectedId)
        && selection.value("path") == catalogPath(selectedId)) return "MANUAL_CHANGE_PRESERVED";

    const QStringList slotsForMode{selectSlot(catalogIds.at(0), files),
                                  selectSlot(catalogIds.at(1), files)};
    const QList<QByteArray> schemes{light, dark};
    Values filesFrom, filesTo;
    auto next = state;
    for (qsizetype i = 0; i < slotsForMode.size(); ++i) {
        const auto id = slotsForMode.at(i);
        const auto path = catalogPath(id);
        if (files.contains(id)) {
            const auto resolved = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                         "color-schemes/" + id + ".colors");
            if (resolved != path || !isUserScheme(path)) return "MANUAL_CHANGE_PRESERVED";
        } else if (existsEntry(path)) {
            return "MANUAL_CHANGE_PRESERVED";
        }
        const auto present = encoded(readFile(path));
        const auto wanted = encoded(schemes.at(i));
        if (files.contains(id) && files.value(id) != present) return "MANUAL_CHANGE_PRESERVED";
        if (present == wanted) continue;
        filesFrom[id] = present;
        filesTo[id] = wanted;
    }

    // Only the selection observed on this controller run can authorize an
    // alignment of a native KCM projection rather than an existing PRISM one.
    const bool observedSwitch = selectionRevision == expected.revision;
    if (!selectedOwned || observedSwitch || !sameConfigScope(state, selection, effective, before))
        retireConfigOwnership(next);
    next.remove("last_error");
    Values from, to, target;
    bool preserve = false;
    if (selectedOwned) {
        const auto selectedIndex = slotsForMode.indexOf(selectedId);
        if (selectedIndex < 0) return "MANUAL_CHANGE_PRESERVED";
        const auto previous = desktopTarget(effective, payload(files.value(selectedId)), selectedId);
        const auto observed = snapshot(effective, previous);
        const auto ownedBefore = next.value("owned").toObject();
        const auto wanted = desktopTarget(effective, schemes.at(selectedIndex), selectedId);
        const auto current = snapshot(effective, wanted);
        preserve = snapshot(local, ownedBefore) != ownedBefore
            || (observed != previous && current != wanted && !(observedSwitch && observed == nativeHeaderProjection(previous)));
        if (preserve && filesTo.contains(selectedId)) return "MANUAL_CHANGE_PRESERVED";
        if (!preserve) {
            auto baseline = next.value("baseline").toObject();
            auto owned = ownedBefore;
            for (const auto &id : wanted.keys()) {
                if (current[id] == wanted[id]) continue;
                require(id != "General/ColorScheme" && !keyGroup(effective, id).isEntryImmutable(keyName(id)),
                        "Policy KDE immutabile o selezione cambiata: " + id);
                from[id] = value(local, id);
                if (!owned.contains(id)) baseline[id] = from[id];
                to[id] = owned[id] = wanted[id];
            }
            if (!to.isEmpty()) {
                next["config_selection"] = selection;
                next["config_scheme_hash"] = wanted["General/ColorSchemeHash"];
                next["owned"] = owned;
                next["baseline"] = baseline;
            }
            target = wanted;
        }
    }
    for (const auto &id : filesTo.keys()) files[id] = filesTo.value(id);
    Values publishedFiles;
    for (const auto &id : slotsForMode) publishedFiles[id] = files.value(id);
    next["catalog"] = files;
    const QJsonObject publication{{"digest", wallpaperDigest}, {"recipe_id", recipeId}};
    const bool samePublication = state.value("published") == publication;
    next["published"] = publication;
    next["digest"] = wallpaperDigest;
    next["recipe_id"] = recipeId;
    const QString status = preserve ? QStringLiteral("MANUAL_CHANGE_PRESERVED")
        : !selectedOwned ? QStringLiteral("SLOTS_PUBLISHED")
        : !to.isEmpty() || !filesTo.isEmpty() ? QStringLiteral("APPLIED")
        : QStringLiteral("UNCHANGED_COLORS");
    if (status == "UNCHANGED_COLORS" && samePublication && state.value("result") == "APPLIED")
        next["result"] = state.value("result");
    else
        next["result"] = status;
    if (status == "MANUAL_CHANGE_PRESERVED") {
        next["protection"] = QJsonObject{
            {"active", true},
            {"scope", QStringLiteral("config")},
            {"policy", QStringLiteral("persist_until_explicit_user_realignment")},
            {"precedence", QStringLiteral("user_over_automation")}
        };
    } else if (status == "APPLIED" || status == "SLOTS_PUBLISHED" || status == "UNCHANGED_COLORS") {
        next.remove("protection");
    }
    if (to.isEmpty() && filesTo.isEmpty()) {
        if (next == state) return preserve ? status : QStringLiteral("UNCHANGED");
        require(stillCurrent() && encoded(readFile(configPath())) == encoded(before),
                "Precondizione cambiata prima della ricevuta");
        verifyPublishedFiles(publishedFiles);
        save(next);
    } else {
        transact(state, next, before, from, to, filesFrom, filesTo, selection, stillCurrent, target, publishedFiles);
    }
    return status;
}

QString restore()
{
    Authority authority;
    QLockFile lock(configPath() + ".lock");
    require(lock.tryLock(0), "kdeglobals occupato");
    auto state = journal();
    if (state.isEmpty()) return "NO_BASELINE";
    recover(state);
    const auto before = readFile(configPath());
    KConfig local(configPath(), KConfig::SimpleConfig);
    KConfig effective("kdeglobals", KConfig::NoGlobals);
    const auto selection = observedSelection(effective);
    const auto selectedId = selection.value("id").toString();
    Values from, to;
    QJsonArray preserved;
    auto files = state.value("catalog").toObject();
    const auto baseline = state.value("baseline").toObject();
    const auto owned = state.value("owned").toObject();
    bool restoreConfig = ownsSelectedFile(selection, files) && sameConfigScope(state, selection, effective, before);
    if (restoreConfig) {
        const auto desired = desktopTarget(effective, payload(files.value(selectedId)), selectedId);
        restoreConfig = snapshot(effective, desired) == desired;
    }
    for (const auto &id : owned.keys()) {
        const auto observed = value(local, id);
        if (restoreConfig && observed == owned[id] && id != "General/ColorScheme"
            && !keyGroup(effective, id).isEntryImmutable(keyName(id))) {
            if (observed != baseline[id]) {
                from[id] = observed;
                to[id] = baseline[id];
            }
        } else {
            preserved.append(id);
        }
    }
    Values filesFrom, filesTo, retained;
    for (const auto &id : files.keys()) {
        const auto path = catalogPath(id);
        if (existsEntry(path) && !isUserScheme(path)) {
            preserved.append(id);
            retained[id] = files[id];
            continue;
        }
        const auto observed = encoded(readFile(path));
        const auto resolved = QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                                                     "color-schemes/" + id + ".colors");
        const bool referenced = selection.isEmpty()
            || (selectedId == id && selection.value("path") == catalogPath(id));
        if (!referenced && resolved == catalogPath(id) && observed == files[id]) {
            filesFrom[id] = observed;
            filesTo[id] = QJsonValue();
        } else if (!observed.isNull()) {
            preserved.append(id);
            // Keep historical attribution for retained files, including edits
            // that must still block replacing the slot on the next startup.
            retained[id] = files[id];
        }
    }
    QJsonObject next{{"result", preserved.isEmpty() ? "RESTORED" : "RESTORED_SELECTIVELY"},
                     {"preserved", preserved}, {"catalog", retained}};
    if (!preserved.isEmpty()) {
        next["protection"] = QJsonObject{
            {"active", true},
            {"scope", QStringLiteral("restored_selectively")},
            {"policy", QStringLiteral("persist_until_explicit_user_realignment")},
            {"precedence", QStringLiteral("user_over_automation")}
        };
    }
    if (from.isEmpty() && filesFrom.isEmpty()) save(next);
    else transact(state, next, before, from, to, filesFrom, filesTo, selection, [] { return true; });
    return next["result"].toString();
}
}
