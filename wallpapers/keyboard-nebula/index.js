const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");
const keys = document.getElementById("keys");

let width = 0;
let height = 0;
let ratio = 1;
let time = 0;
let last = performance.now();
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let pointer = { x: 0, y: 0, normalizedX: 0.5, normalizedY: 0.5, inside: false };
let stars = [];
let flares = [];
let pressed = [];
let settings = Object.assign({
  "star-count": 220,
  "flow-speed": 55,
  palette: "nova",
  "mouse-warp": true,
  "show-keys": true
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});

const palettes = {
  nova: ["#ff6bd6", "#7c5cff", "#58e6ff"],
  ice: ["#c5f6ff", "#5ba8ff", "#ffffff"],
  solar: ["#ffe66d", "#ff7a45", "#ff3d81"]
};

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function boolSetting(key, fallback = false) {
  const value = setting(key, fallback);
  return value === true || value === 1 || value === "1" || value === "true" || value === "yes" || value === "on";
}

function colors() {
  return palettes[setting("palette", "nova")] || palettes.nova;
}

function rgba(hex, alpha) {
  const value = String(hex || "#ffffff").replace("#", "");
  const full = value.length === 3 ? value.split("").map((c) => c + c).join("") : value;
  const number = parseInt(full, 16);
  return `rgba(${(number >> 16) & 255},${(number >> 8) & 255},${number & 255},${alpha})`;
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
  rebuildStars();
}

function rebuildStars() {
  const count = Number(setting("star-count", 220));
  stars = Array.from({ length: count }, (_, i) => ({
    x: (i * 131) % Math.max(1, width),
    y: (i * 197) % Math.max(1, height),
    phase: (i * 17) % 360,
    radius: 0.8 + ((i * 23) % 30) / 12,
    color: colors()[i % colors().length]
  }));
}

function addFlare(key) {
  const colorSet = colors();
  const x = pointer.inside ? pointer.x : width * (0.25 + ((key.charCodeAt(0) || 7) % 50) / 100);
  const y = pointer.inside ? pointer.y : height * (0.25 + ((key.charCodeAt(0) || 9) % 45) / 100);
  flares.push({
    x,
    y,
    life: 1,
    radius: 20,
    key,
    color: colorSet[(key.charCodeAt(0) || 0) % colorSet.length]
  });
  if (flares.length > 24) flares.shift();
}

function draw(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  if (!paused) {
    time += dt * (Number(setting("flow-speed", 55)) / 55);
  }

  ctx.fillStyle = "rgba(7,4,13,0.18)";
  ctx.fillRect(0, 0, width, height);

  const colorSet = colors();
  const nebula = ctx.createLinearGradient(0, 0, width, height);
  nebula.addColorStop(0, rgba(colorSet[0], 0.18));
  nebula.addColorStop(0.5, rgba(colorSet[1], 0.08));
  nebula.addColorStop(1, rgba(colorSet[2], 0.16));
  ctx.fillStyle = nebula;
  ctx.fillRect(0, 0, width, height);

  const warp = boolSetting("mouse-warp", true) && pointer.inside ? 1 : 0;
  for (const star of stars) {
    const dx = pointer.x - star.x;
    const dy = pointer.y - star.y;
    const distance = Math.sqrt(dx * dx + dy * dy) + 1;
    if (!paused) {
      star.x += Math.sin(time + star.phase) * 0.22 + warp * dx / distance * 0.7;
      star.y += Math.cos(time * 0.8 + star.phase) * 0.22 + warp * dy / distance * 0.7;
      if (star.x < -10) star.x = width + 10;
      if (star.x > width + 10) star.x = -10;
      if (star.y < -10) star.y = height + 10;
      if (star.y > height + 10) star.y = -10;
    }
    ctx.fillStyle = rgba(star.color, 0.52 + Math.sin(time * 2 + star.phase) * 0.22);
    ctx.beginPath();
    ctx.arc(star.x, star.y, star.radius, 0, Math.PI * 2);
    ctx.fill();
  }

  for (const flare of flares) {
    flare.radius += dt * 420;
    flare.life -= dt * 0.75;
    ctx.strokeStyle = rgba(flare.color, Math.max(0, flare.life));
    ctx.lineWidth = 2 + flare.life * 6;
    ctx.beginPath();
    ctx.arc(flare.x, flare.y, flare.radius, 0, Math.PI * 2);
    ctx.stroke();
    ctx.fillStyle = rgba(flare.color, 0.5 * flare.life);
    ctx.font = `${28 + flare.life * 42}px Segoe UI, Arial`;
    ctx.fillText(flare.key, flare.x - 12, flare.y + 10);
  }
  flares = flares.filter((flare) => flare.life > 0);

  keys.style.display = boolSetting("show-keys", true) ? "block" : "none";
  keys.textContent = pressed.slice(-8).join(" ");
  keys.style.color = colorSet[0];
  requestAnimationFrame(draw);
}

function applySettings(next) {
  const previousCount = Number(setting("star-count", 220));
  const previousPalette = setting("palette", "nova");
  settings = Object.assign(settings, next || {});
  if (previousCount !== Number(setting("star-count", 220)) || previousPalette !== setting("palette", "nova")) {
    rebuildStars();
  }
}

window.addEventListener("resize", resize);
window.addEventListener("mousemove", (event) => {
  pointer = {
    x: event.clientX,
    y: event.clientY,
    normalizedX: event.clientX / Math.max(1, width),
    normalizedY: event.clientY / Math.max(1, height),
    inside: true
  };
});
window.addEventListener("vhuk:pointer", (event) => {
  pointer = event.detail;
});
window.addEventListener("vhuk:keyboard", (event) => {
  if (event.detail.type === "keydown") {
    pressed.push(event.detail.key);
    if (pressed.length > 12) pressed.shift();
    addFlare(event.detail.key);
  } else {
    pressed = pressed.filter((key) => key !== event.detail.key);
  }
});
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
});
window.addEventListener("vhuk:settings", (event) => {
  applySettings(event.detail.wallpaperSettings);
});

resize();
requestAnimationFrame(draw);
