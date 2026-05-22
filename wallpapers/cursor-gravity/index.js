const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");
const hud = document.getElementById("hud");

let width = 0;
let height = 0;
let ratio = 1;
let time = 0;
let last = performance.now();
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let pointer = { x: 0, y: 0, normalizedX: 0.5, normalizedY: 0.5, inside: false };
let particles = [];
let bursts = [];
let settings = Object.assign({
  "particle-count": 160,
  gravity: 65,
  trail: 32,
  "accent-color": "#6fffe9",
  "keyboard-bursts": true,
  "show-cursor-glow": true
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function boolSetting(key, fallback = false) {
  const value = setting(key, fallback);
  return value === true || value === 1 || value === "1" || value === "true" || value === "yes" || value === "on";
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
  rebuildParticles();
}

function rebuildParticles() {
  const count = Number(setting("particle-count", 160));
  particles = Array.from({ length: count }, (_, i) => ({
    x: (i * 97) % Math.max(1, width),
    y: (i * 193) % Math.max(1, height),
    vx: Math.sin(i * 12.9898) * 0.42,
    vy: Math.cos(i * 78.233) * 0.42,
    size: 1.2 + ((i * 29) % 18) / 10
  }));
}

function addBurst(x, y, strength, key = "") {
  bursts.push({ x, y, radius: 12, strength, life: 1, key });
  if (bursts.length > 18) bursts.shift();
}

function step(dt) {
  if (paused) return;
  const gravity = Number(setting("gravity", 65)) / 65;
  for (const p of particles) {
    const dx = pointer.x - p.x;
    const dy = pointer.y - p.y;
    const distance = Math.sqrt(dx * dx + dy * dy) + 1;
    const reach = pointer.inside ? Math.max(width, height) * 0.46 : Math.max(width, height) * 0.18;
    if (distance < reach && gravity > 0) {
      const force = (1 - distance / reach) * 0.75 * gravity;
      p.vx += (dx / distance) * force;
      p.vy += (dy / distance) * force;
    }

    for (const burst of bursts) {
      const bx = p.x - burst.x;
      const by = p.y - burst.y;
      const bd = Math.sqrt(bx * bx + by * by) + 1;
      const ring = Math.abs(bd - burst.radius);
      if (ring < 60) {
        const push = (1 - ring / 60) * burst.strength * burst.life;
        p.vx += (bx / bd) * push;
        p.vy += (by / bd) * push;
      }
    }

    p.x += p.vx * dt * 60;
    p.y += p.vy * dt * 60;
    p.vx *= 0.965;
    p.vy *= 0.965;
    if (p.x < -20) p.x = width + 20;
    if (p.x > width + 20) p.x = -20;
    if (p.y < -20) p.y = height + 20;
    if (p.y > height + 20) p.y = -20;
  }

  for (const burst of bursts) {
    burst.radius += dt * 620;
    burst.life -= dt * 0.9;
  }
  bursts = bursts.filter((burst) => burst.life > 0);
}

function draw(now) {
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  if (!paused) time += dt;
  step(dt);

  const trail = Number(setting("trail", 32));
  ctx.fillStyle = `rgba(3,8,13,${Math.max(0.06, 1 - trail / 90)})`;
  ctx.fillRect(0, 0, width, height);

  const accent = setting("accent-color", "#6fffe9");
  const bg = ctx.createRadialGradient(width * pointer.normalizedX, height * pointer.normalizedY, 0, width * pointer.normalizedX, height * pointer.normalizedY, Math.max(width, height) * 0.72);
  bg.addColorStop(0, rgba(accent, pointer.inside ? 0.12 : 0.04));
  bg.addColorStop(1, "rgba(0,0,0,0)");
  ctx.fillStyle = bg;
  ctx.fillRect(0, 0, width, height);

  for (const burst of bursts) {
    ctx.strokeStyle = rgba(accent, 0.6 * burst.life);
    ctx.lineWidth = 2 + burst.life * 4;
    ctx.beginPath();
    ctx.arc(burst.x, burst.y, burst.radius, 0, Math.PI * 2);
    ctx.stroke();
    if (burst.key) {
      ctx.fillStyle = rgba(accent, 0.52 * burst.life);
      ctx.font = `${24 + burst.life * 28}px Segoe UI, Arial`;
      ctx.fillText(burst.key, burst.x + burst.radius * 0.32, burst.y - burst.radius * 0.2);
    }
  }

  for (const p of particles) {
    ctx.fillStyle = rgba(accent, 0.55);
    ctx.beginPath();
    ctx.arc(p.x, p.y, p.size, 0, Math.PI * 2);
    ctx.fill();
  }

  if (boolSetting("show-cursor-glow", true) && pointer.inside) {
    const glow = ctx.createRadialGradient(pointer.x, pointer.y, 0, pointer.x, pointer.y, 120);
    glow.addColorStop(0, rgba(accent, 0.38));
    glow.addColorStop(1, rgba(accent, 0));
    ctx.fillStyle = glow;
    ctx.beginPath();
    ctx.arc(pointer.x, pointer.y, 120, 0, Math.PI * 2);
    ctx.fill();
  }

  hud.textContent = window.vhukWE && window.vhukWE.settings.keyboardInteractive
    ? "keyboard input: on"
    : "keyboard input: off";
  requestAnimationFrame(draw);
}

function applySettings(next) {
  const previousCount = Number(setting("particle-count", 160));
  settings = Object.assign(settings, next || {});
  if (previousCount !== Number(setting("particle-count", 160))) {
    rebuildParticles();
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
  if (!boolSetting("keyboard-bursts", true) || event.detail.type !== "keydown") return;
  addBurst(pointer.inside ? pointer.x : width / 2, pointer.inside ? pointer.y : height / 2, 1.4, event.detail.key);
});
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
});
window.addEventListener("vhuk:settings", (event) => {
  applySettings(event.detail.wallpaperSettings);
});

resize();
requestAnimationFrame(draw);
