#include "WallpaperManager.h"

#include "WallpaperLibrary.h"
#include "WallpaperWindow.h"
#include "WindowsDesktop.h"

#include <QCursor>
#include <QGuiApplication>
#include <QScreen>
#include <QStringList>
#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
#ifdef Q_OS_WIN
struct HotkeyStroke
{
    bool valid = false;
    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    bool meta = false;
    int key = 0;
};

int tokenToVirtualKey(const QString &token)
{
    const QString text = token.trimmed().toUpper();
    if (text.length() == 1) {
        const QChar ch = text.at(0);
        if ((ch >= QLatin1Char('A') && ch <= QLatin1Char('Z'))
            || (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))) {
            return ch.unicode();
        }
    }
    if (text.startsWith(QLatin1Char('F'))) {
        bool ok = false;
        const int number = text.mid(1).toInt(&ok);
        if (ok && number >= 1 && number <= 24) {
            return VK_F1 + number - 1;
        }
    }
    if (text == QStringLiteral("SPACE")) return VK_SPACE;
    if (text == QStringLiteral("ENTER") || text == QStringLiteral("RETURN")) return VK_RETURN;
    if (text == QStringLiteral("ESC") || text == QStringLiteral("ESCAPE")) return VK_ESCAPE;
    if (text == QStringLiteral("TAB")) return VK_TAB;
    if (text == QStringLiteral("BACKSPACE")) return VK_BACK;
    if (text == QStringLiteral("DELETE") || text == QStringLiteral("DEL")) return VK_DELETE;
    if (text == QStringLiteral("INSERT") || text == QStringLiteral("INS")) return VK_INSERT;
    if (text == QStringLiteral("HOME")) return VK_HOME;
    if (text == QStringLiteral("END")) return VK_END;
    if (text == QStringLiteral("PAGEUP")) return VK_PRIOR;
    if (text == QStringLiteral("PAGEDOWN")) return VK_NEXT;
    if (text == QStringLiteral("UP")) return VK_UP;
    if (text == QStringLiteral("DOWN")) return VK_DOWN;
    if (text == QStringLiteral("LEFT")) return VK_LEFT;
    if (text == QStringLiteral("RIGHT")) return VK_RIGHT;
    return 0;
}

HotkeyStroke parseHotkey(const QString &text)
{
    HotkeyStroke hotkey;
    const QStringList parts = text.split(QLatin1Char('+'), Qt::SkipEmptyParts);
    for (const QString &part : parts) {
        const QString token = part.trimmed().toUpper();
        if (token == QStringLiteral("CTRL") || token == QStringLiteral("CONTROL")) {
            hotkey.ctrl = true;
        } else if (token == QStringLiteral("ALT")) {
            hotkey.alt = true;
        } else if (token == QStringLiteral("SHIFT")) {
            hotkey.shift = true;
        } else if (token == QStringLiteral("WIN")
                   || token == QStringLiteral("META")
                   || token == QStringLiteral("SUPER")) {
            hotkey.meta = true;
        } else {
            hotkey.key = tokenToVirtualKey(token);
        }
    }
    hotkey.valid = hotkey.key != 0;
    return hotkey;
}

bool keyDown(int virtualKey)
{
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

bool hotkeyDown(const HotkeyStroke &hotkey)
{
    if (!hotkey.valid || !keyDown(hotkey.key)) {
        return false;
    }
    if (hotkey.ctrl && !keyDown(VK_CONTROL)) return false;
    if (hotkey.alt && !keyDown(VK_MENU)) return false;
    if (hotkey.shift && !keyDown(VK_SHIFT)) return false;
    if (hotkey.meta && !keyDown(VK_LWIN) && !keyDown(VK_RWIN)) return false;
    return true;
}

bool shouldForwardVirtualKey(int virtualKey)
{
    return virtualKey >= 8
        && virtualKey <= 254
        && virtualKey != VK_LBUTTON
        && virtualKey != VK_RBUTTON
        && virtualKey != VK_MBUTTON
        && virtualKey != VK_XBUTTON1
        && virtualKey != VK_XBUTTON2;
}
#endif
}

WallpaperManager::WallpaperManager(SettingsManager *settings, WallpaperLibrary *library, QObject *parent)
    : QObject(parent)
    , m_settings(settings)
    , m_library(library)
{
    m_autoPauseTimer.setInterval(1500);
    m_inputTimer.setInterval(33);
    connect(&m_autoPauseTimer, &QTimer::timeout, this, &WallpaperManager::updateAutoPause);
    connect(&m_inputTimer, &QTimer::timeout, this, &WallpaperManager::processGlobalInput);
    connect(m_settings, &SettingsManager::settingsChanged, this, &WallpaperManager::applyRuntimeSettings);
    connect(m_settings, &SettingsManager::wallpaperSettingsChanged, this, &WallpaperManager::applyWallpaperSettings);
    connect(m_settings, &SettingsManager::monitorGroupsChanged, this, &WallpaperManager::refreshScreens);
    connect(m_settings, &SettingsManager::wallpaperAssignmentsChanged, this, &WallpaperManager::rebuildWindows);
    connect(m_library, &WallpaperLibrary::libraryChanged, this, &WallpaperManager::rebuildWindows);
}

WallpaperManager::~WallpaperManager()
{
    qDeleteAll(m_windows);
}

QList<MonitorInfo> WallpaperManager::monitors() const
{
    QList<MonitorInfo> values = m_monitors.values();
    std::sort(values.begin(), values.end(), [](const MonitorInfo &a, const MonitorInfo &b) {
        if (a.geometry.y() == b.geometry.y()) {
            return a.geometry.x() < b.geometry.x();
        }
        return a.geometry.y() < b.geometry.y();
    });
    return values;
}

QList<MonitorInfo> WallpaperManager::physicalMonitors() const
{
    QList<MonitorInfo> values = m_physicalMonitors.values();
    std::sort(values.begin(), values.end(), [](const MonitorInfo &a, const MonitorInfo &b) {
        if (a.physicalGeometry.y() == b.physicalGeometry.y()) {
            return a.physicalGeometry.x() < b.physicalGeometry.x();
        }
        return a.physicalGeometry.y() < b.physicalGeometry.y();
    });
    return values;
}

QString WallpaperManager::assignedWallpaperId(const QString &monitorId) const
{
    return wallpaperForMonitor(monitorId).id;
}

bool WallpaperManager::isPaused() const
{
    return m_manualPaused || m_autoPaused;
}

bool WallpaperManager::isManuallyPaused() const
{
    return m_manualPaused;
}

void WallpaperManager::initialize()
{
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen *) {
        refreshScreens();
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, [this](QScreen *) {
        refreshScreens();
    });

    refreshScreens();
    m_autoPauseTimer.start();
    m_inputTimer.start();
}

void WallpaperManager::refreshScreens()
{
    QMap<QString, MonitorInfo> nextPhysicalMonitors;
    QMap<QString, int> seenIds;
    const QMap<QString, MonitorInfo> previousTargets = m_monitors;

    const QList<QScreen *> screens = QGuiApplication::screens();
    for (QScreen *screen : screens) {
        if (!screen) {
            continue;
        }

        disconnect(screen, nullptr, this, nullptr);
        connect(screen, &QScreen::geometryChanged, this, [this](const QRect &) {
            refreshScreens();
        });
        connect(screen, &QScreen::logicalDotsPerInchChanged, this, [this](qreal) {
            refreshScreens();
        });

        MonitorInfo info = monitorInfoFromScreen(screen);
        const QString baseId = info.id;
        const int duplicateIndex = seenIds.value(baseId, 0);
        seenIds[baseId] = duplicateIndex + 1;
        if (duplicateIndex > 0) {
            info.id = QStringLiteral("%1#%2").arg(baseId).arg(duplicateIndex + 1);
        }
        nextPhysicalMonitors.insert(info.id, info);
    }

    auto differs = [](const QMap<QString, MonitorInfo> &left, const QMap<QString, MonitorInfo> &right) {
        if (left.keys() != right.keys()) {
            return true;
        }
        for (auto it = left.cbegin(); it != left.cend(); ++it) {
            const MonitorInfo other = right.value(it.key());
            if (it.value().geometry != other.geometry
                || it.value().physicalGeometry != other.physicalGeometry
                || it.value().devicePixelRatio != other.devicePixelRatio
                || it.value().isGroup != other.isGroup
                || it.value().memberIds != other.memberIds) {
                return true;
            }
        }
        return false;
    };

    const bool physicalChanged = differs(nextPhysicalMonitors, m_physicalMonitors);
    m_physicalMonitors = nextPhysicalMonitors;
    rebuildTargets();
    const bool targetsChanged = differs(m_monitors, previousTargets);
    rebuildWindows();
    if (physicalChanged || targetsChanged) {
        emit monitorsChanged();
    }
}

void WallpaperManager::applyWallpaper(const QString &monitorId, const QString &wallpaperId)
{
    const WallpaperInfo wallpaper = m_library->wallpaperById(wallpaperId);
    if (!wallpaper.isValid() || !m_monitors.contains(monitorId)) {
        return;
    }

    m_settings->setWallpaperForMonitor(monitorId, wallpaperId);
    if (WallpaperWindow *window = m_windows.value(monitorId, nullptr)) {
        window->setWallpaper(wallpaper);
        applyWindowState(window);
        window->attachToDesktop();
    }

    emit wallpaperAssignmentsChanged();
    emit statusMessage(QStringLiteral("Applied %1 to %2").arg(wallpaper.title, m_monitors.value(monitorId).label()));
}

void WallpaperManager::applyWallpaperToAll(const QString &wallpaperId)
{
    const WallpaperInfo wallpaper = m_library->wallpaperById(wallpaperId);
    if (!wallpaper.isValid()) {
        return;
    }

    for (const MonitorInfo &monitor : monitors()) {
        m_settings->setWallpaperForMonitor(monitor.id, wallpaperId);
        if (WallpaperWindow *window = m_windows.value(monitor.id, nullptr)) {
            window->setWallpaper(wallpaper);
            applyWindowState(window);
            window->attachToDesktop();
        }
    }

    emit wallpaperAssignmentsChanged();
    emit statusMessage(QStringLiteral("Applied %1 to all monitors").arg(wallpaper.title));
}

void WallpaperManager::reloadAll()
{
    for (WallpaperWindow *window : std::as_const(m_windows)) {
        window->reload();
        window->attachToDesktop();
    }
    emit statusMessage(QStringLiteral("Reloaded running wallpapers"));
}

void WallpaperManager::setManualPaused(bool paused)
{
    const bool wasPaused = isPaused();
    m_manualPaused = paused;
    for (WallpaperWindow *window : std::as_const(m_windows)) {
        window->setPaused(isPaused());
    }
    if (wasPaused != isPaused()) {
        emit pauseStateChanged(isPaused());
    }
}

void WallpaperManager::applyRuntimeSettings()
{
    updateAutoPause();
    for (WallpaperWindow *window : std::as_const(m_windows)) {
        applyWindowState(window);
    }
}

void WallpaperManager::processGlobalInput()
{
    const QPoint cursorPosition = QCursor::pos();
    for (WallpaperWindow *window : std::as_const(m_windows)) {
        if (window) {
            window->dispatchPointerPosition(cursorPosition);
        }
    }

#ifdef Q_OS_WIN
    AppSettings settings = m_settings->settings();
    const HotkeyStroke hotkey = parseHotkey(settings.interactionHotkey);
    const bool toggleDown = hotkeyDown(hotkey);
    if (toggleDown && !m_hotkeyWasDown) {
        settings.keyboardInteractionEnabled = !settings.keyboardInteractionEnabled;
        m_settings->setAppSettings(settings);
        emit statusMessage(settings.keyboardInteractionEnabled
                               ? QStringLiteral("Wallpaper keyboard input enabled")
                               : QStringLiteral("Wallpaper keyboard input disabled"));
    }
    m_hotkeyWasDown = toggleDown;

    if (!settings.keyboardInteractionEnabled || isPaused()) {
        for (int virtualKey : std::as_const(m_pressedKeys)) {
            for (WallpaperWindow *window : std::as_const(m_windows)) {
                if (window) {
                    window->dispatchKeyboardEvent(virtualKey, false, false);
                }
            }
        }
        m_pressedKeys.clear();
        return;
    }

    QSet<int> currentKeys;
    for (int virtualKey = 8; virtualKey <= 254; ++virtualKey) {
        if (shouldForwardVirtualKey(virtualKey) && keyDown(virtualKey)) {
            currentKeys.insert(virtualKey);
        }
    }

    for (int virtualKey : currentKeys) {
        if (!m_pressedKeys.contains(virtualKey)) {
            for (WallpaperWindow *window : std::as_const(m_windows)) {
                if (window) {
                    window->dispatchKeyboardEvent(virtualKey, true, false);
                }
            }
        }
    }

    for (int virtualKey : std::as_const(m_pressedKeys)) {
        if (!currentKeys.contains(virtualKey)) {
            for (WallpaperWindow *window : std::as_const(m_windows)) {
                if (window) {
                    window->dispatchKeyboardEvent(virtualKey, false, false);
                }
            }
        }
    }

    m_pressedKeys = currentKeys;
#endif
}

void WallpaperManager::applyWallpaperSettings(const QString &wallpaperId)
{
    for (WallpaperWindow *window : std::as_const(m_windows)) {
        if (!window) {
            continue;
        }
        if (!wallpaperId.isEmpty() && window->wallpaperId() != wallpaperId) {
            continue;
        }
        const WallpaperInfo wallpaper = m_library->wallpaperById(window->wallpaperId());
        if (wallpaper.isValid()) {
            window->setWallpaperSettings(m_settings->wallpaperSettingsJson(wallpaper));
        }
    }
}

MonitorInfo WallpaperManager::monitorInfoFromScreen(QScreen *screen) const
{
    MonitorInfo info;
    info.name = screen->name();
    info.manufacturer = screen->manufacturer();
    info.model = screen->model();
    info.serial = screen->serialNumber();
    info.geometry = screen->geometry();
    info.devicePixelRatio = screen->devicePixelRatio();
    info.logicalDpi = screen->logicalDotsPerInch();
    info.physicalGeometry = WindowsDesktop::physicalMonitorGeometry(info.name, info.geometry, info.devicePixelRatio);
    if (!info.physicalGeometry.isValid()) {
        info.physicalGeometry = info.geometry;
    }

    QStringList idParts;
    if (!info.name.isEmpty()) {
        idParts << info.name;
    }
    if (!info.serial.isEmpty()) {
        idParts << info.serial;
    }
    if (!info.model.isEmpty()) {
        idParts << info.model;
    }
    if (idParts.isEmpty()) {
        idParts << QStringLiteral("%1,%2,%3x%4")
                       .arg(info.geometry.x())
                       .arg(info.geometry.y())
                       .arg(info.geometry.width())
                       .arg(info.geometry.height());
    }
    info.id = idParts.join(QLatin1Char('|'));
    return info;
}

void WallpaperManager::rebuildTargets()
{
    QMap<QString, MonitorInfo> targets;
    QStringList coveredMonitorIds;

    for (const MonitorGroupInfo &group : m_settings->monitorGroups()) {
        QList<MonitorInfo> members;
        QRect logicalUnion;
        QRect physicalUnion;
        for (const QString &monitorId : group.monitorIds) {
            const MonitorInfo member = m_physicalMonitors.value(monitorId);
            if (member.id.isEmpty()) {
                continue;
            }
            members.append(member);
            logicalUnion = logicalUnion.isNull() ? member.geometry : logicalUnion.united(member.geometry);
            physicalUnion = physicalUnion.isNull() ? member.physicalGeometry : physicalUnion.united(member.physicalGeometry);
        }

        if (members.size() < 2 || !physicalUnion.isValid()) {
            continue;
        }

        MonitorInfo target;
        target.id = group.id;
        target.name = group.name;
        target.model = QStringLiteral("Spanned wallpaper");
        target.geometry = logicalUnion;
        target.physicalGeometry = physicalUnion;
        target.devicePixelRatio = members.first().devicePixelRatio;
        target.logicalDpi = members.first().logicalDpi;
        target.isGroup = true;
        target.memberIds = group.monitorIds;
        targets.insert(target.id, target);
        for (const QString &memberId : group.monitorIds) {
            if (!coveredMonitorIds.contains(memberId)) {
                coveredMonitorIds.append(memberId);
            }
        }
    }

    for (const MonitorInfo &monitor : std::as_const(m_physicalMonitors)) {
        if (!coveredMonitorIds.contains(monitor.id)) {
            targets.insert(monitor.id, monitor);
        }
    }

    m_monitors = targets;
}

void WallpaperManager::rebuildWindows()
{
    const QStringList activeMonitorIds = m_monitors.keys();
    const QList<QString> existingIds = m_windows.keys();
    for (const QString &monitorId : existingIds) {
        if (!activeMonitorIds.contains(monitorId)) {
            WallpaperWindow *window = m_windows.take(monitorId);
            window->hide();
            window->deleteLater();
        }
    }

    for (const MonitorInfo &monitor : monitors()) {
        WallpaperWindow *window = m_windows.value(monitor.id, nullptr);
        if (!window) {
            window = new WallpaperWindow(monitor);
            connect(window, &WallpaperWindow::loadFailed, this, &WallpaperManager::statusMessage);
            m_windows.insert(monitor.id, window);
        } else {
            window->setMonitorInfo(monitor);
        }

        const WallpaperInfo wallpaper = wallpaperForMonitor(monitor.id);
        if (wallpaper.isValid() && window->wallpaperId() != wallpaper.id) {
            window->setWallpaper(wallpaper);
        }

        applyWindowState(window);
        window->attachToDesktop();
    }

    emit wallpaperAssignmentsChanged();
}

void WallpaperManager::applyWindowState(WallpaperWindow *window)
{
    if (!window) {
        return;
    }

    const AppSettings settings = m_settings->settings();
    window->setMuted(settings.muted);
    window->setVolume(settings.volume);
    window->setInteractive(settings.interactionEnabled);
    window->setKeyboardInteractive(settings.keyboardInteractionEnabled, settings.interactionHotkey);
    const WallpaperInfo wallpaper = m_library->wallpaperById(window->wallpaperId());
    if (wallpaper.isValid()) {
        window->setWallpaperSettings(m_settings->wallpaperSettingsJson(wallpaper));
    }
    window->setPaused(isPaused());
}

void WallpaperManager::updateAutoPause()
{
    const bool wasPaused = isPaused();
    const AppSettings settings = m_settings->settings();
    bool autoPaused = false;

    if (settings.pauseOnFullscreen && WindowsDesktop::foregroundWindowIsFullscreen()) {
        autoPaused = true;
    }
    if (settings.pauseWhenOnBattery && WindowsDesktop::isOnBatteryPower()) {
        autoPaused = true;
    }

    if (m_autoPaused == autoPaused) {
        return;
    }

    m_autoPaused = autoPaused;
    for (WallpaperWindow *window : std::as_const(m_windows)) {
        window->setPaused(isPaused());
    }
    if (wasPaused != isPaused()) {
        emit pauseStateChanged(isPaused());
    }
}

WallpaperInfo WallpaperManager::wallpaperForMonitor(const QString &monitorId) const
{
    const QString assignedId = m_settings->wallpaperForMonitor(monitorId);
    WallpaperInfo wallpaper = m_library->wallpaperById(assignedId);
    if (wallpaper.isValid()) {
        return wallpaper;
    }

    return m_library->wallpaperById(m_library->defaultWallpaperId());
}
