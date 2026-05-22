const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");

let width = 0;
let height = 0;
let ratio = 1;
let particles = [];
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let pointer = { x: -9999, y: -9999 };
let settings = Object.assign({
  "accent-color": "#4ac7ff",
  "particle-density": 72,
  "link-distance": 135,
  "pointer-force": 60,
  "wave-sound": false,
  "output-volume": 30
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});
let audioContext = null;
let oscillator = null;
let gain = null;

function setting(key, fallback) {
  return settings[key] ?? fallback;
}

function boolSetting(key, fallback = false) {
  const value = setting(key, fallback);
  return value === true || value === 1 || value === "1" || value === "true" || value === "yes" || value === "on";
}

function outputGain() {
  const appVolume = window.vhukWE ? window.vhukWE.volume() : 0.5;
  return 0.012 * appVolume * (Number(setting("output-volume", 30)) / 100);
}

function rgba(hex, alpha) {
  const value = String(hex || "#ffffff").replace("#", "");
  const bigint = parseInt(value.length === 3 ? value.split("").map((c) => c + c).join("") : value, 16);
  return `rgba(${(bigint >> 16) & 255},${(bigint >> 8) & 255},${bigint & 255},${alpha})`;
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
  const density = Number(setting("particle-density", 72));
  const count = Math.max(30, Math.floor((width * height) / 22000 * (density / 72)));
  particles = Array.from({ length: count }, (_, i) => ({
    x: (i * 97) % width,
    y: (i * 53) % height,
    vx: Math.sin(i * 12.989) * 0.45,
    vy: Math.cos(i * 78.233) * 0.45,
    size: 1.2 + ((i * 17) % 20) / 15
  }));
}

function updateAudio() {
  if (!boolSetting("wave-sound") || (window.vhukWE && window.vhukWE.settings.muted)) {
    if (oscillator) {
      try { oscillator.stop(); } catch (error) {}
      oscillator.disconnect();
    }
    if (gain) gain.disconnect();
    oscillator = null;
    gain = null;
    return;
  }
  if (oscillator) return;
  audioContext = audioContext || new AudioContext();
  oscillator = audioContext.createOscillator();
  gain = audioContext.createGain();
  oscillator.type = "sine";
  oscillator.frequency.value = 92;
  gain.gain.value = outputGain();
  oscillator.connect(gain).connect(audioContext.destination);
  oscillator.start();
}

function step() {
  if (!paused) {
    const forceScale = Number(setting("pointer-force", 60)) / 60;
    for (const p of particles) {
      const dx = p.x - pointer.x;
      const dy = p.y - pointer.y;
      const d2 = dx * dx + dy * dy;
      if (d2 < 24000) {
        const force = (24000 - d2) / 24000;
        p.vx += (dx / Math.sqrt(d2 + 1)) * force * 0.06 * forceScale;
        p.vy += (dy / Math.sqrt(d2 + 1)) * force * 0.06 * forceScale;
      }

      p.x += p.vx;
      p.y += p.vy;
      p.vx *= 0.992;
      p.vy *= 0.992;
      if (p.x < -20) p.x = width + 20;
      if (p.x > width + 20) p.x = -20;
      if (p.y < -20) p.y = height + 20;
      if (p.y > height + 20) p.y = -20;
    }
  }
}

function draw() {
  const gradient = ctx.createLinearGradient(0, 0, 0, height);
  gradient.addColorStop(0, "#03111e");
  gradient.addColorStop(0.55, "#062b43");
  gradient.addColorStop(1, "#02060b");
  ctx.fillStyle = gradient;
  ctx.fillRect(0, 0, width, height);

  const linkDistance = Number(setting("link-distance", 135));
  for (let i = 0; i < particles.length; i += 1) {
    const a = particles[i];
    for (let j = i + 1; j < particles.length; j += 1) {
      const b = particles[j];
      const dx = a.x - b.x;
      const dy = a.y - b.y;
      const dist = Math.sqrt(dx * dx + dy * dy);
      if (dist < linkDistance) {
        ctx.strokeStyle = rgba(settings["accent-color"], (1 - dist / linkDistance) * 0.24);
        ctx.beginPath();
        ctx.moveTo(a.x, a.y);
        ctx.lineTo(b.x, b.y);
        ctx.stroke();
      }
    }
  }

  for (const p of particles) {
    ctx.fillStyle = "rgba(205,245,255,0.9)";
    ctx.beginPath();
    ctx.arc(p.x, p.y, p.size, 0, Math.PI * 2);
    ctx.fill();
  }

  if (oscillator && gain) {
    oscillator.frequency.setTargetAtTime(80 + particles.length * 0.45, audioContext.currentTime, 0.2);
    gain.gain.setTargetAtTime(outputGain(), audioContext.currentTime, 0.2);
  }

  step();
  requestAnimationFrame(draw);
}

function applySettings(next) {
  const previousDensity = settings["particle-density"];
  settings = Object.assign(settings, next || {});
  if (previousDensity !== settings["particle-density"]) {
    rebuildParticles();
  }
  updateAudio();
}

window.addEventListener("resize", resize);
window.addEventListener("mousemove", (event) => {
  pointer.x = event.clientX;
  pointer.y = event.clientY;
});
window.addEventListener("mouseleave", () => {
  pointer.x = -9999;
  pointer.y = -9999;
});
window.addEventListener("vhuk:pause", (event) => {
  paused = Boolean(event.detail.paused);
});
window.addEventListener("vhuk:settings", (event) => {
  applySettings(event.detail.wallpaperSettings);
});

resize();
updateAudio();
requestAnimationFrame(draw);
