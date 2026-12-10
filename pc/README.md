# Puesta en marcha en Windows (desde IDEs)

## 1. ESP32 — Arduino IDE

1. En Arduino IDE, añade `https://espressif.github.io/arduino-esp32/package_esp32_index.json` en Preferencias > URLs adicionales del Gestor de tarjetas.
2. En Gestor de tarjetas instala `esp32 by Espressif Systems`. Elige `ESP32 Dev Module` (o el modelo exacto de tu placa) en Herramientas > Placa.
3. En Gestor de bibliotecas instala `NoDelay`, `DHT sensor library by Adafruit`, `Adafruit Unified Sensor` y `LiquidCrystal`.
4. Abre `sistema_monitoreo_servidores_proyecto_final/sistema_monitoreo_servidores_proyecto_final.ino`. Conecta el ESP32 por USB, selecciona el puerto COM en Herramientas > Puerto, pulsa Verificar y después Subir.
5. Graba la página web por separado: desde PowerShell en la raíz ejecuta ` .\\pc\\arduino\\cargar_littlefs.ps1 -Port COM4`, sustituyendo COM4 por el puerto detectado. El botón Subir del IDE programa el firmware; este script programa LittleFS con `data/`.

## 2. Base de datos — MySQL Workbench

1. Inicia el servicio MySQL y abre una conexión local (host `127.0.0.1`, puerto `3306`, usuario `root`).
2. En Workbench abre `sql/crear_base_datos.sql` y ejecútalo con el botón del rayo. Esto crea `monitoreo_servidores.lectura`.
3. Comprueba que aparece la tabla `lectura` con sus columnas antes de iniciar los programas de PC.

## 3. Recolector — PyCharm o VS Code

1. Abre la carpeta del repositorio y configura como intérprete `pc/python/.venv/Scripts/python.exe`. Si no existe el entorno, crea uno en esa ruta e instala `python/requirements.txt`.
2. Verifica en el Administrador de dispositivos el COM asignado. Cierra el Monitor Serie de Arduino IDE; un puerto serie solo puede ser usado por un programa a la vez.
3. Ejecuta `python/recolector_datos.py` con el argumento `--puerto COM4` (reemplaza COM4). La terminal integrada te pedirá la contraseña de MySQL si no defines `MYSQL_PASSWORD`.
4. Deja el recolector en ejecución. Inserta cada línea JSON válida en MySQL; si MySQL falla temporalmente, conserva la lectura actual y reintenta.

## 4. GUI Java — NetBeans

1. En NetBeans usa File > Open Project y abre la carpeta `pc/java` (reconoce `pom.xml` como proyecto Maven).
2. Espera a que Maven descargue/resuelva Connector/J. La clase principal es `mx.itson.monitoreo.Main`; ejecuta el proyecto desde el IDE.
3. Si NetBeans solicita la clase principal, selecciona esa clase. La GUI abre un diálogo de contraseña MySQL (se puede dejar vacío solo si la cuenta realmente no tiene contraseña). Consulta períodos, tabla, gráficas y estadísticas.

## 5. Arranque completo

1. Carga sketch y LittleFS con el mismo COM.
2. Conecta la PC al WiFi `Servidor_ESP32` y abre `http://192.168.4.1` para revisar y sincronizar el reloj.
3. Mantén el ESP32 por USB, inicia el recolector desde PyCharm/VS Code y después la GUI desde NetBeans. Puedes conservar el WiFi del ESP32 activo mientras la USB se usa para datos.

Los scripts `pc/arduino/compilar_o_cargar.ps1`, `pc/configurar_base_datos.ps1`, `pc/python/iniciar_recolector.ps1` y `pc/java/iniciar_gui.ps1` siguen disponibles como alternativas a operar cada proyecto desde su IDE.

El equipo ya tiene MySQL Server 9.6, JDK 25, Maven, Python 3.14 y Arduino CLI. El entorno Python del repositorio tiene instalados `pyserial` y `mysql-connector-python`. Arduino CLI tiene instalado el núcleo ESP32 y las bibliotecas NoDelay, DHT, Adafruit Unified Sensor y LiquidCrystal.

La primera configuración de MySQL requiere que el usuario conozca la contraseña `root`; los programas la piden al iniciar. El firmware envía las marcas de tiempo en UTC; Python guarda UTC en `DATETIME` y Java convierte el rango seleccionado y la presentación a la zona local. Si se cambia un umbral desde la web, el cambio es temporal y vuelve a los valores predeterminados al reiniciar el ESP32.
