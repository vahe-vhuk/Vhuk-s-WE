#include "SettingsManager.h"

#include "AppConstants.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonValue>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>
#include <algorithm>

namespace {
QString normalizedPath(const QString &path)
{
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

QVariant normalizedSettingValue(const QVariant &value, const WallpaperSettingDefinition &definition)
{
    const QString type = definition.type.toLower();
    if (type == QStringLiteral("boolean") || type == QStringLiteral("bool")) {
        if (value.metaType().id() == QMetaType::Bool) {
            return value.toBool();
        }
        const QString text = value.toString().trimmed().toLower();
        return text == QStringLiteral("true")
            || text == QStringLiteral("1")
            || text == QStringLiteral("yes")
            || text == QStringLiteral("on");
    }

    if (type == QStringLiteral("range")
        || type == QStringLiteral("integer")
        || type == QStringLiteral("int")) {
        return value.toInt();
    }

    if (type == QStringLiteral("number")) {
        return value.toDouble();
    }

    return value;
}
}

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
{
    load();
}

AppSettings SettingsManager::settings() const
{
    return m_settings;
}

void SettingsManager::setAppSettings(const AppSettings &settings)
{
    m_settings = settings;
    m_settings.launchOnStartup = runAtStartup();
    saveAppSettings();
    emit settingsChanged();
}

QString SettingsManager::wallpaperForMonitor(const QString &monitorId) const
{
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.beginGroup(QStringLiteral("monitorWallpapers"));
    const QString value = settings.value(monitorKey(monitorId)).toString();
    settings.endGroup();
    return value;
}

void SettingsManager::setWallpaperForMonitor(const QString &monitorId, const QString &wallpaperId)
{
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.beginGroup(QStringLiteral("monitorWallpapers"));
    settings.setValue(monitorKey(monitorId), wallpaperId);
    settings.endGroup();
    emit wallpaperAssignmentsChanged();
}

void SettingsManager::clearMonitorWallpapers()
{
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.beginGroup(QStringLiteral("monitorWallpapers"));
    settings.remove(QString());
    settings.endGroup();
    emit wallpaperAssignmentsChanged();
}

QList<MonitorGroupInfo> SettingsManager::monitorGroups() const
{
    QList<MonitorGroupInfo> groups;
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    const int count = settings.beginReadArray(QStringLiteral("monitorGroups"));
    for (int i = 0; i < count; ++i) {
        settings.setArrayIndex(i);
        MonitorGroupInfo group;
        group.id = settings.value(QStringLiteral("id")).toString();
        group.name = settings.value(QStringLiteral("name")).toString();
        group.monitorIds = settings.value(QStringLiteral("monitorIds")).toStringList();
        if (!group.id.isEmpty() && group.monitorIds.size() >= 2) {
            if (group.name.isEmpty()) {
                group.name = QStringLiteral("Display Group");
            }
            groups.append(group);
        }
    }
    settings.endArray();
    return groups;
}

MonitorGroupInfo SettingsManager::addMonitorGroup(const QString &name, const QStringList &monitorIds)
{
    QStringList uniqueIds;
    for (const QString &monitorId : monitorIds) {
        if (!monitorId.isEmpty() && !monitorId.startsWith(QStringLiteral("group:")) && !uniqueIds.contains(monitorId)) {
            uniqueIds.append(monitorId);
        }
    }

    MonitorGroupInfo group;
    if (uniqueIds.size() < 2) {
        return group;
    }

    group.id = QStringLiteral("group:%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    group.name = name.trimmed().isEmpty() ? QStringLiteral("Display Group") : name.trimmed();
    group.monitorIds = uniqueIds;

    QList<MonitorGroupInfo> groups = monitorGroups();
    groups.append(group);

    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.remove(QStringLiteral("monitorGroups"));
    settings.beginWriteArray(QStringLiteral("monitorGroups"));
    for (int i = 0; i < groups.size(); ++i) {
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("id"), groups.at(i).id);
        settings.setValue(QStringLiteral("name"), groups.at(i).name);
        settings.setValue(QStringLiteral("monitorIds"), groups.at(i).monitorIds);
    }
    settings.endArray();
    emit monitorGroupsChanged();
    return group;
}

void SettingsManager::removeMonitorGroup(const QString &groupId)
{
    QList<MonitorGroupInfo> groups = monitorGroups();
    const qsizetype before = groups.size();
    groups.erase(std::remove_if(groups.begin(), groups.end(), [&groupId](const MonitorGroupInfo &group) {
                     return group.id == groupId;
                 }),
                 groups.end());
    if (groups.size() == before) {
        return;
    }

    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.remove(QStringLiteral("monitorGroups"));
    settings.beginWriteArray(QStringLiteral("monitorGroups"));
    for (int i = 0; i < groups.size(); ++i) {
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("id"), groups.at(i).id);
        settings.setValue(QStringLiteral("name"), groups.at(i).name);
        settings.setValue(QStringLiteral("monitorIds"), groups.at(i).monitorIds);
    }
    settings.endArray();
    emit monitorGroupsChanged();
}

QVariant SettingsManager::wallpaperSettingValue(const QString &wallpaperId,
                                                const WallpaperSettingDefinition &definition) const
{
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.beginGroup(QStringLiteral("wallpaperSettings"));
    settings.beginGroup(wallpaperId);
    const QVariant value = normalizedSettingValue(settings.value(definition.id, definition.defaultValue), definition);
    settings.endGroup();
    settings.endGroup();
    return value;
}

void SettingsManager::setWallpaperSettingValue(const QString &wallpaperId,
                                               const QString &settingId,
                                               const QVariant &value)
{
    if (wallpaperId.isEmpty() || settingId.isEmpty()) {
        return;
    }

    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.beginGroup(QStringLiteral("wallpaperSettings"));
    settings.beginGroup(wallpaperId);
    if (settings.contains(settingId) && settings.value(settingId) == value) {
        settings.endGroup();
        settings.endGroup();
        return;
    }
    settings.setValue(settingId, value);
    settings.endGroup();
    settings.endGroup();
    emit wallpaperSettingsChanged(wallpaperId);
}

QJsonObject SettingsManager::wallpaperSettingsJson(const WallpaperInfo &wallpaper) const
{
    QJsonObject object;
    for (const WallpaperSettingDefinition &definition : wallpaper.settings) {
        if (!definition.isValid()) {
            continue;
        }
        object.insert(definition.id, QJsonValue::fromVariant(wallpaperSettingValue(wallpaper.id, definition)));
    }
    return object;
}

QStringList SettingsManager::customWallpaperRoots() const
{
    return m_customWallpaperRoots;
}

void SettingsManager::addCustomWallpaperRoot(const QString &path)
{
    const QString normalized = normalizedPath(path);
    if (normalized.isEmpty() || m_customWallpaperRoots.contains(normalized)) {
        return;
    }

    m_customWallpaperRoots.append(normalized);
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.setValue(QStringLiteral("library/customRoots"), m_customWallpaperRoots);
    emit libraryRootsChanged();
}

void SettingsManager::removeCustomWallpaperRoot(const QString &path)
{
    const QString normalized = normalizedPath(path);
    const int removed = m_customWallpaperRoots.removeAll(normalized);
    if (removed == 0) {
        return;
    }

    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.setValue(QStringLiteral("library/customRoots"), m_customWallpaperRoots);
    emit libraryRootsChanged();
}

QString SettingsManager::dataRoot() const
{
    QString root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (root.isEmpty()) {
        root = QDir::homePath() + QStringLiteral("/AppData/Local/VhuksWE");
    }
    QDir().mkpath(root);
    return root;
}

QString SettingsManager::wallpapersDataRoot() const
{
    const QString root = dataRoot() + QStringLiteral("/wallpapers");
    QDir().mkpath(root);
    return root;
}

bool SettingsManager::runAtStartup() const
{
#ifdef Q_OS_WIN
    QSettings runKey(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                     QSettings::NativeFormat);
    return runKey.contains(AppConstants::StartupRegistryName);
#else
    return false;
#endif
}

void SettingsManager::setRunAtStartup(bool enabled)
{
#ifdef Q_OS_WIN
    QSettings runKey(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                     QSettings::NativeFormat);
    if (enabled) {
        const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        runKey.setValue(AppConstants::StartupRegistryName,
                        QStringLiteral("\"%1\" --minimized").arg(exe));
    } else {
        runKey.remove(AppConstants::StartupRegistryName);
    }
#else
    Q_UNUSED(enabled)
#endif
    m_settings.launchOnStartup = runAtStartup();
    saveAppSettings();
    emit settingsChanged();
}

void SettingsManager::load()
{
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    m_settings.startMinimized = settings.value(QStringLiteral("app/startMinimized"), false).toBool();
    m_settings.keepRunningOnClose = settings.value(QStringLiteral("app/keepRunningOnClose"), true).toBool();
    m_settings.pauseOnFullscreen = settings.value(QStringLiteral("engine/pauseOnFullscreen"), true).toBool();
    m_settings.pauseWhenOnBattery = settings.value(QStringLiteral("engine/pauseWhenOnBattery"), false).toBool();
    m_settings.interactionEnabled = settings.value(QStringLiteral("engine/interactionEnabled"), false).toBool();
    m_settings.keyboardInteractionEnabled = settings.value(QStringLiteral("engine/keyboardInteractionEnabled"), false).toBool();
    m_settings.muted = settings.value(QStringLiteral("engine/muted"), false).toBool();
    m_settings.reloadOnDisplayChange = settings.value(QStringLiteral("engine/reloadOnDisplayChange"), true).toBool();
    m_settings.interactionHotkey = settings.value(QStringLiteral("engine/interactionHotkey"), QStringLiteral("Ctrl+Alt+K")).toString();
    if (m_settings.interactionHotkey.trimmed().isEmpty()) {
        m_settings.interactionHotkey = QStringLiteral("Ctrl+Alt+K");
    }
    m_settings.volume = settings.value(QStringLiteral("engine/volume"), 100).toInt();
    m_settings.controlPanelSize = settings.value(QStringLiteral("ui/controlPanelSize"), QSize(1160, 760)).toSize();
    m_settings.launchOnStartup = runAtStartup();
    m_customWallpaperRoots = settings.value(QStringLiteral("library/customRoots")).toStringList();
}

void SettingsManager::saveAppSettings()
{
    QSettings settings(AppConstants::OrganizationName, AppConstants::SettingsName);
    settings.setValue(QStringLiteral("app/startMinimized"), m_settings.startMinimized);
    settings.setValue(QStringLiteral("app/keepRunningOnClose"), m_settings.keepRunningOnClose);
    settings.setValue(QStringLiteral("engine/pauseOnFullscreen"), m_settings.pauseOnFullscreen);
    settings.setValue(QStringLiteral("engine/pauseWhenOnBattery"), m_settings.pauseWhenOnBattery);
    settings.setValue(QStringLiteral("engine/interactionEnabled"), m_settings.interactionEnabled);
    settings.setValue(QStringLiteral("engine/keyboardInteractionEnabled"), m_settings.keyboardInteractionEnabled);
    settings.setValue(QStringLiteral("engine/muted"), m_settings.muted);
    settings.setValue(QStringLiteral("engine/reloadOnDisplayChange"), m_settings.reloadOnDisplayChange);
    settings.setValue(QStringLiteral("engine/interactionHotkey"), m_settings.interactionHotkey);
    settings.setValue(QStringLiteral("engine/volume"), m_settings.volume);
    settings.setValue(QStringLiteral("ui/controlPanelSize"), m_settings.controlPanelSize);
    settings.setValue(QStringLiteral("library/customRoots"), m_customWallpaperRoots);
}

QString SettingsManager::monitorKey(const QString &monitorId) const
{
    return QString::fromLatin1(monitorId.toUtf8().toBase64(QByteArray::Base64UrlEncoding
                                                           | QByteArray::OmitTrailingEquals));
}
