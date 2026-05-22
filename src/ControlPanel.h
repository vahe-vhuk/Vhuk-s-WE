#pragma once

#include "SettingsManager.h"
#include "WallpaperInfo.h"

#include <QMainWindow>
#include <QVariant>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QTableWidget;
class QCheckBox;
class QFormLayout;
class QScrollArea;
class WallpaperLibrary;
class WallpaperManager;

class ControlPanel : public QMainWindow
{
    Q_OBJECT

public:
    explicit ControlPanel(SettingsManager *settings,
                          WallpaperLibrary *library,
                          WallpaperManager *manager,
                          QWidget *parent = nullptr);

public slots:
    void showPanel();
    void refreshUi();

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void applySelectedWallpaperToMonitor();
    void applySelectedWallpaperToAll();
    void addWallpaperFolder();
    void removeSelectedWallpaperFolder();
    void openSelectedWallpaperFolder();
    void openDataWallpaperFolder();
    void openWallpaperGuide();
    void resetAssignments();
    void createMonitorGroup();
    void removeSelectedMonitorGroup();
    void saveSettingsFromUi();
    void populateWallpaperSettings();
    void saveWallpaperSetting(const QString &settingId, const QVariant &value);
    void updatePauseButton();

private:
    void buildUi();
    QWidget *buildLibraryPage();
    QWidget *buildSettingsPage();
    void populateMonitors();
    void populateWallpapers();
    void populateSettings();
    QWidget *createWallpaperSettingEditor(const WallpaperInfo &wallpaper,
                                          const WallpaperSettingDefinition &definition);
    void updateWallpaperGrid();
    QString selectedWallpaperId() const;
    QString selectedMonitorId() const;
    QStringList selectedPhysicalMonitorIds() const;
    WallpaperInfo selectedWallpaper() const;
    void selectWallpaper(const QString &wallpaperId);
    void setStatus(const QString &message);

    SettingsManager *m_settings = nullptr;
    WallpaperLibrary *m_library = nullptr;
    WallpaperManager *m_manager = nullptr;

    QTableWidget *m_monitorTable = nullptr;
    QListWidget *m_wallpaperList = nullptr;
    QPushButton *m_applyButton = nullptr;
    QPushButton *m_applyAllButton = nullptr;
    QPushButton *m_pauseButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_wallpaperSettingsTitle = nullptr;
    QLabel *m_wallpaperSettingsDescription = nullptr;
    QScrollArea *m_wallpaperSettingsScroll = nullptr;
    QWidget *m_wallpaperSettingsContainer = nullptr;
    QFormLayout *m_wallpaperSettingsForm = nullptr;

    QCheckBox *m_startMinimized = nullptr;
    QCheckBox *m_keepRunning = nullptr;
    QCheckBox *m_launchOnStartup = nullptr;
    QCheckBox *m_pauseFullscreen = nullptr;
    QCheckBox *m_pauseBattery = nullptr;
    QCheckBox *m_interactionEnabled = nullptr;
    QCheckBox *m_keyboardInteractionEnabled = nullptr;
    QCheckBox *m_muted = nullptr;
    QCheckBox *m_reloadDisplays = nullptr;
    QLineEdit *m_interactionHotkey = nullptr;
    QSlider *m_volumeSlider = nullptr;
    QLabel *m_volumeLabel = nullptr;

    bool m_updating = false;
};
