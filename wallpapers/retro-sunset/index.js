const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");

let width = 0;
let height = 0;
let ratio = 1;
let time = 0;
let last = performance.now();
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let mediaElement = null;
let settings = Object.assign({
  "accent-color": "#ff4f8b",
  "road-speed": 75,
  "sun-size": 100,
  "media-file": "",
  "media-fit": "cover",
  "media-opacity": 35,
  "output-volume": 60
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function mediaVolume(appVolume = window.vhukWE ? window.vhukWE.volume() : 0.5) {
  return Math.max(0, Math.min(1, appVolume * (Number(setting("output-volume", 60)) / 100)));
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
  if (element.tagName.toLowerCase() === "img") {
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

function resize() {
  ratio = Math.min(window.devicePixelRatio || 1, 2);
  width = window.innerWidth;
  height = window.innerHeight;
  canvas.width = Math.floor(width * ratio);
  canvas.height = Math.floor(height * ratio);
  canvas.style.width = `${width}px`;
  canvas.style.height = `${height}px`;
  ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
}

function rgba(hex, alpha) {
  const value = String(hex || "#ffffff").replace("#", "");
  const bigint = parseInt(value.length === 3 ? value.split("").map((c) => c + c).join("") : value, 16);
  return `rgba(${(bigint >> 16) & 255},${(bigint >> 8) & 255},${bigint & 255},${alpha})`;
}

function updateMedia() {
  const path = setting("media-file", "");
  const fit = setting("media-fit", "cover");
  const opacity = Number(setting("media-opacity", 0)) / 100;
  if (!path) {
    if (mediaElement) mediaElement.remove();
    mediaElement = null;
    return;
  }

  const url = window.vhukWE ? window.vhukWE.fileUrl(path) : path;
  const lower = path.toLowerCase();
  const isVideo = /\.(mp4|webm|mov|m4v)$/i.test(lower);
  const isAudio = /\.(mp3|wav|ogg|flac|m4a)$/i.test(lower);
  const tagName = isVideo ? "video" : isAudio ? "audio" : "img";

  if (!mediaElement || mediaElement.tagName.toLowerCase() !== tagName) {
    if (mediaElement) mediaElement.remove();
    mediaElement = document.createElement(tagName);
    mediaElement.className = "media-layer";
    if (tagName !== "img") {
      mediaElement.loop = true;
      mediaElement.autoplay = true;
      mediaElement.controls = false;
      mediaElement.playsInline = true;
      mediaElement.preload = "auto";
      mediaElement.muted = window.vhukWE ? window.vhukWE.settings.muted : false;
      mediaElement.volume = mediaVolume();
    }
    document.body.prepend(mediaElement);
  }

  setMediaSource(mediaElement, path, url);
  mediaElement.style.objectFit = fit === "stretch" ? "fill" : fit;
  mediaElement.style.opacity = String(opacity);
  if (mediaElement.play) mediaElement.play().catch(() => {});
  if (mediaElement.volume !== undefined) {
    mediaElement.volume = mediaVolume();
  }
}

function drawMountains(base, color, offset) {
  ctx.beginPath();
  ctx.moveTo(0, base);
  for (let x = 0; x <= width; x += width / 9) {
    const peak = base - 70 - Math.sin(x * 0.02 + offset) * 45;
    ctx.lineTo(x + width / 18, peak);
    ctx.lineTo(x + width / 9, base);
  }
  ctx.lineTo(width, height);
  ctx.lineTo(0, height);
  ctx.closePath();
  ctx.fillStyle = color;
  ctx.fill();
}

function drawRoad(horizon) {
  const roadTop = horizon + 20;
  const roadBottom = height + 20;
  const center = width / 2;
  const roadWidth = width * 0.62;
  const speed = Number(setting("road-speed", 75)) / 75;

  ctx.fillStyle = "#090612";
  ctx.beginPath();
  ctx.moveTo(center - 52, roadTop);
  ctx.lineTo(center + 52, roadTop);
  ctx.lineTo(center + roadWidth / 2, roadBottom);
  ctx.lineTo(center - roadWidth / 2, roadBottom);
  ctx.closePath();
  ctx.fill();

  ctx.strokeStyle = rgba(settings["accent-color"], 0.78);
  ctx.lineWidth = 3;
  ctx.beginPath();
  ctx.moveTo(center - 52, roadTop);
  ctx.lineTo(center - roadWidth / 2, roadBottom);
  ctx.moveTo(center + 52, roadTop);
  ctx.lineTo(center + roadWidth / 2, roadBottom);
  ctx.stroke();

  for (let i = 0; i < 24; i += 1) {
    const p = ((i + time * 5 * speed) % 24) / 24;
    const y = roadTop + Math.pow(p, 2.1) * (roadBottom - roadTop);
    const span = 80 + p * roadWidth;
    ctx.strokeStyle = `rgba(111,231,255,${0.12 + p * 0.46})`;
    ctx.lineWidth = 1 + p * 2;
    ctx.beginPath();
    ctx.moveTo(center - span / 2, y);
    ctx.lineTo(center + span / 2, y);
    ctx.stroke();
  }

  ctx.strokeStyle = "rgba(255,255,255,0.85)";
  ctx.setLineDash([24, 22]);
  ctx.lineDashOffset = -time * 80 * speed;
  ctx.lineWidth = 4;
  ctx.beginPath();
  ctx.moveTo(center, roadTop + 15);
  ctx.lineTo(center, roadBottom);
  ctx.stroke();
  ctx.setLineDash([]);
}

function draw(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  if (!paused) {
    time += dt;
  }

  const bg = ctx.createLinearGradient(0, 0, 0, height);
  bg.addColorStop(0, "#160d3a");
  bg.addColorStop(0.45, "#40184d");
  bg.addColorStop(1, "#090612");
  ctx.fillStyle = bg;
  ctx.fillRect(0, 0, width, height);

  const sunX = width / 2;
  const sunY = height * 0.36;
  const sunR = Math.min(width, height) * 0.18 * (Number(setting("sun-size", 100)) / 100);
  const sun = ctx.createRadialGradient(sunX, sunY, 0, sunX, sunY, sunR);
  sun.addColorStop(0, "#fff6a8");
  sun.addColorStop(0.55, "#ff9b52");
  sun.addColorStop(1, rgba(settings["accent-color"], 0));
  ctx.fillStyle = sun;
  ctx.beginPath();
  ctx.arc(sunX, sunY, sunR, 0, Math.PI * 2);
  ctx.fill();

  ctx.globalCompositeOperation = "destination-out";
  for (let i = 0; i < 8; i += 1) {
    ctx.fillRect(sunX - sunR, sunY - sunR + 20 + i * 22, sunR * 2, 8);
  }
  ctx.globalCompositeOperation = "source-over";

  drawMountains(height * 0.58, "#1a0d28", 0);
  drawMountains(height * 0.64, "#0e0920", 1.7);
  drawRoad(height * 0.6);

  requestAnimationFrame(draw);
}

function applySettings(next) {
  settings = Object.assign(settings, next || {});
  updateMedia();
}

window.addEventListener("resize", resize);
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
  if (mediaElement && mediaElement.pause && paused) mediaElement.pause();
  if (mediaElement && mediaElement.play && !paused) mediaElement.play().catch(() => {});
});
window.addEventListener("vhuk:settings", (event) => {
  applySettings(event.detail.wallpaperSettings);
  if (mediaElement && mediaElement.volume !== undefined) {
    mediaElement.muted = event.detail.muted;
    mediaElement.volume = mediaVolume(event.detail.volume / 100);
  }
});

resize();
updateMedia();
requestAnimationFrame(draw);
