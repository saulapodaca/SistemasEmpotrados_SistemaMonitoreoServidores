"""Receives ESP32 JSON telemetry over serial and stores it in local MySQL."""

import argparse
import getpass
import json
import math
import os
import sys
import time
from datetime import datetime, timezone

import mysql.connector
import serial
from serial.tools import list_ports

BAUDIOS = 115200
SEGUNDOS_REINTENTO = 3
BD_HOST = "127.0.0.1"
BD_PUERTO = 3306
BD_USUARIO = "root"
BD_NOMBRE = "monitoreo_servidores"
ESTADOS_VALIDOS = {"NORMAL", "ENFRIAMIENTO", "PUERTA ABIERTA", "ALARMA CRITICA"}

SQL_INSERTAR = """
INSERT INTO lectura
    (fecha_hora, hora_de_esp32, fecha_recepcion, temperatura, humedad,
     oscuro, puerta_abierta, estado, ac_on, luz_on, buzzer_on)
VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s)
"""


def interpretar_linea(linea: str, fecha_recepcion: datetime):
    """Return a normalized DB row from a JSON telemetry line, or None."""
    try:
        datos = json.loads(linea)
    except json.JSONDecodeError:
        return None
    if not isinstance(datos, dict):
        return None

    oscuro = datos.get("oscuro")
    puerta_abierta = datos.get("puertaAbierta")
    estado = datos.get("estado")
    actuadores = (datos.get("acOn"), datos.get("luzOn"), datos.get("buzzerOn"))
    if not isinstance(oscuro, bool) or not isinstance(puerta_abierta, bool):
        return None
    if estado not in ESTADOS_VALIDOS or not all(isinstance(v, bool) for v in actuadores):
        return None

    sensores = (datos.get("temperatura"), datos.get("humedad"))
    for valor in sensores:
        if isinstance(valor, bool) or not isinstance(valor, (int, float, type(None))):
            return None
        if isinstance(valor, (int, float)) and not math.isfinite(float(valor)):
            return None

    fecha_hora = fecha_recepcion
    hora_de_esp32 = False
    texto_fecha = datos.get("fechaHora")
    if isinstance(texto_fecha, str):
        try:
            instante = datetime.fromisoformat(texto_fecha.replace("Z", "+00:00"))
            if instante.tzinfo is None:
                instante = instante.replace(tzinfo=timezone.utc)
            fecha_hora = instante.astimezone(timezone.utc).replace(tzinfo=None)
            hora_de_esp32 = True
        except ValueError:
            pass  # Keep the PC reception time when the device timestamp is invalid.

    return (
        fecha_hora,
        hora_de_esp32,
        fecha_recepcion,
        None if sensores[0] is None else round(float(sensores[0]), 1),
        None if sensores[1] is None else round(float(sensores[1]), 1),
        oscuro,
        puerta_abierta,
        estado,
        actuadores[0],
        actuadores[1],
        actuadores[2],
    )


def conectar_bd(args, contrasena):
    return mysql.connector.connect(
        host=args.host,
        port=args.puerto_bd,
        user=args.usuario,
        password=contrasena,
        database=args.bd,
        autocommit=True,
    )


def guardar_lectura(conexion, lectura):
    conexion.ping(reconnect=True, attempts=3, delay=2)
    cursor = conexion.cursor()
    try:
        cursor.execute(SQL_INSERTAR, lectura)
    finally:
        cursor.close()


def abrir_puerto(args):
    """Open or reopen the serial port without toggling ESP32 reset pins."""
    while True:
        try:
            puerto = serial.Serial(port=None, baudrate=args.baudios, timeout=1)
            puerto.port = args.puerto
            puerto.dtr = False
            puerto.rts = False
            puerto.open()
            print(f"Puerto {args.puerto} abierto a {args.baudios} baudios.")
            return puerto
        except serial.SerialException as error:
            print(f"No se pudo abrir {args.puerto}: {error}. Reintentando en {SEGUNDOS_REINTENTO} s...")
            time.sleep(SEGUNDOS_REINTENTO)


def mostrar_lectura(lectura):
    fecha, hora_esp32, _, temp, humedad, oscuro, puerta, estado, ac, luz, buzzer = lectura
    hora = "ESP32" if hora_esp32 else "PC"
    temp_texto = "--" if temp is None else f"{temp:.1f} °C"
    humedad_texto = "--" if humedad is None else f"{humedad:.1f} %"
    print(f"[{fecha:%Y-%m-%d %H:%M:%S} UTC, hora {hora}] {temp_texto} | {humedad_texto} | "
          f"{'Oscuro' if oscuro else 'Luz'} | puerta {'ABIERTA' if puerta else 'cerrada'} | {estado} | "
          f"A/C {'ON' if ac else 'OFF'} | luz {'ON' if luz else 'OFF'} | buzzer {'ON' if buzzer else 'OFF'}")


def recolectar(args, conexion):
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
                continue
            linea = crudo.decode("utf-8", errors="replace").strip()
            recepcion_utc = datetime.now(timezone.utc).replace(tzinfo=None, microsecond=0)
            lectura = interpretar_linea(linea, recepcion_utc)
            if lectura is None:
                continue
            while True:
                try:
                    guardar_lectura(conexion, lectura)
                    break
                except mysql.connector.Error as error:
                    print(f"Error al guardar en MySQL; conservando esta lectura y reintentando en {SEGUNDOS_REINTENTO} s: {error}")
                    time.sleep(SEGUNDOS_REINTENTO)
            guardadas += 1
            mostrar_lectura(lectura)
    finally:
        if puerto.is_open:
            puerto.close()
        print(f"Puerto cerrado. Lecturas guardadas en esta sesión: {guardadas}")


def leer_argumentos():
    parser = argparse.ArgumentParser(description="Recolector de telemetría del ESP32 a MySQL local")
    parser.add_argument("--puerto", default=os.environ.get("ESP32_PORT"),
                        help="Puerto serial del ESP32, por ejemplo COM5")
    parser.add_argument("--baudios", type=int, default=int(os.environ.get("ESP32_BAUD", BAUDIOS)))
    parser.add_argument("--host", default=os.environ.get("MYSQL_HOST", BD_HOST))
    parser.add_argument("--puerto-bd", type=int, default=int(os.environ.get("MYSQL_PORT", BD_PUERTO)))
    parser.add_argument("--usuario", default=os.environ.get("MYSQL_USER", BD_USUARIO))
    parser.add_argument("--bd", default=os.environ.get("MYSQL_DATABASE", BD_NOMBRE))
    parser.add_argument("--listar-puertos", action="store_true")
    return parser.parse_args()


def main():
    args = leer_argumentos()
    if args.listar_puertos:
        puertos = list_ports.comports()
        if not puertos:
            print("No se encontraron puertos seriales.")
        for puerto in puertos:
            print(f"{puerto.device}\t{puerto.description}")
        return 0
    if not args.puerto:
        print("Indique el puerto con --puerto (use --listar-puertos para verlos).", file=sys.stderr)
        return 1

    contrasena = os.environ.get("MYSQL_PASSWORD")
    if contrasena is None:
        contrasena = getpass.getpass(f"Contraseña MySQL para '{args.usuario}': ")
    try:
        conexion = conectar_bd(args, contrasena)
    except mysql.connector.Error as error:
        print(f"No se pudo conectar a MySQL: {error}", file=sys.stderr)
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
    raise SystemExit(main())
