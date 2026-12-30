import {ESPLoader, Transport} from "esptool-js";
import {parse,encode,keys,flash} from "./settings.mjs";

const el = id => document.getElementById(id);
const firmware = Uint8Array.from(atob(FIRMWARE_B64), c => c.charCodeAt(0));
const initial = el("notice").textContent;
const unsupported = "USB installation requires desktop Chrome or Edge. You can still save a local file under More settings.";
let update = false, busy = false;

function message(text="", error=false) {
  el("msg").textContent = text;
  el("msg").className = error ? "error" : "";
  el("msg").hidden = !text;
}
function refresh() {
  el("count").textContent = new TextEncoder().encode(el("ssid").value).length + " / 32 bytes";
  message(navigator.serial ? "" : unsupported, !navigator.serial);
}
function mode(only) {
  update = only;
  el("full").setAttribute("aria-pressed", String(!update));
  el("update").setAttribute("aria-pressed", String(update));
  el("notice").textContent = only ? "Use this option if the board already runs this Aiways version. It will restart and briefly disconnect all devices." : initial;
  el("action").textContent = only ? "Apply settings" : "Install via USB";
  refresh();
}
function reveal(show) {
  el("password").type = show ? "text" : "password";
  el("eye").setAttribute("aria-label",show ? "Hide password" : "Show password");
  el("slash").toggleAttribute("hidden", !show);
}
el("eye").onclick = () => reveal(el("password").type === "password");
el("random").onclick = () => {
  const alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  el("password").value = Array.from(crypto.getRandomValues(new Uint8Array(18)), b => alphabet[b%32]).join("");
  reveal(true);
  refresh();
};
el("full").onclick = () => mode(false);
el("update").onclick = () => mode(true);
el("fields").oninput = refresh;

function config() {
  return encode(Object.fromEntries(keys.map(k => [k, el(k).value])));
}
function download(name, bytes) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([bytes], {type:"application/octet-stream"}));
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
el("bin").onclick = () => download("firmware.bin", firmware);
el("save").onclick = () => {
  try { download("config.txt",config()); message("Keep the file private. It contains your Wi-Fi password."); }
  catch(e) { message(e.message,true); }
};
el("open").onclick = () => el("file").click();
el("file").onchange = async () => {
  const f = el("file").files[0];
  el("file").value = "";
  if (!f) return;
  try {
    if (f.size > 512) throw Error("File too large. Select config.txt.");
    const c = parse(new TextDecoder("utf-8",{fatal:true}).decode(await f.arrayBuffer()));
    if (busy) return;
    if (c.password) encode(c);
    else encode({...c, password:"check-only"});
    for (const k of keys) el(k).value = c[k];
    reveal(false);
    refresh();
    message(c.password ? "Settings loaded locally. Review them before continuing." : "Enter a password before continuing.");
  } catch(e) {message(e.message,true);}
};
window.addEventListener("beforeunload", e => {
  if (busy) {e.preventDefault(); e.returnValue = true;}
});
window.addEventListener("pagehide", () => {for (const k of keys) el(k).value = el(k).defaultValue || (k==="channel"?"6":k==="clients"?"4":"");reveal(false);refresh();});
el("go").onclick = async () => {
  if (busy) return;
  let bytes, transport;
  try { bytes = config(); } catch(e) {message(e.message,true);return;}
  if (!navigator.serial) return message(unsupported,true);
  if (!update && !confirm("Are you using a Waveshare ESP32-S3-A7670E-4G? This will overwrite the current ESP32 firmware and settings. Back up anything you need before continuing.")) return;
  try {
    busy = true;
    for (const id of ["full","update","fields","go"]) el(id).disabled = true;
    reveal(false);
    el("progress").value = 0;
    message("Choose the serial port for your board.");
    const port = await navigator.serial.requestPort();
    message("Connecting over USB. Keep the cable plugged in until the transfer is complete.");
    transport = new Transport(port,false);
    const loader = new ESPLoader({transport,baudrate:460800,terminal:{clean(){},write(){},writeLine(){}}});
    await flash(loader,firmware,bytes,update, percent => {
      el("progress").hidden = false;
      el("progress").value = percent;
      message("Writing and verifying files … " + percent + " %");
    });
    drawPins("0010");
    message("Transfer verified. Power off completely. Set 1 CAM OFF, 2 HUB OFF, 3 4G ON and 4 USB OFF. Power on again. Your Wi-Fi network will appear once the modem has a 4G connection.");
  } catch(e) {
    if (e.name === "NotFoundError") message("No port selected.");
    else message("Transfer stopped. " + e.message + " Check HUB ON, the data cable and UART port. If needed, hold BOOT, press and release RESET, then release BOOT and try again.",true);
  } finally {
    if (transport) await transport.disconnect().catch(()=>{});
    busy = false;
    el("progress").hidden = true;
    for (const id of ["full","update","fields","go"]) el(id).disabled = false;
  }
};
refresh();

// These are the user's observations, never GPIO commands or firmware settings.
const pins = [...document.querySelectorAll("[data-pin]")];
function drawPins(bits) {
  pins.forEach((pin,i) => {
    const on = bits[i] === "1";
    pin.setAttribute("aria-checked", String(on));
    pin.querySelector("span").textContent = on ? "ON" : "OFF";
  });
  el("hotspot").setAttribute("aria-pressed", String(bits === "0010"));
  el("usbSetup").setAttribute("aria-pressed", String(bits === "0110"));
  const advice = [];
  if (bits[0] === "1") advice.push("Turn CAM off to save power.");
  if (bits[2] === "0") advice.push("Turn 4G on to power the modem.");
  if (bits[3] === "1") advice.push("Turn USB off to connect the modem to the ESP32.");
  if (bits[1] === "1") advice.push("HUB is on for USB installation. Switch it off for standalone use.");
  else if (bits === "0010") advice.push("Hotspot setup matches. Only switch 3 should be up. For USB installation, also turn HUB on.");
  else advice.push("Turn HUB on when installing over USB.");
  el("dipStatus").textContent = advice.join(" ");
  el("dipStatus").classList.toggle("warning",!["0010","0110"].includes(bits));
}
el("hotspot").onclick = () => drawPins("0010");
el("usbSetup").onclick = () => drawPins("0110");
for (const pin of pins) {
  pin.onclick = () => drawPins(pins.map(p => (p.getAttribute("aria-checked") === "true") !== (p === pin) ? "1" : "0").join(""));
}
drawPins("0010");
