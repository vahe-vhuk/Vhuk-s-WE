#pragma once

#include <QObject>

class QAction;
class ControlPanel;
class QSystemTrayIcon;
class SettingsManager;
class WallpaperManager;

class TrayController : public QObject
{
    Q_OBJECT

public:
    explicit TrayController(ControlPanel *panel,
                            WallpaperManager *manager,
                            SettingsManager *settings,
                            QObject *parent = nullptr);

private slots:
    void updatePauseAction();

private:
    QSystemTrayIcon *m_tray = nullptr;
    QAction *m_pauseAction = nullptr;
    ControlPanel *m_panel = nullptr;
    WallpaperManager *m_manager = nullptr;
    SettingsManager *m_settings = nullptr;
};

