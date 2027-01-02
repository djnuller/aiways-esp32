import { ESPLoader, Transport } from "esptool-js";
import { showHotspotSetup } from "./switches.mjs";
import { flash } from "./flash.mjs";
import { parse, encode, keys, validate } from "./settings.mjs";

const el = (id) => document.getElementById(id);
const firmware = Uint8Array.from(atob(FIRMWARE_B64), (c) => c.charCodeAt(0));
const initial = el("notice").textContent;
const unsupported =
  "USB installation requires desktop Chrome or Edge. You can still save a local file under More settings.";
let settingsOnly = false;
let busy = false;

function setBusy(active) {
  busy = active;
  for (const id of ["full", "update", "fields", "go"]) el(id).disabled = active;
}

function message(text = "", error = false) {
  el("msg").textContent = text;
  el("msg").className = error ? "error" : "";
  el("msg").hidden = !text;
}

function showProgress(stage, percent) {
  el("transfer").hidden = false;
  el("stage").textContent = stage;
  el("percent").textContent = percent == null ? "" : percent + "%";
  if (percent == null) el("progress").removeAttribute("value");
  else el("progress").value = percent;
}

function refresh() {
  if (!busy) el("transfer").hidden = el("done").hidden = true;
  el("count").textContent = new TextEncoder().encode(el("ssid").value).length + " / 32 bytes";
  message(navigator.serial ? "" : unsupported, !navigator.serial);
}

function selectMode(only) {
  settingsOnly = only;
  el("full").setAttribute("aria-pressed", String(!settingsOnly));
  el("update").setAttribute("aria-pressed", String(settingsOnly));
  el("notice").textContent = only
    ? "Use this option if the board already runs this Aiways version. It will restart and briefly disconnect all devices."
    : initial;
  el("action").textContent = only ? "Apply settings" : "Install via USB";
  refresh();
}

function reveal(show) {
  el("password").type = show ? "text" : "password";
  el("eye").setAttribute("aria-label", show ? "Hide password" : "Show password");
  el("slash").toggleAttribute("hidden", !show);
}
el("eye").onclick = () => reveal(el("password").type === "password");
el("random").onclick = () => {
  const alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  el("password").value = Array.from(
    crypto.getRandomValues(new Uint8Array(18)),
    (b) => alphabet[b % alphabet.length],
  ).join("");
  reveal(true);
  refresh();
};
el("full").onclick = () => selectMode(false);
el("update").onclick = () => selectMode(true);
el("fields").oninput = refresh;
el("carrier").onchange = (event) => {
  if (!event.target.value) return;
  el("apn").value = event.target.value;
  event.target.selectedIndex = 0;
  refresh();
};

function config() {
  return encode(Object.fromEntries(keys.map((k) => [k, el(k).value])));
}

function download(name, bytes) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([bytes], { type: "application/octet-stream" }));
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
el("bin").onclick = () => download("firmware.bin", firmware);
el("save").onclick = () => {
  try {
    download("config.txt", config());
    message("Keep the file private. It contains your Wi-Fi password.");
  } catch (e) {
    message(e.message, true);
  }
};
el("open").onclick = () => el("file").click();
el("file").onchange = async () => {
  const file = el("file").files[0];
  el("file").value = "";
  if (!file) return;
  try {
    if (file.size > 512) throw Error("File too large. Select config.txt.");
    const settings = parse(
      new TextDecoder("utf-8", { fatal: true }).decode(await file.arrayBuffer()),
    );
    if (busy) return;
    validate(settings, { allowBlankPassword: true });
    for (const key of keys) el(key).value = settings[key];
    reveal(false);
    refresh();
    message(
      settings.password
        ? "Settings loaded locally. Review them before continuing."
        : "Enter a password before continuing.",
    );
  } catch (e) {
    message(e.message, true);
  }
};

window.addEventListener("beforeunload", (e) => {
  if (busy) {
    e.preventDefault();
    e.returnValue = true;
  }
});
window.addEventListener("pagehide", () => {
  for (const key of keys) {
    const field = el(key);
    if (field instanceof HTMLSelectElement)
      field.selectedIndex = [...field.options].findIndex((option) => option.defaultSelected);
    else field.value = field.defaultValue;
  }
  el("installedSsid").textContent = "";
  reveal(false);
  refresh();
});

el("go").onclick = async () => {
  if (busy) return;
  let bytes, transport;
  try {
    bytes = config();
  } catch (e) {
    message(e.message, true);
    return;
  }
  if (!navigator.serial) return message(unsupported, true);
  if (
    !settingsOnly &&
    !confirm(
      "Are you using a Waveshare ESP32-S3-A7670E-4G? This will overwrite the current ESP32 firmware and settings. Back up anything you need before continuing.",
    )
  )
    return;
  try {
    setBusy(true);
    reveal(false);
    el("done").hidden = true;
    showProgress("Select your board");
    message("Choose the serial port for your board.");
    const port = await navigator.serial.requestPort();
    message("Connecting over USB. Keep the cable plugged in until the transfer is complete.");
    showProgress("Checking ESP32 and flash");
    transport = new Transport(port, false);
    const loader = new ESPLoader({
      transport,
      baudrate: 460800,
      terminal: { clean() {}, write() {}, writeLine() {} },
    });
    await flash(loader, firmware, bytes, settingsOnly, (percent, stage) => {
      showProgress(stage, percent);
      message("Keep the USB cable connected.");
    });
    showHotspotSetup();
    showProgress(settingsOnly ? "Settings written" : "Firmware and settings written", 100);
    message();
    el("installedSsid").textContent = el("ssid").value;
    el("done").hidden = false;
    el("finished").focus();
    el("transfer").scrollIntoView({ block: "nearest" });
  } catch (e) {
    el("transfer").hidden = true;
    if (!transport && e.name === "NotFoundError") message("No port selected.");
    else
      message(
        "Transfer stopped. " +
          e.message +
          " Check HUB ON, the data cable and UART port. If needed, hold BOOT, press and release RESET, then release BOOT and try again.",
        true,
      );
  } finally {
    if (transport) await transport.disconnect().catch(() => {});
    setBusy(false);
  }
};
refresh();
