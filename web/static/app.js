async function api(path, opts = {}) {
  const res = await fetch(path, opts);
  if (!res.ok) {
    const t = await res.text();
    throw new Error(t || res.statusText);
  }
  return res.json();
}

function $(id) {
  return document.getElementById(id);
}

async function refreshHealth() {
  try {
    const h = await api("/api/health");
    $("health").textContent = `schema ${h.schema} · plan ${h.temp_plan}`;
    $("health").classList.add("ok");
  } catch {
    $("health").textContent = "backend offline";
  }
}

async function refreshPorts() {
  const data = await api("/api/ports");
  const sel = $("port");
  sel.innerHTML = "";
  for (const p of data.ports) {
    const opt = document.createElement("option");
    opt.value = p.device;
    opt.textContent = `${p.device} — ${p.description}`;
    sel.appendChild(opt);
  }
  if (!data.ports.length) {
    const opt = document.createElement("option");
    opt.value = "";
    opt.textContent = "No ports found";
    sel.appendChild(opt);
  }
}

async function refreshCapture() {
  const s = await api("/api/capture");
  $("capStatus").textContent = s.running
    ? `running ${s.port} · samples ${s.samples}`
    : s.last_error
      ? `error: ${s.last_error}`
      : "idle";
  if (s.recent && s.recent.length) {
    $("live").textContent = s.recent
      .slice(0, 8)
      .map((r) => JSON.stringify(r))
      .join("\n");
  }
}

async function refreshSessions() {
  const data = await api("/api/sessions");
  const root = $("sessions");
  root.innerHTML = "";
  if (!data.sessions.length) {
    root.innerHTML = `<div class="muted">Inga sessioner ännu</div>`;
    return;
  }
  for (const s of data.sessions) {
    const row = document.createElement("div");
    row.className = "rowline";
    row.innerHTML = `
      <div><strong>${s.id}</strong><div class="muted">${s.device_id}</div></div>
      <div>${s.samples} samples</div>
      <div>${(s.bytes / 1024).toFixed(1)} KB</div>
    `;
    const btn = document.createElement("button");
    btn.textContent = "Coverage";
    btn.onclick = () => loadCoverage(s.id);
    row.appendChild(btn);
    root.appendChild(row);
  }
}

async function loadCoverage(id) {
  $("covTitle").textContent = id;
  const cov = await api(`/api/sessions/${encodeURI(id)}/coverage`);
  const chips = $("scenarios");
  chips.innerHTML = "";
  for (const [name, count] of Object.entries(cov.scenarios || {})) {
    const el = document.createElement("div");
    el.className = "chip";
    el.innerHTML = `${name}: <strong>${count}</strong>`;
    chips.appendChild(el);
  }
  const reasons = Object.entries(cov.log_reason || {})
    .map(([k, v]) => `${k}:${v}`)
    .join(" · ");
  $("covTitle").textContent = `${id} · ${cov.samples} samples · ${reasons}`;

  const ranges = $("ranges");
  ranges.innerHTML = `<div class="rowline"><div>field</div><div>min</div><div>max</div><div>n</div></div>`;
  for (const [k, v] of Object.entries(cov.ranges || {})) {
    const row = document.createElement("div");
    row.className = "rowline";
    row.innerHTML = `<div>${k}</div><div>${fmt(v.min)}</div><div>${fmt(v.max)}</div><div>${v.n}</div>`;
    ranges.appendChild(row);
  }
  drawChart(cov.series || []);
}

function fmt(v) {
  if (v === null || v === undefined) return "—";
  if (typeof v === "number") return Number(v).toFixed(3);
  return String(v);
}

function drawChart(series) {
  const canvas = $("chart");
  const ctx = canvas.getContext("2d");
  const w = canvas.width;
  const h = canvas.height;
  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = "#0b1016";
  ctx.fillRect(0, 0, w, h);
  if (!series.length) return;

  const keys = [
    { k: "i_out_a", color: "#3d9cf0" },
    { k: "duty", color: "#3ecf8e" },
    { k: "t_mosfet_c", color: "#f0b429" },
  ];
  for (const { k, color } of keys) {
    const vals = series.map((p) => p[k]).filter((v) => v !== null && v !== undefined);
    if (!vals.length) continue;
    const min = Math.min(...vals);
    const max = Math.max(...vals);
    const span = max - min || 1;
    ctx.strokeStyle = color;
    ctx.lineWidth = 1.5;
    ctx.beginPath();
    series.forEach((p, i) => {
      const v = p[k];
      if (v === null || v === undefined) return;
      const x = (i / Math.max(1, series.length - 1)) * (w - 20) + 10;
      const y = h - 15 - ((v - min) / span) * (h - 30);
      if (i === 0) ctx.moveTo(x, y);
      else ctx.lineTo(x, y);
    });
    ctx.stroke();
  }
  ctx.fillStyle = "#8b9bb0";
  ctx.font = "12px sans-serif";
  ctx.fillText("blue=i_out  green=duty  amber=t_mosfet", 12, 16);
}

$("refreshPorts").onclick = () => refreshPorts().catch(alert);
$("refreshSessions").onclick = () => refreshSessions().catch(alert);
$("startCap").onclick = async () => {
  try {
    await api("/api/capture/start", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        port: $("port").value,
        baud: Number($("baud").value) || 115200,
      }),
    });
    await refreshCapture();
  } catch (e) {
    alert(e.message);
  }
};
$("stopCap").onclick = async () => {
  await api("/api/capture/stop", { method: "POST" });
  await refreshCapture();
  await refreshSessions();
};
$("simulate").onclick = async () => {
  $("simMsg").textContent = "Simulating…";
  try {
    const r = await api("/api/simulate", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ seconds: 3, device_id: "esc-sim-web" }),
    });
    $("simMsg").textContent = `Wrote ${r.samples} samples → ${r.path}`;
    await refreshSessions();
    await loadCoverage(r.path);
  } catch (e) {
    $("simMsg").textContent = e.message;
  }
};
$("upload").onchange = async (ev) => {
  const file = ev.target.files[0];
  if (!file) return;
  const fd = new FormData();
  fd.append("file", file);
  const res = await fetch("/api/upload?device_id=upload", { method: "POST", body: fd });
  const data = await res.json();
  if (!res.ok) {
    alert(JSON.stringify(data));
    return;
  }
  $("simMsg").textContent = `Uploaded ${data.samples} samples → ${data.path}`;
  await refreshSessions();
};

refreshHealth();
refreshPorts().catch(() => {});
refreshSessions().catch(() => {});
setInterval(() => {
  refreshCapture().catch(() => {});
}, 1000);
