const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");
const metric = document.getElementById("metric");
const readout = document.querySelector(".readout");

let width = 0;
let height = 0;
let ratio = 1;
let time = 0;
let last = performance.now();
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let settings = Object.assign({
  "accent-color": "#8be05f",
  "panel-count": 9,
  "scan-speed": 80,
  "show-metric": true,
  "microphone": false,
  "tone-enabled": false,
  "output-volume": 25
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});
let analyser = null;
let micStream = null;
let audioData = new Uint8Array(64);
let toneContext = null;
let toneOscillator = null;
let toneGain = null;

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function boolSetting(key, fallback = false) {
  const value = setting(key, fallback);
  return value === true || value === 1 || value === "1" || value === "true" || value === "yes" || value === "on";
}

function outputGain() {
  const appVolume = window.vhukWE ? window.vhukWE.volume() : 0.5;
  return 0.01 * appVolume * (Number(setting("output-volume", 25)) / 100);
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

async function updateMicrophone() {
  if (!boolSetting("microphone")) {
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
    settings["microphone"] = false;
  }
}

function micLevel() {
  if (!analyser) return 0;
  analyser.getByteFrequencyData(audioData);
  return audioData.reduce((sum, value) => sum + value, 0) / (audioData.length * 255);
}

function updateTone() {
  if (!boolSetting("tone-enabled") || (window.vhukWE && window.vhukWE.settings.muted)) {
    if (toneOscillator) {
      try { toneOscillator.stop(); } catch (error) {}
      toneOscillator.disconnect();
    }
    if (toneGain) toneGain.disconnect();
    toneOscillator = null;
    toneGain = null;
    return;
  }
  if (toneOscillator) return;
  toneContext = toneContext || new AudioContext();
  toneOscillator = toneContext.createOscillator();
  toneGain = toneContext.createGain();
  toneOscillator.type = "sawtooth";
  toneOscillator.frequency.value = 55;
  toneGain.gain.value = outputGain();
  toneOscillator.connect(toneGain).connect(toneContext.destination);
  toneOscillator.start();
}

function drawPanel(x, y, w, h, seed, level) {
  ctx.strokeStyle = rgba(settings["accent-color"], 0.28);
  ctx.fillStyle = "rgba(7, 22, 17, 0.52)";
  ctx.lineWidth = 1;
  ctx.fillRect(x, y, w, h);
  ctx.strokeRect(x, y, w, h);

  ctx.beginPath();
  for (let i = 0; i < 34; i += 1) {
    const px = x + (i / 33) * w;
    const value = Math.sin(time * (0.7 + seed * 0.08) + i * 0.55 + seed) * (0.28 + level * 0.35)
      + Math.sin(time * 1.6 + i * 0.17) * 0.12;
    const py = y + h * (0.5 - value);
    if (i === 0) ctx.moveTo(px, py);
    else ctx.lineTo(px, py);
  }
  ctx.strokeStyle = rgba(settings["accent-color"], 0.86);
  ctx.stroke();
}

function draw(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  const scanSpeed = Number(setting("scan-speed", 80)) / 80;
  if (!paused) {
    time += dt * scanSpeed;
  }

  const level = micLevel();
  ctx.fillStyle = "#06100d";
  ctx.fillRect(0, 0, width, height);

  ctx.strokeStyle = rgba(settings["accent-color"], 0.08);
  for (let x = 0; x < width; x += 42) {
    ctx.beginPath();
    ctx.moveTo(x, 0);
    ctx.lineTo(x, height);
    ctx.stroke();
  }
  for (let y = 0; y < height; y += 42) {
    ctx.beginPath();
    ctx.moveTo(0, y);
    ctx.lineTo(width, y);
    ctx.stroke();
  }

  const panelCount = Number(setting("panel-count", 9));
  const columns = Math.ceil(Math.sqrt(panelCount));
  const rows = Math.ceil(panelCount / columns);
  const panelW = Math.max(180, Math.min(340, width * 0.58 / columns));
  const panelH = Math.max(70, Math.min(130, height * 0.45 / rows));
  const startX = width * 0.36;
  const startY = height * 0.14;
  for (let i = 0; i < panelCount; i += 1) {
    const col = i % columns;
    const row = Math.floor(i / columns);
    drawPanel(startX + col * (panelW + 22), startY + row * (panelH + 22), panelW, panelH, i, level);
  }

  const scanY = (time * 120) % (height + 160) - 80;
  const scan = ctx.createLinearGradient(0, scanY - 40, 0, scanY + 40);
  scan.addColorStop(0, rgba(settings["accent-color"], 0));
  scan.addColorStop(0.5, rgba(settings["accent-color"], 0.22 + level * 0.3));
  scan.addColorStop(1, rgba(settings["accent-color"], 0));
  ctx.fillStyle = scan;
  ctx.fillRect(0, scanY - 40, width, 80);

  const value = 42 + Math.sin(time * 0.8) * 18 + Math.sin(time * 2.1) * 6 + level * 40;
  metric.textContent = value.toFixed(1);
  readout.style.display = boolSetting("show-metric", true) ? "block" : "none";
  readout.style.color = settings["accent-color"];

  if (toneOscillator && toneGain) {
    toneOscillator.frequency.setTargetAtTime(50 + value * 1.8, toneContext.currentTime, 0.15);
    toneGain.gain.setTargetAtTime(outputGain(), toneContext.currentTime, 0.15);
  }

  requestAnimationFrame(draw);
}

function applySettings(next) {
  settings = Object.assign(settings, next || {});
  updateMicrophone();
  updateTone();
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
updateTone();
requestAnimationFrame(draw);
