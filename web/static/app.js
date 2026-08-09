/**
 * EmbedML collection SPA — layout/UX inspired by ThermoFlow.
 */

const state = {
  theme: localStorage.getItem("embedml-theme") || "dark",
  currentView: "dashboard",
  sessions: [],
  lastSample: null,
  chartSource: "ingen data",
  mainChart: null,
  covChart: null,
  selectedSessionId: null,
  probe: null,
  lastSeries: null,
};

function $(id) {
  return document.getElementById(id);
}

async function api(path, opts = {}) {
  const res = await fetch(path, opts);
  if (!res.ok) {
    const t = await res.text();
    throw new Error(t || res.statusText);
  }
  const ct = res.headers.get("content-type") || "";
  if (ct.includes("application/json")) return res.json();
  return res.text();
}

function toast(message, type = "info") {
  const el = document.createElement("div");
  el.className = `toast ${type}`;
  el.innerHTML = `<i class="fas fa-${
    type === "success" ? "check-circle" :
    type === "error" ? "exclamation-circle" :
    type === "warning" ? "exclamation-triangle" : "info-circle"
  }"></i><span></span>`;
  el.querySelector("span").textContent = message;
  $("toast-container").appendChild(el);
  setTimeout(() => {
    el.style.opacity = "0";
    setTimeout(() => el.remove(), 300);
  }, 3200);
}

function setTheme(theme) {
  state.theme = theme;
  document.documentElement.setAttribute("data-theme", theme);
  localStorage.setItem("embedml-theme", theme);
  const icon = $("theme-toggle")?.querySelector("i");
  if (icon) {
    icon.className = theme === "dark" ? "fas fa-moon" : "fas fa-sun";
  }
  // Chart.js colors depend on theme — rebuild if needed
  if (state.mainChart && state.lastSeries) {
    drawMainChart(state.lastSeries, state.chartSource);
  }
}

function showView(name) {
  state.currentView = name;
  document.querySelectorAll(".view").forEach((v) => v.classList.remove("active"));
  document.querySelectorAll(".nav-link[data-view]").forEach((a) => {
    a.classList.toggle("active", a.dataset.view === name);
  });
  const view = $(`view-${name}`);
  if (view) view.classList.add("active");
  if (name === "sessions") refreshSessions().catch(showErr);
  if (name === "capture") refreshPorts().catch(() => {});
  if (name === "dashboard") refreshDashboard().catch(showErr);
  if (name === "flash") refreshProbe().catch(showErr);
}

function showErr(e) {
  toast(e.message || String(e), "error");
}

function fmt(v, digits = 2) {
  if (v === null || v === undefined || Number.isNaN(v)) return "—";
  if (typeof v === "number") return v.toFixed(digits);
  return String(v);
}

function chartColors() {
  const light = state.theme === "light";
  return {
    grid: light ? "rgba(0,0,0,0.08)" : "rgba(255,255,255,0.08)",
    text: light ? "#4a4a5a" : "#a0a0b0",
    iout: "#3d9cf0",
    duty: "#4ecdc4",
    tmos: "#f0b429",
  };
}

function makeLineChart(canvas, series, title) {
  const c = chartColors();
  const labels = series.map((p, i) => (p.ts_ms != null ? p.ts_ms : i));
  const cfg = {
    type: "line",
    data: {
      labels,
      datasets: [
        {
          label: "i_out (A)",
          data: series.map((p) => p.i_out_a),
          borderColor: c.iout,
          backgroundColor: "transparent",
          tension: 0.25,
          pointRadius: 0,
          borderWidth: 2,
        },
        {
          label: "duty",
          data: series.map((p) => p.duty),
          borderColor: c.duty,
          backgroundColor: "transparent",
          tension: 0.25,
          pointRadius: 0,
          borderWidth: 2,
          yAxisID: "y1",
        },
        {
          label: "t_mosfet (°C)",
          data: series.map((p) => p.t_mosfet_c),
          borderColor: c.tmos,
          backgroundColor: "transparent",
          tension: 0.25,
          pointRadius: 0,
          borderWidth: 2,
        },
      ],
    },
    options: {
      responsive: true,
      maintainAspectRatio: false,
      interaction: { mode: "index", intersect: false },
      plugins: {
        legend: {
          labels: { color: c.text, boxWidth: 12 },
        },
        title: title
          ? { display: true, text: title, color: c.text }
          : { display: false },
      },
      scales: {
        x: {
          ticks: { color: c.text, maxTicksLimit: 8 },
          grid: { color: c.grid },
        },
        y: {
          ticks: { color: c.text },
          grid: { color: c.grid },
          title: { display: true, text: "A / °C", color: c.text },
        },
        y1: {
          position: "right",
          min: 0,
          max: 1.05,
          ticks: { color: c.text },
          grid: { drawOnChartArea: false },
          title: { display: true, text: "duty", color: c.text },
        },
      },
    },
  };
  return new Chart(canvas, cfg);
}

function drawMainChart(series, sourceLabel) {
  state.lastSeries = series;
  state.chartSource = sourceLabel || "data";
  $("chart-source").textContent = state.chartSource;
  const canvas = $("main-chart");
  if (state.mainChart) {
    state.mainChart.destroy();
    state.mainChart = null;
  }
  if (!series || !series.length) return;
  state.mainChart = makeLineChart(canvas, series, null);
}

function drawCovChart(series) {
  const canvas = $("cov-chart");
  if (state.covChart) {
    state.covChart.destroy();
    state.covChart = null;
  }
  if (!series || !series.length) return;
  state.covChart = makeLineChart(canvas, series, null);
}

function updateKpis(sample) {
  if (!sample) {
    $("kpi-iout").textContent = "-- A";
    $("kpi-duty").textContent = "-- / --";
    $("kpi-tmos").textContent = "-- °C";
    return;
  }
  state.lastSample = sample;
  $("kpi-iout").textContent = `${fmt(sample.i_out_a, 2)} A`;
  $("kpi-duty").textContent = `${fmt(sample.duty, 2)} / ${fmt(sample.setpoint, 2)}`;
  $("kpi-tmos").textContent = `${fmt(sample.t_mosfet_c, 1)} °C`;
}

function setConnection(mode, text) {
  const el = $("connection-status");
  el.classList.remove("online", "offline", "recording");
  if (mode) el.classList.add(mode);
  el.querySelector(".status-text").textContent = text;
}

async function refreshHealth() {
  try {
    const h = await api("/api/health");
    return h;
  } catch {
    setConnection("offline", "Backend offline");
    throw new Error("Backend offline");
  }
}

async function refreshPorts() {
  const data = await api("/api/ports");
  const sel = $("port");
  const prev = sel.value;
  sel.innerHTML = "";
  if (!data.ports.length) {
    const opt = document.createElement("option");
    opt.value = "";
    opt.textContent = "Inga portar";
    sel.appendChild(opt);
    return;
  }
  for (const p of data.ports) {
    const opt = document.createElement("option");
    opt.value = p.device;
    opt.textContent = `${p.device} — ${p.description || ""}`;
    sel.appendChild(opt);
  }
  if (prev) sel.value = prev;
}

async function refreshCapture() {
  const s = await api("/api/capture");
  $("capStatus").textContent = s.running
    ? `spelar in ${s.port} · ${s.samples} samples`
    : s.last_error
      ? `fel: ${s.last_error}`
      : "idle";

  if (s.running) {
    setConnection("recording", `Capture · ${s.samples}`);
    $("stat-capture").textContent = "REC";
  } else {
    $("stat-capture").textContent = "idle";
  }

  if (s.recent && s.recent.length) {
    $("live").textContent = s.recent
      .slice(0, 12)
      .map((r) => JSON.stringify(r))
      .join("\n");
    $("live-count").textContent = String(s.samples || s.recent.length);
    updateKpis(s.recent[0]);
    // live mini series from recent (reversed chronological → chronological)
    const series = [...s.recent].reverse().map((r) => ({
      ts_ms: r.ts_ms,
      i_out_a: r.i_out_a,
      duty: r.duty,
      t_mosfet_c: r.t_mosfet_c,
      setpoint: r.setpoint,
    }));
    if (state.currentView === "dashboard" || s.running) {
      drawMainChart(series, "live capture");
    }
  }
  return s;
}

async function refreshSessions() {
  const data = await api("/api/sessions");
  state.sessions = data.sessions || [];
  $("stat-sessions").textContent = String(state.sessions.length);
  const total = state.sessions.reduce((a, s) => a + (s.samples || 0), 0);
  $("stat-samples").textContent = String(total);

  const root = $("sessions");
  root.innerHTML = "";
  if (!state.sessions.length) {
    root.innerHTML = `<div class="glass-card"><p class="muted-line">Inga sessioner ännu. Kör simulering eller serial capture.</p></div>`;
    return state.sessions;
  }

  for (const s of state.sessions) {
    const row = document.createElement("div");
    row.className = "session-row";
    row.innerHTML = `
      <div>
        <strong>${escapeHtml(s.id)}</strong>
        <div class="meta">${escapeHtml(s.device_id || "")}</div>
      </div>
      <div>${s.samples} samples</div>
      <div>${(s.bytes / 1024).toFixed(1)} KB</div>
    `;
    const btn = document.createElement("button");
    btn.type = "button";
    btn.className = "btn primary";
    btn.innerHTML = `<i class="fas fa-map"></i> Coverage`;
    btn.onclick = () => {
      loadCoverage(s.id).catch(showErr);
      showView("coverage");
    };
    row.appendChild(btn);
    root.appendChild(row);
  }
  return state.sessions;
}

function escapeHtml(str) {
  return String(str)
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
}

async function loadCoverage(id) {
  state.selectedSessionId = id;
  $("covTitle").textContent = id;
  const cov = await api(`/api/sessions/${encodeURI(id)}/coverage`);
  const reasons = Object.entries(cov.log_reason || {})
    .map(([k, v]) => `${k}:${v}`)
    .join(" · ");
  $("covTitle").textContent = `${id} · ${cov.samples} samples${reasons ? " · " + reasons : ""}`;

  const chips = $("scenarios");
  chips.innerHTML = "";
  for (const [name, count] of Object.entries(cov.scenarios || {})) {
    const el = document.createElement("div");
    el.className = "chip";
    el.innerHTML = `${escapeHtml(name)} <strong>${count}</strong>`;
    chips.appendChild(el);
  }

  const ranges = $("ranges");
  ranges.innerHTML = `<div class="range-row head"><div>fält</div><div>min</div><div>max</div><div>n</div></div>`;
  for (const [k, v] of Object.entries(cov.ranges || {})) {
    const row = document.createElement("div");
    row.className = "range-row";
    row.innerHTML = `<div>${escapeHtml(k)}</div><div>${fmt(v.min, 3)}</div><div>${fmt(v.max, 3)}</div><div>${v.n}</div>`;
    ranges.appendChild(row);
  }

  const series = cov.series || [];
  drawCovChart(series);
  drawMainChart(series, `session ${id.split("/").pop()}`);
  if (series.length) {
    updateKpis(series[series.length - 1]);
  }
  toast(`Coverage laddad (${cov.samples} samples)`, "success");
}

async function refreshDashboard() {
  await refreshHealth();
  const cap = await refreshCapture().catch(() => null);
  await refreshSessions();
  if (!cap?.running && state.sessions.length && !state.lastSeries?.length) {
    // auto-load newest session preview
    try {
      await loadCoverage(state.sessions[0].id);
    } catch {
      /* ignore empty */
    }
  }
  if (cap?.running) {
    setConnection("recording", `Capture · ${cap.samples}`);
  } else {
    setConnection("online", "Backend online");
  }
}

async function startCapture() {
  const port = $("port").value;
  if (!port) {
    toast("Välj COM-port", "warning");
    return;
  }
  await api("/api/capture/start", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({
      port,
      baud: Number($("baud").value) || 115200,
    }),
  });
  toast("Capture startad", "success");
  await refreshCapture();
}

async function stopCapture() {
  await api("/api/capture/stop", { method: "POST" });
  toast("Capture stoppad", "info");
  await refreshCapture();
  await refreshSessions();
}

async function runSimulate() {
  $("simMsg").textContent = "Simulerar…";
  try {
    const r = await api("/api/simulate", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ seconds: 3, device_id: "esc-sim-web" }),
    });
    $("simMsg").textContent = `${r.samples} samples → ${r.path}`;
    toast("Simulering klar", "success");
    await refreshSessions();
    await loadCoverage(r.path);
    showView("coverage");
  } catch (e) {
    $("simMsg").textContent = e.message;
    showErr(e);
  }
}

async function uploadFile(file) {
  const fd = new FormData();
  fd.append("file", file);
  const res = await fetch("/api/upload?device_id=upload", { method: "POST", body: fd });
  const data = await res.json();
  if (!res.ok) throw new Error(JSON.stringify(data));
  $("simMsg").textContent = `Uppladdat ${data.samples} → ${data.path}`;
  toast("Fil uppladdad", "success");
  await refreshSessions();
  await loadCoverage(data.path);
  showView("coverage");
}

function kindLabel(kind) {
  const map = {
    stlink: "ST-Link (programmerare)",
    dfu: "USB DFU (bootloader)",
    serial: "Serieport / USB-TTL",
    other: "USB",
  };
  return map[kind] || kind || "enhet";
}

async function refreshProbe() {
  const probe = await api("/api/stm32/probe");
  state.probe = probe;

  const usb = probe.usb_hints || [];
  const ports = probe.serial_ports || [];
  // Prefer programmer-related devices; still show serial adapters
  const interestingUsb = usb.filter((u) =>
    ["stlink", "dfu", "serial", "other"].includes(u.kind)
  );

  const devRoot = $("probe-devices");
  const badge = $("probe-status-badge");
  const summary = $("probe-summary");
  devRoot.innerHTML = "";

  const items = [];
  for (const u of interestingUsb) {
    items.push({
      title: u.name,
      kind: kindLabel(u.kind),
      tag: "USB",
      priority: u.kind === "stlink" || u.kind === "dfu" ? 0 : 1,
    });
  }
  for (const p of ports) {
    items.push({
      title: `${p.device} — ${p.description || "serial"}`,
      kind: "Serieport (t.ex. logg / USB-TTL)",
      tag: "COM",
      priority: 2,
    });
  }
  items.sort((a, b) => a.priority - b.priority);

  if (!items.length) {
    badge.textContent = "ingen enhet";
    badge.style.color = "var(--warning)";
    summary.textContent =
      "Ingen ST-Link, DFU eller serieport hittades. Koppla hårdvara eller följ länkarna nedan för att flasha.";
  } else {
    const hasProg = items.some((i) => i.priority === 0);
    badge.textContent = hasProg ? "programmerare hittad" : "enhet/port hittad";
    badge.style.color = "var(--success)";
    summary.textContent = hasProg
      ? "En programmerare eller bootloader syns. Flasha i CubeIDE / CubeProgrammer, sedan Capture för logg."
      : "Serieport syns (bra för logg). För att flasha Blue Pill behövs oftast ST-Link — se länkarna nedan.";
  }

  for (const it of items) {
    const row = document.createElement("div");
    row.className = "probe-item";
    row.innerHTML = `<div><div>${escapeHtml(it.title)}</div><div class="kind">${escapeHtml(it.kind)}</div></div><span class="ok">${escapeHtml(it.tag)}</span>`;
    devRoot.appendChild(row);
  }

  return probe;
}

function wireUi() {
  document.querySelectorAll(".nav-link[data-view]").forEach((a) => {
    a.addEventListener("click", (ev) => {
      ev.preventDefault();
      showView(a.dataset.view);
    });
  });
  document.querySelectorAll("[data-goto]").forEach((btn) => {
    btn.addEventListener("click", () => showView(btn.dataset.goto));
  });

  $("theme-toggle").onclick = () => {
    setTheme(state.theme === "dark" ? "light" : "dark");
  };
  $("refresh-btn").onclick = () => {
    refreshDashboard().then(() => toast("Uppdaterat", "info")).catch(showErr);
  };

  $("refreshPorts").onclick = () => refreshPorts().then(() => toast("Portar uppdaterade", "info")).catch(showErr);
  $("startCap").onclick = () => startCapture().catch(showErr);
  $("stopCap").onclick = () => stopCapture().catch(showErr);
  $("simulate").onclick = () => runSimulate();
  $("dash-simulate").onclick = () => runSimulate();
  $("refreshSessions").onclick = () => refreshSessions().catch(showErr);
  $("upload").onchange = (ev) => {
    const file = ev.target.files?.[0];
    if (file) uploadFile(file).catch(showErr);
  };

  $("probe-refresh").onclick = () =>
    refreshProbe().then(() => toast("Uppdaterat", "info")).catch(showErr);
}

async function boot() {
  setTheme(state.theme);
  wireUi();
  try {
    await refreshDashboard();
    await refreshPorts().catch(() => {});
  } catch (e) {
    showErr(e);
  }
  $("loading-screen").classList.add("hidden");
  setInterval(() => {
    refreshCapture().catch(() => {});
  }, 1000);
}

boot();
