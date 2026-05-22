const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");
const timeLabel = document.getElementById("time");
const dateLabel = document.getElementById("date");
const clockBox = document.getElementById("clock");

let width = 0;
let height = 0;
let ratio = 1;
let time = 0;
let last = performance.now();
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let settings = Object.assign({
  "accent-color": "#ffb84d",
  "show-clock": true,
  "clock-format": "24h",
  "gear-speed": 45,
  "city-lights": 70,
  "tick-sound": false,
  "output-volume": 35
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});
let audioContext = null;
let tickTimer = null;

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

function rgba(hex, alpha) {
  const value = String(hex || "#ffffff").replace("#", "");
  const bigint = parseInt(value.length === 3 ? value.split("").map((c) => c + c).join("") : value, 16);
  return `rgba(${(bigint >> 16) & 255},${(bigint >> 8) & 255},${bigint & 255},${alpha})`;
}

function updateClock() {
  const now = new Date();
  const hour12 = settings["clock-format"] === "12h";
  timeLabel.textContent = now.toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", hour12 });
  dateLabel.textContent = now.toLocaleDateString([], { weekday: "long", month: "long", day: "numeric" });
  clockBox.style.display = boolSetting("show-clock", true) ? "block" : "none";
}

function playTick() {
  if (!boolSetting("tick-sound") || paused || (window.vhukWE && window.vhukWE.settings.muted)) return;
  audioContext = audioContext || new AudioContext();
  const gain = audioContext.createGain();
  const osc = audioContext.createOscillator();
  const appVolume = window.vhukWE ? window.vhukWE.volume() : 0.5;
  const wallpaperVolume = Number(setting("output-volume", 35)) / 100;
  const volume = appVolume * wallpaperVolume;
  if (volume <= 0) return;
  gain.gain.setValueAtTime(0.0001, audioContext.currentTime);
  gain.gain.exponentialRampToValueAtTime(0.025 * volume, audioContext.currentTime + 0.01);
  gain.gain.exponentialRampToValueAtTime(0.0001, audioContext.currentTime + 0.12);
  osc.frequency.value = 880;
  osc.type = "triangle";
  osc.connect(gain).connect(audioContext.destination);
  osc.start();
  osc.stop(audioContext.currentTime + 0.14);
}

function updateTickTimer() {
  if (tickTimer) clearInterval(tickTimer);
  tickTimer = null;
  if (boolSetting("tick-sound")) {
    tickTimer = setInterval(playTick, 1000);
  }
}

function drawGear(cx, cy, radius, teeth, rotation, color) {
  ctx.save();
  ctx.translate(cx, cy);
  ctx.rotate(rotation);
  ctx.beginPath();
  for (let i = 0; i < teeth * 2; i += 1) {
    const r = i % 2 === 0 ? radius : radius * 0.84;
    const a = (Math.PI * 2 * i) / (teeth * 2);
    ctx.lineTo(Math.cos(a) * r, Math.sin(a) * r);
  }
  ctx.closePath();
  ctx.strokeStyle = color;
  ctx.lineWidth = Math.max(1, radius * 0.025);
  ctx.stroke();
  ctx.beginPath();
  ctx.arc(0, 0, radius * 0.42, 0, Math.PI * 2);
  ctx.stroke();
  ctx.restore();
}

function drawCity() {
  const base = height * 0.78;
  const lights = Number(setting("city-lights", 70)) / 100;
  ctx.fillStyle = "#080b14";
  ctx.fillRect(0, base, width, height - base);

  for (let i = 0; i < 40; i += 1) {
    const w = 38 + (i % 5) * 15;
    const h = 80 + ((i * 37) % 180);
    const x = i * 58 - 20;
    const y = base - h;
    ctx.fillStyle = i % 3 === 0 ? "#111827" : "#0c1322";
    ctx.fillRect(x, y, w, h);
    ctx.fillStyle = rgba(settings["accent-color"], 0.22 + lights * 0.62);
    for (let yy = y + 15; yy < base - 12; yy += 24) {
      for (let xx = x + 8; xx < x + w - 8; xx += 18) {
        if ((xx + yy + i + Math.floor(time)) % 4 !== 0) {
          ctx.fillRect(xx, yy, 5, 9);
        }
      }
    }
  }
}

function draw(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  const speed = Number(setting("gear-speed", 45)) / 45;
  if (!paused) {
    time += dt * speed;
  }

  const sky = ctx.createLinearGradient(0, 0, 0, height);
  sky.addColorStop(0, "#080917");
  sky.addColorStop(0.5, "#13152a");
  sky.addColorStop(1, "#06070d");
  ctx.fillStyle = sky;
  ctx.fillRect(0, 0, width, height);

  ctx.fillStyle = "rgba(255, 255, 255, 0.75)";
  for (let i = 0; i < 100; i += 1) {
    const x = (i * 113) % width;
    const y = (i * 71) % (height * 0.52);
    const alpha = 0.25 + Math.sin(time + i) * 0.18;
    ctx.globalAlpha = alpha;
    ctx.fillRect(x, y, 2, 2);
  }
  ctx.globalAlpha = 1;

  drawGear(width * 0.22, height * 0.32, Math.min(width, height) * 0.18, 24, time * 0.18, rgba(settings["accent-color"], 0.24));
  drawGear(width * 0.36, height * 0.43, Math.min(width, height) * 0.12, 18, -time * 0.28, "rgba(103,140,255,0.22)");
  drawGear(width * 0.15, height * 0.52, Math.min(width, height) * 0.1, 16, time * 0.35, "rgba(255,255,255,0.16)");
  drawCity();

  requestAnimationFrame(draw);
}

function applySettings(next) {
  settings = Object.assign(settings, next || {});
  updateClock();
  updateTickTimer();
}

window.addEventListener("resize", resize);
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
});
window.addEventListener("vhuk:settings", (event) => {
  applySettings(event.detail.wallpaperSettings);
});

resize();
updateClock();
updateTickTimer();
setInterval(updateClock, 1000);
requestAnimationFrame(draw);
