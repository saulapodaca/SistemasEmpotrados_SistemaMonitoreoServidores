# ESP32 con Arduino IDE o Arduino CLI

El sketch está en `sistema_monitoreo_servidores_proyecto_final/` y su archivo `.ino` tiene el mismo nombre de la carpeta, por lo que se puede abrir directamente desde Arduino IDE.

## Arduino IDE

1. En Preferences/Preferencias, añade la URL estable del gestor ESP32: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
2. En Boards Manager/Gestor de tarjetas, instala **esp32 by Espressif Systems** y selecciona **ESP32 Dev Module** (o el modelo exacto impreso en la placa).
3. En Library Manager/Gestor de bibliotecas, instala **NoDelay**, **DHT sensor library by Adafruit**, **Adafruit Unified Sensor** y **LiquidCrystal**.
4. Abre `sistema_monitoreo_servidores_proyecto_final/sistema_monitoreo_servidores_proyecto_final.ino`, elige Tools > Board y Tools > Port, pulsa Verify y luego Upload.
5. Para grabar las páginas `data/` en LittleFS, ejecuta `pc/arduino/cargar_littlefs.ps1 -Port COM4` desde PowerShell (sustituye COM4 por el puerto real). Esta tarea se hace aparte del botón Upload del sketch.

La página del ESP32 necesita los archivos de `data/` cargados en LittleFS. Los scripts PowerShell compilan/cargan el sketch usando Arduino CLI y generan la imagen LittleFS.

## Arduino CLI (opcional)

Instala el núcleo `esp32:esp32` y las mismas bibliotecas antes de usar los scripts:

```powershell
arduino-cli core install esp32:esp32
arduino-cli lib install NoDelay "DHT sensor library" "Adafruit Unified Sensor" LiquidCrystal
```

Desde la raíz del repositorio:

```powershell
.\pc\arduino\compilar_o_cargar.ps1
.\pc\arduino\compilar_o_cargar.ps1 -Upload -Port COM4
.\pc\arduino\cargar_littlefs.ps1 -Port COM4
```

Sustituye `COM4` por el puerto que aparezca al conectar la placa. El script de compilación conserva el sketch original; el cargador LittleFS genera una imagen temporal con los archivos `data/` y la graba en la partición SPIFFS/LittleFS del esquema predeterminado de 4 MB.
