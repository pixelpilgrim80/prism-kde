#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QStringList>

struct Binding {
    QJsonArray rows;
    QStringList errors;
};

inline Binding bindDesktops(const QJsonObject &identity, const QJsonObject &topology)
{
    Binding result;
    QMap<int, QJsonObject> screens;
    QSet<QString> connectors;
    QMap<int, int> counts;
    const auto activity = identity["current_activity"].toString();
    if (activity.isEmpty())
        result.errors << "missing_current_activity";
    for (const auto &value : topology["screens"].toArray()) {
        const auto screen = value.toObject();
        const int index = screen["plasma_index"].toInt(-1);
        const auto connector = screen["connector"].toString();
        if (index < 0 || connector.isEmpty() || screens.contains(index) || connectors.contains(connector)
            || screen["logical_geometry"].toObject().isEmpty()) {
            result.errors << "invalid_or_conflicting_physical_output";
            continue;
        }
        screens.insert(index, screen);
        connectors.insert(connector);
    }
    if (screens.isEmpty())
        result.errors << "no_physical_outputs";
    QSet<int> ids;
    for (const auto &value : identity["containments"].toArray()) {
        auto row = value.toObject();
        const int id = row["containment"].toInt(-1);
        const int index = row["screen"].toInt(-1);
        const auto screen = screens.value(index);
        QString reason;
        if (id < 0 || ids.contains(id))
            result.errors << "invalid_or_duplicate_containment_id";
        ids.insert(id);
        if (row["kind"] != "desktop")
            reason = "not_desktop";
        else if (activity.isEmpty() || row["activity"].toString() != activity)
            reason = "not_current_activity";
        else if (screen.isEmpty())
            reason = "no_physical_output_for_index";
        else {
            ++counts[index];
            if (screen["logical_geometry"] != row["geometry"]) {
                reason = "physical_geometry_mismatch";
                result.errors << reason;
            }
        }
        const bool bound = reason.isEmpty();
        row["active"] = bound;
        row["binding_reason"] = bound ? QString("physical_desktop") : reason;
        if (bound)
            row["connector"] = screen["connector"];
        else
            row["parameters_reason"] = reason;
        result.rows.append(row);
    }
    for (auto it = screens.cbegin(); it != screens.cend(); ++it) {
        if (counts.value(it.key()) != 1)
            result.errors << QString("physical_desktop_count:%1:%2").arg(it.key()).arg(counts.value(it.key()));
    }
    if (!result.errors.isEmpty()) {
        for (qsizetype i = 0; i < result.rows.size(); ++i) {
            auto row = result.rows[i].toObject();
            if (row["active"].toBool()) {
                row["active"] = false;
                row["binding_reason"] = "physical_binding_conflict";
                row["parameters_reason"] = row["binding_reason"];
                result.rows[i] = row;
            }
        }
    }
    return result;
}

inline bool matchingParameters(const QJsonObject &row, const QJsonObject &first, const QJsonObject &second)
{
    const auto plugin = row["plugin"].toString();
    return !plugin.isEmpty() && first == second && second["wallpaperPlugin"].toString() == plugin;
}

inline QStringList consistencyErrors(QStringList errors, bool parametersMatch,
                                     const QJsonObject &before, const QJsonObject &after,
                                     const QJsonObject &topologyBefore, const QJsonObject &topologyAfter,
                                     const QString &owner, const QString &ownerAfter)
{
    if (!parametersMatch)
        errors << "wallpaper_parameters_mismatch";
    if (before != after)
        errors << "identity_changed";
    if (topologyBefore != topologyAfter)
        errors << "topology_changed";
    if (owner.isEmpty() || owner != ownerAfter)
        errors << "owner_changed_or_unavailable";
    return errors;
}
