import { ESPLoader, Transport } from "https://esm.sh/esptool-js@0.8.0?bundle";

const $ = id => document.getElementById(id);
const log = message => { $("log").textContent += "\n" + message; $("log").scrollTop = $("log").scrollHeight; };
let manifest = null, port = null, transport = null, loader = null, detected = null, connected = false;

let serialApi = null;\n\nconst targets = [
  { match: /ESP32-S3/i, id: "esp32s3", label: "ESP32-S3" },
  { match: /ESP32-C3/i, id: "esp32c3", label: "ESP32-C3" },
  { match: /^ESP32(?:$|[- ]?(?:D0WD|PICO|WROOM|WROVER))/i, id: "esp32dev", label: "ESP32 (classic / WROOM)" }
];

async function loadManifest() {
  try {
    const response = await fetch("./firmware/manifest.json", { cache: "no-store" });
    if (!response.ok) throw new Error("Firmware package is not published yet (HTTP " + response.status + ").");
    manifest = await response.json();
    const available = Object.keys(manifest.targets || {});
    $("package").textContent = "Packaged targets: " + available.join(", ") + "\nRelease: " + (manifest.version || "development");
    log("Firmware manifest loaded: " + available.join(", "));
  } catch (error) {
    $("package").textContent = error.message;
    $("package").className = "status bad";
    log(error.message);
  }
}

function resolveTarget(chipName) {
  const item = targets.find(candidate => candidate.match.test(chipName));
  if (!item) throw new Error("Detected chip is not yet packaged: " + chipName);
  const target = manifest?.targets?.[item.id];
  if (!target) throw new Error("No packaged NEXUS image for " + item.label);
  return { ...item, image: target };
}

async function sha256Hex(bytes) {
  const digest = await crypto.subtle.digest("SHA-256", bytes);
  return [...new Uint8Array(digest)].map(x => x.toString(16).padStart(2, "0")).join("");
}

async function fetchVerified(file) {
  const response = await fetch("./firmware/" + file.path, { cache: "no-store" });
  if (!response.ok) throw new Error("Missing packaged image: " + file.path);
  const bytes = new Uint8Array(await response.arrayBuffer());
  const actual = await sha256Hex(bytes);
  if (actual.toLowerCase() !== file.sha256.toLowerCase()) throw new Error("SHA-256 mismatch for " + file.path);
  log("Verified " + file.path + " (" + bytes.length.toLocaleString() + " bytes)");
  return bytes;
}

$("connect").addEventListener("click", async () => {
  $("connect").disabled = true;
  try {
    if (!("serial" in navigator)) throw new Error("Web Serial is unavailable in this browser. Open this page in a supported Chromium browser.");
    if (!manifest) await loadManifest();
    if (!manifest) throw new Error("Firmware manifest unavailable.");
    serialApi = navigator.serial;\n    if (!serialApi && navigator.usb) {\n      const polyfill = await import("https://esm.sh/@cmuav/web-serial-polyfill@1.2.0?bundle");\n      serialApi = polyfill.serial;\n      log("Using Android WebUSB serial compatibility layer.");\n    }\n    if (!serialApi) throw new Error("No compatible Web Serial or WebUSB serial interface is available.");\n    port = await serialApi.requestPort();
    transport = new Transport(port, true);
    loader = new ESPLoader({
      transport,
      baudrate: 460800,
      serialOptions: { bufferSize: 65536 },
      terminal: {
        clean() { $("log").textContent = ""; },
        writeLine(data) { log(data); },
        write(data) { $("log").textContent += data; }
      },
      debugLogging: false
    });
    $("device").textContent = "Connecting to ROM bootloader…";
    const chipName = await loader.main();
    detected = resolveTarget(chipName);\n    $("profileWrap").hidden = detected.id !== "esp32dev";
    connected = true;
    $("device").textContent = "Detected: " + chipName + "\nSelected firmware: " + detected.label + "\nPackage: " + (manifest.version || "development");
    $("device").className = "status good";
    $("flash").disabled = false;
    $("result").textContent = "Device ready. Flashing is the next action.";
    log("Chip detection complete. Firmware selection was automatic.");
  } catch (error) {
    connected = false;
    $("device").textContent = error.message || String(error);
    $("device").className = "status bad";
    log("CONNECT ERROR: " + (error.stack || error));
  } finally {
    $("connect").disabled = false;
  }
});

$("flash").addEventListener("click", async () => {
  if (!connected || !detected || !loader) return;
  $("flash").disabled = true;
  $("connect").disabled = true;
  $("result").textContent = "Verifying firmware package…";
  $("progress").style.width = "0%";
  try {
    const files = [];
    const selectedTarget = detected.id === "esp32dev" && $("profile").value === "cc1101" ? manifest.targets.esp32dev_cc1101 : detected.image;\n    if (!selectedTarget) throw new Error("Selected hardware profile has no packaged firmware.");\n    for (const entry of selectedTarget.files) {
      const data = await fetchVerified(entry);
      files.push({ data, address: Number(entry.address) });
    }
    $("result").textContent = "Package verified. Writing " + detected.label + " firmware…";
    await loader.writeFlash({
      fileArray: files,
      flashMode: "dio",
      flashFreq: "40m",
      flashSize: selectedTarget.flashSize || "4MB",
      eraseAll: false,
      compress: true,
      reportProgress: (fileIndex, written, total) => {
        const percent = total ? Math.min(100, written / total * 100) : 0;
        $("progress").style.width = percent.toFixed(1) + "%";
        $("progressText").textContent = "Writing image " + (fileIndex + 1) + " of " + files.length + " · " + percent.toFixed(1) + "%";
      }
    });
    await loader.after("hard_reset");
    $("result").textContent = "Flash completed and device reset. Connect to the NEXUS device Wi-Fi to open the dashboard.";
    $("result").className = "status good";
    $("progress").style.width = "100%";
    $("progressText").textContent = "Flash complete.";
    log("FLASH COMPLETE: " + detected.label);
  } catch (error) {
    $("result").textContent = error.message || String(error);
    $("result").className = "status bad";
    log("FLASH ERROR: " + (error.stack || error));
  } finally {
    $("flash").disabled = !connected;
    $("connect").disabled = false;
  }
});

loadManifest();