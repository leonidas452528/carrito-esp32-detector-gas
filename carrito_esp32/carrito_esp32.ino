// ═══════════════════════════════════════════
// CARRITO DETECTOR DE GAS — ESP32 + TELEGRAM
// Version final — baliza en lugar, /parar, /continuar, /estado
// ═══════════════════════════════════════════

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>

// ── WiFi y Telegram: copia secrets.example.h como secrets.h y llénalo ──
#include "secrets.h"
const char* ssid     = WIFI_SSID;
const char* password = WIFI_PASSWORD;

WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

// ── PINES MOTORES ──
#define ENA 14
#define IN1 27
#define IN2 26
#define ENB 32
#define IN3 25
#define IN4 33

// ── PINES SENSORES ──
#define TRIG       5
#define ECHO       18
#define SENSOR_GAS 34
#define BUZZER     13

// ── CONFIGURACIÓN ──
#define UMBRAL_GAS     2000
#define CONFIRMAR_GAS  3
#define DIST_OBSTACULO 15
#define T_AVANZAR      400
#define T_GIRAR        500
#define T_ESCANEAR     250
#define BOT_INTERVAL   1000

// ── VARIABLES ──
bool gasDetectado = false;
bool esperandoCmd = false;
bool sistemaParo  = false;
int  contadorGas  = 0;
unsigned long ultimoBot    = 0;
unsigned long ultimoPitido = 0;

// ════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(ENA, OUTPUT); pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(ENB, OUTPUT); pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, HIGH); // apagado
  pinMode(BUZZER, INPUT);     // alta impedancia — sin fuga
  detener();

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Conectando WiFi...");
  int intentos = 0;
  while (WiFi.status() != WL_CONNECTED && intentos < 30) {
    delay(500);
    Serial.print(".");
    intentos++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(" Conectado!");
    Serial.println(WiFi.localIP());
    secured_client.setInsecure();
    enviarTelegram("Carrito iniciado y explorando.\nComandos:\n/continuar - reanudar tras gas\n/parar - detener todo\n/estado - consultar estado");
  } else {
    Serial.println(" Sin WiFi");
  }

  Serial.println("Calentando sensor 3 segundos...");
  delay(3000);
  Serial.println("Listo!");
}

// ════════════════════════════════════════════
void loop() {
  // Revisar comandos Telegram siempre
  if (millis() - ultimoBot > BOT_INTERVAL) {
    revisarComandos();
    ultimoBot = millis();
  }

  // Sistema parado — no hace nada más
  if (sistemaParo) return;

  // Esperando /continuar — pitido cada 3 seg
  if (esperandoCmd) {
    if (millis() - ultimoPitido > 3000) {
      pitido(1);
      ultimoPitido = millis();
    }
    return;
  }

  explorar();
}

// ── REVISAR COMANDOS TELEGRAM ─────────────────
void revisarComandos() {
  if (WiFi.status() != WL_CONNECTED) return;
  int n = bot.getUpdates(bot.last_message_received + 1);
  for (int i = 0; i < n; i++) {
    String texto = bot.messages[i].text;
    String chat  = bot.messages[i].chat_id;
    Serial.print("Cmd: "); Serial.println(texto);

    if (texto == "/continuar") {
      if (sistemaParo) {
        bot.sendMessage(chat, "El sistema esta parado. Reinicia el carrito para continuar.", "");
      } else if (esperandoCmd) {
        esperandoCmd = false;
        gasDetectado = false;
        contadorGas  = 0;
        pinMode(BUZZER, INPUT); // apagar buzzer
        bot.sendMessage(chat, "Carrito reanudando exploracion...", "");
        Serial.println("Reanudando...");
      } else {
        bot.sendMessage(chat, "El carrito ya esta explorando.", "");
      }
    }
    else if (texto == "/parar") {
      sistemaParo  = true;
      esperandoCmd = false;
      detener();
      pinMode(BUZZER, INPUT); // apagar buzzer
      bot.sendMessage(chat, "Carrito DETENIDO. Reinicia para volver a explorar.", "");
      Serial.println("Sistema parado por comando /parar");
    }
    else if (texto == "/estado") {
      if (sistemaParo)
        bot.sendMessage(chat, "Estado: PARADO por comando. Reinicia el carrito.", "");
      else if (esperandoCmd)
        bot.sendMessage(chat, "Estado: DETENIDO en zona con gas. Escribe /continuar para reanudar.", "");
      else
        bot.sendMessage(chat, "Estado: EXPLORANDO activamente.", "");
    }
    else if (texto == "/start") {
      bot.sendMessage(chat, "Comandos:\n/continuar - reanudar tras gas\n/parar - detener todo\n/estado - consultar estado", "");
    }
  }
}

// ── EXPLORACIÓN ──────────────────────────────
void explorar() {
  int valorGas = analogRead(SENSOR_GAS);
  Serial.print("Gas: "); Serial.print(valorGas);

  if (valorGas > UMBRAL_GAS) {
    contadorGas++;
    Serial.print("  [Confirmando: "); Serial.print(contadorGas);
    Serial.print("/"); Serial.println(CONFIRMAR_GAS);
    if (contadorGas < CONFIRMAR_GAS) return;
  } else {
    contadorGas = 0;
    Serial.println();
  }

  if (contadorGas >= CONFIRMAR_GAS) {
    Serial.println("*** GAS CONFIRMADO ***");
    gasDetectado = true;
    esperandoCmd = true;
    detener();
    pitido(3);
    enviarTelegram("ALERTA: Gas detectado!\nCarrito detenido en el lugar.\n/continuar para reanudar\n/parar para detener todo");
    return;
  }

  long distFrente = leerDistancia();
  Serial.print("  Frente: "); Serial.print(distFrente); Serial.println(" cm");

  if (distFrente == 0 || distFrente > DIST_OBSTACULO) {
    avanzar(T_AVANZAR);
    return;
  }

  Serial.println("Obstaculo! Escaneando...");
  detener(); delay(200);

  girarIzquierda(T_ESCANEAR); detener(); delay(300);
  long distIzq = leerDistancia();
  Serial.print("Izq: "); Serial.println(distIzq);

  girarDerecha(T_ESCANEAR); detener(); delay(300);
  girarDerecha(T_ESCANEAR); detener(); delay(300);
  long distDer = leerDistancia();
  Serial.print("Der: "); Serial.println(distDer);

  girarIzquierda(T_ESCANEAR); detener(); delay(200);

  if (distIzq == 0 && distDer == 0) {
    girarDerecha(T_GIRAR);
  } else if (distIzq == 0 || distIzq > distDer) {
    girarIzquierda(T_GIRAR);
  } else {
    girarDerecha(T_GIRAR);
  }
  detener(); delay(100);
}

// ── BUZZER (positivo al 5V, negativo al GPIO) ─
// LOW = suena, INPUT = alta impedancia (sin fuga)
void pitido(int veces) {
  pinMode(BUZZER, OUTPUT);
  for (int i = 0; i < veces; i++) {
    digitalWrite(BUZZER, LOW);  delay(300);
    digitalWrite(BUZZER, HIGH); delay(300);
  }
  digitalWrite(BUZZER, HIGH);
  pinMode(BUZZER, INPUT); // alta impedancia al terminar
}

// ── MOVIMIENTOS ──────────────────────────────
void avanzar(int ms) {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  digitalWrite(ENA, HIGH); digitalWrite(ENB, HIGH);
  delay(ms);
}
void girarDerecha(int ms) {
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, HIGH);
  digitalWrite(ENA, HIGH); digitalWrite(ENB, HIGH);
  delay(ms);
}
void girarIzquierda(int ms) {
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH);
  digitalWrite(IN3, HIGH); digitalWrite(IN4, LOW);
  digitalWrite(ENA, HIGH); digitalWrite(ENB, HIGH);
  delay(ms);
}
void detener() {
  digitalWrite(ENA, LOW);  digitalWrite(ENB, LOW);
  digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);  digitalWrite(IN4, LOW);
}

// ── SENSOR DISTANCIA ──────────────────────────
long leerDistancia() {
  digitalWrite(TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long t = pulseIn(ECHO, HIGH, 25000);
  return t * 0.034 / 2;
}

// ── ENVIAR MENSAJE A TELEGRAM ─────────────────
void enviarTelegram(String mensaje) {
  if (WiFi.status() != WL_CONNECTED) return;
  bool ok = bot.sendMessage(CHAT_ID, mensaje, "");
  if (ok) Serial.println("Telegram: enviado!");
  else   Serial.println("Telegram: fallo");
}