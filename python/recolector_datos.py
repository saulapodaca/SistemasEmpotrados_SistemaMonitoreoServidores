"""
Recolector de Datos - Proyecto Final Sistemas Empotrados
Sistema de Monitoreo de Cuarto de Servidores

Subsistema de la PC que se ejecuta por separado de la aplicación de usuario (Java).
Recibe por el puerto serial las lecturas de sensores que envía el ESP32 y almacena
cada lectura en la base de datos local MySQL (tabla `lectura`).

Formato de cada lectura que envía el ESP32 (una línea JSON cada 2 s):
    {"fechaHora":"2026-12-10T18:30:00Z","temperatura":24.5,"oscuro":false,"puertaAbierta":false}

    - fechaHora:     hora UTC del ESP32, o null si su reloj aún no se sincroniza
                     desde la página /reloj. En ese caso se usa la hora de la PC.
    - temperatura:   °C del DHT11, o null si la lectura falló.
    - oscuro:        LDR, true = oscuro.
    - puertaAbierta: sensor IR, true = puerta abierta.

Las demás líneas que imprime el ESP32 (mensajes de arranque, IP, etc.) se ignoran.

Uso:
    python recolector_datos.py --puerto COM5
    python recolector_datos.py --listar-puertos

La contraseña de MySQL se toma de la variable de entorno MYSQL_PASSWORD; si no
existe, el programa la pide al iniciar.
"""

import argparse
import getpass
import json
import os
import sys
import time
from datetime import datetime, timezone

import mysql.connector
import serial
from serial.tools import list_ports

# Valores por omisión (se pueden cambiar con argumentos de línea de comandos)
BAUDIOS = 115200                 # Debe coincidir con Serial.begin() del ESP32
SEGUNDOS_REINTENTO = 3           # Espera antes de reintentar abrir el puerto
BD_HOST = "localhost"
BD_PUERTO = 3306
BD_USUARIO = "root"
BD_NOMBRE = "monitoreo_servidores"

SQL_INSERTAR = (
    "INSERT INTO lectura "
    "(fecha_hora, hora_de_esp32, fecha_recepcion, temperatura, oscuro, puerta_abierta) "
    "VALUES (%s, %s, %s, %s, %s, %s)"
)


def interpretar_linea(linea, fecha_recepcion):
    """
    Convierte una línea recibida por el puerto serial en una lectura.

    Parámetros:
        linea:           texto recibido, sin el salto de línea.
        fecha_recepcion: datetime local en que la PC recibió la línea.

    Regresa:
        Un diccionario con los campos de la tabla `lectura`, o None si la línea
        no es una lectura válida (por ejemplo, un mensaje de arranque del ESP32).
    """
    if not linea.startswith("{"):
        return None
    try:
        datos = json.loads(linea)
    except json.JSONDecodeError:
        return None
    if not isinstance(datos, dict):
        return None

    oscuro = datos.get("oscuro")
    puerta_abierta = datos.get("puertaAbierta")
    if not isinstance(oscuro, bool) or not isinstance(puerta_abierta, bool):
        return None

    temperatura = datos.get("temperatura")
    if isinstance(temperatura, bool) or not isinstance(temperatura, (int, float, type(None))):
        return None

    # La hora del ESP32 llega en UTC; se guarda en hora local, igual que fecha_recepcion.
    fecha_hora = fecha_recepcion
    hora_de_esp32 = False
    texto_fecha = datos.get("fechaHora")
    if isinstance(texto_fecha, str):
        try:
            utc = datetime.strptime(texto_fecha, "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=timezone.utc)
            fecha_hora = utc.astimezone().replace(tzinfo=None)
            hora_de_esp32 = True
        except ValueError:
            pass  # Fecha mal formada: se conserva la hora de la PC

    return {
        "fecha_hora": fecha_hora,
        "hora_de_esp32": hora_de_esp32,
        "fecha_recepcion": fecha_recepcion,
        "temperatura": None if temperatura is None else round(float(temperatura), 1),
        "oscuro": oscuro,
        "puerta_abierta": puerta_abierta,
    }


def conectar_bd(args, contrasena):
    """Abre la conexión con la base de datos MySQL local."""
    return mysql.connector.connect(
        host=args.host,
        port=args.puerto_bd,
        user=args.usuario,
        password=contrasena,
        database=args.bd,
        autocommit=True,
    )


def guardar_lectura(conexion, lectura):
    """
    Inserta una lectura en la tabla `lectura`.
    Si la conexión con MySQL se perdió, intenta reconectarse antes de insertar.
    """
    conexion.ping(reconnect=True, attempts=3, delay=2)
    cursor = conexion.cursor()
    try:
        cursor.execute(SQL_INSERTAR, (
            lectura["fecha_hora"],
            lectura["hora_de_esp32"],
            lectura["fecha_recepcion"],
            lectura["temperatura"],
            lectura["oscuro"],
            lectura["puerta_abierta"],
        ))
    finally:
        cursor.close()


def abrir_puerto(args):
    """
    Abre el puerto serial del ESP32. Si no está disponible (ESP32 desconectado),
    reintenta cada SEGUNDOS_REINTENTO segundos hasta lograrlo.
    """
    while True:
        try:
            puerto = serial.Serial(args.puerto, args.baudios, timeout=1)
            print(f"Puerto {args.puerto} abierto a {args.baudios} baudios.")
            return puerto
        except serial.SerialException as error:
            print(f"No se pudo abrir {args.puerto}: {error}. "
                  f"Reintentando en {SEGUNDOS_REINTENTO} s...")
            time.sleep(SEGUNDOS_REINTENTO)


def mostrar_lectura(lectura):
    """Imprime en consola un resumen de la lectura almacenada."""
    temp = "--" if lectura["temperatura"] is None else f"{lectura['temperatura']:.1f} °C"
    origen = "ESP32" if lectura["hora_de_esp32"] else "PC"
    print(f"[{lectura['fecha_hora']:%Y-%m-%d %H:%M:%S} ({origen})] "
          f"Temp: {temp} | "
          f"{'Oscuro' if lectura['oscuro'] else 'Luz'} | "
          f"Puerta {'ABIERTA' if lectura['puerta_abierta'] else 'cerrada'}")


def recolectar(args, conexion):
    """
    Ciclo principal: lee líneas del puerto serial y guarda cada lectura válida.
    Si el puerto se desconecta, lo vuelve a abrir y continúa.
    """
    puerto = abrir_puerto(args)
    guardadas = 0
    try:
        while True:
            try:
                crudo = puerto.readline()
            except serial.SerialException as error:
                print(f"Se perdió la conexión serial: {error}")
                puerto.close()
                time.sleep(SEGUNDOS_REINTENTO)
                puerto = abrir_puerto(args)
                continue

            if not crudo:
                continue  # Tiempo de espera agotado sin datos

            linea = crudo.decode("utf-8", errors="replace").strip()
            lectura = interpretar_linea(linea, datetime.now().replace(microsecond=0))
            if lectura is None:
                if linea:
                    print(f"(ignorado) {linea}")
                continue

            try:
                guardar_lectura(conexion, lectura)
            except mysql.connector.Error as error:
                print(f"Error al guardar en MySQL, lectura descartada: {error}")
                continue

            guardadas += 1
            mostrar_lectura(lectura)
    finally:
        puerto.close()
        print(f"Puerto cerrado. Lecturas guardadas en esta sesión: {guardadas}")


def leer_argumentos():
    """Define y lee los argumentos de línea de comandos."""
    parser = argparse.ArgumentParser(
        description="Recolector de datos del ESP32 hacia MySQL (Sistema de Monitoreo de Servidores)")
    parser.add_argument("--puerto", help="Puerto serial del ESP32, por ejemplo COM5 o /dev/ttyUSB0")
    parser.add_argument("--baudios", type=int, default=BAUDIOS, help=f"Velocidad serial (por omisión {BAUDIOS})")
    parser.add_argument("--host", default=BD_HOST, help=f"Servidor MySQL (por omisión {BD_HOST})")
    parser.add_argument("--puerto-bd", type=int, default=BD_PUERTO, help=f"Puerto MySQL (por omisión {BD_PUERTO})")
    parser.add_argument("--usuario", default=BD_USUARIO, help=f"Usuario MySQL (por omisión {BD_USUARIO})")
    parser.add_argument("--bd", default=BD_NOMBRE, help=f"Base de datos (por omisión {BD_NOMBRE})")
    parser.add_argument("--listar-puertos", action="store_true", help="Muestra los puertos seriales disponibles y termina")
    return parser.parse_args()


def main():
    args = leer_argumentos()

    if args.listar_puertos:
        puertos = list_ports.comports()
        if not puertos:
            print("No se encontraron puertos seriales.")
        for p in puertos:
            print(f"{p.device}\t{p.description}")
        return 0

    if not args.puerto:
        print("Indique el puerto del ESP32 con --puerto (use --listar-puertos para verlos).")
        return 1

    contrasena = os.environ.get("MYSQL_PASSWORD")
    if contrasena is None:
        contrasena = getpass.getpass(f"Contraseña de MySQL para '{args.usuario}': ")

    try:
        conexion = conectar_bd(args, contrasena)
    except mysql.connector.Error as error:
        print(f"No se pudo conectar a MySQL: {error}")
        return 1
    print(f"Conectado a MySQL ({args.host}/{args.bd}). Presione Ctrl+C para terminar.")

    try:
        recolectar(args, conexion)
    except KeyboardInterrupt:
        print("\nRecolector detenido por el usuario.")
    finally:
        conexion.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
