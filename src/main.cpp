#include <Arduino.h>
#include <ESP32Servo.h>
#include <WebServer.h>
#include <WiFi.h>

#include "secrets.h"

namespace {
constexpr uint8_t SERVO_PIN = 4;
constexpr uint8_t DEFAULT_ANGLE = 0;
constexpr uint8_t OPPOSITE_ANGLE = 180;
constexpr uint32_t SERVO_MOVE_INTERVAL_MS = 5000;
static const char ACCESS_POINT_SSID[] = "ESP32-C3-Servo";
static const char ACCESS_POINT_PASSWORD[] = "servo1234";

Servo servo;
WebServer server(80);
uint8_t currentAngle = DEFAULT_ANGLE;
uint32_t lastServoMoveAt = 0;

const char PAGE[] = R"rawliteral(
<!doctype html>
<html lang="fr">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1">
  <title>Commande du servomoteur</title>
  <style>
    :root {
      color-scheme: dark;
      font-family: system-ui, sans-serif;
    }
    body {
      align-items: center;
      background: #10141c;
      display: flex;
      justify-content: center;
      margin: 0;
      min-height: 100vh;
    }
    main {
      background: #1b2330;
      border-radius: 18px;
      box-shadow: 0 16px 50px #0008;
      padding: 2rem;
      text-align: center;
      width: min(80vw, 440px);
    }
    h1 { margin-top: 0; }
    output {
      display: block;
      font-size: 2.5rem;
      font-variant-numeric: tabular-nums;
      font-weight: 700;
      margin: 1rem 0;
    }
    input[type="range"] {
      accent-color: #4c9aff;
      width: 100%;
    }
    #status {
      color: #aab6c8;
      min-height: 1.5em;
    }
  </style>
</head>
<body>
  <main>
    <h1>Servo SG90</h1>
    <label for="angle">Position</label>
    <output id="angleValue">%ANGLE% &deg;</output>
    <input id="angle" type="range" min="0" max="180" step="1" value="%ANGLE%">
    <p id="status">Prêt</p>
  </main>
  <script>
    const slider = document.querySelector("#angle");
    const output = document.querySelector("#angleValue");
    const status = document.querySelector("#status");
    let timer;
    let requestNumber = 0;

    slider.addEventListener("input", () => {
      const angle = Number(slider.value);
      output.innerHTML = `${angle} &deg;`;
      clearTimeout(timer);
      const thisRequest = ++requestNumber;
      timer = setTimeout(async () => {
        status.textContent = "Commande en cours...";
        try {
          const response = await fetch(`/set?angle=${angle}`);
          if (!response.ok) throw new Error(await response.text());
          if (thisRequest === requestNumber) status.textContent = "Position appliquée";
        } catch (error) {
          if (thisRequest === requestNumber) status.textContent = "Erreur de commande";
        }
      }, 80);
    });
  </script>
</body>
</html>
)rawliteral";

String buildPage() {
  String page(PAGE);
  page.replace("%ANGLE%", String(currentAngle));
  return page;
}

void handleRoot() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "text/html; charset=utf-8", buildPage());
}

void handleSetAngle() {
  if (!server.hasArg("angle")) {
    server.send(400, "text/plain", "Parametre 'angle' manquant");
    return;
  }

  const int requestedAngle = server.arg("angle").toInt();
  if (requestedAngle < 0 || requestedAngle > 180) {
    server.send(400, "text/plain", "L'angle doit etre compris entre 0 et 180");
    return;
  }

  currentAngle = static_cast<uint8_t>(requestedAngle);
  servo.write(currentAngle);
  server.send(200, "text/plain", String(currentAngle));
}

void connectWifi() {
  Serial.printf("Connexion au Wi-Fi %s...\n", WIFI_SSID);
  WiFi.onEvent(
      [](arduino_event_id_t, arduino_event_info_t info) {
        const uint8_t reason = info.wifi_sta_disconnected.reason;
        Serial.printf("\nDeconnexion Wi-Fi : code %u (%s)\n", reason,
                      WiFi.disconnectReasonName(
                          static_cast<wifi_err_reason_t>(reason)));
      },
      ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}
}  // namespace

void setup() {
  Serial.begin(115200);

  servo.setPeriodHertz(50);
  servo.attach(SERVO_PIN, 500, 2500);
  if (!servo.attached()) {
    Serial.println("Impossible d'attacher le servomoteur.");
    return;
  }
  servo.write(currentAngle);
  lastServoMoveAt = millis();
  Serial.printf("Position initiale du servo : %u degres\n", currentAngle);

  WiFi.mode(WIFI_AP);
  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  if (!WiFi.softAP(ACCESS_POINT_SSID, ACCESS_POINT_PASSWORD, 6, false, 1)) {
    Serial.println("Echec du point d'acces local");
  } else {
    Serial.printf("Point d'acces %s actif sur le canal 6\n",
                  ACCESS_POINT_SSID);
    Serial.printf("Adresse http://%s\n", WiFi.softAPIP().toString().c_str());
  }
  connectWifi();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/set", HTTP_GET, handleSetAngle);
  server.onNotFound(
      []() { server.send(404, "text/plain", "Page introuvable"); });
  server.begin();
  Serial.println("Serveur web demarre.");
}

void loop() {
  server.handleClient();

  const uint32_t now = millis();
  if (now - lastServoMoveAt >= SERVO_MOVE_INTERVAL_MS) {
    currentAngle =
        currentAngle == DEFAULT_ANGLE ? OPPOSITE_ANGLE : DEFAULT_ANGLE;
    servo.write(currentAngle);
    lastServoMoveAt = now;
    Serial.printf("Position du servo : %u degres\n", currentAngle);
  }

  static uint32_t lastApStatusAt = 0;
  if (now - lastApStatusAt >= 10000) {
    lastApStatusAt = now;
    Serial.printf("Point d'acces : %u client(s); WiFi externe : ",
                  WiFi.softAPgetStationNum());
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("connecte, IP %s\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.printf("statut %d\n", WiFi.status());
    }
  }

  delay(2);
}
