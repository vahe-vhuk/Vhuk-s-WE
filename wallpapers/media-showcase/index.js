const host = document.getElementById("host");
const tint = document.getElementById("tint");
const placeholder = document.getElementById("placeholder");
let media = null;
let settings = Object.assign({
  "media-file": "",
  fit: "cover",
  "background-color": "#050914",
  "overlay-tint": "#4f8cff",
  "tint-strength": 20,
  blur: 0,
  "output-volume": 70
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function mediaVolume() {
  const appVolume = window.vhukWE ? window.vhukWE.volume() : 0.7;
  return Math.max(0, Math.min(1, appVolume * (Number(setting("output-volume", 70)) / 100)));
}

function createElement(path) {
  const lower = path.toLowerCase();
  if (/\.(mp4|webm|mov|m4v)$/i.test(lower)) return document.createElement("video");
  if (/\.(mp3|wav|ogg|flac|m4a)$/i.test(lower)) return document.createElement("audio");
  return document.createElement("img");
}

function mimeType(path) {
  const lower = path.toLowerCase();
  if (lower.endsWith(".mp4") || lower.endsWith(".m4v")) return "video/mp4";
  if (lower.endsWith(".webm")) return "video/webm";
  if (lower.endsWith(".mov")) return "video/quicktime";
  if (lower.endsWith(".mp3")) return "audio/mpeg";
  if (lower.endsWith(".wav")) return "audio/wav";
  if (lower.endsWith(".ogg")) return "audio/ogg";
  if (lower.endsWith(".flac")) return "audio/flac";
  if (lower.endsWith(".m4a")) return "audio/mp4";
  return "";
}

function setMediaSource(element, path, url) {
  if (element.dataset.sourceUrl === url) return;
  element.dataset.sourceUrl = url;
  if (element.tagName === "IMG") {
    element.src = url;
    return;
  }

  element.innerHTML = "";
  const source = document.createElement("source");
  source.src = url;
  const type = mimeType(path);
  if (type) source.type = type;
  element.appendChild(source);
  element.load();
}

function apply() {
  document.body.style.background = settings["background-color"];
  tint.style.background = settings["overlay-tint"];
  tint.style.opacity = String(Number(setting("tint-strength", 0)) / 100);
  const path = setting("media-file", "");
  placeholder.style.display = path ? "none" : "grid";
  if (!path) {
    host.innerHTML = "";
    media = null;
    return;
  }

  const nextTag = createElement(path).tagName;
  if (!media || media.tagName !== nextTag) {
    host.innerHTML = "";
    media = createElement(path);
    if (media.tagName !== "IMG") {
      media.autoplay = true;
      media.loop = true;
      media.controls = false;
      media.playsInline = true;
      media.preload = "auto";
    }
    host.appendChild(media);
  }

  const url = window.vhukWE ? window.vhukWE.fileUrl(path) : path;
  setMediaSource(media, path, url);
  const fit = setting("fit", "cover") === "stretch" ? "fill" : setting("fit", "cover");
  media.style.objectFit = fit;
  media.style.filter = `blur(${Number(setting("blur", 0))}px)`;
  if (media.volume !== undefined) {
    media.muted = window.vhukWE ? window.vhukWE.settings.muted : false;
    media.volume = mediaVolume();
    media.play().catch(() => {});
  }
}

window.addEventListener("vhuk:settings", (event) => {
  settings = Object.assign(settings, event.detail.wallpaperSettings || {});
  apply();
});
window.addEventListener("vhuk:pause", (event) => {
  if (!media || !media.pause) return;
  if (event.detail.paused) media.pause();
  else media.play().catch(() => {});
});

apply();
