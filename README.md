# Vhuk`s WE

`Vhuk`s WE` is a Windows 10/11 live wallpaper engine built with C++/Qt qmake. It runs in the background from the system tray, opens a control panel on demand, and renders HTML/CSS/JS wallpaper projects with Qt WebEngine behind the desktop icons.

## Features

- One live WebEngine wallpaper window per connected monitor.
- Per-monitor wallpaper assignment from the control panel.
- Display groups for multi-monitor spans. Select two or more physical desktops and create a group to run one wallpaper across their Windows display-layout union.
- Background tray mode with Open, Pause, Reload, wallpaper-folder, and Quit actions.
- Single-instance behavior: launching the app again opens the existing control panel.
- Persistent settings with Windows startup support through `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`.
- Automatic pause while fullscreen apps are active.
- Optional pause on battery power.
- Wallpaper audio mute and volume injection for media elements.
- Wallpaper microphone/media-capture permission handling for local wallpaper projects.
- Dynamic per-wallpaper settings declared in `wallpaper.json` and edited live from the control panel.
- Wallpaper media settings can point at local video, audio, photo, or GIF files.
- Optional mouse interaction with wallpaper pages.
- Global cursor-position events for wallpapers, even while click-through mode is enabled.
- Optional global keyboard event forwarding for wallpapers, with a configurable toggle hotkey.
- Display hotplug and geometry refresh support.
- Bundled test wallpapers extracted to the user data folder on first run.
- Custom wallpaper library folders. A wallpaper project must contain `index.html`; `index.js` is optional for single-file wallpapers.
- Built-in wallpaper creator guide opened from the control panel.

## Build Requirements

- Windows 10 or Windows 11.
- Qt 6 with these modules installed:
  - Qt Widgets
  - Qt WebEngine Widgets
  - Qt Network
- A C++17 compiler supported by your Qt kit, such as MSVC or MinGW.

## Build With qmake

From a Qt Developer Command Prompt:

```bat
git clone https://github.com/vahe-vhuk/Vhuk-s-WE.git
cd Vhuk-s-WE
qmake VhuksWE.pro
nmake
```

For MinGW kits, use:

```bat
mingw32-make
```

You can also open `VhuksWE.pro` directly in Qt Creator and build the selected Qt 6 Desktop kit.

## Build One-File Installer

The installer is defined in `installer/VhuksWE.iss` and is built with Inno Setup 6. It packages the deployed Qt release folder, bundled default wallpapers, this README, and the wallpaper creator guide.

```bat
git clone https://github.com/vahe-vhuk/Vhuk-s-WE.git
cd Vhuk-s-WE
qmake VhuksWE.pro
nmake
windeployqt --release --no-translations release\VhuksWE.exe
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\VhuksWE.iss
```

The output file is written to:

```text
dist\VhuksWE-Setup-1.0.0.exe
```

## Running

The app name shown to users is `Vhuk`s WE`. The qmake target is `VhuksWE.exe` for toolchain compatibility.

On first launch, the control panel opens. After that you can close it and the engine keeps running in the system tray when the "Keep running when the control panel closes" setting is enabled.

To start hidden:

```bat
VhuksWE.exe --minimized
```

## Wallpaper Project Format

Each wallpaper is a folder:

```text
my-wallpaper/
  wallpaper.json
  index.html
  style.css
  index.js
  preview.svg
```

For classic projects, `index.js` is the main script. `index.html` should load it with:

```html
<script src="index.js"></script>
```

For single-file projects, put your CSS in `<style>` and JavaScript in `<script>` inside `index.html`. The control panel has a `Guide` button with a full modern single-file starter.

Optional metadata:

```json
{
  "id": "my-wallpaper",
  "title": "My Wallpaper",
  "author": "Your Name",
  "description": "Short description",
  "accent": "#4ac7ff",
  "settings": [
    { "id": "speed", "label": "Speed", "type": "range", "default": 60, "min": 0, "max": 120 },
    { "id": "accent-color", "label": "Accent color", "type": "color", "default": "#4ac7ff" },
    { "id": "media-file", "label": "Media file", "type": "file", "default": "" }
  ]
}
```

The host injects a small runtime API before the page runs:

```js
window.vhukWE.monitor
window.vhukWE.wallpaper
window.vhukWE.settings
window.vhukWE.wallpaperSettings
window.vhukWE.fileUrl(path)
window.vhukWE.isPaused()
window.vhukWE.volume()
window.vhukWE.onPause((paused) => {})
window.vhukWE.onSettings((settings) => {})
window.vhukWE.onPointer((pointer) => {})
window.vhukWE.onKeyboard((event) => {})
```

Wallpapers also receive `vhuk:pause`, `vhuk:settings`, `vhuk:pointer`, and `vhuk:keyboard` events. Keyboard events are forwarded only when keyboard interaction is enabled in the app settings or toggled with the configured hotkey.

Supported setting types are `boolean`, `range`, `number`, `integer`, `color`, `select`, `file`, `directory`, `textarea`, `password`, `info`, and `text`. Setting changes are sent to running wallpapers immediately through `vhuk:settings`.
