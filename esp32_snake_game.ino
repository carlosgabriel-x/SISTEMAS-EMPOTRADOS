#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>

// ─── Configuración de la red ───────────────────────────────────────────────
const char* SSID     = "SNAKE ARCADE";
const char* PASSWORD = "";          // Dejar vacío = red abierta
const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress SUBNET(255, 255, 255, 0);
const byte DNS_PORT = 53;

DNSServer  dnsServer;
WebServer  server(80);

// ─── HTML del juego (comprimido en PROGMEM) ────────────────────────────────
const char GAME_HTML[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1, user-scalable=no">
<title> Snake Arcade — ESP32</title>
<style>
  @import url('https://fonts.googleapis.com/css2?family=Press+Start+2P&display=swap');

  :root {
    --bg:      #0a0a0f;
    --panel:   #12121a;
    --border:  #1e1e2e;
    --green:   #39ff14;
    --green2:  #00e676;
    --red:     #ff1744;
    --yellow:  #ffd600;
    --cyan:    #00e5ff;
    --text:    #e0e0e0;
    --dim:     #555;
    --cell:    18px;
    --cols:    20;
    --rows:    20;
  }

  * { box-sizing: border-box; margin: 0; padding: 0; }

  body {
    background: var(--bg);
    color: var(--text);
    font-family: 'Press Start 2P', monospace;
    min-height: 100dvh;
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 16px;
    padding: 12px;
    overflow: hidden;
  }

  /* Scanlines overlay */
  body::before {
    content: '';
    position: fixed; inset: 0;
    background: repeating-linear-gradient(
      0deg,
      transparent,
      transparent 2px,
      rgba(0,0,0,.15) 2px,
      rgba(0,0,0,.15) 4px
    );
    pointer-events: none;
    z-index: 100;
  }

  h1 {
    font-size: clamp(10px, 3.5vw, 18px);
    color: var(--green);
    text-shadow: 0 0 12px var(--green), 0 0 30px var(--green2);
    letter-spacing: 2px;
    animation: flicker 4s infinite;
  }

  @keyframes flicker {
    0%,95%,97%,100% { opacity: 1; }
    96% { opacity: .6; }
  }

  /* Score bar */
  #hud {
    display: flex;
    gap: 24px;
    font-size: 8px;
    color: var(--cyan);
  }
  #hud span { color: var(--yellow); }

  /* Canvas wrapper */
  #wrap {
    position: relative;
    border: 2px solid var(--green);
    box-shadow: 0 0 20px var(--green), 0 0 60px rgba(57,255,20,.2);
    border-radius: 4px;
    overflow: hidden;
  }

  canvas {
    display: block;
    background: var(--panel);
    image-rendering: pixelated;
  }

  /* Overlay (start / game-over) */
  #overlay {
    position: absolute; inset: 0;
    background: rgba(10,10,15,.85);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 14px;
    backdrop-filter: blur(2px);
  }
  #overlay h2 {
    font-size: clamp(10px, 4vw, 22px);
    color: var(--red);
    text-shadow: 0 0 10px var(--red);
  }
  #overlay p  { font-size: 7px; color: var(--dim); text-align: center; line-height: 1.8; }
  #overlay button {
    margin-top: 6px;
    padding: 10px 20px;
    background: transparent;
    border: 2px solid var(--green);
    color: var(--green);
    font-family: inherit;
    font-size: 8px;
    cursor: pointer;
    text-shadow: 0 0 8px var(--green);
    box-shadow: 0 0 12px var(--green);
    transition: background .2s;
    border-radius: 2px;
  }
  #overlay button:hover { background: rgba(57,255,20,.15); }

  /* Mobile D-pad */
  #dpad {
    display: grid;
    grid-template-columns: repeat(3, 48px);
    grid-template-rows: repeat(3, 48px);
    gap: 4px;
  }
  .dBtn {
    background: var(--panel);
    border: 1px solid var(--border);
    color: var(--text);
    font-size: 18px;
    border-radius: 6px;
    cursor: pointer;
    user-select: none;
    -webkit-tap-highlight-color: transparent;
    display: flex; align-items: center; justify-content: center;
    transition: background .1s, transform .1s;
    touch-action: manipulation;
  }
  .dBtn:active { background: #1e1e2e; transform: scale(.92); }
  #btnU { grid-column: 2; grid-row: 1; }
  #btnL { grid-column: 1; grid-row: 2; }
  #btnR { grid-column: 3; grid-row: 2; }
  #btnD { grid-column: 2; grid-row: 3; }

  #info { font-size: 6px; color: var(--dim); text-align: center; }
</style>
</head>
<body>

<h1> SNAKE ARCADE</h1>

<div id="hud">
  SCORE: <span id="sc">0</span> &nbsp;|&nbsp; BEST: <span id="hi">0</span> &nbsp;|&nbsp; LVL: <span id="lv">1</span>
</div>

<div id="wrap">
  <canvas id="c"></canvas>
  <div id="overlay">
    <h2 id="ovTitle">SNAKE</h2>
    <p id="ovMsg">Usa las flechas del teclado<br>o el D-pad para mover la serpiente.<br>¡Come la fruta, no las paredes!</p>
    <button id="ovBtn" onclick="startGame()">▶ INICIAR</button>
  </div>
</div>

<!-- Mobile D-pad -->
<div id="dpad">
  <div class="dBtn" id="btnU" ontouchstart="setDir(0,-1)" onclick="setDir(0,-1)">▲</div>
  <div class="dBtn" id="btnL" ontouchstart="setDir(-1,0)" onclick="setDir(-1,0)">◀</div>
  <div class="dBtn" id="btnR" ontouchstart="setDir(1,0)"  onclick="setDir(1,0)">▶</div>
  <div class="dBtn" id="btnD" ontouchstart="setDir(0,1)"  onclick="setDir(0,1)">▼</div>
</div>

<p id="info">Conectado a ESP32 • 192.168.4.1</p>

<script>
const COLS = 20, ROWS = 20, CELL = 18;
const canvas = document.getElementById('c');
const ctx    = canvas.getContext('2d');
canvas.width  = COLS * CELL;
canvas.height = ROWS * CELL;

const COLOR_BG     = '#12121a';
const COLOR_SNAKE  = '#39ff14';
const COLOR_HEAD   = '#00e676';
const COLOR_FOOD   = '#ff1744';
const COLOR_GRID   = '#1a1a25';
const COLOR_SHINE  = 'rgba(57,255,20,0.25)';

let snake, dir, nextDir, food, score, best = 0, loop, alive, level;

// Fruits pool for variety
const FRUITS = ['🍎','🍊','🍋','🍇','🍓','🫐','🍑'];
let currentFruit = '🍎';

function startGame() {
  document.getElementById('overlay').style.display = 'none';
  snake   = [{x:10,y:10},{x:9,y:10},{x:8,y:10}];
  dir     = {x:1, y:0};
  nextDir = {x:1, y:0};
  score   = 0;
  level   = 1;
  alive   = true;
  placeFood();
  updateHUD();
  clearInterval(loop);
  loop = setInterval(tick, getSpeed());
}

function getSpeed() { return Math.max(80, 200 - (level - 1) * 15); }

function setDir(dx, dy) {
  // Prevent 180° reversal
  if (dx === -dir.x && dy === -dir.y) return;
  nextDir = {x: dx, y: dy};
}

function placeFood() {
  do {
    food = {x: Math.floor(Math.random()*COLS), y: Math.floor(Math.random()*ROWS)};
  } while (snake.some(s => s.x===food.x && s.y===food.y));
  currentFruit = FRUITS[Math.floor(Math.random()*FRUITS.length)];
}

function tick() {
  dir = {...nextDir};
  const head = {x: snake[0].x + dir.x, y: snake[0].y + dir.y};

  // Wall collision
  if (head.x < 0 || head.x >= COLS || head.y < 0 || head.y >= ROWS) { gameOver(); return; }
  // Self collision
  if (snake.some(s => s.x===head.x && s.y===head.y)) { gameOver(); return; }

  snake.unshift(head);

  if (head.x === food.x && head.y === food.y) {
    score++;
    if (score > best) best = score;
    if (score % 5 === 0) { level++; clearInterval(loop); loop = setInterval(tick, getSpeed()); }
    placeFood();
  } else {
    snake.pop();
  }

  updateHUD();
  draw();
}

function draw() {
  // Background
  ctx.fillStyle = COLOR_BG;
  ctx.fillRect(0, 0, canvas.width, canvas.height);

  // Grid
  ctx.strokeStyle = COLOR_GRID;
  ctx.lineWidth = 0.5;
  for (let x = 0; x <= COLS; x++) { ctx.beginPath(); ctx.moveTo(x*CELL,0); ctx.lineTo(x*CELL,canvas.height); ctx.stroke(); }
  for (let y = 0; y <= ROWS; y++) { ctx.beginPath(); ctx.moveTo(0,y*CELL); ctx.lineTo(canvas.width,y*CELL); ctx.stroke(); }

  // Snake body
  snake.forEach((seg, i) => {
    const ratio = 1 - i / snake.length;
    ctx.fillStyle = i === 0 ? COLOR_HEAD : `rgba(57,${100 + Math.floor(ratio*155)},20,${0.6 + ratio*0.4})`;
    const pad = i === 0 ? 1 : 2;
    ctx.beginPath();
    ctx.roundRect(seg.x*CELL+pad, seg.y*CELL+pad, CELL-pad*2, CELL-pad*2, 3);
    ctx.fill();

    // Head shine
    if (i === 0) {
      ctx.fillStyle = COLOR_SHINE;
      ctx.beginPath();
      ctx.roundRect(seg.x*CELL+pad+2, seg.y*CELL+pad+2, (CELL-pad*2)*0.5, (CELL-pad*2)*0.4, 2);
      ctx.fill();
    }
  });

  // Food (emoji)
  ctx.font = `${CELL - 2}px serif`;
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  ctx.fillText(currentFruit, food.x*CELL + CELL/2, food.y*CELL + CELL/2 + 1);
}

function gameOver() {
  clearInterval(loop);
  alive = false;
  // Flash effect
  let flashes = 0;
  const fl = setInterval(() => {
    ctx.fillStyle = flashes % 2 === 0 ? 'rgba(255,23,68,.3)' : 'transparent';
    ctx.fillRect(0,0,canvas.width,canvas.height);
    if (++flashes > 5) {
      clearInterval(fl);
      showOverlay('GAME OVER', `Puntuación: ${score}  |  Récord: ${best}\nNivel alcanzado: ${level}`, '↺ REINTENTAR');
    }
  }, 80);
}

function showOverlay(title, msg, btn) {
  const ov = document.getElementById('overlay');
  document.getElementById('ovTitle').textContent  = title;
  document.getElementById('ovMsg').textContent    = msg;
  document.getElementById('ovBtn').textContent    = btn;
  ov.style.display = 'flex';
}

function updateHUD() {
  document.getElementById('sc').textContent = score;
  document.getElementById('hi').textContent = best;
  document.getElementById('lv').textContent = level;
}

// Keyboard
document.addEventListener('keydown', e => {
  const map = {
    ArrowUp:    [0,-1], ArrowDown:  [0,1],
    ArrowLeft:  [-1,0], ArrowRight: [1,0],
    w:[0,-1], s:[0,1], a:[-1,0], d:[1,0]
  };
  const d = map[e.key];
  if (d) { e.preventDefault(); setDir(...d); }
});

// Initial draw
draw();
</script>
</body>
</html>
)rawhtml";

// ─── Handlers ─────────────────────────────────────────────────────────────
void handleRoot() {
  server.send_P(200, "text/html", GAME_HTML);
}

void handleNotFound() {
  // Captive portal: redirigir TODO al juego
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "");
}

// ─── Setup ────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  Serial.println("\n  Snake Arcade ESP32  ");

  // Crear Access Point
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(AP_IP, AP_IP, SUBNET);
  WiFi.softAP(SSID, PASSWORD);   // sin contraseña = red abierta

  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  // DNS: redirigir todo dominio a nosotros (captive portal)
  dnsServer.start(DNS_PORT, "*", AP_IP);

  // Rutas web
  server.on("/",            handleRoot);
  server.on("/index.html",  handleRoot);
  server.on("/generate_204",handleRoot);   // Android captive portal
  server.on("/hotspot-detect.html", handleRoot); // iOS captive portal
  server.onNotFound(handleNotFound);

  server.begin();
  Serial.println("Servidor HTTP iniciado.");
  Serial.println("Conéctate a la red \" SNAKE ARCADE\" y abre el navegador.");
}

// ─── Loop ─────────────────────────────────────────────────────────────────
void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
}
