#pragma once

#include "WallpaperInfo.h"

#include <QObject>
#include <QVector>

class SettingsManager;

class WallpaperLibrary : public QObject
{
    Q_OBJECT

public:
    explicit WallpaperLibrary(SettingsManager *settings, QObject *parent = nullptr);

    QVector<WallpaperInfo> wallpapers() const;
    WallpaperInfo wallpaperById(const QString &id) const;
    QString defaultWallpaperId() const;
    bool contains(const QString &id) const;

public slots:
    void reload();

signals:
    void libraryChanged();

private:
    void extractBundledWallpapers();
    void scanRoot(const QString &rootPath, bool bundled);
    void scanWallpaperDirectory(const QString &dirPath, bool bundled);
    WallpaperInfo readWallpaperInfo(const QString &dirPath, bool bundled) const;
    QString makeUniqueId(const QString &baseId) const;

    SettingsManager *m_settings = nullptr;
    QVector<WallpaperInfo> m_wallpapers;
};

