const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");

let width = 0;
let height = 0;
let ratio = 1;
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let last = performance.now();
let time = 0;
let settings = Object.assign({
  "primary-color": "#18d6a4",
  "secondary-color": "#5b82ff",
  "aurora-intensity": 70,
  "grid-speed": 55,
  "show-grid": true,
  "sound-reactive": false
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});
let analyser = null;
let micStream = null;
let audioData = new Uint8Array(64);

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function boolSetting(key, fallback = false) {
  const value = setting(key, fallback);
  return value === true || value === 1 || value === "1" || value === "true" || value === "yes" || value === "on";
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

function hexToRgba(hex, alpha) {
  const value = String(hex || "#ffffff").replace("#", "");
  const bigint = parseInt(value.length === 3 ? value.split("").map((c) => c + c).join("") : value, 16);
  const r = (bigint >> 16) & 255;
  const g = (bigint >> 8) & 255;
  const b = bigint & 255;
  return `rgba(${r},${g},${b},${alpha})`;
}

async function updateMicrophone() {
  if (!boolSetting("sound-reactive")) {
    if (micStream) micStream.getTracks().forEach((track) => track.stop());
    micStream = null;
    analyser = null;
    return;
  }
  if (analyser || !navigator.mediaDevices) return;
  try {
    micStream = await navigator.mediaDevices.getUserMedia({ audio: true, video: false });
    const audioContext = new AudioContext();
    const source = audioContext.createMediaStreamSource(micStream);
    analyser = audioContext.createAnalyser();
    analyser.fftSize = 128;
    source.connect(analyser);
    audioData = new Uint8Array(analyser.frequencyBinCount);
  } catch (error) {
    settings["sound-reactive"] = false;
  }
}

function micLevel() {
  if (!analyser) return 0;
  analyser.getByteFrequencyData(audioData);
  return audioData.reduce((sum, value) => sum + value, 0) / (audioData.length * 255);
}

function auroraRibbon(yBase, colorA, colorB, offset, reactiveLevel) {
  const intensity = Number(setting("aurora-intensity", 70)) / 70;
  const gradient = ctx.createLinearGradient(0, yBase - 160, width, yBase + 180);
  gradient.addColorStop(0, hexToRgba(colorA, 0));
  gradient.addColorStop(0.5, hexToRgba(colorB, Math.min(0.8, 0.42 * intensity + reactiveLevel * 0.35)));
  gradient.addColorStop(1, "rgba(255,255,255,0)");

  ctx.beginPath();
  ctx.moveTo(-40, yBase);
  for (let x = -40; x <= width + 40; x += 18) {
    const wave = Math.sin(x * 0.006 + time * 0.8 + offset) * (80 + reactiveLevel * 80);
    const pulse = Math.sin(x * 0.017 - time * 1.4 + offset) * (28 + reactiveLevel * 45);
    ctx.lineTo(x, yBase + wave + pulse);
  }
  ctx.lineTo(width + 40, -80);
  ctx.lineTo(-40, -80);
  ctx.closePath();
  ctx.fillStyle = gradient;
  ctx.fill();
}

function drawGrid() {
  if (!boolSetting("show-grid", true)) return;
  const horizon = height * 0.58;
  const bottom = height + 60;
  const gridSpeed = Number(setting("grid-speed", 55)) / 55;
  ctx.save();
  ctx.strokeStyle = hexToRgba(settings["primary-color"], 0.28);
  ctx.lineWidth = 1;

  for (let i = -24; i <= 24; i += 1) {
    const x = width / 2 + i * 74;
    ctx.beginPath();
    ctx.moveTo(width / 2, horizon);
    ctx.lineTo(x + Math.sin(time * gridSpeed + i) * 14, bottom);
    ctx.stroke();
  }

  for (let i = 0; i < 28; i += 1) {
    const progress = i / 28;
    const y = horizon + Math.pow(progress, 2.15) * (bottom - horizon);
    const alpha = 0.12 + progress * 0.3;
    ctx.strokeStyle = hexToRgba(settings["secondary-color"], alpha);
    ctx.beginPath();
    ctx.moveTo(0, y + Math.sin(time * 1.5 * gridSpeed + i) * 1.5);
    ctx.lineTo(width, y + Math.sin(time * 1.5 * gridSpeed + i) * 1.5);
    ctx.stroke();
  }
  ctx.restore();
}

function draw(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  if (!paused) {
    time += dt;
  }

  const level = micLevel();
  const sky = ctx.createLinearGradient(0, 0, 0, height);
  sky.addColorStop(0, "#060914");
  sky.addColorStop(0.45, "#091b33");
  sky.addColorStop(1, "#02040a");
  ctx.fillStyle = sky;
  ctx.fillRect(0, 0, width, height);

  auroraRibbon(height * 0.42, settings["primary-color"], settings["primary-color"], 0, level);
  auroraRibbon(height * 0.34, settings["secondary-color"], settings["secondary-color"], 2.4, level * 0.8);
  auroraRibbon(height * 0.28, "#ffffff", settings["primary-color"], 4.2, level * 0.5);
  drawGrid();

  requestAnimationFrame(draw);
}

function applySettings(next) {
  settings = Object.assign(settings, next || {});
  updateMicrophone();
}

window.addEventListener("resize", resize);
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
});
window.addEventListener("vhuk:settings", (event) => {
  applySettings(event.detail.wallpaperSettings);
});

resize();
updateMicrophone();
requestAnimationFrame(draw);
