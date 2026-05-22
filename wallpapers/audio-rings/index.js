const canvas = document.getElementById("scene");
const ctx = canvas.getContext("2d");
let width = 0;
let height = 0;
let ratio = 1;
let time = 0;
let paused = Boolean(window.vhukWE && window.vhukWE.isPaused());
let settings = Object.assign({
  "ring-color": "#ff5fd2",
  "background-color": "#080712",
  microphone: true,
  sensitivity: 70,
  "ring-count": 7,
  "test-tone": false,
  "output-volume": 20
}, window.vhukWE ? window.vhukWE.wallpaperSettings : {});
let analyser = null;
let stream = null;
let data = new Uint8Array(64);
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
  return 0.012 * appVolume * (Number(setting("output-volume", 20)) / 100);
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
}

async function updateInput() {
  if (!boolSetting("microphone")) {
    if (stream) stream.getTracks().forEach((track) => track.stop());
    stream = null;
    analyser = null;
    return;
  }
  if (analyser || !navigator.mediaDevices) return;
  try {
    stream = await navigator.mediaDevices.getUserMedia({ audio: true, video: false });
    audioContext = audioContext || new AudioContext();
    const source = audioContext.createMediaStreamSource(stream);
    analyser = audioContext.createAnalyser();
    analyser.fftSize = 128;
    source.connect(analyser);
    data = new Uint8Array(analyser.frequencyBinCount);
  } catch (error) {
    settings.microphone = false;
  }
}

function updateTone() {
  if (!boolSetting("test-tone") || (window.vhukWE && window.vhukWE.settings.muted)) {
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
  oscillator.frequency.value = 128;
  gain.gain.value = outputGain();
  oscillator.connect(gain).connect(audioContext.destination);
  oscillator.start();
}

function level() {
  if (!analyser) return 0.2 + Math.sin(time * 1.5) * 0.08;
  analyser.getByteFrequencyData(data);
  return data.reduce((sum, value) => sum + value, 0) / (data.length * 255);
}

function draw() {
  if (!paused) time += 0.016;
  const pulse = level() * (Number(setting("sensitivity", 70)) / 70);
  ctx.fillStyle = settings["background-color"];
  ctx.fillRect(0, 0, width, height);

  const cx = width / 2;
  const cy = height / 2;
  const count = Number(setting("ring-count", 7));
  ctx.lineWidth = 2;
  for (let i = 0; i < count; i += 1) {
    const p = i / count;
    const radius = Math.min(width, height) * (0.08 + p * 0.42) + pulse * 90 * (1 - p * 0.5);
    ctx.strokeStyle = rgba(settings["ring-color"], 0.85 - p * 0.55);
    ctx.beginPath();
    for (let a = 0; a <= Math.PI * 2 + 0.1; a += 0.05) {
      const wave = Math.sin(a * (5 + i) + time * (1.4 + p)) * pulse * 24;
      const x = cx + Math.cos(a) * (radius + wave);
      const y = cy + Math.sin(a) * (radius + wave);
      if (a === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    }
    ctx.stroke();
  }

  if (oscillator && gain) {
    oscillator.frequency.setTargetAtTime(110 + pulse * 260, audioContext.currentTime, 0.12);
    gain.gain.setTargetAtTime(outputGain(), audioContext.currentTime, 0.12);
  }

  requestAnimationFrame(draw);
}

function applySettings(next) {
  settings = Object.assign(settings, next || {});
  updateInput();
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
updateInput();
updateTone();
requestAnimationFrame(draw);
