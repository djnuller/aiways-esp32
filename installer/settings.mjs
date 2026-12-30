export const keys = ["ssid", "password", "apn", "channel", "clients"];
const enc = new TextEncoder();
export function parse(text) {
  if (enc.encode(text).length > 512 || text.includes("\0")) throw Error("Choose a UTF-8 text file of 512 bytes or less.");
  const c = Object.create(null);
  for (const line of text.replace(/^\uFEFF/, "").split(/[\r\n]/)) {
    if (!line || line.startsWith("#")) continue;
    const i = line.indexOf("=");
    const k = line.slice(0, i);
    if (i < 1 || !keys.includes(k) || k in c) throw Error("Unknown or duplicate field in config.txt.");
    c[k] = line.slice(i+1);
  }
  return {ssid:"", password:"", apn:"", channel:"6", clients:"4", ...c};
}

export function encode(c) {
  const size = enc.encode(c.ssid).length;
  if (!size || size > 32 || /[\x00-\x1f\x7f]|^ | $/.test(c.ssid))
    throw Error("Use a network name of 1–32 bytes with no leading or trailing spaces.");
  if (!/^[\x20-\x7e]{8,63}$/.test(c.password) || /^ | $/.test(c.password))
    throw Error("Use 8–63 printable ASCII characters. Spaces are allowed only inside the password.");
  if (!/^[a-zA-Z0-9.-]{0,100}$/.test(c.apn))
    throw Error("Use up to 100 letters (A–Z), digits, dots or hyphens for the APN.");
  if (!["1","6","11"].includes(c.channel) || !["1","2","3","4"].includes(c.clients))
    throw Error("Choose a valid channel and a device limit from 1 to 4.");
  return enc.encode(keys.map(k => k + "=" + c[k] + "\n").join(""));
}

export async function flash(loader, image, config, update, progress) {
  // Check protection in ROM before uploading the temporary flasher stub.
  await loader.detectChip();
  if (loader.chip.CHIP_NAME !== "ESP32-S3") throw Error("The selected device is not an ESP32-S3.");
  const security = await loader.getSecurityInfo();
  if (loader.secureDownloadMode || security.parsedFlags.SECURE_BOOT_EN || security.flashCryptCnt)
    throw Error("Protected flash detected. Installation stopped.");
  await loader.chip.postConnect(loader);
  await loader.runStub();
  if (!loader.IS_STUB) throw Error("The USB flasher did not start.");
  if (loader.romBaudrate !== loader.baudrate) await loader.changeBaud();
  if (await loader.detectFlashSize() !== "16MB") throw Error("This installer requires a board with 16 MB of flash.");
  const fileArray = [];
  if (update) {
    // Match the exact partition table and app descriptor before writing only settings.
    for (const addr of [0x8000, 0x10000]) {
      const current = await loader.readFlash(addr, 256);
      if (current.length !== 256 || !current.every((v,i) => v === image[addr+i]))
        throw Error("This firmware version was not found. Choose Full install first.");
    }
  } else {
    fileArray.push({address:0, data:image});
  }
  fileArray.push({address:0x300000, data:config});
  await loader.writeFlash({
    fileArray, compress:true, eraseAll:false, flashSize:"keep", flashMode:"keep", flashFreq:"keep",
    reportProgress:(file, n, total) => progress(Math.min(99, Math.round(100*(file+n/total)/fileArray.length)))
  });
  await loader.after("hard_reset");
}
