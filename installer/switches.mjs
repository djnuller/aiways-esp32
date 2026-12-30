// Diagram only. No switch setting is saved or sent to the device.
const el = (id) => document.getElementById(id);
const HOTSPOT = "0010";
const USB_SETUP = "0110";
export function showHotspotSetup() {
  drawPins(HOTSPOT);
}
const pins = [...document.querySelectorAll("[data-pin]")];
function drawPins(bits) {
  pins.forEach((pin, i) => {
    const on = bits[i] === "1";
    pin.setAttribute("aria-checked", String(on));
    pin.querySelector("span").textContent = on ? "ON" : "OFF";
  });
  el("hotspot").setAttribute("aria-pressed", String(bits === HOTSPOT));
  el("usbSetup").setAttribute("aria-pressed", String(bits === USB_SETUP));
  const advice = [];
  if (bits[0] === "1") advice.push("Turn CAM off to save power.");
  if (bits[2] === "0") advice.push("Turn 4G on to power the modem.");
  if (bits[3] === "1") advice.push("Turn USB off to connect the modem to the ESP32.");
  if (bits[1] === "1")
    advice.push("HUB is on for USB installation. Switch it off for standalone use.");
  else if (bits === HOTSPOT)
    advice.push(
      "Hotspot setup matches. Only switch 3 should be up. For USB installation, also turn HUB on.",
    );
  else advice.push("Turn HUB on when installing over USB.");
  el("dipStatus").textContent = advice.join(" ");
  el("dipStatus").classList.toggle("warning", ![HOTSPOT, USB_SETUP].includes(bits));
}
el("hotspot").onclick = () => drawPins(HOTSPOT);
el("usbSetup").onclick = () => drawPins(USB_SETUP);
for (const pin of pins) {
  pin.onclick = () => {
    const isOn = pin.getAttribute("aria-checked") === "true";
    pin.setAttribute("aria-checked", String(!isOn));
    const bits = pins.map((button) => (button.getAttribute("aria-checked") === "true" ? "1" : "0"));
    drawPins(bits.join(""));
  };
}
showHotspotSetup();
