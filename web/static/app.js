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
  selectedMethodId: null,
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

async function refreshProbe() {
  const probe = await api("/api/stm32/probe");
  state.probe = probe;

  const usb = probe.usb_hints || [];
  const nSt = usb.filter((u) => u.kind === "stlink").length;
  const nDfu = usb.filter((u) => u.kind === "dfu").length;
  const nTools = (probe.tools || []).filter((t) => t.available).length;
  $("probe-stlink").textContent = String(nSt);
  $("probe-dfu").textContent = String(nDfu);
  $("probe-serial").textContent = String((probe.serial_ports || []).length);
  $("probe-tools").textContent = String(nTools);

  const rec = probe.recommended_method;
  $("flash-rec-badge").textContent = rec ? `rekommenderat: ${rec}` : "välj metod";
  $("flash-notes").textContent = (probe.notes || []).join(" ");

  // devices
  const devRoot = $("probe-devices");
  devRoot.innerHTML = "";
  if (!usb.length && !(probe.serial_ports || []).length) {
    devRoot.innerHTML = `<div class="probe-item"><span>Inget STM32-relaterat USB hittades just nu</span><span class="no">koppla ST-Link / USB-TTL</span></div>`;
  }
  for (const u of usb) {
    const row = document.createElement("div");
    row.className = "probe-item";
    row.innerHTML = `<div><div>${escapeHtml(u.name)}</div><div class="kind">${escapeHtml(u.kind)}</div></div><span class="ok">USB</span>`;
    devRoot.appendChild(row);
  }
  for (const p of probe.serial_ports || []) {
    const row = document.createElement("div");
    row.className = "probe-item";
    row.innerHTML = `<div><div>${escapeHtml(p.device)} — ${escapeHtml(p.description)}</div><div class="kind">serial</div></div><span class="ok">COM</span>`;
    devRoot.appendChild(row);
  }

  // tools
  const toolRoot = $("probe-tools-list");
  toolRoot.innerHTML = "";
  for (const t of probe.tools || []) {
    const row = document.createElement("div");
    row.className = "probe-item";
    row.innerHTML = `<div><div>${escapeHtml(t.name)}</div><div class="meta" style="color:var(--text-muted);font-size:0.78rem">${escapeHtml(t.notes || "")}</div></div><span class="${t.available ? "ok" : "no"}">${t.available ? "hittad" : "saknas"}</span>`;
    toolRoot.appendChild(row);
  }

  // methods
  if (!state.selectedMethodId) {
    state.selectedMethodId = rec || (probe.methods && probe.methods[0]?.id) || null;
  }
  renderMethods(probe.methods || [], state.selectedMethodId);

  // firmware select
  const sel = $("fw-select");
  sel.innerHTML = "";
  const files = probe.firmware_files || [];
  if (!files.length) {
    const opt = document.createElement("option");
    opt.value = "";
    opt.textContent = "Ingen .bin/.elf i repo ännu — bygg i CubeIDE";
    sel.appendChild(opt);
  } else {
    for (const f of files) {
      const opt = document.createElement("option");
      opt.value = f.path;
      opt.textContent = `${f.path} (${(f.size / 1024).toFixed(1)} KB)`;
      sel.appendChild(opt);
    }
  }
  updateFlashButton();

  // pin map
  const pins = probe.bluepill_wiring || {};
  const pinRoot = $("pin-map");
  pinRoot.innerHTML = "";
  for (const [title, map] of Object.entries(pins)) {
    const block = document.createElement("div");
    block.className = "pin-block";
    block.innerHTML = `<h5>${escapeHtml(title)}</h5>`;
    for (const [k, v] of Object.entries(map)) {
      block.innerHTML += `<div><strong>${escapeHtml(k)}</strong>: ${escapeHtml(String(v))}</div>`;
    }
    pinRoot.appendChild(block);
  }

  refreshAiStatus().catch(() => {});
  return probe;
}

function renderMethods(methods, selectedId) {
  const root = $("flash-methods");
  root.innerHTML = "";
  const rec = state.probe?.recommended_method;
  for (const m of methods) {
    const card = document.createElement("div");
    card.className = "method-card";
    if (m.id === selectedId) card.classList.add("selected");
    if (m.id === rec) card.classList.add("recommended");
    card.dataset.id = m.id;
    const tags = [
      m.auto ? `<span class="pill-tag auto">auto-detekterad</span>` : "",
      m.available ? `<span class="pill-tag avail">redo / delvis</span>` : `<span class="pill-tag unavail">guide only</span>`,
      `<span class="pill-tag">${escapeHtml(m.difficulty)}</span>`,
    ].join("");
    card.innerHTML = `
      <h4>${escapeHtml(m.title)} ${tags}</h4>
      <p class="summary">${escapeHtml(m.summary)}</p>
      <div class="method-meta">krav: ${(m.requirements || []).map(escapeHtml).join(" · ")}</div>
      <ol>${(m.steps || []).map((s) => `<li>${escapeHtml(s)}</li>`).join("")}</ol>
      ${m.command_example ? `<p class="muted-line"><code>${escapeHtml(m.command_example)}</code></p>` : ""}
    `;
    card.onclick = () => {
      state.selectedMethodId = m.id;
      renderMethods(methods, m.id);
      updateFlashButton();
    };
    root.appendChild(card);
  }
}

function updateFlashButton() {
  const btn = $("flash-run");
  const m = state.selectedMethodId;
  const fw = $("fw-select")?.value;
  const can = (m === "stlink_swd" || m === "usb_dfu") && !!fw;
  btn.disabled = !can;
}

async function runFlashClick() {
  const method_id = state.selectedMethodId;
  const firmware_path = $("fw-select").value;
  if (!method_id || !firmware_path) {
    toast("Välj metod och firmware-fil", "warning");
    return;
  }
  if (!confirm(`Flasha enheten?\n\nMetod: ${method_id}\nFil: ${firmware_path}\n\nDetta skriver till MCU-flash.`)) {
    return;
  }
  $("flash-log").textContent = "Kör flash…\n";
  try {
    const r = await api("/api/stm32/flash", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ method_id, firmware_path, confirm: true }),
    });
    $("flash-log").textContent =
      `cmd: ${(r.cmd || []).join(" ")}\n` +
      `ok=${r.ok} code=${r.returncode}\n\n` +
      `${r.stdout || ""}\n${r.stderr || ""}`;
    toast(r.ok ? "Flash OK" : "Flash misslyckades — se logg", r.ok ? "success" : "error");
  } catch (e) {
    $("flash-log").textContent = e.message;
    showErr(e);
  }
}

async function refreshAiStatus() {
  try {
    const s = await api("/api/ai/status");
    $("ai-badge").textContent = s.enabled ? `på · ${s.model}` : "av · sätt XAI_API_KEY";
    $("ai-badge").style.color = s.enabled ? "var(--success)" : "var(--warning)";
  } catch {
    $("ai-badge").textContent = "okänd";
  }
}

function appendAi(role, text) {
  const log = $("ai-chat-log");
  const b = document.createElement("div");
  b.className = `ai-bubble ${role === "user" ? "user" : "bot"}`;
  b.textContent = text;
  log.appendChild(b);
  log.scrollTop = log.scrollHeight;
}

async function sendAi(message) {
  const msg = (message || $("ai-input").value || "").trim();
  if (!msg) return;
  $("ai-input").value = "";
  appendAi("user", msg);
  try {
    const r = await api("/api/ai/chat", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ message: msg, include_probe: true }),
    });
    appendAi("bot", r.reply || "");
  } catch (e) {
    let err = e.message;
    try {
      const j = JSON.parse(err);
      err = j.detail || err;
    } catch { /* plain */ }
    appendAi("bot", err);
    toast("AI: " + err, "warning");
  }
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

  $("probe-refresh").onclick = () => refreshProbe().then(() => toast("Skannat", "info")).catch(showErr);
  $("flash-run").onclick = () => runFlashClick();
  $("fw-select").onchange = () => updateFlashButton();
  $("ai-send").onclick = () => sendAi();
  $("ai-input").addEventListener("keydown", (ev) => {
    if (ev.key === "Enter") sendAi();
  });
  document.querySelectorAll("[data-ai-prompt]").forEach((btn) => {
    btn.addEventListener("click", () => sendAi(btn.dataset.aiPrompt));
  });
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
