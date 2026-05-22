const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");
const message = document.getElementById("message");

let width = 0;
let height = 0;
let ratio = 1;
let columns = [];
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let settings = Object.assign({
  "glyph-color": "#00ff9d",
  "background-color": "#020806",
  "density": 70,
  "fall-speed": 65,
  "glow": 55,
  "message": "VHUK`S WE"
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});

const glyphs = "01ABCDEFGHIJKLMNOPQRSTUVWXYZ{}[]<>/\\#$%&+-=*";

function setting(key, fallback) {
  return settings[key] ?? fallback;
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
  rebuildColumns();
}

function rebuildColumns() {
  const density = Number(setting("density", 70));
  const fontSize = Math.max(12, Math.floor(26 - density / 10));
  const count = Math.ceil(width / fontSize);
  columns = Array.from({ length: count }, (_, i) => ({
    x: i * fontSize,
    y: Math.random() * height,
    speed: 0.8 + ((i * 37) % 100) / 80,
    fontSize
  }));
}

function rgba(hex, alpha) {
  const value = String(hex || "#ffffff").replace("#", "");
  const bigint = parseInt(value.length === 3 ? value.split("").map((c) => c + c).join("") : value, 16);
  return `rgba(${(bigint >> 16) & 255},${(bigint >> 8) & 255},${bigint & 255},${alpha})`;
}

function draw() {
  ctx.fillStyle = rgba(settings["background-color"], 0.18);
  ctx.fillRect(0, 0, width, height);

  const speed = Number(setting("fall-speed", 65)) / 65;
  const glow = Number(setting("glow", 55));
  ctx.shadowColor = settings["glyph-color"];
  ctx.shadowBlur = glow / 5;

  for (const column of columns) {
    ctx.font = `${column.fontSize}px Cascadia Mono, Consolas, monospace`;
    for (let i = 0; i < 12; i += 1) {
      const y = column.y - i * column.fontSize;
      if (y < -column.fontSize || y > height + column.fontSize) continue;
      const index = Math.floor((column.x * 13 + y * 7 + i * 17) % glyphs.length);
      ctx.fillStyle = i === 0 ? "rgba(240,255,248,0.95)" : rgba(settings["glyph-color"], Math.max(0, 0.72 - i * 0.06));
      ctx.fillText(glyphs[index], column.x, y);
    }
    if (!paused) {
      column.y += column.fontSize * column.speed * speed * 0.42;
      if (column.y > height + column.fontSize * 12) {
        column.y = -Math.random() * height * 0.4;
      }
    }
  }
  ctx.shadowBlur = 0;
  message.textContent = setting("message", "");
  message.style.color = settings["glyph-color"];
  requestAnimationFrame(draw);
}

window.addEventListener("resize", resize);
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
});
window.addEventListener("vhuk:settings", (event) => {
  const oldDensity = setting("density", 70);
  settings = Object.assign(settings, event.detail.wallpaperSettings || {});
  if (oldDensity !== setting("density", 70)) rebuildColumns();
});

resize();
requestAnimationFrame(draw);
