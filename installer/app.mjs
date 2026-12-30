import {ESPLoader, Transport} from "esptool-js";
import {parse,encode,keys,flash} from "./settings.mjs";

const el = id => document.getElementById(id);
const firmware = Uint8Array.from(atob(FIRMWARE_B64), c => c.charCodeAt(0));
const initial = el("notice").textContent;
const unsupported = "USB-installation kræver Chrome eller Edge på en computer. Du kan stadig gemme en konfigurationsfil under Flere indstillinger.";
let update = false, busy = false;

function message(text="", error=false) {
  el("msg").textContent = text;
  el("msg").className = error ? "error" : "";
  el("msg").hidden = !text;
}
function refresh() {
  el("count").textContent = new TextEncoder().encode(el("ssid").value).length + " / 32 byte";
  message(navigator.serial ? "" : unsupported, !navigator.serial);
}
function mode(only) {
  update = only;
  el("full").setAttribute("aria-pressed", String(!update));
  el("update").setAttribute("aria-pressed", String(update));
  el("notice").textContent = only ? "Opdatér et board med denne version af Aiways. Det genstarter, og tilsluttede enheder mister kortvarigt forbindelsen." : initial;
  el("action").textContent = only ? "Overfør indstillinger" : "Installér via USB";
  refresh();
}
function reveal(show) {
  el("password").type = show ? "text" : "password";
  el("eye").setAttribute("aria-label",show ? "Skjul kodeord" : "Vis kodeord");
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
  try { download("config.txt",config()); message("Gem filen privat. Den indeholder dit Wi-Fi-kodeord."); }
  catch(e) { message(e.message,true); }
};
el("open").onclick = () => el("file").click();
el("file").onchange = async () => {
  const f = el("file").files[0];
  el("file").value = "";
  if (!f) return;
  try {
    if (f.size > 512) throw Error("Filen er for stor. Vælg config.txt.");
    const c = parse(new TextDecoder("utf-8",{fatal:true}).decode(await f.arrayBuffer()));
    if (busy) return;
    if (c.password) encode(c);
    else encode({...c, password:"check-only"});
    for (const k of keys) el(k).value = c[k];
    reveal(false);
    refresh();
    message(c.password ? "Indstillingerne er læst lokalt. Kontrollér dem før overførsel." : "Indtast et kodeord før overførsel.");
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
  if (!update && !confirm("Har du et Waveshare ESP32-S3-A7670E-4G? Installationen overskriver ESP32-programmet og dets indstillinger. Fortsæt kun, hvis du har gemt det, du skal bruge.")) return;
  try {
    busy = true;
    for (const id of ["full","update","fields","go"]) el(id).disabled = true;
    reveal(false);
    el("progress").value = 0;
    message("Vælg boardets serielle port i browseren.");
    const port = await navigator.serial.requestPort();
    message("Opretter USB-forbindelse. Lad kablet sidde, til installationen er færdig.");
    transport = new Transport(port,false);
    const loader = new ESPLoader({transport,baudrate:460800,terminal:{clean(){},write(){},writeLine(){}}});
    await flash(loader,firmware,bytes,update, percent => {
      el("progress").hidden = false;
      el("progress").value = percent;
      message("Overfører og kontrollerer filer … " + percent + " %");
    });
    message("Overførslen er bekræftet. Sluk helt, og tænd igen med 4G ON og USB OFF. Når 4G er klar, kan du finde dit Wi-Fi på telefonen.");
  } catch(e) {
    if (e.name === "NotFoundError") message("Der blev ikke valgt en port.");
    else message("Overførslen blev afbrudt. " + e.message + " Kontrollér datakablet og UART-porten. Hold evt. BOOT inde, tryk og slip RESET, og slip BOOT. Prøv igen.",true);
  } finally {
    if (transport) await transport.disconnect().catch(()=>{});
    busy = false;
    el("progress").hidden = true;
    for (const id of ["full","update","fields","go"]) el(id).disabled = false;
  }
};
refresh();
