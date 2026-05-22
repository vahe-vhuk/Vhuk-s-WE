#pragma once

#include "WallpaperInfo.h"

#include <QJsonObject>
#include <QObject>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QVariant>

struct AppSettings
{
    bool startMinimized = false;
    bool keepRunningOnClose = true;
    bool launchOnStartup = false;
    bool pauseOnFullscreen = true;
    bool pauseWhenOnBattery = false;
    bool interactionEnabled = false;
    bool keyboardInteractionEnabled = false;
    bool muted = false;
    bool reloadOnDisplayChange = true;
    QString interactionHotkey = QStringLiteral("Ctrl+Alt+K");
    int volume = 100;
    QSize controlPanelSize = QSize(1160, 760);
};

class SettingsManager : public QObject
{
    Q_OBJECT

public:
    explicit SettingsManager(QObject *parent = nullptr);

    AppSettings settings() const;
    void setAppSettings(const AppSettings &settings);

    QString wallpaperForMonitor(const QString &monitorId) const;
    void setWallpaperForMonitor(const QString &monitorId, const QString &wallpaperId);
    void clearMonitorWallpapers();

    QList<MonitorGroupInfo> monitorGroups() const;
    MonitorGroupInfo addMonitorGroup(const QString &name, const QStringList &monitorIds);
    void removeMonitorGroup(const QString &groupId);

    QVariant wallpaperSettingValue(const QString &wallpaperId,
                                   const WallpaperSettingDefinition &definition) const;
    void setWallpaperSettingValue(const QString &wallpaperId, const QString &settingId, const QVariant &value);
    QJsonObject wallpaperSettingsJson(const WallpaperInfo &wallpaper) const;

    QStringList customWallpaperRoots() const;
    void addCustomWallpaperRoot(const QString &path);
    void removeCustomWallpaperRoot(const QString &path);

    QString dataRoot() const;
    QString wallpapersDataRoot() const;

    bool runAtStartup() const;
    void setRunAtStartup(bool enabled);

signals:
    void settingsChanged();
    void wallpaperAssignmentsChanged();
    void wallpaperSettingsChanged(const QString &wallpaperId);
    void monitorGroupsChanged();
    void libraryRootsChanged();

private:
    void load();
    void saveAppSettings();
    QString monitorKey(const QString &monitorId) const;

    AppSettings m_settings;
    QStringList m_customWallpaperRoots;
};
