const state = {
  mode: "single",
  running: false,
};

const elements = {
  engineDot: document.getElementById("engineDot"),
  engineStatus: document.getElementById("engineStatus"),
  modeGrid: document.getElementById("modeGrid"),
  filePreset: document.getElementById("filePreset"),
  filePath: document.getElementById("filePath"),
  threads: document.getElementById("threads"),
  batchSize: document.getElementById("batchSize"),
  chunks: document.getElementById("chunks"),
  outputPath: document.getElementById("outputPath"),
  filterLevel: document.getElementById("filterLevel"),
  filterAction: document.getElementById("filterAction"),
  filterUser: document.getElementById("filterUser"),
  timeWindow: document.getElementById("timeWindow"),
  runButton: document.getElementById("runButton"),
  generateButton: document.getElementById("generateButton"),
  terminalOutput: document.getElementById("terminalOutput"),
  benchmarkOutput: document.getElementById("benchmarkOutput"),
  totalLines: document.getElementById("totalLines"),
  validLines: document.getElementById("validLines"),
  malformedLines: document.getElementById("malformedLines"),
  throughput: document.getElementById("throughput"),
  batchMemory: document.getElementById("batchMemory"),
  infoCount: document.getElementById("infoCount"),
  warnCount: document.getElementById("warnCount"),
  errorCount: document.getElementById("errorCount"),
  debugCount: document.getElementById("debugCount"),
};

function setRunning(running) {
  state.running = running;
  elements.runButton.disabled = running;
  elements.generateButton.disabled = running;
  elements.runButton.textContent = running ? "Running..." : "Run Mode";
}

function setStatus(ok, message) {
  elements.engineDot.classList.toggle("ready", ok);
  elements.engineDot.classList.toggle("error", !ok);
  elements.engineStatus.textContent = message;
}

function payload() {
  return {
    mode: state.mode,
    file: elements.filePath.value.trim(),
    threads: Number(elements.threads.value),
    batchSize: Number(elements.batchSize.value),
    chunks: Number(elements.chunks.value),
    output: elements.outputPath.value.trim(),
    filterLevel: elements.filterLevel.value.trim(),
    filterAction: elements.filterAction.value.trim(),
    filterUser: elements.filterUser.value ? Number(elements.filterUser.value) : null,
    timeWindow: elements.timeWindow.value,
  };
}

async function api(path, options = {}) {
  const response = await fetch(path, {
    headers: { "Content-Type": "application/json" },
    ...options,
  });
  const data = await response.json();
  if (!response.ok) {
    throw new Error(data.error || `Request failed with status ${response.status}`);
  }
  return data;
}

function parseMetric(output, label) {
  const escaped = label.replace(/[.*+?^${}()|[\]\\]/g, "\\$&");
  const match = output.match(new RegExp(`${escaped}:\\s*([^\\n\\r]+)`, "i"));
  return match ? match[1].trim() : "-";
}

function updateMetrics(output) {
  elements.totalLines.textContent = parseMetric(output, "Total lines");
  elements.validLines.textContent = parseMetric(output, "Valid lines");
  elements.malformedLines.textContent = parseMetric(output, "Malformed lines");
  elements.throughput.textContent = parseMetric(output, "Throughput");
  elements.batchMemory.textContent = parseMetric(output, "Approx max batch memory");
  elements.infoCount.textContent = parseMetric(output, "INFO");
  elements.warnCount.textContent = parseMetric(output, "WARN");
  elements.errorCount.textContent = parseMetric(output, "ERROR");
  elements.debugCount.textContent = parseMetric(output, "DEBUG");
}

function showOutput(text) {
  elements.terminalOutput.textContent = text || "No output.";
  updateMetrics(text || "");
}

async function refreshBenchmarkDoc() {
  try {
    const data = await api("/api/benchmark-doc");
    elements.benchmarkOutput.textContent = data.content || "No benchmark document yet.";
  } catch (error) {
    elements.benchmarkOutput.textContent = error.message;
  }
}

async function refreshStatus() {
  try {
    const data = await api("/api/status");
    setStatus(data.executableExists, data.executableExists ? "Engine executable found" : "Build the C++ executable first");
    if (data.largeLogExists) {
      elements.filePreset.querySelector('option[value="data/large.log"]').textContent = "Large generated log";
    }
  } catch (error) {
    setStatus(false, error.message);
  }
}

async function runMode() {
  setRunning(true);
  showOutput(`Running ${state.mode} mode...`);

  try {
    const data = await api("/api/run", {
      method: "POST",
      body: JSON.stringify(payload()),
    });
    showOutput(data.output);
    await refreshBenchmarkDoc();
  } catch (error) {
    showOutput(error.message);
  } finally {
    setRunning(false);
  }
}

async function generateLogs() {
  setRunning(true);
  showOutput("Generating 100,000 synthetic log lines...");

  try {
    const data = await api("/api/generate", {
      method: "POST",
      body: JSON.stringify({ lines: 100000, output: "data/large.log" }),
    });
    elements.filePreset.value = "data/large.log";
    elements.filePath.value = "data/large.log";
    showOutput(data.output);
    await refreshStatus();
  } catch (error) {
    showOutput(error.message);
  } finally {
    setRunning(false);
  }
}

elements.modeGrid.addEventListener("click", (event) => {
  const button = event.target.closest(".mode-button");
  if (!button || state.running) {
    return;
  }

  state.mode = button.dataset.mode;
  document.querySelectorAll(".mode-button").forEach((item) => item.classList.remove("active"));
  button.classList.add("active");
});

elements.filePreset.addEventListener("change", () => {
  elements.filePath.value = elements.filePreset.value;
});

document.querySelectorAll(".tab-button").forEach((button) => {
  button.addEventListener("click", () => {
    document.querySelectorAll(".tab-button").forEach((item) => item.classList.remove("active"));
    button.classList.add("active");

    const showBenchmark = button.dataset.tab === "benchmark";
    elements.terminalOutput.classList.toggle("hidden", showBenchmark);
    elements.benchmarkOutput.classList.toggle("hidden", !showBenchmark);

    if (showBenchmark) {
      refreshBenchmarkDoc();
    }
  });
});

elements.runButton.addEventListener("click", runMode);
elements.generateButton.addEventListener("click", generateLogs);

refreshStatus();
refreshBenchmarkDoc();
