-- Esquema local común al recolector Python y la aplicación Java.
-- Las columnas fecha_hora y fecha_recepcion se guardan como UTC sin zona (DATETIME).
CREATE DATABASE IF NOT EXISTS monitoreo_servidores
  CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;

USE monitoreo_servidores;

CREATE TABLE IF NOT EXISTS lectura (
  id BIGINT UNSIGNED NOT NULL AUTO_INCREMENT COMMENT 'Identificador de lectura',
  fecha_hora DATETIME NOT NULL COMMENT 'Hora del sensado en UTC; usa recepción PC si el reloj ESP32 no está sincronizado',
  hora_de_esp32 BOOLEAN NOT NULL COMMENT 'TRUE si fecha_hora proviene del reloj del ESP32',
  fecha_recepcion DATETIME NOT NULL COMMENT 'Hora de recepción en la PC, UTC',
  temperatura DECIMAL(5,1) NULL COMMENT 'Temperatura DHT11 en °C; NULL si falló el sensor',
  humedad DECIMAL(5,1) NULL COMMENT 'Humedad relativa DHT11 en %; NULL si falló el sensor',
  oscuro BOOLEAN NOT NULL COMMENT 'LDR: TRUE indica oscuridad',
  puerta_abierta BOOLEAN NOT NULL COMMENT 'IR: TRUE indica puerta abierta',
  estado VARCHAR(24) NOT NULL COMMENT 'Estado de la máquina de estados ESP32',
  ac_on BOOLEAN NOT NULL COMMENT 'TRUE si está activo el ventilador',
  luz_on BOOLEAN NOT NULL COMMENT 'TRUE si está activa la luz',
  buzzer_on BOOLEAN NOT NULL COMMENT 'TRUE si la alarma está activa',
  PRIMARY KEY (id),
  INDEX idx_lectura_fecha_hora (fecha_hora)
) ENGINE = InnoDB
  COMMENT = 'Mediciones y estado de actuadores de la sala de servidores';
