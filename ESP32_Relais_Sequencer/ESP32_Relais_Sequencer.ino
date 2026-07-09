#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>

static const char *AP_SSID = "ESP32-Relais-Setup";
static const char *AP_PASSWORD = "relais1234";

static const uint8_t MAX_RELAYS = 8;
static const uint8_t DEFAULT_PINS[MAX_RELAYS] = {32, 33, 25, 26, 27, 14, 12, 13};
static const bool ALLOW_RUN_ON_BOOT = true;
static const uint32_t AUTOSTART_DELAY_MS = 5000;

WebServer server(80);
Preferences prefs;

struct RelayConfig {
  uint8_t activeRelays;
  uint8_t pins[MAX_RELAYS];
  uint32_t holdMs[MAX_RELAYS];
  uint32_t pauseMs[MAX_RELAYS];
  bool activeLow;
  bool runOnBoot;
};

RelayConfig config;

enum SequencePhase {
  PHASE_HOLD,
  PHASE_PAUSE
};

bool sequenceRunning = false;
bool autostartPending = false;
uint8_t currentRelay = 0;
SequencePhase phase = PHASE_HOLD;
uint32_t phaseStartedAt = 0;
uint32_t bootReadyAt = 0;

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!doctype html>
<html lang="de">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Relais Sequencer</title>
  <style>
    :root {
      color-scheme: light;
      --bg: #f4f7fb;
      --panel: #ffffff;
      --panel-2: #eef4ff;
      --text: #162033;
      --muted: #66748a;
      --line: #dbe4f0;
      --brand: #2563eb;
      --brand-2: #1d4ed8;
      --ok: #16a34a;
      --warn: #d97706;
      --shadow: 0 18px 48px rgba(27, 44, 77, .12);
    }

    * { box-sizing: border-box; }
    body {
      margin: 0;
      min-height: 100vh;
      background:
        radial-gradient(circle at top left, rgba(37, 99, 235, .14), transparent 32rem),
        linear-gradient(180deg, #f8fbff 0%, var(--bg) 100%);
      color: var(--text);
      font: 15px/1.45 system-ui, -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
    }

    main {
      width: min(1120px, calc(100% - 32px));
      margin: 0 auto;
      padding: 32px 0;
    }

    header {
      display: flex;
      justify-content: space-between;
      gap: 20px;
      align-items: flex-start;
      margin-bottom: 22px;
    }

    h1 {
      margin: 0 0 8px;
      font-size: clamp(28px, 4vw, 44px);
      line-height: 1.05;
      letter-spacing: 0;
    }

    .lead {
      margin: 0;
      color: var(--muted);
      max-width: 680px;
    }

    .status {
      min-width: 220px;
      padding: 14px 16px;
      border: 1px solid var(--line);
      border-radius: 8px;
      background: rgba(255, 255, 255, .78);
      box-shadow: var(--shadow);
    }

    .status strong {
      display: block;
      font-size: 20px;
      margin-bottom: 4px;
    }

    .status span {
      color: var(--muted);
      font-size: 13px;
    }

    .grid {
      display: grid;
      grid-template-columns: 1fr 320px;
      gap: 18px;
      align-items: start;
    }

    section, aside {
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 8px;
      box-shadow: var(--shadow);
    }

    .toolbar {
      display: flex;
      flex-wrap: wrap;
      gap: 12px;
      padding: 16px;
      border-bottom: 1px solid var(--line);
      background: var(--panel-2);
      border-radius: 8px 8px 0 0;
    }

    button {
      border: 0;
      border-radius: 8px;
      padding: 11px 16px;
      color: #fff;
      background: var(--brand);
      font: inherit;
      font-weight: 700;
      cursor: pointer;
      transition: transform .12s ease, background .12s ease;
    }

    button:hover { background: var(--brand-2); transform: translateY(-1px); }
    button.secondary { color: var(--text); background: #e5edf8; }
    button.secondary:hover { background: #d9e5f5; }
    button.stop { background: #dc2626; }
    button.stop:hover { background: #b91c1c; }

    .form {
      padding: 16px;
      display: grid;
      gap: 16px;
    }

    .settings {
      display: grid;
      grid-template-columns: repeat(4, minmax(0, 1fr));
      gap: 12px;
    }

    label {
      display: grid;
      gap: 7px;
      color: var(--muted);
      font-size: 13px;
      font-weight: 650;
    }

    input, select {
      width: 100%;
      border: 1px solid var(--line);
      border-radius: 8px;
      padding: 11px 12px;
      color: var(--text);
      background: #fff;
      font: inherit;
    }

    input:focus, select:focus {
      outline: 3px solid rgba(37, 99, 235, .18);
      border-color: var(--brand);
    }

    .relays {
      display: grid;
      grid-template-columns: repeat(2, minmax(0, 1fr));
      gap: 12px;
    }

    .relay {
      border: 1px solid var(--line);
      border-radius: 8px;
      padding: 14px;
      display: grid;
      gap: 12px;
      background: #fff;
    }

    .relay-head {
      display: flex;
      justify-content: space-between;
      align-items: center;
      gap: 10px;
    }

    .relay-title {
      display: flex;
      align-items: center;
      gap: 9px;
      font-weight: 800;
    }

    .dot {
      width: 12px;
      height: 12px;
      border-radius: 50%;
      background: #cbd5e1;
      box-shadow: 0 0 0 5px rgba(148, 163, 184, .18);
    }

    .relay.active .dot {
      background: var(--ok);
      box-shadow: 0 0 0 5px rgba(22, 163, 74, .18);
    }

    .relay.inactive {
      opacity: .58;
    }

    .relay-grid {
      display: grid;
      grid-template-columns: repeat(3, minmax(0, 1fr));
      gap: 10px;
    }

    aside {
      padding: 16px;
      display: grid;
      gap: 14px;
    }

    .meter {
      height: 10px;
      overflow: hidden;
      border-radius: 999px;
      background: #e5edf8;
    }

    .meter > div {
      width: 0%;
      height: 100%;
      background: linear-gradient(90deg, var(--brand), #38bdf8);
      transition: width .2s ease;
    }

    .hint {
      margin: 0;
      color: var(--muted);
      font-size: 13px;
    }

    .toast {
      position: fixed;
      right: 18px;
      bottom: 18px;
      max-width: min(380px, calc(100% - 36px));
      padding: 13px 15px;
      border-radius: 8px;
      color: #fff;
      background: #172033;
      box-shadow: var(--shadow);
      transform: translateY(20px);
      opacity: 0;
      pointer-events: none;
      transition: .18s ease;
    }

    .toast.show {
      transform: translateY(0);
      opacity: 1;
    }

    @media (max-width: 860px) {
      header, .grid { grid-template-columns: 1fr; display: grid; }
      .status { min-width: 0; }
      .settings, .relays { grid-template-columns: 1fr; }
      .relay-grid { grid-template-columns: 1fr; }
    }
  </style>
</head>
<body>
  <main>
    <header>
      <div>
        <h1>Relais Sequencer</h1>
        <p class="lead">Bis zu acht Relais werden nacheinander eingeschaltet, gehalten, ausgeschaltet und nach einer einstellbaren Pause zum naechsten Kanal weitergeschaltet.</p>
      </div>
      <div class="status">
        <strong id="runText">Lade...</strong>
        <span id="detailText">ESP32 wird abgefragt</span>
      </div>
    </header>

    <div class="grid">
      <section>
        <div class="toolbar">
          <button type="button" id="startBtn">Start</button>
          <button type="button" id="stopBtn" class="stop">Stop</button>
          <button type="button" id="saveBtn" class="secondary">Speichern</button>
        </div>

        <form id="configForm" class="form">
          <div class="settings">
            <label>
              Aktive Relais
              <select name="activeRelays" id="activeRelays"></select>
            </label>
            <label>
              Relais-Logik
              <select name="activeLow" id="activeLow">
                <option value="1">LOW = angezogen</option>
                <option value="0">HIGH = angezogen</option>
              </select>
            </label>
            <label>
              Nach Start automatisch laufen
              <select name="runOnBoot" id="runOnBoot">
                <option value="0">Nein</option>
                <option value="1">Ja</option>
              </select>
            </label>
            <label>
              Access Point
              <input value="ESP32-Relais-Setup" readonly>
            </label>
          </div>

          <div class="relays" id="relays"></div>
        </form>
      </section>

      <aside>
        <div>
          <strong>Aktueller Schritt</strong>
          <p class="hint" id="stepText">Noch kein Status.</p>
        </div>
        <div class="meter"><div id="progressBar"></div></div>
        <p class="hint">Nach dem Speichern werden Pins neu initialisiert. GPIO 34 bis 39 sind beim ESP32 nur Eingaenge und sollten nicht fuer Relais verwendet werden.</p>
        <p class="hint">Autostart beginnt 5 Sekunden nach dem Booten. So bleiben WLAN, Webserver und Relais-Pins beim Start stabil.</p>
        <p class="hint">WLAN: <strong>ESP32-Relais-Setup</strong><br>Passwort: <strong>relais1234</strong><br>Adresse: <strong>192.168.4.1</strong></p>
      </aside>
    </div>
  </main>
  <div class="toast" id="toast"></div>

  <script>
    const form = document.getElementById('configForm');
    const relaysEl = document.getElementById('relays');
    const activeRelaysEl = document.getElementById('activeRelays');
    const runText = document.getElementById('runText');
    const detailText = document.getElementById('detailText');
    const stepText = document.getElementById('stepText');
    const progressBar = document.getElementById('progressBar');
    const toastEl = document.getElementById('toast');

    let cfg = null;

    for (let i = 1; i <= 8; i++) {
      const option = document.createElement('option');
      option.value = i;
      option.textContent = i;
      activeRelaysEl.appendChild(option);
    }

    function toast(message) {
      toastEl.textContent = message;
      toastEl.classList.add('show');
      setTimeout(() => toastEl.classList.remove('show'), 2200);
    }

    function renderRelays() {
      relaysEl.innerHTML = '';
      for (let i = 0; i < 8; i++) {
        const card = document.createElement('div');
        card.className = 'relay';
        card.dataset.index = i;
        card.innerHTML = `
          <div class="relay-head">
            <div class="relay-title"><span class="dot"></span>Relais ${i + 1}</div>
            <small>${i < Number(activeRelaysEl.value) ? 'aktiv' : 'inaktiv'}</small>
          </div>
          <div class="relay-grid">
            <label>GPIO<input type="number" min="0" max="39" name="pin${i}" value="${cfg.pins[i]}"></label>
            <label>Haltezeit ms<input type="number" min="50" step="50" name="hold${i}" value="${cfg.holdMs[i]}"></label>
            <label>Pause ms<input type="number" min="0" step="50" name="pause${i}" value="${cfg.pauseMs[i]}"></label>
          </div>`;
        if (i >= Number(activeRelaysEl.value)) card.classList.add('inactive');
        relaysEl.appendChild(card);
      }
    }

    function applyConfig(data) {
      cfg = data;
      activeRelaysEl.value = data.activeRelays;
      document.getElementById('activeLow').value = data.activeLow ? '1' : '0';
      document.getElementById('runOnBoot').value = data.runOnBoot ? '1' : '0';
      renderRelays();
    }

    async function loadConfig() {
      const response = await fetch('/api/config');
      applyConfig(await response.json());
    }

    async function saveConfig() {
      const data = new FormData(form);
      const response = await fetch('/api/config', { method: 'POST', body: new URLSearchParams(data) });
      const json = await response.json();
      applyConfig(json);
      toast('Einstellungen gespeichert');
    }

    async function control(action) {
      await fetch('/api/control?action=' + encodeURIComponent(action), { method: 'POST' });
      await loadState();
    }

    async function loadState() {
      const response = await fetch('/api/state');
      const state = await response.json();
      runText.textContent = state.running ? 'Laeuft' : 'Gestoppt';
      detailText.textContent = state.running ? `Relais ${state.relay + 1}, ${state.phase}` : 'Alle Relais sind aus';
      stepText.textContent = state.running
        ? `Relais ${state.relay + 1}: ${state.phase}, ${state.remainingMs} ms verbleibend`
        : 'Sequenz ist angehalten.';
      progressBar.style.width = `${state.progress}%`;
      document.querySelectorAll('.relay').forEach((el, index) => {
        el.classList.toggle('active', state.running && index === state.relay && state.phase === 'halten');
        el.classList.toggle('inactive', index >= Number(activeRelaysEl.value));
        el.querySelector('small').textContent = index < Number(activeRelaysEl.value) ? 'aktiv' : 'inaktiv';
      });
    }

    activeRelaysEl.addEventListener('change', renderRelays);
    document.getElementById('saveBtn').addEventListener('click', saveConfig);
    document.getElementById('startBtn').addEventListener('click', () => control('start'));
    document.getElementById('stopBtn').addEventListener('click', () => control('stop'));

    loadConfig().then(loadState).catch(() => toast('ESP32 nicht erreichbar'));
    setInterval(loadState, 650);
  </script>
</body>
</html>
)rawliteral";

bool isSafeRelayPin(uint8_t pin) {
  if (pin >= 34 && pin <= 39) return false;  // input only
  if (pin >= 6 && pin <= 11) return false;   // connected to flash
  if (pin == 0 || pin == 1 || pin == 2 || pin == 3) return false;
  if (pin == 4 || pin == 5 || pin == 15) return false; // boot strapping pins
  if (pin == 16 || pin == 17) return false;  // often used by PSRAM on WROVER boards
  return pin <= 33;
}

uint8_t safeRelayPin(uint8_t requestedPin, uint8_t relayIndex) {
  if (isSafeRelayPin(requestedPin)) return requestedPin;
  return DEFAULT_PINS[relayIndex];
}

uint8_t inactiveLevel() {
  return config.activeLow ? HIGH : LOW;
}

void setRelay(uint8_t index, bool on) {
  if (index >= MAX_RELAYS) return;
  uint8_t pin = config.pins[index];

  if (config.activeLow) {
    if (on) {
      digitalWrite(pin, LOW);
      pinMode(pin, OUTPUT);
    } else {
      digitalWrite(pin, HIGH);
      pinMode(pin, INPUT_PULLUP);
    }
  } else {
    digitalWrite(pin, on ? HIGH : LOW);
    pinMode(pin, OUTPUT);
  }
}

void allRelaysOff() {
  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    setRelay(i, false);
  }
}

void applyPinModes() {
  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    config.pins[i] = safeRelayPin(config.pins[i], i);
    if (config.activeLow) {
      digitalWrite(config.pins[i], HIGH);
      pinMode(config.pins[i], INPUT_PULLUP);
    } else {
      digitalWrite(config.pins[i], inactiveLevel());
      pinMode(config.pins[i], OUTPUT);
    }
  }
  allRelaysOff();
}

void loadConfig() {
  prefs.begin("relayseq", true);
  config.activeRelays = prefs.getUChar("count", 4);
  config.activeLow = prefs.getBool("actlow", false);
  config.runOnBoot = ALLOW_RUN_ON_BOOT && prefs.getBool("bootrun", false);

  if (config.activeRelays < 1 || config.activeRelays > MAX_RELAYS) {
    config.activeRelays = 4;
  }

  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    char key[8];
    snprintf(key, sizeof(key), "pin%u", i);
    config.pins[i] = safeRelayPin(prefs.getUChar(key, DEFAULT_PINS[i]), i);

    snprintf(key, sizeof(key), "hold%u", i);
    config.holdMs[i] = prefs.getULong(key, 1000);

    snprintf(key, sizeof(key), "pause%u", i);
    config.pauseMs[i] = prefs.getULong(key, 500);
  }
  prefs.end();
}

void saveConfig() {
  prefs.begin("relayseq", false);
  prefs.putUChar("count", config.activeRelays);
  prefs.putBool("actlow", config.activeLow);
  prefs.putBool("bootrun", config.runOnBoot);

  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    char key[8];
    snprintf(key, sizeof(key), "pin%u", i);
    prefs.putUChar(key, config.pins[i]);

    snprintf(key, sizeof(key), "hold%u", i);
    prefs.putULong(key, config.holdMs[i]);

    snprintf(key, sizeof(key), "pause%u", i);
    prefs.putULong(key, config.pauseMs[i]);
  }
  prefs.end();
}

String configJson() {
  String json = "{";
  json += "\"activeRelays\":";
  json += String(config.activeRelays);
  json += ",";
  json += "\"activeLow\":";
  json += config.activeLow ? "true" : "false";
  json += ",";
  json += "\"runOnBoot\":";
  json += config.runOnBoot ? "true" : "false";
  json += ",";

  json += "\"pins\":[";
  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    if (i) json += ",";
    json += String(config.pins[i]);
  }
  json += "],\"holdMs\":[";
  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    if (i) json += ",";
    json += String(config.holdMs[i]);
  }
  json += "],\"pauseMs\":[";
  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    if (i) json += ",";
    json += String(config.pauseMs[i]);
  }
  json += "]}";
  return json;
}

uint32_t currentDuration() {
  if (!sequenceRunning) return 0;
  return phase == PHASE_HOLD ? config.holdMs[currentRelay] : config.pauseMs[currentRelay];
}

void startSequence() {
  allRelaysOff();
  currentRelay = 0;
  phase = PHASE_HOLD;
  phaseStartedAt = millis();
  sequenceRunning = true;
  setRelay(currentRelay, true);
}

void stopSequence() {
  sequenceRunning = false;
  autostartPending = false;
  allRelaysOff();
}

void updateAutostart() {
  if (!autostartPending || sequenceRunning) return;
  if (millis() - bootReadyAt < AUTOSTART_DELAY_MS) return;
  autostartPending = false;
  startSequence();
}

void updateSequence() {
  if (!sequenceRunning || config.activeRelays == 0) return;

  uint32_t now = millis();
  uint32_t elapsed = now - phaseStartedAt;
  uint32_t duration = currentDuration();

  if (elapsed < duration) return;

  if (phase == PHASE_HOLD) {
    setRelay(currentRelay, false);
    phase = PHASE_PAUSE;
    phaseStartedAt = now;
  } else {
    currentRelay++;
    if (currentRelay >= config.activeRelays) {
      currentRelay = 0;
    }
    phase = PHASE_HOLD;
    phaseStartedAt = now;
    setRelay(currentRelay, true);
  }
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleConfigGet() {
  server.send(200, "application/json", configJson());
}

void handleConfigPost() {
  bool wasRunning = sequenceRunning;
  stopSequence();

  if (server.hasArg("activeRelays")) {
    uint8_t value = constrain(server.arg("activeRelays").toInt(), 1, MAX_RELAYS);
    config.activeRelays = value;
  }
  config.activeLow = server.arg("activeLow") == "1";
  config.runOnBoot = server.arg("runOnBoot") == "1";

  for (uint8_t i = 0; i < MAX_RELAYS; i++) {
    String pinName = "pin" + String(i);
    String holdName = "hold" + String(i);
    String pauseName = "pause" + String(i);

    if (server.hasArg(pinName)) {
      config.pins[i] = safeRelayPin(constrain(server.arg(pinName).toInt(), 0, 39), i);
    }
    if (server.hasArg(holdName)) {
      long value = server.arg(holdName).toInt();
      config.holdMs[i] = value < 50 ? 50UL : (uint32_t)value;
    }
    if (server.hasArg(pauseName)) {
      long value = server.arg(pauseName).toInt();
      config.pauseMs[i] = value < 0 ? 0UL : (uint32_t)value;
    }
  }

  saveConfig();
  applyPinModes();
  if (wasRunning) startSequence();
  server.send(200, "application/json", configJson());
}

void handleState() {
  uint32_t duration = currentDuration();
  uint32_t elapsed = sequenceRunning ? millis() - phaseStartedAt : 0;
  uint32_t remaining = sequenceRunning && elapsed < duration ? duration - elapsed : 0;
  uint8_t progress = sequenceRunning && duration > 0 ? constrain((elapsed * 100UL) / duration, 0UL, 100UL) : 0;

  String json = "{";
  json += "\"running\":";
  json += sequenceRunning ? "true" : "false";
  json += ",";
  json += "\"relay\":";
  json += String(currentRelay);
  json += ",";
  json += "\"phase\":\"";
  json += phase == PHASE_HOLD ? "halten" : "pause";
  json += "\",";
  json += "\"remainingMs\":";
  json += String(remaining);
  json += ",";
  json += "\"progress\":";
  json += String(progress);
  json += "}";
  server.send(200, "application/json", json);
}

void handleControl() {
  String action = server.arg("action");
  if (action == "start") {
    startSequence();
  } else if (action == "stop") {
    stopSequence();
  }
  server.send(200, "application/json", "{\"ok\":true}");
}

void setupWebServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/config", HTTP_GET, handleConfigGet);
  server.on("/api/config", HTTP_POST, handleConfigPost);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/control", HTTP_POST, handleControl);
  server.onNotFound([]() {
    server.send(404, "text/plain", "Nicht gefunden");
  });
  server.begin();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println();
  Serial.println("Boot: Start");

  Serial.println("Boot: Lade Einstellungen");
  loadConfig();
  Serial.println("Boot: Initialisiere Relais-Pins");
  applyPinModes();

  Serial.println("Boot: Starte Access Point");
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.println("Boot: Starte Webserver");
  setupWebServer();

  Serial.println("ESP32 Relais Sequencer gestartet");
  Serial.print("WLAN: ");
  Serial.println(AP_SSID);
  Serial.print("Adresse: ");
  Serial.println(WiFi.softAPIP());

  if (config.runOnBoot) {
    Serial.println("Autostart: Sequenz startet in 5 Sekunden");
    autostartPending = true;
    bootReadyAt = millis();
  }
}

void loop() {
  server.handleClient();
  updateAutostart();
  updateSequence();
}
