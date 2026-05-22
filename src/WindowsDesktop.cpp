#include "WindowsDesktop.h"

#include <QDebug>
#include <QtMath>

#ifdef Q_OS_WIN
#include <qt_windows.h>

namespace {
constexpr UINT kWorkerWMessage = 0x052C;

struct DesktopHost
{
    HWND hwnd = nullptr;
    HWND shellView = nullptr;
    QRect screenRect;
};

bool hasShellView(HWND window)
{
    return FindWindowExW(window, nullptr, L"SHELLDLL_DefView", nullptr) != nullptr;
}

QRect windowRect(HWND window)
{
    RECT rect = {};
    if (!GetWindowRect(window, &rect)) {
        return {};
    }
    return QRect(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
}

QRect virtualDesktopRect()
{
    return QRect(GetSystemMetrics(SM_XVIRTUALSCREEN),
                 GetSystemMetrics(SM_YVIRTUALSCREEN),
                 GetSystemMetrics(SM_CXVIRTUALSCREEN),
                 GetSystemMetrics(SM_CYVIRTUALSCREEN));
}

void prepareWorkerW()
{
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (progman) {
        DWORD_PTR result = 0;
        SendMessageTimeoutW(progman, kWorkerWMessage, 0, 0, SMTO_NORMAL, 1000, &result);
    }
}

DesktopHost findDesktopHost()
{
    prepareWorkerW();

    HWND progman = FindWindowW(L"Progman", nullptr);
    const QRect virtualDesktop = virtualDesktopRect();
    DesktopHost host;

    struct SearchState
    {
        QRect virtualDesktop;
        HWND firstWorkerWithoutIcons = nullptr;
        HWND visibleWorkerWithoutIcons = nullptr;
        HWND iconHost = nullptr;
        HWND shellView = nullptr;
    } state { virtualDesktop, nullptr, nullptr, nullptr, nullptr };

    EnumWindows([](HWND topWindow, LPARAM param) -> BOOL {
        auto *state = reinterpret_cast<SearchState *>(param);

        wchar_t className[128] = {};
        GetClassNameW(topWindow, className, 128);
        const bool worker = wcscmp(className, L"WorkerW") == 0;
        const QRect rect = windowRect(topWindow);
        const bool usefulSize = rect.width() > 0
            && rect.height() > 0
            && rect.intersects(state->virtualDesktop);
        HWND shellView = FindWindowExW(topWindow, nullptr, L"SHELLDLL_DefView", nullptr);

        if (worker && usefulSize && !shellView) {
            if (!state->firstWorkerWithoutIcons) {
                state->firstWorkerWithoutIcons = topWindow;
            }
            if (IsWindowVisible(topWindow) && !state->visibleWorkerWithoutIcons) {
                state->visibleWorkerWithoutIcons = topWindow;
            }
        }

        if (shellView) {
            state->iconHost = topWindow;
            state->shellView = shellView;
        }

        return TRUE;
    }, reinterpret_cast<LPARAM>(&state));

    if (state.iconHost && state.shellView) {
        host.hwnd = state.iconHost;
        host.shellView = state.shellView;
    } else if (progman && (host.shellView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr))) {
        host.hwnd = progman;
    } else if (state.visibleWorkerWithoutIcons) {
        host.hwnd = state.visibleWorkerWithoutIcons;
    } else if (state.firstWorkerWithoutIcons) {
        host.hwnd = state.firstWorkerWithoutIcons;
    } else {
        host.hwnd = progman;
    }

    if (host.hwnd && !IsWindowVisible(host.hwnd)) {
        ShowWindow(host.hwnd, SW_SHOWNA);
    }
    host.screenRect = host.hwnd ? windowRect(host.hwnd) : QRect();

    return host;
}

POINT mapScreenPointToClient(HWND parent, const QRect &screenGeometry)
{
    POINT point = { screenGeometry.x(), screenGeometry.y() };
    ScreenToClient(parent, &point);
    return point;
}

QString errorText(DWORD error)
{
    if (error == ERROR_SUCCESS) {
        return QString();
    }

    LPWSTR buffer = nullptr;
    const DWORD size = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER
                                          | FORMAT_MESSAGE_FROM_SYSTEM
                                          | FORMAT_MESSAGE_IGNORE_INSERTS,
                                      nullptr,
                                      error,
                                      MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                                      reinterpret_cast<LPWSTR>(&buffer),
                                      0,
                                      nullptr);
    QString text;
    if (size && buffer) {
        text = QString::fromWCharArray(buffer).trimmed();
        LocalFree(buffer);
    }
    return text;
}

QString normalizeDisplayName(QString name)
{
    name = name.trimmed();
    if (name.startsWith(QStringLiteral("\\\\.\\"))) {
        return name;
    }
    if (name.startsWith(QStringLiteral("DISPLAY"), Qt::CaseInsensitive)) {
        return QStringLiteral("\\\\.\\") + name;
    }
    return name;
}
}
#endif

bool WindowsDesktop::attachWindowToDesktop(WId windowId, const QRect &geometry)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(windowId);
    DesktopHost host = findDesktopHost();
    if (!hwnd || !host.hwnd) {
        qWarning() << "Cannot attach wallpaper window to desktop. hwnd/parent missing";
        return false;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_POPUP);
    style |= WS_CHILD | WS_VISIBLE;
    SetWindowLongPtrW(hwnd, GWL_STYLE, style);

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    exStyle &= ~WS_EX_APPWINDOW;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);

    if (GetParent(hwnd) != host.hwnd) {
        SetParent(hwnd, host.hwnd);
    }

    const POINT position = mapScreenPointToClient(host.hwnd, geometry);
    HWND zOrder = host.shellView ? host.shellView : HWND_TOP;
    SetWindowPos(hwnd,
                 zOrder,
                 position.x,
                 position.y,
                 geometry.width(),
                 geometry.height(),
                 SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    return true;
#else
    Q_UNUSED(windowId)
    Q_UNUSED(geometry)
    return false;
#endif
}

QRect WindowsDesktop::physicalMonitorGeometry(const QString &screenName,
                                              const QRect &logicalGeometry,
                                              qreal devicePixelRatio)
{
#ifdef Q_OS_WIN
    const QString targetName = normalizeDisplayName(screenName);
    struct SearchState
    {
        QString targetName;
        QRect result;
    } state { targetName, QRect() };

    EnumDisplayMonitors(nullptr, nullptr, [](HMONITOR monitor, HDC, LPRECT, LPARAM param) -> BOOL {
        auto *state = reinterpret_cast<SearchState *>(param);
        MONITORINFOEXW info = {};
        info.cbSize = sizeof(MONITORINFOEXW);
        if (!GetMonitorInfoW(monitor, &info)) {
            return TRUE;
        }

        const QString deviceName = QString::fromWCharArray(info.szDevice);
        if (!state->targetName.isEmpty()
            && deviceName.compare(state->targetName, Qt::CaseInsensitive) == 0) {
            state->result = QRect(info.rcMonitor.left,
                                  info.rcMonitor.top,
                                  info.rcMonitor.right - info.rcMonitor.left,
                                  info.rcMonitor.bottom - info.rcMonitor.top);
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&state));

    if (state.result.isValid()) {
        return state.result;
    }
#endif

    if (qFuzzyCompare(devicePixelRatio, 1.0)) {
        return logicalGeometry;
    }
    return QRect(qRound(logicalGeometry.x() * devicePixelRatio),
                 qRound(logicalGeometry.y() * devicePixelRatio),
                 qRound(logicalGeometry.width() * devicePixelRatio),
                 qRound(logicalGeometry.height() * devicePixelRatio));
}

void WindowsDesktop::setWindowClickThrough(WId windowId, bool enabled)
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(windowId);
    if (!hwnd) {
        return;
    }

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    if (enabled) {
        exStyle |= WS_EX_TRANSPARENT;
    } else {
        exStyle &= ~WS_EX_TRANSPARENT;
    }
    exStyle &= ~WS_EX_APPWINDOW;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
#else
    Q_UNUSED(windowId)
    Q_UNUSED(enabled)
#endif
}

bool WindowsDesktop::foregroundWindowIsFullscreen()
{
#ifdef Q_OS_WIN
    HWND foreground = GetForegroundWindow();
    if (!foreground || foreground == GetShellWindow()) {
        return false;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(foreground, &pid);
    if (pid == GetCurrentProcessId()) {
        return false;
    }

    if (!IsWindowVisible(foreground) || IsIconic(foreground)) {
        return false;
    }

    RECT rect = {};
    if (!GetWindowRect(foreground, &rect)) {
        return false;
    }

    HMONITOR monitor = MonitorFromWindow(foreground, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitorInfo = {};
    monitorInfo.cbSize = sizeof(MONITORINFO);
    if (!GetMonitorInfoW(monitor, &monitorInfo)) {
        return false;
    }

    constexpr int tolerance = 3;
    return rect.left <= monitorInfo.rcMonitor.left + tolerance
        && rect.top <= monitorInfo.rcMonitor.top + tolerance
        && rect.right >= monitorInfo.rcMonitor.right - tolerance
        && rect.bottom >= monitorInfo.rcMonitor.bottom - tolerance;
#else
    return false;
#endif
}

bool WindowsDesktop::isOnBatteryPower()
{
#ifdef Q_OS_WIN
    SYSTEM_POWER_STATUS status = {};
    if (!GetSystemPowerStatus(&status)) {
        return false;
    }
    return status.ACLineStatus == 0;
#else
    return false;
#endif
}

QString WindowsDesktop::lastErrorText()
{
#ifdef Q_OS_WIN
    return errorText(GetLastError());
#else
    return QString();
#endif
}
