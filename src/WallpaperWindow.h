#pragma once

#include "WallpaperInfo.h"

#include <QJsonObject>
#include <QPoint>
#include <QWebEngineView>

class WallpaperWindow : public QWebEngineView
{
    Q_OBJECT

public:
    explicit WallpaperWindow(const MonitorInfo &monitor, QWidget *parent = nullptr);

    QString wallpaperId() const;
    MonitorInfo monitorInfo() const;

    void setMonitorInfo(const MonitorInfo &monitor);
    void setWallpaper(const WallpaperInfo &wallpaper);
    void reload();
    void attachToDesktop();

    void setPaused(bool paused);
    void setMuted(bool muted);
    void setVolume(int volume);
    void setInteractive(bool interactive);
    void setKeyboardInteractive(bool keyboardInteractive, const QString &toggleHotkey);
    void setWallpaperSettings(const QJsonObject &settings);
    void dispatchPointerPosition(const QPoint &globalPosition);
    void dispatchKeyboardEvent(int virtualKey, bool pressed, bool repeat);

signals:
    void loadFailed(const QString &message);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onLoadFinished(bool ok);

private:
    void configureWebEngine();
    void installRuntimeScript();
    void dispatchRuntimeSettings();
    QString runtimePayloadJson() const;

    MonitorInfo m_monitor;
    WallpaperInfo m_wallpaper;
    bool m_paused = false;
    bool m_muted = false;
    int m_volume = 100;
    bool m_interactive = false;
    bool m_keyboardInteractive = false;
    QString m_toggleHotkey;
    QJsonObject m_wallpaperSettings;
};
