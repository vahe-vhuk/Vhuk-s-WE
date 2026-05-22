#include "TrayController.h"

#include "AppConstants.h"
#include "ControlPanel.h"
#include "SettingsManager.h"
#include "WallpaperManager.h"

#include <QAction>
#include <QApplication>
#include <QDesktopServices>
#include <QMenu>
#include <QPainter>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QUrl>

namespace {
QIcon trayIcon()
{
    QIcon icon(QStringLiteral(":/assets/appicon.svg"));
    if (!icon.isNull()) {
        return icon;
    }

    QPixmap pixmap(64, 64);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setBrush(QColor("#2664ff"));
    painter.setPen(Qt::NoPen);
    painter.drawRoundedRect(QRectF(4, 4, 56, 56), 12, 12);
    painter.setPen(Qt::white);
    QFont font = painter.font();
    font.setBold(true);
    font.setPointSize(26);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, QStringLiteral("V"));
    return QIcon(pixmap);
}
}

TrayController::TrayController(ControlPanel *panel,
                               WallpaperManager *manager,
                               SettingsManager *settings,
                               QObject *parent)
    : QObject(parent)
    , m_panel(panel)
    , m_manager(manager)
    , m_settings(settings)
{
    m_tray = new QSystemTrayIcon(trayIcon(), this);
    m_tray->setToolTip(AppConstants::DisplayName);

    auto *menu = new QMenu();
    QAction *openAction = menu->addAction(qApp->style()->standardIcon(QStyle::SP_DesktopIcon),
                                          QStringLiteral("Open Control Panel"));
    m_pauseAction = menu->addAction(QString());
    QAction *reloadAction = menu->addAction(qApp->style()->standardIcon(QStyle::SP_BrowserReload),
                                            QStringLiteral("Reload Wallpapers"));
    QAction *folderAction = menu->addAction(qApp->style()->standardIcon(QStyle::SP_DirOpenIcon),
                                            QStringLiteral("Open Wallpaper Folder"));
    menu->addSeparator();
    QAction *quitAction = menu->addAction(qApp->style()->standardIcon(QStyle::SP_DialogCloseButton),
                                          QStringLiteral("Quit"));

    m_tray->setContextMenu(menu);

    connect(openAction, &QAction::triggered, m_panel, &ControlPanel::showPanel);
    connect(m_pauseAction, &QAction::triggered, this, [this]() {
        m_manager->setManualPaused(!m_manager->isManuallyPaused());
        updatePauseAction();
    });
    connect(reloadAction, &QAction::triggered, m_manager, &WallpaperManager::reloadAll);
    connect(folderAction, &QAction::triggered, this, [this]() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(m_settings->wallpapersDataRoot()));
    });
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);
    connect(m_manager, &WallpaperManager::pauseStateChanged, this, &TrayController::updatePauseAction);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            m_panel->showPanel();
        }
    });

    updatePauseAction();
    m_tray->show();
}

void TrayController::updatePauseAction()
{
    if (!m_pauseAction) {
        return;
    }

    if (m_manager->isManuallyPaused()) {
        m_pauseAction->setText(QStringLiteral("Resume Wallpapers"));
        m_pauseAction->setIcon(qApp->style()->standardIcon(QStyle::SP_MediaPlay));
    } else {
        m_pauseAction->setText(QStringLiteral("Pause Wallpapers"));
        m_pauseAction->setIcon(qApp->style()->standardIcon(QStyle::SP_MediaPause));
    }
}

