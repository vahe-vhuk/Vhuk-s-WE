#include "WallpaperLibrary.h"

#include "SettingsManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

namespace {
const QStringList kBundledWallpapers = {
    QStringLiteral("audio-rings"),
    QStringLiteral("aurora-grid"),
    QStringLiteral("clockwork-city"),
    QStringLiteral("cursor-gravity"),
    QStringLiteral("keyboard-nebula"),
    QStringLiteral("media-showcase"),
    QStringLiteral("neon-matrix"),
    QStringLiteral("particle-ocean"),
    QStringLiteral("retro-sunset"),
    QStringLiteral("system-pulse"),
};

const QStringList kWallpaperFiles = {
    QStringLiteral("wallpaper.json"),
    QStringLiteral("index.html"),
    QStringLiteral("style.css"),
    QStringLiteral("index.js"),
    QStringLiteral("preview.svg"),
};

QString cleanId(QString id)
{
    id = id.trimmed().toLower();
    id.replace(QRegularExpression(QStringLiteral("[^a-z0-9_.-]+")), QStringLiteral("-"));
    id.replace(QRegularExpression(QStringLiteral("-+")), QStringLiteral("-"));
    id = id.trimmed();
    while (id.startsWith(QLatin1Char('-'))) {
        id.remove(0, 1);
    }
    while (id.endsWith(QLatin1Char('-'))) {
        id.chop(1);
    }
    return id.isEmpty() ? QStringLiteral("wallpaper") : id;
}

QVariant jsonValueToVariant(const QJsonValue &value)
{
    if (value.isBool()) {
        return value.toBool();
    }
    if (value.isDouble()) {
        return value.toDouble();
    }
    if (value.isString()) {
        return value.toString();
    }
    return value.toVariant();
}

QVector<WallpaperSettingDefinition> readSettingsSchema(const QJsonArray &array)
{
    QVector<WallpaperSettingDefinition> definitions;
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        WallpaperSettingDefinition definition;
        definition.id = cleanId(object.value(QStringLiteral("id")).toString());
        definition.label = object.value(QStringLiteral("label")).toString(definition.id);
        definition.type = object.value(QStringLiteral("type")).toString(QStringLiteral("range")).toLower();
        definition.description = object.value(QStringLiteral("description")).toString();
        definition.filter = object.value(QStringLiteral("filter")).toString();
        definition.unit = object.value(QStringLiteral("unit")).toString();
        definition.defaultValue = jsonValueToVariant(object.value(QStringLiteral("default")));
        definition.minValue = jsonValueToVariant(object.value(QStringLiteral("min")));
        definition.maxValue = jsonValueToVariant(object.value(QStringLiteral("max")));
        definition.step = jsonValueToVariant(object.value(QStringLiteral("step")));

        const QJsonArray options = object.value(QStringLiteral("options")).toArray();
        for (const QJsonValue &optionValue : options) {
            const QJsonObject optionObject = optionValue.toObject();
            WallpaperSettingOption option;
            option.value = optionObject.value(QStringLiteral("value")).toString();
            option.label = optionObject.value(QStringLiteral("label")).toString(option.value);
            if (!option.value.isEmpty()) {
                definition.options.append(option);
            }
        }

        if (definition.isValid()) {
            definitions.append(definition);
        }
    }
    return definitions;
}
}

WallpaperLibrary::WallpaperLibrary(SettingsManager *settings, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
{
    connect(m_settings, &SettingsManager::libraryRootsChanged, this, &WallpaperLibrary::reload);
    reload();
}

QVector<WallpaperInfo> WallpaperLibrary::wallpapers() const
{
    return m_wallpapers;
}

WallpaperInfo WallpaperLibrary::wallpaperById(const QString &id) const
{
    for (const WallpaperInfo &wallpaper : m_wallpapers) {
        if (wallpaper.id == id) {
            return wallpaper;
        }
    }
    return {};
}

QString WallpaperLibrary::defaultWallpaperId() const
{
    if (contains(QStringLiteral("aurora-grid"))) {
        return QStringLiteral("aurora-grid");
    }
    return m_wallpapers.isEmpty() ? QString() : m_wallpapers.first().id;
}

bool WallpaperLibrary::contains(const QString &id) const
{
    return wallpaperById(id).isValid();
}

void WallpaperLibrary::reload()
{
    extractBundledWallpapers();
    m_wallpapers.clear();
    scanRoot(m_settings->wallpapersDataRoot(), true);

    for (const QString &root : m_settings->customWallpaperRoots()) {
        scanRoot(root, false);
    }

    emit libraryChanged();
}

void WallpaperLibrary::extractBundledWallpapers()
{
    const QString root = m_settings->wallpapersDataRoot();
    for (const QString &wallpaperId : kBundledWallpapers) {
        QDir dir(root + QLatin1Char('/') + wallpaperId);
        if (!dir.exists()) {
            QDir().mkpath(dir.absolutePath());
        }

        for (const QString &fileName : kWallpaperFiles) {
            const QString sourcePath = QStringLiteral(":/wallpapers/%1/%2").arg(wallpaperId, fileName);
            const QString destinationPath = dir.filePath(fileName);
            QFile source(sourcePath);
            if (!source.open(QIODevice::ReadOnly)) {
                continue;
            }
            const QByteArray sourceBytes = source.readAll();

            QFile destination(destinationPath);
            if (destination.open(QIODevice::ReadOnly) && destination.readAll() == sourceBytes) {
                destination.close();
                continue;
            }
            destination.close();

            if (QFileInfo::exists(destinationPath)) {
                QFile::remove(destinationPath);
            }
            if (!destination.open(QIODevice::WriteOnly)) {
                continue;
            }
            destination.write(sourceBytes);
            destination.close();
            destination.setPermissions(QFileDevice::ReadOwner
                                       | QFileDevice::WriteOwner
                                       | QFileDevice::ReadUser
                                       | QFileDevice::WriteUser
                                       | QFileDevice::ReadGroup
                                       | QFileDevice::ReadOther);
        }
    }
}

void WallpaperLibrary::scanRoot(const QString &rootPath, bool bundled)
{
    QDir root(rootPath);
    if (!root.exists()) {
        return;
    }

    if (QFileInfo::exists(root.filePath(QStringLiteral("index.html")))) {
        scanWallpaperDirectory(root.absolutePath(), bundled);
        return;
    }

    const QFileInfoList children = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo &child : children) {
        scanWallpaperDirectory(child.absoluteFilePath(), bundled);
    }
}

void WallpaperLibrary::scanWallpaperDirectory(const QString &dirPath, bool bundled)
{
    WallpaperInfo info = readWallpaperInfo(dirPath, bundled);
    if (!info.isValid()) {
        return;
    }

    info.id = makeUniqueId(info.id);
    m_wallpapers.append(info);
}

WallpaperInfo WallpaperLibrary::readWallpaperInfo(const QString &dirPath, bool bundled) const
{
    QDir dir(dirPath);
    if (!QFileInfo::exists(dir.filePath(QStringLiteral("index.html")))) {
        return {};
    }

    WallpaperInfo info;
    info.path = dir.absolutePath();
    info.entryFile = dir.filePath(QStringLiteral("index.html"));
    info.previewPath = dir.filePath(QStringLiteral("preview.svg"));
    info.id = cleanId(QFileInfo(dirPath).fileName());
    info.title = QFileInfo(dirPath).fileName();
    info.author = QStringLiteral("Unknown");
    info.description = QStringLiteral("HTML/CSS/JS wallpaper project");
    info.bundled = bundled;

    QFile metadata(dir.filePath(QStringLiteral("wallpaper.json")));
    if (metadata.open(QIODevice::ReadOnly)) {
        const QJsonObject object = QJsonDocument::fromJson(metadata.readAll()).object();
        info.id = cleanId(object.value(QStringLiteral("id")).toString(info.id));
        info.title = object.value(QStringLiteral("title")).toString(info.title);
        info.author = object.value(QStringLiteral("author")).toString(info.author);
        info.description = object.value(QStringLiteral("description")).toString(info.description);
        const QString accent = object.value(QStringLiteral("accent")).toString();
        if (QColor(accent).isValid()) {
            info.accent = QColor(accent);
        }
        info.settings = readSettingsSchema(object.value(QStringLiteral("settings")).toArray());
    }

    return info;
}

QString WallpaperLibrary::makeUniqueId(const QString &baseId) const
{
    const QString base = cleanId(baseId);
    QString candidate = base;
    int suffix = 2;
    while (contains(candidate)) {
        candidate = QStringLiteral("%1-%2").arg(base).arg(suffix++);
    }
    return candidate;
}
