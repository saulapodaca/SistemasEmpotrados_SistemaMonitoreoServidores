# Recolector serial → MySQL

`recolector_datos.py` es el segundo programa del subsistema de PC. Lee las líneas JSON que emite el ESP32 a 115200 baudios, valida sensores, estado y actuadores, y almacena cada lectura en `monitoreo_servidores.lectura`.

La marca del ESP32 se guarda en UTC. Si el reloj todavía no se sincronizó o la marca está mal formada, el programa conserva la hora UTC de recepción de la PC y marca `hora_de_esp32` como falsa.

Ejemplo:

```powershell
python -m venv pc\python\.venv
pc\python\.venv\Scripts\python.exe -m pip install -r python\requirements.txt
pc\python\.venv\Scripts\python.exe python\recolector_datos.py --listar-puertos
.\pc\python\iniciar_recolector.ps1 -Port COM4
```
