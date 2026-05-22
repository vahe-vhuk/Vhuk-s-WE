#pragma once

#include <QColor>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

struct WallpaperSettingOption
{
    QString value;
    QString label;
};

struct WallpaperSettingDefinition
{
    QString id;
    QString label;
    QString type;
    QString description;
    QString filter;
    QString unit;
    QVariant defaultValue;
    QVariant minValue;
    QVariant maxValue;
    QVariant step;
    QVector<WallpaperSettingOption> options;

    bool isValid() const
    {
        return !id.isEmpty() && !type.isEmpty();
    }
};

struct WallpaperInfo
{
    QString id;
    QString title;
    QString author;
    QString description;
    QString path;
    QString entryFile;
    QString previewPath;
    QColor accent = QColor("#2664ff");
    QVector<WallpaperSettingDefinition> settings;
    bool bundled = false;

    bool isValid() const
    {
        return !id.isEmpty() && !path.isEmpty() && !entryFile.isEmpty();
    }
};

struct MonitorInfo
{
    QString id;
    QString name;
    QString manufacturer;
    QString model;
    QString serial;
    QRect geometry;
    QRect physicalGeometry;
    qreal devicePixelRatio = 1.0;
    qreal logicalDpi = 96.0;
    bool isGroup = false;
    QStringList memberIds;

    QString label() const
    {
        if (!model.isEmpty() && model != name) {
            return name + QStringLiteral(" - ") + model;
        }
        return name.isEmpty() ? QStringLiteral("Display") : name;
    }
};

struct MonitorGroupInfo
{
    QString id;
    QString name;
    QStringList monitorIds;
};
