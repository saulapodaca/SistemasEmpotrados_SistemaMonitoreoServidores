#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <LiquidCrystal.h>
#include <DHT.h>
#include <NoDelay.h>


// Pines LCD 1602 (RS, E, D4, D5, D6, D7)
LiquidCrystal lcd(19, 23, 18, 17, 16, 13);

// Pines Sensores (3.3V)
const int PIN_DHT = 4;
const int PIN_LDR = 34; // Módulo 3 pines (DO: HIGH = Oscuro, LOW = Luz)
const int PIN_IR  = 35; // Sensor IR (HIGH = Cerrada / sin detección, LOW = Abierta / con detección)
DHT dht(PIN_DHT, DHT11);

// Pines Actuadores (5V / 3.3V)
const int PIN_BUZZER   = 25;
const int PIN_RELE_LUZ = 26; // Canal 1 -> LED Blanco
const int PIN_RELE_AC  = 27; // Canal 2 -> Ventilador 5V

// Máquina de estados
enum EstadoSistema {
  NORMAL,
  ENFRIAMIENTO,
  PUERTA_ABIERTA,
  ALARMA_CRITICA
};

EstadoSistema estadoActual = NORMAL;

// Parámetros que se pueden configurar desde desde la Web
float tempEnfriamiento = 25.0;      // A esta temperatura se enciende el ventilador
float tempCritica      = 26.0;      // A esta temperatura se dispara la alarma crítica
unsigned long tiempoMaxPuerta = 5000; // 5 segundos con puerta abierta -> Alarma Crítica
bool luzAutomatica     = true;      // Encendido automático con puerta abierta y oscuridad

// Variables de telemetría y control
float temperatura = 24.0;
bool estaOscuro   = false;
bool puertaAbierta = false;
bool luzEncendida = false;
bool acEncendido  = false;
bool buzzerActivo = false;

unsigned long inicioPuertaAbierta = 0;
bool estadoBuzzerIntermitente = false;

// Temporizadores no bloqueantes
noDelay timerSensores(2000); // Lee DHT11 y actualiza lógica cada 2s
noDelay timerLCD(1000);      // Refresca pantalla LCD cada 1s
noDelay timerBuzzer(350);    // Pulso intermitente de alarma cada 350ms

WebServer server(80);

// Actuadores
// Calibrado para relé activo en HIGH (HIGH = ON, LOW = OFF)
void setLuz(bool encender) {
  luzEncendida = encender;
  digitalWrite(PIN_RELE_LUZ, encender ? HIGH : LOW);
}

void setAC(bool encender) {
  acEncendido = encender;
  digitalWrite(PIN_RELE_AC, encender ? HIGH : LOW);
}

void setBuzzer(bool encender) {
  buzzerActivo = encender;
  if (!encender) {
    digitalWrite(PIN_BUZZER, LOW);
  }
}

String obtenerNombreEstado(EstadoSistema est) {
  switch (est) {
    case NORMAL:         return "NORMAL";
    case ENFRIAMIENTO:   return "ENFRIAMIENTO";
    case PUERTA_ABIERTA: return "PUERTA ABIERTA";
    case ALARMA_CRITICA: return "ALARMA CRITICA";
    default:             return "DESCONOCIDO";
  }
}

// Evaluación de máquina de estados
void actualizarMaquinaEstados() {
  // Leer sensores digitales en tiempo real
  estaOscuro    = (digitalRead(PIN_LDR) == HIGH);
  puertaAbierta = (digitalRead(PIN_IR) == LOW);

  // Encender solo con la puerta abierta y sin luz ambiental 
  setLuz(puertaAbierta && luzAutomatica && estaOscuro);

  // Control de temporizador de puerta abierta
  if (puertaAbierta) {
    if (inicioPuertaAbierta == 0) {
      inicioPuertaAbierta = millis();
    }
  } else {
    inicioPuertaAbierta = 0;
  }

  bool tiempoPuertaExcedido = (puertaAbierta && (millis() - inicioPuertaAbierta >= tiempoMaxPuerta));

  // Transiciones con jerarquía de prioridad (Alarma Crítica > Puerta > Enfriamiento > Normal)
  if (temperatura >= tempCritica || tiempoPuertaExcedido) {
    estadoActual = ALARMA_CRITICA;
    setAC(true);
    setBuzzer(true);
  } 
  else if (puertaAbierta) {
    estadoActual = PUERTA_ABIERTA;
    setAC(temperatura >= tempEnfriamiento);
    setBuzzer(false);
  } 
  else if (temperatura >= tempEnfriamiento) {
    estadoActual = ENFRIAMIENTO;
    setAC(true);
    setBuzzer(false);
  } 
  else {
    estadoActual = NORMAL;
    setAC(false);
    setBuzzer(false);
  }
}
//endpoints del servidor wweb cpon little fs
void configurarServidorWeb() {
  // Servir archivos estáticos desde LittleFS
  server.serveStatic("/", LittleFS, "/index.html");
  server.serveStatic("/style.css", LittleFS, "/style.css");
  server.serveStatic("/app.js", LittleFS, "/app.js");

  // API GET: Devuelve estado, sensores y parámetros en formato JSON
  server.on("/api/estado", HTTP_GET, []() {
    String json = "{";
    json += "\"estado\":\"" + obtenerNombreEstado(estadoActual) + "\",";
    json += "\"temperatura\":" + String(temperatura, 1) + ",";
    json += "\"oscuro\":" + String(estaOscuro ? "true" : "false") + ",";
    json += "\"puertaAbierta\":" + String(puertaAbierta ? "true" : "false") + ",";
    json += "\"luzOn\":" + String(luzEncendida ? "true" : "false") + ",";
    json += "\"acOn\":" + String(acEncendido ? "true" : "false") + ",";
    json += "\"buzzerOn\":" + String(buzzerActivo ? "true" : "false") + ",";
    json += "\"tempEnf\":" + String(tempEnfriamiento, 1) + ",";
    json += "\"tempCrit\":" + String(tempCritica, 1) + ",";
    json += "\"tiempoPuerta\":" + String(tiempoMaxPuerta / 1000) + ",";
    json += "\"luzAuto\":" + String(luzAutomatica ? "true" : "false");
    json += "}";
    server.send(200, "application/json", json);
  });

  // API POST: Actualiza umbrales desde el formulario web
  server.on("/api/config", HTTP_POST, []() {
    if (server.hasArg("tempEnf")) tempEnfriamiento = server.arg("tempEnf").toFloat();
    if (server.hasArg("tempCrit")) tempCritica = server.arg("tempCrit").toFloat();
    if (server.hasArg("tiempoPuerta")) tiempoMaxPuerta = server.arg("tiempoPuerta").toInt() * 1000UL;
    if (server.hasArg("luzAuto")) luzAutomatica = (server.arg("luzAuto") == "1");

    actualizarMaquinaEstados();
    server.send(200, "application/json", "{\"ok\":true}");
  });

  server.begin();
}
// Inicio del programa
void setup() {
  Serial.begin(115200);

  // Configurar pines de sensores y actuadores
  pinMode(PIN_LDR, INPUT);
  pinMode(PIN_IR, INPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_RELE_LUZ, OUTPUT);
  pinMode(PIN_RELE_AC, OUTPUT);

  // Iniciar con todos los actuadores apagados
  setLuz(false);
  setAC(false);
  setBuzzer(false);

  // Iniciar sensores y pantalla LCD 1602
  dht.begin();
  lcd.begin(16, 2);
  lcd.print("Iniciando FS...");

  // Montar sistema de archivos LittleFS
  if (!LittleFS.begin(true)) {
    Serial.println("Error montando LittleFS");
    lcd.setCursor(0, 1);
    lcd.print("Error LittleFS");
    delay(2000);
  }

  // Configurar el ESP32 como Punto de Acceso (AP) propio
  lcd.clear();
  lcd.print("Iniciando WiFi...");
  Serial.println("\nCreando Punto de Acceso (AP)...");

  WiFi.mode(WIFI_AP);
  WiFi.softAP("Servidor_ESP32", "12345678");

  IPAddress IP = WiFi.softAPIP();
  Serial.println(IP); // Siempre será 192.168.4.1

  // Mostrar credenciales e IP en la LCD durante 3 segundos
  lcd.clear();
  lcd.print("WiFi:Servidor_ESP32");
  lcd.setCursor(0, 1);
  lcd.print("192.168.4.1");
  delay(3000);

  // Arrancar el servidor web y los endpoints de la API
  configurarServidorWeb();
}

void loop() {
  // Atender peticiones HTTP de la interfaz web
  server.handleClient();

  // 1. Lectura periódica del DHT11 (cada 2s)
  if (timerSensores.update()) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      temperatura = t;
      humedad = h;
    }
  }

  // 2. Evaluar máquina de estados continuamente
  actualizarMaquinaEstados();

  // 3. Control intermitente del Buzzer en Alarma Crítica
  if (buzzerActivo) {
    if (timerBuzzer.update()) {
      estadoBuzzerIntermitente = !estadoBuzzerIntermitente;
      digitalWrite(PIN_BUZZER, estadoBuzzerIntermitente ? HIGH : LOW);
    }
  }

  // 4. Actualizar pantalla LCD 1602 cada 1s
  if (timerLCD.update()) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("T:"); lcd.print(temperatura, 1); lcd.print("C ");
    lcd.print(estaOscuro ? "OSC" : "LUZ");

    lcd.setCursor(0, 1);
    switch (estadoActual) {
      case NORMAL:         lcd.print("EST: NORMAL"); break;
      case ENFRIAMIENTO:   lcd.print("EST: ENFRIANDO"); break;
      case PUERTA_ABIERTA: lcd.print("ALERTA: PUERTA!"); break;
      case ALARMA_CRITICA: lcd.print("!! ALARMA CRIT !!"); break;
    }
  }
}