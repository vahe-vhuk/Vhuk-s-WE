#pragma once

#include <QList>
#include <QRect>
#include <QString>
#include <QtGlobal>
#include <qwindowdefs.h>

class QScreen;

class WindowsDesktop
{
public:
    static bool attachWindowToDesktop(WId windowId, const QRect &geometry);
    static QRect physicalMonitorGeometry(const QString &screenName, const QRect &logicalGeometry, qreal devicePixelRatio);
    static void setWindowClickThrough(WId windowId, bool enabled);
    static bool foregroundWindowIsFullscreen();
    static bool isOnBatteryPower();
    static QString lastErrorText();
};
