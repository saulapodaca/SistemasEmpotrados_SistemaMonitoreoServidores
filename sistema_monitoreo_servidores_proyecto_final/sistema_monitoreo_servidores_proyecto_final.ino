#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <LiquidCrystal.h>
#include <DHT.h>
#include <NoDelay.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>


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
float temperatura = NAN;
float humedad = NAN;
char fechaHoraSensado[21] = "";
bool relojSincronizado = false;
bool estaOscuro   = false;
bool puertaAbierta = false;
bool luzEncendida = false;
bool acEncendido  = false;
bool buzzerActivo = false;

bool tiempoPuertaExcedido = false;
bool estadoBuzzerIntermitente = false;

// Temporizadores no bloqueantes
noDelay timerSensores(2000); // Muestrea los tres sensores cada 2 s
noDelay timerPuerta(5000); // Aciva la alarma a los 5 s de puerta abierta
noDelay timerInicioLCD(3000);
bool mostrandoInicio = true;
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
  setLuz(puertaAbierta && luzAutomatica && estaOscuro);

  if (puertaAbierta && !tiempoPuertaExcedido) {
    tiempoPuertaExcedido = timerPuerta.update();
  }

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
// Mantener la última muestra y publicar una línea JSON por USB serial.
String jsonSensores();

void leerSensores() {
  const time_t instante = time(nullptr);
  fechaHoraSensado[0] = '\0';
  if (relojSincronizado) {
    struct tm utc;
    if (gmtime_r(&instante, &utc)) {
      strftime(fechaHoraSensado, sizeof(fechaHoraSensado), "%Y-%m-%dT%H:%M:%SZ", &utc);
    }
  }

  estaOscuro = digitalRead(PIN_LDR) == HIGH;
  const bool nuevaPuertaAbierta = digitalRead(PIN_IR) == LOW;
  if (nuevaPuertaAbierta != puertaAbierta) {
    tiempoPuertaExcedido = false;
    if (nuevaPuertaAbierta) {
      timerPuerta.start();
    } else {
      timerPuerta.stop();
    }
    puertaAbierta = nuevaPuertaAbierta;
  }

  temperatura = dht.readTemperature();
  humedad = dht.readHumidity();
  actualizarMaquinaEstados();
  Serial.println(jsonSensores());
}

String jsonSensores() {
  String json = "{";
  json += "\"fechaHora\":";
  json += fechaHoraSensado[0] ? String("\"") + fechaHoraSensado + "\"" : String("null");
  json += ",\"temperatura\":" + (isnan(temperatura) ? String("null") : String(temperatura, 1));
  json += ",\"humedad\":" + (isnan(humedad) ? String("null") : String(humedad, 1));
  json += ",\"oscuro\":" + String(estaOscuro ? "true" : "false");
  json += ",\"puertaAbierta\":" + String(puertaAbierta ? "true" : "false");
  json += ",\"estado\":\"" + obtenerNombreEstado(estadoActual) + "\"";
  json += ",\"acOn\":" + String(acEncendido ? "true" : "false");
  json += ",\"luzOn\":" + String(luzEncendida ? "true" : "false");
  json += ",\"buzzerOn\":" + String(buzzerActivo ? "true" : "false");
  json += "}";
  return json;
}

// Servidor web y sincronización del reloj desde el navegador
void configurarServidorWeb() {
  // Servir archivos estáticos desde LittleFS
  server.serveStatic("/", LittleFS, "/index.html");
  server.serveStatic("/style.css", LittleFS, "/style.css");
  server.serveStatic("/app.js", LittleFS, "/app.js");

  // API GET: Devuelve estado, sensores y parámetros en formato JSON
  server.on("/api/estado", HTTP_GET, []() {
    String json = jsonSensores();
    json.remove(json.length() - 1);
    json += ",\"tempEnf\":" + String(tempEnfriamiento, 1) + ",";
    json += "\"tempCrit\":" + String(tempCritica, 1) + ",";
    json += "\"tiempoPuerta\":" + String(tiempoMaxPuerta / 1000) + ",";
    json += "\"luzAuto\":" + String(luzAutomatica ? "true" : "false");
    json += "}";
    server.send(200, "application/json", json);
  });

  server.serveStatic("/reloj", LittleFS, "/reloj.html");

  server.on("/api/reloj", HTTP_POST, []() {
    const String epoch = server.arg("epoch");
    const long long segundos = atoll(epoch.c_str());
    if (epoch.length() != 10 || strspn(epoch.c_str(), "0123456789") != 10 ||
        segundos < 1704067200LL || segundos > 2147483647LL) {
      server.send(400, "text/plain", "Fecha fuera de rango");
      return;
    }

    const struct timeval hora = {static_cast<time_t>(segundos), 0};
    if (settimeofday(&hora, nullptr) != 0) {
      server.send(500, "text/plain", "Error al ajustar el reloj");
      return;
    }
    relojSincronizado = true;
    server.send(200, "text/plain", "OK");
  });

  // API POST: Actualiza umbrales desde el formulario web
  server.on("/api/config", HTTP_POST, []() {
    float nuevoTempEnfriamiento = tempEnfriamiento;
    float nuevoTempCritica = tempCritica;
    if (server.hasArg("tempEnf")) {
      const String valor = server.arg("tempEnf");
      char *fin = nullptr;
      nuevoTempEnfriamiento = strtof(valor.c_str(), &fin);
      if (fin == valor.c_str() || *fin != '\0' || !isfinite(nuevoTempEnfriamiento)) {
        server.send(400, "application/json", "{\"ok\":false,\"error\":\"Umbral de enfriamiento inválido\"}");
        return;
      }
    }
    if (server.hasArg("tempCrit")) {
      const String valor = server.arg("tempCrit");
      char *fin = nullptr;
      nuevoTempCritica = strtof(valor.c_str(), &fin);
      if (fin == valor.c_str() || *fin != '\0' || !isfinite(nuevoTempCritica)) {
        server.send(400, "application/json", "{\"ok\":false,\"error\":\"Umbral crítico inválido\"}");
        return;
      }
    }
    long nuevoTiempoPuerta = tiempoMaxPuerta / 1000UL;
    if (server.hasArg("tiempoPuerta")) {
      const String valor = server.arg("tiempoPuerta");
      char *fin = nullptr;
      nuevoTiempoPuerta = strtol(valor.c_str(), &fin, 10);
      if (fin == valor.c_str() || *fin != '\0') {
        server.send(400, "application/json", "{\"ok\":false,\"error\":\"Tiempo de puerta inválido\"}");
        return;
      }
    }
    if (nuevoTempEnfriamiento < 0 || nuevoTempEnfriamiento > 50 ||
        nuevoTempCritica <= nuevoTempEnfriamiento || nuevoTempCritica > 50 ||
        nuevoTiempoPuerta < 2 || nuevoTiempoPuerta > 120) {
      server.send(400, "application/json", "{\"ok\":false,\"error\":\"Rangos: 0-50 °C, umbral crítico mayor y puerta 2-120 s\"}");
      return;
    }
    String nuevoLuzAuto = luzAutomatica ? "1" : "0";
    if (server.hasArg("luzAuto")) {
      nuevoLuzAuto = server.arg("luzAuto");
      if (nuevoLuzAuto != "0" && nuevoLuzAuto != "1") {
        server.send(400, "application/json", "{\"ok\":false,\"error\":\"Opción de luz automática inválida\"}");
        return;
      }
    }

    tempEnfriamiento = nuevoTempEnfriamiento;
    tempCritica = nuevoTempCritica;
    luzAutomatica = nuevoLuzAuto == "1";
    const unsigned long nuevoTiempoMs = static_cast<unsigned long>(nuevoTiempoPuerta) * 1000UL;
    if (nuevoTiempoMs != tiempoMaxPuerta) {
      tiempoMaxPuerta = nuevoTiempoMs;
      timerPuerta.setdelay(tiempoMaxPuerta);
      tiempoPuertaExcedido = false;
      if (puertaAbierta) timerPuerta.start();
    }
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
  timerInicioLCD.start();
  timerPuerta.setdelay(tiempoMaxPuerta);
  timerPuerta.stop();
  timerSensores.start();

  // Arrancar el servidor web y los endpoints de la API
  configurarServidorWeb();
}

void loop() {
  // Atender peticiones HTTP de la interfaz web
  server.handleClient();

  if (timerSensores.update()) {
    leerSensores();
  }

  actualizarMaquinaEstados();

  // 3. Control intermitente del Buzzer en Alarma Crítica
  if (buzzerActivo) {
    if (timerBuzzer.update()) {
      estadoBuzzerIntermitente = !estadoBuzzerIntermitente;
      digitalWrite(PIN_BUZZER, estadoBuzzerIntermitente ? HIGH : LOW);
    }
  }

  // 4. Actualizar pantalla LCD 1602 cada 1s
  if (mostrandoInicio && timerInicioLCD.update()) {
    mostrandoInicio = false;
  }
  if (!mostrandoInicio && timerLCD.update()) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("T:");
    if (isnan(temperatura)) {
      lcd.print("-- ");
    } else {
      lcd.print(temperatura, 1);
      lcd.print("C ");
    }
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
