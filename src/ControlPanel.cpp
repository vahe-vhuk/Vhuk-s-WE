#include "ControlPanel.h"

#include "AppConstants.h"
#include "WallpaperLibrary.h"
#include "WallpaperManager.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLineEdit>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {
QListWidgetItem *selectedItem(QListWidget *list)
{
    const QList<QListWidgetItem *> items = list->selectedItems();
    return items.isEmpty() ? nullptr : items.first();
}

QIcon fallbackWallpaperIcon(const WallpaperInfo &wallpaper)
{
    QPixmap pixmap(320, 180);
    pixmap.fill(wallpaper.accent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    QLinearGradient gradient(QPointF(0, 0), QPointF(320, 180));
    gradient.setColorAt(0.0, wallpaper.accent.lighter(130));
    gradient.setColorAt(0.55, QColor("#151923"));
    gradient.setColorAt(1.0, wallpaper.accent.darker(170));
    painter.fillRect(pixmap.rect(), gradient);
    painter.setPen(QPen(QColor(255, 255, 255, 170), 2));
    for (int i = 0; i < 9; ++i) {
        painter.drawEllipse(QPointF(36 + i * 32, 90 + qSin(i) * 30), 36 + i * 2, 36 + i * 2);
    }
    painter.setPen(Qt::white);
    QFont font = painter.font();
    font.setBold(true);
    font.setPointSize(22);
    painter.setFont(font);
    painter.drawText(pixmap.rect().adjusted(18, 0, -18, -16), Qt::AlignLeft | Qt::AlignBottom, wallpaper.title);
    return QIcon(pixmap);
}

bool folderContainsWallpaper(const QString &path)
{
    QDir dir(path);
    if (QFileInfo::exists(dir.filePath(QStringLiteral("index.html")))) {
        return true;
    }

    const QFileInfoList children = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo &child : children) {
        QDir childDir(child.absoluteFilePath());
        if (QFileInfo::exists(childDir.filePath(QStringLiteral("index.html")))) {
            return true;
        }
    }
    return false;
}
}

ControlPanel::ControlPanel(SettingsManager *settings,
                           WallpaperLibrary *library,
                           WallpaperManager *manager,
                           QWidget *parent)
    : QMainWindow(parent)
    , m_settings(settings)
    , m_library(library)
    , m_manager(manager)
{
    buildUi();
    resize(m_settings->settings().controlPanelSize);

    connect(m_library, &WallpaperLibrary::libraryChanged, this, &ControlPanel::refreshUi);
    connect(m_settings, &SettingsManager::settingsChanged, this, &ControlPanel::populateSettings);
    connect(m_manager, &WallpaperManager::monitorsChanged, this, &ControlPanel::refreshUi);
    connect(m_manager, &WallpaperManager::wallpaperAssignmentsChanged, this, &ControlPanel::refreshUi);
    connect(m_manager, &WallpaperManager::pauseStateChanged, this, &ControlPanel::updatePauseButton);
    connect(m_manager, &WallpaperManager::statusMessage, this, &ControlPanel::setStatus);

    refreshUi();
}

void ControlPanel::showPanel()
{
    refreshUi();
    showNormal();
    raise();
    activateWindow();
}

void ControlPanel::refreshUi()
{
    if (m_updating) {
        return;
    }

    populateMonitors();
    populateWallpapers();
    populateSettings();
    populateWallpaperSettings();
    updatePauseButton();
}

void ControlPanel::closeEvent(QCloseEvent *event)
{
    AppSettings settings = m_settings->settings();
    settings.controlPanelSize = size();
    m_settings->setAppSettings(settings);

    if (settings.keepRunningOnClose) {
        hide();
        event->ignore();
        setStatus(QStringLiteral("Control panel hidden. %1 is still running in the tray.").arg(AppConstants::DisplayName));
        return;
    }

    event->accept();
    qApp->quit();
}

void ControlPanel::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    updateWallpaperGrid();
}

void ControlPanel::applySelectedWallpaperToMonitor()
{
    const QString wallpaperId = selectedWallpaperId();
    const QString monitorId = selectedMonitorId();
    if (wallpaperId.isEmpty() || monitorId.isEmpty()) {
        QMessageBox::information(this, AppConstants::DisplayName, QStringLiteral("Select a monitor and a wallpaper first."));
        return;
    }

    m_manager->applyWallpaper(monitorId, wallpaperId);
    refreshUi();
}

void ControlPanel::applySelectedWallpaperToAll()
{
    const QString wallpaperId = selectedWallpaperId();
    if (wallpaperId.isEmpty()) {
        QMessageBox::information(this, AppConstants::DisplayName, QStringLiteral("Select a wallpaper first."));
        return;
    }

    m_manager->applyWallpaperToAll(wallpaperId);
    refreshUi();
}

void ControlPanel::addWallpaperFolder()
{
    const QString path = QFileDialog::getExistingDirectory(this,
                                                           QStringLiteral("Add HTML wallpaper folder"),
                                                           QDir::homePath());
    if (path.isEmpty()) {
        return;
    }

    if (!folderContainsWallpaper(path)) {
        QMessageBox::warning(this,
                             AppConstants::DisplayName,
                             QStringLiteral("That folder does not contain a wallpaper project. A wallpaper folder must include index.html."));
        return;
    }

    m_settings->addCustomWallpaperRoot(path);
    m_library->reload();
    refreshUi();
    setStatus(QStringLiteral("Added wallpaper folder: %1").arg(QDir::toNativeSeparators(path)));
}

void ControlPanel::removeSelectedWallpaperFolder()
{
    const WallpaperInfo wallpaper = selectedWallpaper();
    if (!wallpaper.isValid()) {
        return;
    }
    if (wallpaper.bundled) {
        QMessageBox::information(this, AppConstants::DisplayName, QStringLiteral("Bundled test wallpapers cannot be removed from the library."));
        return;
    }

    const QString wallpaperPath = QDir(wallpaper.path).canonicalPath();
    QString rootToRemove;
    for (const QString &root : m_settings->customWallpaperRoots()) {
        const QString canonicalRoot = QDir(root).canonicalPath();
        if (wallpaperPath == canonicalRoot || wallpaperPath.startsWith(canonicalRoot + QLatin1Char('/'))) {
            rootToRemove = root;
            break;
        }
    }

    if (rootToRemove.isEmpty()) {
        QMessageBox::information(this, AppConstants::DisplayName, QStringLiteral("This wallpaper is not linked to a removable library folder."));
        return;
    }

    m_settings->removeCustomWallpaperRoot(rootToRemove);
    m_library->reload();
    refreshUi();
    setStatus(QStringLiteral("Removed library folder: %1").arg(QDir::toNativeSeparators(rootToRemove)));
}

void ControlPanel::openSelectedWallpaperFolder()
{
    const WallpaperInfo wallpaper = selectedWallpaper();
    if (!wallpaper.isValid()) {
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(wallpaper.path));
}

void ControlPanel::openDataWallpaperFolder()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_settings->wallpapersDataRoot()));
}

void ControlPanel::openWallpaperGuide()
{
    const QString guidePath = QDir(m_settings->dataRoot()).filePath(QStringLiteral("wallpaper-guide.html"));
    QFile::remove(guidePath);
    if (!QFile::copy(QStringLiteral(":/docs/wallpaper-guide.html"), guidePath)) {
        QMessageBox::warning(this,
                             AppConstants::DisplayName,
                             QStringLiteral("Could not open the wallpaper creator guide."));
        return;
    }
    QFile(guidePath).setPermissions(QFileDevice::ReadOwner
                                    | QFileDevice::WriteOwner
                                    | QFileDevice::ReadUser
                                    | QFileDevice::WriteUser
                                    | QFileDevice::ReadGroup
                                    | QFileDevice::ReadOther);
    QDesktopServices::openUrl(QUrl::fromLocalFile(guidePath));
}

void ControlPanel::resetAssignments()
{
    if (QMessageBox::question(this,
                              AppConstants::DisplayName,
                              QStringLiteral("Reset all monitor wallpaper assignments to the default wallpaper?"))
        != QMessageBox::Yes) {
        return;
    }

    m_settings->clearMonitorWallpapers();
    m_manager->refreshScreens();
    refreshUi();
}

void ControlPanel::createMonitorGroup()
{
    const QStringList monitorIds = selectedPhysicalMonitorIds();
    if (monitorIds.size() < 2) {
        QMessageBox::information(this,
                                 AppConstants::DisplayName,
                                 QStringLiteral("Select two or more physical desktops to create a spanned wallpaper group."));
        return;
    }

    const QString name = QStringLiteral("Group %1").arg(m_settings->monitorGroups().size() + 1);
    MonitorGroupInfo group = m_settings->addMonitorGroup(name, monitorIds);
    if (!group.id.isEmpty()) {
        m_settings->setWallpaperForMonitor(group.id, selectedWallpaperId().isEmpty()
                                                         ? m_library->defaultWallpaperId()
                                                         : selectedWallpaperId());
        setStatus(QStringLiteral("Created %1 across %2 displays").arg(group.name).arg(group.monitorIds.size()));
    }
    m_manager->refreshScreens();
    refreshUi();
}

void ControlPanel::removeSelectedMonitorGroup()
{
    const QString monitorId = selectedMonitorId();
    if (!monitorId.startsWith(QStringLiteral("group:"))) {
        QMessageBox::information(this, AppConstants::DisplayName, QStringLiteral("Select a display group first."));
        return;
    }

    m_settings->removeMonitorGroup(monitorId);
    m_manager->refreshScreens();
    refreshUi();
    setStatus(QStringLiteral("Removed display group"));
}

void ControlPanel::saveSettingsFromUi()
{
    if (m_updating) {
        return;
    }

    AppSettings settings = m_settings->settings();
    settings.startMinimized = m_startMinimized->isChecked();
    settings.keepRunningOnClose = m_keepRunning->isChecked();
    settings.pauseOnFullscreen = m_pauseFullscreen->isChecked();
    settings.pauseWhenOnBattery = m_pauseBattery->isChecked();
    settings.interactionEnabled = m_interactionEnabled->isChecked();
    settings.keyboardInteractionEnabled = m_keyboardInteractionEnabled->isChecked();
    settings.muted = m_muted->isChecked();
    settings.reloadOnDisplayChange = m_reloadDisplays->isChecked();
    settings.interactionHotkey = m_interactionHotkey->text().trimmed().isEmpty()
        ? QStringLiteral("Ctrl+Alt+K")
        : m_interactionHotkey->text().trimmed();
    settings.volume = m_volumeSlider->value();
    settings.controlPanelSize = size();

    m_settings->setAppSettings(settings);
    m_settings->setRunAtStartup(m_launchOnStartup->isChecked());
    m_manager->applyRuntimeSettings();

    m_volumeLabel->setText(QStringLiteral("%1%").arg(settings.volume));
}

void ControlPanel::populateWallpaperSettings()
{
    if (!m_wallpaperSettingsForm || !m_wallpaperSettingsTitle) {
        return;
    }

    while (m_wallpaperSettingsForm->rowCount() > 0) {
        m_wallpaperSettingsForm->removeRow(0);
    }

    const WallpaperInfo wallpaper = selectedWallpaper();
    if (!wallpaper.isValid()) {
        m_wallpaperSettingsTitle->setText(QStringLiteral("No wallpaper selected"));
        m_wallpaperSettingsDescription->clear();
        return;
    }

    m_wallpaperSettingsTitle->setText(wallpaper.title);
    m_wallpaperSettingsDescription->setText(wallpaper.description);

    if (wallpaper.settings.isEmpty()) {
        auto *label = new QLabel(QStringLiteral("This wallpaper does not expose custom settings."), m_wallpaperSettingsContainer);
        label->setWordWrap(true);
        m_wallpaperSettingsForm->addRow(label);
        return;
    }

    for (const WallpaperSettingDefinition &definition : wallpaper.settings) {
        QWidget *editor = createWallpaperSettingEditor(wallpaper, definition);
        if (!editor) {
            continue;
        }
        if (!definition.description.isEmpty()) {
            editor->setToolTip(definition.description);
        }
        QString label = definition.label;
        if (!definition.unit.isEmpty()) {
            label += QStringLiteral(" (%1)").arg(definition.unit);
        }
        m_wallpaperSettingsForm->addRow(label, editor);
    }
}

void ControlPanel::saveWallpaperSetting(const QString &settingId, const QVariant &value)
{
    if (m_updating) {
        return;
    }

    const QString wallpaperId = selectedWallpaperId();
    if (wallpaperId.isEmpty()) {
        return;
    }

    m_settings->setWallpaperSettingValue(wallpaperId, settingId, value);
    setStatus(QStringLiteral("Updated %1 setting").arg(m_library->wallpaperById(wallpaperId).title));
}

void ControlPanel::updatePauseButton()
{
    if (!m_pauseButton) {
        return;
    }

    if (m_manager->isManuallyPaused()) {
        m_pauseButton->setText(QStringLiteral("Resume All"));
        m_pauseButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    } else {
        m_pauseButton->setText(QStringLiteral("Pause All"));
        m_pauseButton->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
    }
    populateMonitors();
}

QWidget *ControlPanel::createWallpaperSettingEditor(const WallpaperInfo &wallpaper,
                                                    const WallpaperSettingDefinition &definition)
{
    const QVariant value = m_settings->wallpaperSettingValue(wallpaper.id, definition);
    const QString type = definition.type.toLower();

    if (type == QStringLiteral("info")) {
        auto *label = new QLabel(definition.description.isEmpty() ? definition.label : definition.description,
                                 m_wallpaperSettingsContainer);
        label->setWordWrap(true);
        return label;
    }

    if (type == QStringLiteral("boolean") || type == QStringLiteral("bool")) {
        auto *checkBox = new QCheckBox(m_wallpaperSettingsContainer);
        checkBox->setChecked(value.toBool());
        connect(checkBox, &QCheckBox::toggled, this, [this, id = definition.id](bool checked) {
            saveWallpaperSetting(id, checked);
        });
        return checkBox;
    }

    if (type == QStringLiteral("select") || type == QStringLiteral("choice")) {
        auto *combo = new QComboBox(m_wallpaperSettingsContainer);
        for (const WallpaperSettingOption &option : definition.options) {
            combo->addItem(option.label, option.value);
        }
        const int index = combo->findData(value.toString());
        if (index >= 0) {
            combo->setCurrentIndex(index);
        }
        connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, id = definition.id]() {
            saveWallpaperSetting(id, combo->currentData().toString());
        });
        return combo;
    }

    if (type == QStringLiteral("color")) {
        auto *button = new QPushButton(m_wallpaperSettingsContainer);
        auto applyColor = [button](const QColor &color) {
            button->setText(color.name(QColor::HexRgb));
            button->setStyleSheet(QStringLiteral("QPushButton { background:%1; color:%2; }")
                                      .arg(color.name(QColor::HexRgb),
                                           color.lightness() < 128 ? QStringLiteral("#ffffff") : QStringLiteral("#101010")));
        };
        QColor color(value.toString());
        if (!color.isValid()) {
            color = QColor(definition.defaultValue.toString());
        }
        if (!color.isValid()) {
            color = wallpaper.accent;
        }
        applyColor(color);
        connect(button, &QPushButton::clicked, this, [this, button, applyColor, id = definition.id]() {
            const QColor current(button->text());
            const QColor color = QColorDialog::getColor(current.isValid() ? current : QColor("#ffffff"), this);
            if (!color.isValid()) {
                return;
            }
            applyColor(color);
            saveWallpaperSetting(id, color.name(QColor::HexRgb));
        });
        return button;
    }

    if (type == QStringLiteral("file") || type == QStringLiteral("media")) {
        auto *row = new QWidget(m_wallpaperSettingsContainer);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        auto *lineEdit = new QLineEdit(value.toString(), row);
        auto *browse = new QPushButton(style()->standardIcon(QStyle::SP_DialogOpenButton), QString(), row);
        browse->setFixedWidth(34);
        layout->addWidget(lineEdit, 1);
        layout->addWidget(browse);
        connect(lineEdit, &QLineEdit::editingFinished, this, [this, lineEdit, id = definition.id]() {
            saveWallpaperSetting(id, lineEdit->text());
        });
        connect(browse, &QPushButton::clicked, this, [this, lineEdit, definition]() {
            const QString path = QFileDialog::getOpenFileName(this,
                                                              QStringLiteral("Select media file"),
                                                              lineEdit->text().isEmpty() ? QDir::homePath() : QFileInfo(lineEdit->text()).absolutePath(),
                                                              definition.filter.isEmpty()
                                                                  ? QStringLiteral("Media (*.mp4 *.webm *.mov *.mp3 *.wav *.ogg *.png *.jpg *.jpeg *.gif);;All files (*.*)")
                                                                  : definition.filter);
            if (path.isEmpty()) {
                return;
            }
            lineEdit->setText(QDir::toNativeSeparators(path));
            saveWallpaperSetting(definition.id, path);
        });
        return row;
    }

    if (type == QStringLiteral("directory") || type == QStringLiteral("folder")) {
        auto *row = new QWidget(m_wallpaperSettingsContainer);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        auto *lineEdit = new QLineEdit(value.toString(), row);
        auto *browse = new QPushButton(style()->standardIcon(QStyle::SP_DirOpenIcon), QString(), row);
        browse->setFixedWidth(34);
        layout->addWidget(lineEdit, 1);
        layout->addWidget(browse);
        connect(lineEdit, &QLineEdit::editingFinished, this, [this, lineEdit, id = definition.id]() {
            saveWallpaperSetting(id, lineEdit->text());
        });
        connect(browse, &QPushButton::clicked, this, [this, lineEdit, id = definition.id]() {
            const QString path = QFileDialog::getExistingDirectory(this,
                                                                   QStringLiteral("Select folder"),
                                                                   lineEdit->text().isEmpty() ? QDir::homePath() : lineEdit->text());
            if (path.isEmpty()) {
                return;
            }
            lineEdit->setText(QDir::toNativeSeparators(path));
            saveWallpaperSetting(id, path);
        });
        return row;
    }

    if (type == QStringLiteral("range")) {
        auto *row = new QWidget(m_wallpaperSettingsContainer);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        auto *slider = new QSlider(Qt::Horizontal, row);
        auto *label = new QLabel(row);
        const int minimum = definition.minValue.isValid() ? definition.minValue.toInt() : 0;
        const int maximum = definition.maxValue.isValid() ? definition.maxValue.toInt() : 100;
        slider->setRange(minimum, maximum);
        slider->setValue(value.toInt());
        label->setMinimumWidth(42);
        label->setText(QString::number(slider->value()));
        layout->addWidget(slider, 1);
        layout->addWidget(label);
        connect(slider, &QSlider::valueChanged, this, [this, label, id = definition.id](int nextValue) {
            label->setText(QString::number(nextValue));
            saveWallpaperSetting(id, nextValue);
        });
        return row;
    }

    if (type == QStringLiteral("number")) {
        auto *spinBox = new QDoubleSpinBox(m_wallpaperSettingsContainer);
        spinBox->setRange(definition.minValue.isValid() ? definition.minValue.toDouble() : -999999.0,
                          definition.maxValue.isValid() ? definition.maxValue.toDouble() : 999999.0);
        spinBox->setSingleStep(definition.step.isValid() ? definition.step.toDouble() : 1.0);
        spinBox->setDecimals(2);
        spinBox->setValue(value.toDouble());
        connect(spinBox, &QDoubleSpinBox::valueChanged, this, [this, id = definition.id](double nextValue) {
            saveWallpaperSetting(id, nextValue);
        });
        return spinBox;
    }

    if (type == QStringLiteral("integer") || type == QStringLiteral("int")) {
        auto *spinBox = new QSpinBox(m_wallpaperSettingsContainer);
        spinBox->setRange(definition.minValue.isValid() ? definition.minValue.toInt() : -999999,
                          definition.maxValue.isValid() ? definition.maxValue.toInt() : 999999);
        spinBox->setSingleStep(definition.step.isValid() ? definition.step.toInt() : 1);
        spinBox->setValue(value.toInt());
        connect(spinBox, &QSpinBox::valueChanged, this, [this, id = definition.id](int nextValue) {
            saveWallpaperSetting(id, nextValue);
        });
        return spinBox;
    }

    if (type == QStringLiteral("textarea") || type == QStringLiteral("multiline")) {
        auto *edit = new QPlainTextEdit(value.toString(), m_wallpaperSettingsContainer);
        edit->setMinimumHeight(84);
        connect(edit, &QPlainTextEdit::textChanged, this, [this, edit, id = definition.id]() {
            saveWallpaperSetting(id, edit->toPlainText());
        });
        return edit;
    }

    auto *lineEdit = new QLineEdit(value.toString(), m_wallpaperSettingsContainer);
    if (type == QStringLiteral("password")) {
        lineEdit->setEchoMode(QLineEdit::Password);
    }
    connect(lineEdit, &QLineEdit::editingFinished, this, [this, lineEdit, id = definition.id]() {
        saveWallpaperSetting(id, lineEdit->text());
    });
    return lineEdit;
}

void ControlPanel::buildUi()
{
    setWindowTitle(QStringLiteral("%1 Control Panel").arg(AppConstants::DisplayName));
    setWindowIcon(QIcon(QStringLiteral(":/assets/appicon.svg")));
    setMinimumSize(940, 620);
    setStyleSheet(QStringLiteral(R"CSS(
QMainWindow {
    background: #f4f7fb;
}
QTabWidget::pane {
    border: 1px solid #d8e0ec;
    border-radius: 8px;
    background: #ffffff;
}
QTabBar::tab {
    padding: 7px 14px;
    margin-right: 4px;
    border: 1px solid #d8e0ec;
    border-bottom: none;
    border-top-left-radius: 6px;
    border-top-right-radius: 6px;
    background: #edf3fb;
}
QTabBar::tab:selected {
    background: #ffffff;
    color: #14324a;
}
QGroupBox {
    border: 1px solid #d8e0ec;
    border-radius: 8px;
    margin-top: 10px;
    background: #ffffff;
    font-weight: 600;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 10px;
    padding: 0 6px;
    color: #16334d;
}
QWidget#CommandBar {
    border: 1px solid #d8e0ec;
    border-radius: 8px;
    background: #ffffff;
}
QPushButton {
    border: 1px solid #c8d4e3;
    border-radius: 6px;
    padding: 6px 10px;
    background: #f7faff;
    color: #10283d;
}
QPushButton:hover {
    background: #eaf3ff;
    border-color: #8eb8e8;
}
QPushButton:pressed {
    background: #dbeeff;
}
QTableWidget, QListWidget, QScrollArea, QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QPlainTextEdit {
    border: 1px solid #d8e0ec;
    border-radius: 6px;
    background: #ffffff;
}
QHeaderView::section {
    background: #eef4fb;
    border: none;
    border-right: 1px solid #d8e0ec;
    padding: 6px;
    font-weight: 600;
}
QListWidget::item {
    border-radius: 8px;
    padding: 6px;
}
QListWidget::item:selected {
    background: #dcebff;
    color: #10283d;
}
)CSS"));

    auto *tabs = new QTabWidget(this);
    tabs->addTab(buildLibraryPage(), style()->standardIcon(QStyle::SP_DesktopIcon), QStringLiteral("Wallpapers"));
    tabs->addTab(buildSettingsPage(), style()->standardIcon(QStyle::SP_FileDialogDetailedView), QStringLiteral("Settings"));
    setCentralWidget(tabs);

    m_statusLabel = new QLabel(QStringLiteral("Engine ready"), this);
    statusBar()->addPermanentWidget(m_statusLabel, 1);
}

QWidget *ControlPanel::buildLibraryPage()
{
    auto *page = new QWidget(this);
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(12, 12, 12, 12);
    pageLayout->setSpacing(10);

    auto *commandBar = new QWidget(page);
    commandBar->setObjectName(QStringLiteral("CommandBar"));
    auto *commandLayout = new QHBoxLayout(commandBar);
    commandLayout->setContentsMargins(10, 8, 10, 8);
    commandLayout->setSpacing(8);
    m_applyButton = new QPushButton(style()->standardIcon(QStyle::SP_DialogApplyButton), QStringLiteral("Apply"), commandBar);
    m_applyAllButton = new QPushButton(style()->standardIcon(QStyle::SP_DialogYesButton), QStringLiteral("Apply All"), commandBar);
    auto *refreshButton = new QPushButton(style()->standardIcon(QStyle::SP_BrowserReload), QStringLiteral("Refresh"), commandBar);
    auto *createGroupButton = new QPushButton(style()->standardIcon(QStyle::SP_FileDialogNewFolder), QStringLiteral("Create Group"), commandBar);
    auto *removeGroupButton = new QPushButton(style()->standardIcon(QStyle::SP_DialogDiscardButton), QStringLiteral("Remove Group"), commandBar);
    auto *addButton = new QPushButton(style()->standardIcon(QStyle::SP_DialogOpenButton), QStringLiteral("Add Folder"), commandBar);
    auto *removeButton = new QPushButton(style()->standardIcon(QStyle::SP_TrashIcon), QStringLiteral("Remove Folder"), commandBar);
    auto *openButton = new QPushButton(style()->standardIcon(QStyle::SP_DirOpenIcon), QStringLiteral("Open Folder"), commandBar);
    auto *reloadButton = new QPushButton(style()->standardIcon(QStyle::SP_BrowserReload), QStringLiteral("Reload Running"), commandBar);
    auto *guideButton = new QPushButton(style()->standardIcon(QStyle::SP_FileDialogInfoView), QStringLiteral("Guide"), commandBar);
    m_pauseButton = new QPushButton(commandBar);
    commandLayout->addWidget(m_applyButton);
    commandLayout->addWidget(m_applyAllButton);
    commandLayout->addWidget(refreshButton);
    commandLayout->addSpacing(12);
    commandLayout->addWidget(createGroupButton);
    commandLayout->addWidget(removeGroupButton);
    commandLayout->addSpacing(12);
    commandLayout->addWidget(addButton);
    commandLayout->addWidget(removeButton);
    commandLayout->addWidget(openButton);
    commandLayout->addWidget(reloadButton);
    commandLayout->addWidget(guideButton);
    commandLayout->addStretch(1);
    commandLayout->addWidget(m_pauseButton);
    pageLayout->addWidget(commandBar);

    auto *monitorGroup = new QGroupBox(QStringLiteral("Connected Desktops"), page);
    monitorGroup->setMaximumHeight(152);
    auto *monitorLayout = new QVBoxLayout(monitorGroup);
    monitorLayout->setContentsMargins(10, 8, 10, 10);
    m_monitorTable = new QTableWidget(monitorGroup);
    m_monitorTable->setColumnCount(4);
    m_monitorTable->setHorizontalHeaderLabels({QStringLiteral("Desktop"),
                                               QStringLiteral("Resolution"),
                                               QStringLiteral("Wallpaper"),
                                               QStringLiteral("Status")});
    m_monitorTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_monitorTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_monitorTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_monitorTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_monitorTable->verticalHeader()->setVisible(false);
    m_monitorTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_monitorTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_monitorTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_monitorTable->setAlternatingRowColors(true);
    monitorLayout->addWidget(m_monitorTable);
    pageLayout->addWidget(monitorGroup);

    auto *libraryGroup = new QGroupBox(QStringLiteral("Wallpaper Library"), page);
    auto *libraryLayout = new QVBoxLayout(libraryGroup);

    auto *libraryContent = new QSplitter(Qt::Horizontal, libraryGroup);
    m_wallpaperList = new QListWidget(libraryGroup);
    m_wallpaperList->setViewMode(QListView::IconMode);
    m_wallpaperList->setIconSize(QSize(180, 102));
    m_wallpaperList->setGridSize(QSize(220, 158));
    m_wallpaperList->setResizeMode(QListView::Adjust);
    m_wallpaperList->setMovement(QListView::Static);
    m_wallpaperList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_wallpaperList->setWordWrap(true);
    libraryContent->addWidget(m_wallpaperList);

    auto *settingsGroup = new QGroupBox(QStringLiteral("Wallpaper Settings"), libraryGroup);
    settingsGroup->setMinimumWidth(280);
    auto *settingsLayout = new QVBoxLayout(settingsGroup);
    m_wallpaperSettingsTitle = new QLabel(settingsGroup);
    QFont titleFont = m_wallpaperSettingsTitle->font();
    titleFont.setBold(true);
    titleFont.setPointSize(titleFont.pointSize() + 1);
    m_wallpaperSettingsTitle->setFont(titleFont);
    m_wallpaperSettingsDescription = new QLabel(settingsGroup);
    m_wallpaperSettingsDescription->setWordWrap(true);
    m_wallpaperSettingsDescription->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_wallpaperSettingsScroll = new QScrollArea(settingsGroup);
    m_wallpaperSettingsScroll->setWidgetResizable(true);
    m_wallpaperSettingsContainer = new QWidget(m_wallpaperSettingsScroll);
    m_wallpaperSettingsForm = new QFormLayout(m_wallpaperSettingsContainer);
    m_wallpaperSettingsForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    m_wallpaperSettingsForm->setLabelAlignment(Qt::AlignLeft);
    m_wallpaperSettingsScroll->setWidget(m_wallpaperSettingsContainer);
    settingsLayout->addWidget(m_wallpaperSettingsTitle);
    settingsLayout->addWidget(m_wallpaperSettingsDescription);
    settingsLayout->addWidget(m_wallpaperSettingsScroll, 1);
    libraryContent->addWidget(settingsGroup);
    libraryContent->setStretchFactor(0, 5);
    libraryContent->setStretchFactor(1, 2);
    libraryLayout->addWidget(libraryContent, 1);
    pageLayout->addWidget(libraryGroup, 1);

    connect(m_applyButton, &QPushButton::clicked, this, &ControlPanel::applySelectedWallpaperToMonitor);
    connect(m_applyAllButton, &QPushButton::clicked, this, &ControlPanel::applySelectedWallpaperToAll);
    connect(refreshButton, &QPushButton::clicked, m_manager, &WallpaperManager::refreshScreens);
    connect(createGroupButton, &QPushButton::clicked, this, &ControlPanel::createMonitorGroup);
    connect(removeGroupButton, &QPushButton::clicked, this, &ControlPanel::removeSelectedMonitorGroup);
    connect(addButton, &QPushButton::clicked, this, &ControlPanel::addWallpaperFolder);
    connect(removeButton, &QPushButton::clicked, this, &ControlPanel::removeSelectedWallpaperFolder);
    connect(openButton, &QPushButton::clicked, this, &ControlPanel::openSelectedWallpaperFolder);
    connect(reloadButton, &QPushButton::clicked, m_manager, &WallpaperManager::reloadAll);
    connect(guideButton, &QPushButton::clicked, this, &ControlPanel::openWallpaperGuide);
    connect(m_wallpaperList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *) {
        applySelectedWallpaperToMonitor();
    });
    connect(m_wallpaperList, &QListWidget::currentItemChanged, this, [this]() {
        populateWallpaperSettings();
    });
    connect(m_pauseButton, &QPushButton::clicked, this, [this]() {
        m_manager->setManualPaused(!m_manager->isManuallyPaused());
        updatePauseButton();
    });

    return page;
}

QWidget *ControlPanel::buildSettingsPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    auto *appGroup = new QGroupBox(QStringLiteral("Application"), page);
    auto *appForm = new QFormLayout(appGroup);
    m_launchOnStartup = new QCheckBox(QStringLiteral("Start with Windows"), appGroup);
    m_startMinimized = new QCheckBox(QStringLiteral("Start hidden in the system tray"), appGroup);
    m_keepRunning = new QCheckBox(QStringLiteral("Keep running when the control panel closes"), appGroup);
    appForm->addRow(m_launchOnStartup);
    appForm->addRow(m_startMinimized);
    appForm->addRow(m_keepRunning);
    layout->addWidget(appGroup);

    auto *engineGroup = new QGroupBox(QStringLiteral("Engine"), page);
    auto *engineForm = new QFormLayout(engineGroup);
    m_pauseFullscreen = new QCheckBox(QStringLiteral("Pause while another application is fullscreen"), engineGroup);
    m_pauseBattery = new QCheckBox(QStringLiteral("Pause while running on battery"), engineGroup);
    m_interactionEnabled = new QCheckBox(QStringLiteral("Allow mouse interaction with wallpapers"), engineGroup);
    m_keyboardInteractionEnabled = new QCheckBox(QStringLiteral("Forward keyboard events to wallpapers"), engineGroup);
    m_reloadDisplays = new QCheckBox(QStringLiteral("Rebuild wallpaper windows when displays change"), engineGroup);
    m_muted = new QCheckBox(QStringLiteral("Mute wallpaper audio"), engineGroup);
    m_interactionHotkey = new QLineEdit(engineGroup);
    m_interactionHotkey->setPlaceholderText(QStringLiteral("Ctrl+Alt+K"));
    m_interactionHotkey->setToolTip(QStringLiteral("Global hotkey that toggles keyboard event forwarding. Examples: Ctrl+Alt+K, Shift+F9, Ctrl+Alt+Space."));

    auto *volumeRow = new QWidget(engineGroup);
    auto *volumeLayout = new QHBoxLayout(volumeRow);
    volumeLayout->setContentsMargins(0, 0, 0, 0);
    m_volumeSlider = new QSlider(Qt::Horizontal, volumeRow);
    m_volumeSlider->setRange(0, 100);
    m_volumeLabel = new QLabel(volumeRow);
    m_volumeLabel->setMinimumWidth(42);
    volumeLayout->addWidget(m_volumeSlider, 1);
    volumeLayout->addWidget(m_volumeLabel);

    engineForm->addRow(m_pauseFullscreen);
    engineForm->addRow(m_pauseBattery);
    engineForm->addRow(m_interactionEnabled);
    engineForm->addRow(m_keyboardInteractionEnabled);
    engineForm->addRow(QStringLiteral("Keyboard toggle hotkey"), m_interactionHotkey);
    engineForm->addRow(m_reloadDisplays);
    engineForm->addRow(m_muted);
    engineForm->addRow(QStringLiteral("Wallpaper audio volume"), volumeRow);
    layout->addWidget(engineGroup);

    auto *libraryGroup = new QGroupBox(QStringLiteral("Library"), page);
    auto *libraryLayout = new QHBoxLayout(libraryGroup);
    auto *openDataButton = new QPushButton(style()->standardIcon(QStyle::SP_DirOpenIcon), QStringLiteral("Open Installed Wallpapers"), libraryGroup);
    auto *resetButton = new QPushButton(style()->standardIcon(QStyle::SP_DialogResetButton), QStringLiteral("Reset Assignments"), libraryGroup);
    libraryLayout->addWidget(openDataButton);
    libraryLayout->addWidget(resetButton);
    libraryLayout->addStretch();
    layout->addWidget(libraryGroup);
    layout->addStretch(1);

    const QList<QCheckBox *> boxes = {m_launchOnStartup,
                                      m_startMinimized,
                                      m_keepRunning,
                                      m_pauseFullscreen,
                                      m_pauseBattery,
                                      m_interactionEnabled,
                                      m_keyboardInteractionEnabled,
                                      m_reloadDisplays,
                                      m_muted};
    for (QCheckBox *box : boxes) {
        connect(box, &QCheckBox::toggled, this, &ControlPanel::saveSettingsFromUi);
    }
    connect(m_interactionHotkey, &QLineEdit::editingFinished, this, &ControlPanel::saveSettingsFromUi);
    connect(m_volumeSlider, &QSlider::valueChanged, this, &ControlPanel::saveSettingsFromUi);
    connect(openDataButton, &QPushButton::clicked, this, &ControlPanel::openDataWallpaperFolder);
    connect(resetButton, &QPushButton::clicked, this, &ControlPanel::resetAssignments);

    return page;
}

void ControlPanel::populateMonitors()
{
    if (!m_monitorTable) {
        return;
    }

    const QString previous = selectedMonitorId();
    m_monitorTable->setRowCount(0);

    const QList<MonitorInfo> monitors = m_manager->monitors();
    int row = 0;
    for (const MonitorInfo &monitor : monitors) {
        m_monitorTable->insertRow(row);

        auto *nameItem = new QTableWidgetItem(monitor.label());
        nameItem->setData(Qt::UserRole, monitor.id);
        nameItem->setData(Qt::UserRole + 1, monitor.isGroup);
        nameItem->setToolTip(monitor.id);
        if (monitor.isGroup) {
            nameItem->setIcon(style()->standardIcon(QStyle::SP_ComputerIcon));
            nameItem->setToolTip(QStringLiteral("%1\nMembers: %2").arg(monitor.id, monitor.memberIds.join(QStringLiteral(", "))));
        }
        m_monitorTable->setItem(row, 0, nameItem);

        m_monitorTable->setItem(row,
                                1,
                                new QTableWidgetItem(QStringLiteral("%1 x %2")
                                                         .arg(monitor.physicalGeometry.width())
                                                         .arg(monitor.physicalGeometry.height())));

        const WallpaperInfo wallpaper = m_library->wallpaperById(m_manager->assignedWallpaperId(monitor.id));
        m_monitorTable->setItem(row, 2, new QTableWidgetItem(wallpaper.isValid() ? wallpaper.title : QStringLiteral("None")));

        const QString status = monitor.isGroup
            ? QStringLiteral("Group")
            : (m_manager->isPaused() ? QStringLiteral("Paused") : QStringLiteral("Running"));
        m_monitorTable->setItem(row, 3, new QTableWidgetItem(status));
        ++row;
    }

    if (m_monitorTable->rowCount() > 0) {
        int selectedRow = 0;
        for (int i = 0; i < m_monitorTable->rowCount(); ++i) {
            if (m_monitorTable->item(i, 0)->data(Qt::UserRole).toString() == previous) {
                selectedRow = i;
                break;
            }
        }
        m_monitorTable->selectRow(selectedRow);
    }
}

void ControlPanel::populateWallpapers()
{
    if (!m_wallpaperList) {
        return;
    }

    const QString previous = selectedWallpaperId();
    m_wallpaperList->clear();

    for (const WallpaperInfo &wallpaper : m_library->wallpapers()) {
        QIcon icon;
        if (QFileInfo::exists(wallpaper.previewPath)) {
            icon = QIcon(wallpaper.previewPath);
        }
        if (icon.isNull()) {
            icon = fallbackWallpaperIcon(wallpaper);
        }

        auto *item = new QListWidgetItem(icon, wallpaper.title + QStringLiteral("\n") + wallpaper.author);
        item->setData(Qt::UserRole, wallpaper.id);
        item->setToolTip(QStringLiteral("%1\n%2\n%3").arg(wallpaper.title, wallpaper.description, wallpaper.path));
        m_wallpaperList->addItem(item);
    }

    if (!previous.isEmpty()) {
        selectWallpaper(previous);
    }
    if (!selectedItem(m_wallpaperList) && m_wallpaperList->count() > 0) {
        m_wallpaperList->setCurrentRow(0);
    }
    updateWallpaperGrid();
}

void ControlPanel::populateSettings()
{
    if (!m_startMinimized) {
        return;
    }

    m_updating = true;
    const AppSettings settings = m_settings->settings();
    m_launchOnStartup->setChecked(m_settings->runAtStartup());
    m_startMinimized->setChecked(settings.startMinimized);
    m_keepRunning->setChecked(settings.keepRunningOnClose);
    m_pauseFullscreen->setChecked(settings.pauseOnFullscreen);
    m_pauseBattery->setChecked(settings.pauseWhenOnBattery);
    m_interactionEnabled->setChecked(settings.interactionEnabled);
    m_keyboardInteractionEnabled->setChecked(settings.keyboardInteractionEnabled);
    m_interactionHotkey->setText(settings.interactionHotkey);
    m_reloadDisplays->setChecked(settings.reloadOnDisplayChange);
    m_muted->setChecked(settings.muted);
    m_volumeSlider->setValue(settings.volume);
    m_volumeLabel->setText(QStringLiteral("%1%").arg(settings.volume));
    m_updating = false;
}

QString ControlPanel::selectedWallpaperId() const
{
    QListWidgetItem *item = selectedItem(m_wallpaperList);
    return item ? item->data(Qt::UserRole).toString() : QString();
}

QString ControlPanel::selectedMonitorId() const
{
    const QList<QTableWidgetItem *> selected = m_monitorTable->selectedItems();
    if (selected.isEmpty()) {
        return QString();
    }
    const int row = selected.first()->row();
    return m_monitorTable->item(row, 0)->data(Qt::UserRole).toString();
}

QStringList ControlPanel::selectedPhysicalMonitorIds() const
{
    QStringList ids;
    const QModelIndexList rows = m_monitorTable->selectionModel()
        ? m_monitorTable->selectionModel()->selectedRows()
        : QModelIndexList();
    for (const QModelIndex &index : rows) {
        QTableWidgetItem *item = m_monitorTable->item(index.row(), 0);
        if (!item) {
            continue;
        }
        const QString monitorId = item->data(Qt::UserRole).toString();
        const bool isGroup = item->data(Qt::UserRole + 1).toBool();
        if (!monitorId.isEmpty() && !isGroup && !ids.contains(monitorId)) {
            ids.append(monitorId);
        }
    }
    return ids;
}

WallpaperInfo ControlPanel::selectedWallpaper() const
{
    return m_library->wallpaperById(selectedWallpaperId());
}

void ControlPanel::selectWallpaper(const QString &wallpaperId)
{
    for (int i = 0; i < m_wallpaperList->count(); ++i) {
        QListWidgetItem *item = m_wallpaperList->item(i);
        if (item->data(Qt::UserRole).toString() == wallpaperId) {
            m_wallpaperList->setCurrentItem(item);
            return;
        }
    }
}

void ControlPanel::updateWallpaperGrid()
{
    if (!m_wallpaperList || !m_wallpaperList->viewport()) {
        return;
    }

    const int viewportWidth = m_wallpaperList->viewport()->width();
    const int columns = qBound(2, viewportWidth / 230, 6);
    const int cellWidth = qMax(190, (viewportWidth - 24) / columns);
    const int iconWidth = qBound(150, cellWidth - 36, 260);
    m_wallpaperList->setGridSize(QSize(cellWidth, qRound(iconWidth * 0.72) + 58));
    m_wallpaperList->setIconSize(QSize(iconWidth, qRound(iconWidth * 0.57)));
}

void ControlPanel::setStatus(const QString &message)
{
    if (m_statusLabel) {
        m_statusLabel->setText(message);
    }
    statusBar()->showMessage(message, 5000);
}
