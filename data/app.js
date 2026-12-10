let formularioCargado = false;

async function actualizarDatos() {
  try {
    const res = await fetch('/api/estado');
    const data = await res.json();

    document.getElementById('val-temp').textContent = data.temperatura.toFixed(1);
    document.getElementById('val-hum').textContent = data.humedad.toFixed(0);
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

  const res = await fetch('/api/config', { method: 'POST', body: params });
  if (res.ok) {
    const msg = document.getElementById('msg-guardado');
    msg.textContent = '¡Parámetros actualizados en el ESP32!';
    setTimeout(() => msg.textContent = '', 3000);
  }
});

setInterval(actualizarDatos, 1500);
actualizarDatos();