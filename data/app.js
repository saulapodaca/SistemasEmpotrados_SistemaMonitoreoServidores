let formularioCargado = false;
let ultimaSincronizacion = 0;

async function actualizarDatos() {
  try {
    // Sincroniza el reloj UTC del ESP32 con el navegador conectado al punto de acceso.
    if (Date.now() - ultimaSincronizacion > 60000) {
      const reloj = new URLSearchParams({ epoch: Math.floor(Date.now() / 1000).toString() });
      const respuestaReloj = await fetch('/api/reloj', { method: 'POST', body: reloj });
      if (respuestaReloj.ok) ultimaSincronizacion = Date.now();
    }
    const res = await fetch('/api/estado');
    const data = await res.json();

    document.getElementById('val-temp').textContent = numeroSensor(data.temperatura, 1);
    document.getElementById('val-hum').textContent = numeroSensor(data.humedad, 0);
    const fechaHora = document.getElementById('val-fecha-hora');
    if (fechaHora) {
      fechaHora.textContent = data.fechaHora
        ? new Date(data.fechaHora).toLocaleString()
        : 'Sin sincronizar';
    }
    document.getElementById('val-luz').textContent = data.oscuro ? 'Oscuro' : 'Iluminado';
    document.getElementById('val-puerta').textContent = data.puertaAbierta ? 'ABIERTA' : 'Cerrada';

    const badge = document.getElementById('badge-estado');
    badge.textContent = 'ESTADO: ' + data.estado;
    badge.className = 'badge ';
    if (data.estado === 'NORMAL') badge.classList.add('normal');
    else if (data.estado === 'ENFRIAMIENTO') badge.classList.add('enfriamiento');
    else if (data.estado === 'PUERTA ABIERTA') badge.classList.add('puerta');
    else badge.classList.add('critica');

    actualizarPill('pill-ac', 'A/C (Ventilador): ', data.acOn);
    actualizarPill('pill-luz', 'Luz Interior: ', data.luzOn);
    actualizarPill('pill-buz', 'Alarma Sonora: ', data.buzzerOn);

    if (!formularioCargado) {
      document.getElementById('tempEnf').value = data.tempEnf;
      document.getElementById('tempCrit').value = data.tempCrit;
      document.getElementById('tiempoPuerta').value = data.tiempoPuerta;
      document.getElementById('luzAuto').value = data.luzAuto ? '1' : '0';
      formularioCargado = true;
    }
  } catch (e) {
    console.error('Error consultando ESP32:', e);
  }
}

function numeroSensor(valor, decimales) {
  return typeof valor === 'number' && Number.isFinite(valor)
    ? valor.toFixed(decimales)
    : '--';
}

function actualizarPill(id, texto, activo) {
  const el = document.getElementById(id);
  el.textContent = texto + (activo ? 'ON' : 'OFF');
  el.className = 'pill ' + (activo ? 'on' : 'off');
}

document.getElementById('form-config').addEventListener('submit', async (e) => {
  e.preventDefault();
  const params = new URLSearchParams();
  params.append('tempEnf', document.getElementById('tempEnf').value);
  params.append('tempCrit', document.getElementById('tempCrit').value);
  params.append('tiempoPuerta', document.getElementById('tiempoPuerta').value);
  params.append('luzAuto', document.getElementById('luzAuto').value);

  const msg = document.getElementById('msg-guardado');
  try {
    const res = await fetch('/api/config', { method: 'POST', body: params });
    const resultado = await res.json().catch(() => ({}));
    if (!res.ok) throw new Error(resultado.error || 'No se pudieron guardar los parámetros.');
    msg.textContent = '¡Parámetros actualizados en el ESP32!';
    setTimeout(() => msg.textContent = '', 3000);
  } catch (error) {
    msg.textContent = error.message || 'No se pudo contactar al ESP32.';
  }
});

setInterval(actualizarDatos, 1500);
actualizarDatos();
