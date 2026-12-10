# Lanzador Python en Windows

La implementación fuente del recolector es [`python/recolector_datos.py`](../../python/recolector_datos.py). Este directorio conserva el entorno virtual local y el lanzador PowerShell.

Desde la raíz del repositorio, instala dependencias una sola vez:

```powershell
python -m venv pc\python\.venv
pc\python\.venv\Scripts\python.exe -m pip install -r python\requirements.txt
```

Después inicia el recolector indicando el puerto del ESP32:

```powershell
.\pc\python\iniciar_recolector.ps1 -Port COM4
```

El lanzador solicita la contraseña MySQL sin guardarla. Para listar puertos ejecuta `pc\python\.venv\Scripts\python.exe python\recolector_datos.py --listar-puertos`.
