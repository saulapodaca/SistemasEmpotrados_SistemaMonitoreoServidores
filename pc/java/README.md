# Aplicación Java de monitoreo

GUI Swing para consultar lecturas históricas de MySQL, filtrar por fechas, ver gráficas de temperatura y humedad, revisar los estados y actuadores registrados y consultar promedio, mínimo y máximo.

## Requisitos

- JDK 17 o posterior
- Maven 3.8 o posterior
- MySQL 8
- Tabla `monitoreo_servidores.lectura` creada con `../../sql/crear_base_datos.sql`
- El recolector Python debe estar ejecutándose para que entren lecturas nuevas.

## Ejecución

Desde la raíz del repositorio, inicia la GUI con PowerShell:

```powershell
.\pc\java\iniciar_gui.ps1
```

El lanzador solicita la contraseña de MySQL sin guardarla. Si ejecutas la clase desde NetBeans, la GUI la solicita en un diálogo cuando `MYSQL_PASSWORD` no está configurada. También puedes configurar `MYSQL_URL`, `MYSQL_USER` y `MYSQL_PASSWORD` en la sesión antes de iniciarlo.

La conexión predeterminada usa `localhost`, puerto `3306`, base de datos `monitoreo_servidores` y usuario `root`. El lanzador pide la contraseña de MySQL de forma interactiva.
