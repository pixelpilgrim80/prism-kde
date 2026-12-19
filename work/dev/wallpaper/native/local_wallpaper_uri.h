#pragma once

#include <QString>
#include <QStringList>
#include <QStringDecoder>
#include <QUrl>

namespace PrismWallpaper {

struct LocalSource {
    QString path;
    QString variant;
};

inline LocalSource localSource(const QString &input)
{
    QString path;
    QString variant;
    if (input.startsWith('/')) {
        // Bare POSIX paths are literal. URL escapes apply only to file URIs.
        path = input;
    } else {
        if (!input.startsWith(QStringLiteral("file:"), Qt::CaseInsensitive))
            return {};
        QString encoded = input;
        encoded.replace(' ', QStringLiteral("%20"));
        const QUrl url(encoded, QUrl::StrictMode);
        if (!url.isValid() || !url.isLocalFile() || !url.host().isEmpty()
            || !url.userInfo().isEmpty() || url.port() != -1 || url.hasQuery())
            return {};
        variant = url.fragment();
        if (url.hasFragment() && variant != "light" && variant != "dark" && variant != "day-night")
            return {};
        // An escaped separator must not change the hierarchy of the path.
        const auto uriPath = url.path(QUrl::FullyEncoded);
        if (uriPath.contains("%2f", Qt::CaseInsensitive) || uriPath.contains("%5c", Qt::CaseInsensitive))
            return {};
        QStringDecoder utf8(QStringDecoder::Utf8, QStringConverter::Flag::Stateless
                                                  | QStringConverter::Flag::ConvertInitialBom);
        path = utf8.decode(QByteArray::fromPercentEncoding(uriPath.toLatin1()));
        if (utf8.hasError()) return {};
    }
    if (!path.startsWith('/') || path.startsWith("//") || path.contains('\\')
        || path.contains(QChar(0)))
        return {};
    for (const auto c : path)
        if (c.category() == QChar::Other_Control)
            return {};
    const auto parts = path.split('/');
    if (parts.contains(QStringLiteral("..")) || parts.contains(QStringLiteral(".")))
        return {};
    return {path, variant};
}

} // namespace PrismWallpaper
