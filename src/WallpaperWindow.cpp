#include "WallpaperWindow.h"

#include "AppConstants.h"
#include "WindowsDesktop.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QShowEvent>
#include <QTimer>
#include <QUrl>
#include <QWebEnginePermission>
#include <QWebEnginePage>
#include <QWebEngineScript>
#include <QWebEngineScriptCollection>
#include <QWebEngineSettings>
#include <QtGlobal>

namespace {
class WallpaperPage : public QWebEnginePage
{
public:
    explicit WallpaperPage(QObject *parent = nullptr)
        : QWebEnginePage(parent)
    {
    }

protected:
    void javaScriptConsoleMessage(JavaScriptConsoleMessageLevel level,
                                  const QString &message,
                                  int lineNumber,
                                  const QString &sourceId) override
    {
        Q_UNUSED(level)
        qInfo().noquote() << QStringLiteral("[Wallpaper JS] %1:%2 %3")
                                 .arg(sourceId, QString::number(lineNumber), message);
    }
};

QString jsBool(bool value)
{
    return value ? QStringLiteral("true") : QStringLiteral("false");
}

QString virtualKeyName(int virtualKey)
{
    if (virtualKey >= 'A' && virtualKey <= 'Z') {
        return QString(QChar(virtualKey));
    }
    if (virtualKey >= '0' && virtualKey <= '9') {
        return QString(QChar(virtualKey));
    }

    switch (virtualKey) {
    case 8:
        return QStringLiteral("Backspace");
    case 9:
        return QStringLiteral("Tab");
    case 13:
        return QStringLiteral("Enter");
    case 16:
        return QStringLiteral("Shift");
    case 17:
        return QStringLiteral("Control");
    case 18:
        return QStringLiteral("Alt");
    case 27:
        return QStringLiteral("Escape");
    case 32:
        return QStringLiteral(" ");
    case 33:
        return QStringLiteral("PageUp");
    case 34:
        return QStringLiteral("PageDown");
    case 35:
        return QStringLiteral("End");
    case 36:
        return QStringLiteral("Home");
    case 37:
        return QStringLiteral("ArrowLeft");
    case 38:
        return QStringLiteral("ArrowUp");
    case 39:
        return QStringLiteral("ArrowRight");
    case 40:
        return QStringLiteral("ArrowDown");
    case 45:
        return QStringLiteral("Insert");
    case 46:
        return QStringLiteral("Delete");
    default:
        if (virtualKey >= 112 && virtualKey <= 135) {
            return QStringLiteral("F%1").arg(virtualKey - 111);
        }
        return QStringLiteral("VK_%1").arg(virtualKey);
    }
}
}

WallpaperWindow::WallpaperWindow(const MonitorInfo &monitor, QWidget *parent)
    : QWebEngineView(parent)
    , m_monitor(monitor)
{
    setWindowTitle(QStringLiteral("%1 - %2").arg(AppConstants::DisplayName, monitor.label()));
    setWindowFlags(Qt::FramelessWindowHint
                   | Qt::Tool
                   | Qt::WindowDoesNotAcceptFocus
                   | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_NativeWindow);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAutoFillBackground(false);
    setPage(new WallpaperPage(this));
    setContextMenuPolicy(Qt::NoContextMenu);

    configureWebEngine();
    connect(page(), &QWebEnginePage::permissionRequested, this, [](QWebEnginePermission permission) {
        using PermissionType = QWebEnginePermission::PermissionType;
        switch (permission.permissionType()) {
        case PermissionType::MediaAudioCapture:
        case PermissionType::MediaVideoCapture:
        case PermissionType::MediaAudioVideoCapture:
        case PermissionType::DesktopVideoCapture:
        case PermissionType::DesktopAudioVideoCapture:
            permission.grant();
            break;
        default:
            permission.deny();
            break;
        }
    });
    connect(this, &QWebEngineView::loadFinished, this, &WallpaperWindow::onLoadFinished);

    setMonitorInfo(monitor);
}

QString WallpaperWindow::wallpaperId() const
{
    return m_wallpaper.id;
}

MonitorInfo WallpaperWindow::monitorInfo() const
{
    return m_monitor;
}

void WallpaperWindow::setMonitorInfo(const MonitorInfo &monitor)
{
    m_monitor = monitor;
    setWindowTitle(QStringLiteral("%1 - %2").arg(AppConstants::DisplayName, monitor.label()));
    setGeometry(monitor.geometry);
    if (isVisible()) {
        attachToDesktop();
    }
    dispatchRuntimeSettings();
}

void WallpaperWindow::setWallpaper(const WallpaperInfo &wallpaper)
{
    if (!wallpaper.isValid()) {
        return;
    }

    m_wallpaper = wallpaper;
    installRuntimeScript();
    load(QUrl::fromLocalFile(wallpaper.entryFile));
}

void WallpaperWindow::reload()
{
    if (m_wallpaper.isValid()) {
        installRuntimeScript();
        QWebEngineView::reload();
    }
}

void WallpaperWindow::attachToDesktop()
{
    setGeometry(m_monitor.geometry);
    if (!isVisible()) {
        show();
    }

    const QRect targetGeometry = m_monitor.physicalGeometry.isValid()
        ? m_monitor.physicalGeometry
        : m_monitor.geometry;
    WindowsDesktop::attachWindowToDesktop(winId(), targetGeometry);
    WindowsDesktop::setWindowClickThrough(winId(), !m_interactive);
    setAttribute(Qt::WA_TransparentForMouseEvents, !m_interactive);
}

void WallpaperWindow::setPaused(bool paused)
{
    if (m_paused == paused) {
        return;
    }
    m_paused = paused;
    dispatchRuntimeSettings();
}

void WallpaperWindow::setMuted(bool muted)
{
    if (m_muted == muted) {
        return;
    }
    m_muted = muted;
    if (page()) {
        page()->setAudioMuted(m_muted || m_volume <= 0);
    }
    dispatchRuntimeSettings();
}

void WallpaperWindow::setVolume(int volume)
{
    const int clamped = qBound(0, volume, 100);
    if (m_volume == clamped) {
        return;
    }
    m_volume = clamped;
    if (page()) {
        page()->setAudioMuted(m_muted || m_volume <= 0);
    }
    dispatchRuntimeSettings();
}

void WallpaperWindow::setWallpaperSettings(const QJsonObject &settings)
{
    if (m_wallpaperSettings == settings) {
        return;
    }
    m_wallpaperSettings = settings;
    dispatchRuntimeSettings();
}

void WallpaperWindow::setInteractive(bool interactive)
{
    if (m_interactive == interactive) {
        return;
    }
    m_interactive = interactive;
    attachToDesktop();
    dispatchRuntimeSettings();
}

void WallpaperWindow::setKeyboardInteractive(bool keyboardInteractive, const QString &toggleHotkey)
{
    if (m_keyboardInteractive == keyboardInteractive && m_toggleHotkey == toggleHotkey) {
        return;
    }
    m_keyboardInteractive = keyboardInteractive;
    m_toggleHotkey = toggleHotkey;
    dispatchRuntimeSettings();
}

void WallpaperWindow::dispatchPointerPosition(const QPoint &globalPosition)
{
    if (!page() || !m_monitor.geometry.isValid()) {
        return;
    }

    const QPoint local = globalPosition - m_monitor.geometry.topLeft();
    const bool inside = QRect(QPoint(0, 0), m_monitor.geometry.size()).contains(local);
    QJsonObject pointer;
    pointer.insert(QStringLiteral("globalX"), globalPosition.x());
    pointer.insert(QStringLiteral("globalY"), globalPosition.y());
    pointer.insert(QStringLiteral("x"), local.x());
    pointer.insert(QStringLiteral("y"), local.y());
    pointer.insert(QStringLiteral("normalizedX"), m_monitor.geometry.width() > 0
                                                 ? qBound(0.0, local.x() / double(m_monitor.geometry.width()), 1.0)
                                                 : 0.0);
    pointer.insert(QStringLiteral("normalizedY"), m_monitor.geometry.height() > 0
                                                 ? qBound(0.0, local.y() / double(m_monitor.geometry.height()), 1.0)
                                                 : 0.0);
    pointer.insert(QStringLiteral("width"), m_monitor.geometry.width());
    pointer.insert(QStringLiteral("height"), m_monitor.geometry.height());
    pointer.insert(QStringLiteral("inside"), inside);

    const QString code = QStringLiteral("window.__vhukDispatchPointer && window.__vhukDispatchPointer(%1);")
                             .arg(QString::fromUtf8(QJsonDocument(pointer).toJson(QJsonDocument::Compact)));
    page()->runJavaScript(code);
}

void WallpaperWindow::dispatchKeyboardEvent(int virtualKey, bool pressed, bool repeat)
{
    if (!page() || !m_keyboardInteractive) {
        return;
    }

    QJsonObject event;
    event.insert(QStringLiteral("type"), pressed ? QStringLiteral("keydown") : QStringLiteral("keyup"));
    event.insert(QStringLiteral("virtualKey"), virtualKey);
    event.insert(QStringLiteral("key"), virtualKeyName(virtualKey));
    event.insert(QStringLiteral("code"), QStringLiteral("VK_%1").arg(virtualKey));
    event.insert(QStringLiteral("repeat"), repeat);
    event.insert(QStringLiteral("altKey"), false);
    event.insert(QStringLiteral("ctrlKey"), false);
    event.insert(QStringLiteral("shiftKey"), false);
    event.insert(QStringLiteral("metaKey"), false);

    const QString code = QStringLiteral("window.__vhukDispatchKeyboard && window.__vhukDispatchKeyboard(%1);")
                             .arg(QString::fromUtf8(QJsonDocument(event).toJson(QJsonDocument::Compact)));
    page()->runJavaScript(code);
}

void WallpaperWindow::showEvent(QShowEvent *event)
{
    QWebEngineView::showEvent(event);
    attachToDesktop();
}

void WallpaperWindow::onLoadFinished(bool ok)
{
    if (!ok) {
        const QString message = QStringLiteral("Failed to load %1").arg(m_wallpaper.entryFile);
        emit loadFailed(message);
        setHtml(QStringLiteral("<!doctype html><html><body style=\"margin:0;background:#080a10;color:#fff;"
                               "font:16px Segoe UI,Arial;display:grid;place-items:center;height:100vh\">"
                               "<div><h2>Wallpaper failed to load</h2><p>%1</p></div></body></html>")
                    .arg(message.toHtmlEscaped()),
                QUrl::fromLocalFile(m_wallpaper.path + QLatin1Char('/')));
        return;
    }

    if (page()) {
        page()->setAudioMuted(m_muted || m_volume <= 0);
    }
    dispatchRuntimeSettings();
    attachToDesktop();
    QTimer::singleShot(250, this, [this]() {
        attachToDesktop();
    });
    QTimer::singleShot(1000, this, [this]() {
        attachToDesktop();
    });
}

void WallpaperWindow::configureWebEngine()
{
    QWebEngineSettings *webSettings = settings();
    webSettings->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
    webSettings->setAttribute(QWebEngineSettings::LocalStorageEnabled, true);
    webSettings->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
    webSettings->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
    webSettings->setAttribute(QWebEngineSettings::WebGLEnabled, true);
    webSettings->setAttribute(QWebEngineSettings::Accelerated2dCanvasEnabled, true);
    webSettings->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    webSettings->setAttribute(QWebEngineSettings::ScreenCaptureEnabled, true);
    webSettings->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);
    webSettings->setAttribute(QWebEngineSettings::ShowScrollBars, false);
}

void WallpaperWindow::installRuntimeScript()
{
    if (!page()) {
        return;
    }

    auto &scripts = page()->scripts();
    const QList<QWebEngineScript> existing = scripts.find(QStringLiteral("vhuk-we-runtime"));
    for (const QWebEngineScript &script : existing) {
        scripts.remove(script);
    }

    const QString source = QStringLiteral(R"JS(
(function() {
  const payload = %1;
  window.__vhukPaused = payload.settings.paused;
  window.__vhukVolume = payload.settings.volume / 100;
  window.__vhukMuted = payload.settings.muted;
  window.__vhukInteractive = payload.settings.interactive;
  window.__vhukKeyboardInteractive = payload.settings.keyboardInteractive;
  window.__vhukPointer = { x: 0, y: 0, globalX: 0, globalY: 0, normalizedX: 0, normalizedY: 0, inside: false };
  window.__vhukWallpaperSettings = payload.wallpaper.settings || {};
  function vhukFileUrl(path) {
    const text = String(path || '').replace(/\\/g, '/');
    if (/^[A-Za-z]:\//.test(text)) {
      const parts = text.split('/').map(function(part, index) {
        return index === 0 ? part : encodeURIComponent(part);
      });
      return 'file:///' + parts.join('/');
    }
    return text;
  }
  window.vhukWE = {
    appName: payload.appName,
    version: payload.version,
    monitor: payload.monitor,
    wallpaper: payload.wallpaper,
    settings: payload.settings,
    wallpaperSettings: window.__vhukWallpaperSettings,
    pointer: function() { return window.__vhukPointer; },
    fileUrl: vhukFileUrl,
    isPaused: function() { return window.__vhukPaused; },
    volume: function() { return window.__vhukVolume; },
    onPause: function(callback) {
      window.addEventListener('vhuk:pause', function(event) { callback(event.detail.paused, event.detail); });
    },
    onSettings: function(callback) {
      window.addEventListener('vhuk:settings', function(event) { callback(event.detail); });
    },
    onPointer: function(callback) {
      window.addEventListener('vhuk:pointer', function(event) { callback(event.detail); });
    },
    onKeyboard: function(callback) {
      window.addEventListener('vhuk:keyboard', function(event) { callback(event.detail); });
    }
  };
  window.__vhukDispatchPointer = function(detail) {
    window.__vhukPointer = detail;
    window.dispatchEvent(new CustomEvent('vhuk:pointer', { detail: detail }));
  };
  window.__vhukDispatchKeyboard = function(detail) {
    window.dispatchEvent(new CustomEvent('vhuk:keyboard', { detail: detail }));
  };
  document.documentElement.dataset.vhukWallpaperEngine = 'true';
  document.documentElement.classList.toggle('vhuk-paused', window.__vhukPaused);
  document.documentElement.classList.toggle('vhuk-keyboard-interactive', window.__vhukKeyboardInteractive);
})();
)JS").arg(runtimePayloadJson());

    QWebEngineScript script;
    script.setName(QStringLiteral("vhuk-we-runtime"));
    script.setInjectionPoint(QWebEngineScript::DocumentCreation);
    script.setWorldId(QWebEngineScript::MainWorld);
    script.setRunsOnSubFrames(true);
    script.setSourceCode(source);
    scripts.insert(script);
}

void WallpaperWindow::dispatchRuntimeSettings()
{
    if (!page()) {
        return;
    }

    const QString code = QStringLiteral(R"JS(
(function() {
  const payload = %5;
  const detail = {
    paused: %1,
    muted: %2,
    volume: %3,
    interactive: %4,
    keyboardInteractive: payload.settings.keyboardInteractive,
    monitor: payload.monitor,
    wallpaper: payload.wallpaper,
    wallpaperSettings: payload.wallpaper.settings || {}
  };
  window.__vhukPaused = detail.paused;
  window.__vhukMuted = detail.muted;
  window.__vhukVolume = detail.volume / 100;
  window.__vhukInteractive = detail.interactive;
  window.__vhukKeyboardInteractive = payload.settings.keyboardInteractive;
  window.__vhukWallpaperSettings = detail.wallpaperSettings;
  if (window.vhukWE) {
    window.vhukWE.monitor = detail.monitor;
    window.vhukWE.wallpaper = detail.wallpaper;
    window.vhukWE.settings = payload.settings;
    window.vhukWE.wallpaperSettings = detail.wallpaperSettings;
  }
  document.documentElement.classList.toggle('vhuk-paused', detail.paused);
  document.documentElement.classList.toggle('vhuk-keyboard-interactive', payload.settings.keyboardInteractive);
  document.querySelectorAll('audio,video').forEach(function(media) {
    media.muted = detail.muted || detail.volume <= 0;
  });
  window.dispatchEvent(new CustomEvent('vhuk:settings', { detail: detail }));
  window.dispatchEvent(new CustomEvent('vhuk:pause', { detail: { paused: detail.paused } }));
})();
)JS")
                             .arg(jsBool(m_paused),
                                  jsBool(m_muted),
                                  QString::number(m_volume),
                                  jsBool(m_interactive),
                                  runtimePayloadJson());

    page()->runJavaScript(code);
}

QString WallpaperWindow::runtimePayloadJson() const
{
    QJsonObject monitor;
    monitor.insert(QStringLiteral("id"), m_monitor.id);
    monitor.insert(QStringLiteral("name"), m_monitor.name);
    monitor.insert(QStringLiteral("label"), m_monitor.label());
    monitor.insert(QStringLiteral("x"), m_monitor.geometry.x());
    monitor.insert(QStringLiteral("y"), m_monitor.geometry.y());
    monitor.insert(QStringLiteral("width"), m_monitor.geometry.width());
    monitor.insert(QStringLiteral("height"), m_monitor.geometry.height());
    monitor.insert(QStringLiteral("physicalX"), m_monitor.physicalGeometry.x());
    monitor.insert(QStringLiteral("physicalY"), m_monitor.physicalGeometry.y());
    monitor.insert(QStringLiteral("physicalWidth"), m_monitor.physicalGeometry.width());
    monitor.insert(QStringLiteral("physicalHeight"), m_monitor.physicalGeometry.height());
    monitor.insert(QStringLiteral("devicePixelRatio"), m_monitor.devicePixelRatio);
    monitor.insert(QStringLiteral("logicalDpi"), m_monitor.logicalDpi);

    QJsonObject settings;
    settings.insert(QStringLiteral("paused"), m_paused);
    settings.insert(QStringLiteral("muted"), m_muted);
    settings.insert(QStringLiteral("volume"), m_volume);
    settings.insert(QStringLiteral("interactive"), m_interactive);
    settings.insert(QStringLiteral("keyboardInteractive"), m_keyboardInteractive);
    settings.insert(QStringLiteral("interactionHotkey"), m_toggleHotkey);

    QJsonObject wallpaper;
    wallpaper.insert(QStringLiteral("id"), m_wallpaper.id);
    wallpaper.insert(QStringLiteral("title"), m_wallpaper.title);
    wallpaper.insert(QStringLiteral("path"), m_wallpaper.path);
    wallpaper.insert(QStringLiteral("settings"), m_wallpaperSettings);

    QJsonObject payload;
    payload.insert(QStringLiteral("appName"), AppConstants::DisplayName);
    payload.insert(QStringLiteral("version"), AppConstants::Version);
    payload.insert(QStringLiteral("monitor"), monitor);
    payload.insert(QStringLiteral("settings"), settings);
    payload.insert(QStringLiteral("wallpaper"), wallpaper);

    return QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Compact));
}
