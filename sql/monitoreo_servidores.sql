-- =============================================================================
-- Script de creación de la Base de Datos local
-- Proyecto Final Sistemas Empotrados - Sistema de Monitoreo de Cuarto de Servidores
--
-- Tabla `lectura`: cada renglón es una lectura de sensores enviada por el ESP32
-- por el puerto serial y almacenada por el Recolector de Datos (Python).
-- La aplicación de usuario (Java) consulta esta tabla para mostrar estadísticas.
-- =============================================================================

CREATE DATABASE IF NOT EXISTS monitoreo_servidores
  DEFAULT CHARACTER SET utf8mb4
  DEFAULT COLLATE utf8mb4_unicode_ci;

USE monitoreo_servidores;

CREATE TABLE IF NOT EXISTS lectura (
  id                 INT UNSIGNED NOT NULL AUTO_INCREMENT
                     COMMENT 'Identificador único de la lectura',
  fecha_hora         DATETIME     NOT NULL
                     COMMENT 'Fecha y hora (local) del sensado. Si el reloj del ESP32 no está sincronizado se usa la hora de recepción en la PC',
  hora_de_esp32      BOOLEAN      NOT NULL
                     COMMENT 'TRUE si fecha_hora viene del reloj del ESP32, FALSE si se tomó de la PC',
  fecha_recepcion    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP
                     COMMENT 'Fecha y hora (local) en que la PC recibió la lectura',
  temperatura        DECIMAL(5,1) NULL
                     COMMENT 'Temperatura en °C del DHT11. NULL si el sensor falló',
  oscuro             BOOLEAN      NOT NULL
                     COMMENT 'Sensor LDR: TRUE = oscuro, FALSE = hay luz',
  puerta_abierta     BOOLEAN      NOT NULL
                     COMMENT 'Sensor IR: TRUE = puerta abierta, FALSE = cerrada',
  PRIMARY KEY (id),
  INDEX idx_lectura_fecha_hora (fecha_hora)
) ENGINE = InnoDB
  COMMENT = 'Lecturas de sensores recibidas del ESP32 por puerto serial';
