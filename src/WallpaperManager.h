#pragma once

#include "SettingsManager.h"
#include "WallpaperInfo.h"

#include <QObject>
#include <QMap>
#include <QSet>
#include <QTimer>

class QScreen;
class WallpaperLibrary;
class WallpaperWindow;

class WallpaperManager : public QObject
{
    Q_OBJECT

public:
    explicit WallpaperManager(SettingsManager *settings, WallpaperLibrary *library, QObject *parent = nullptr);
    ~WallpaperManager() override;

    QList<MonitorInfo> monitors() const;
    QList<MonitorInfo> physicalMonitors() const;
    QString assignedWallpaperId(const QString &monitorId) const;
    bool isPaused() const;
    bool isManuallyPaused() const;

public slots:
    void initialize();
    void refreshScreens();
    void applyWallpaper(const QString &monitorId, const QString &wallpaperId);
    void applyWallpaperToAll(const QString &wallpaperId);
    void reloadAll();
    void setManualPaused(bool paused);
    void applyRuntimeSettings();
    void applyWallpaperSettings(const QString &wallpaperId = QString());

signals:
    void monitorsChanged();
    void wallpaperAssignmentsChanged();
    void pauseStateChanged(bool paused);
    void statusMessage(const QString &message);

private:
    MonitorInfo monitorInfoFromScreen(QScreen *screen) const;
    void processGlobalInput();
    void rebuildTargets();
    void rebuildWindows();
    void applyWindowState(WallpaperWindow *window);
    void updateAutoPause();
    WallpaperInfo wallpaperForMonitor(const QString &monitorId) const;

    SettingsManager *m_settings = nullptr;
    WallpaperLibrary *m_library = nullptr;
    QMap<QString, MonitorInfo> m_physicalMonitors;
    QMap<QString, MonitorInfo> m_monitors;
    QMap<QString, WallpaperWindow *> m_windows;
    QTimer m_autoPauseTimer;
    QTimer m_inputTimer;
    QSet<int> m_pressedKeys;
    bool m_hotkeyWasDown = false;
    bool m_manualPaused = false;
    bool m_autoPaused = false;
};
