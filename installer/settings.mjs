export const keys = ["ssid", "password", "apn", "channel", "clients"];
const enc = new TextEncoder();
export function parse(text) {
  if (enc.encode(text).length > 512 || text.includes("\0")) throw Error("Filen skal være en lille UTF-8-tekstfil på højst 512 byte.");
  const c = Object.create(null);
  for (const line of text.replace(/^\uFEFF/, "").split(/[\r\n]/)) {
    if (!line || line.startsWith("#")) continue;
    const i = line.indexOf("=");
    const k = line.slice(0, i);
    if (i < 1 || !keys.includes(k) || k in c) throw Error("Ukendt eller gentaget felt i config.txt.");
    c[k] = line.slice(i+1);
  }
  return {ssid:"", password:"", apn:"", channel:"6", clients:"4", ...c};
}

export function encode(c) {
  const size = enc.encode(c.ssid).length;
  if (!size || size > 32 || /[\x00-\x1f\x7f]|^ | $/.test(c.ssid))
    throw Error("Vælg et netværksnavn på 1–32 byte uden mellemrum i starten eller slutningen.");
  if (!/^[\x20-\x7e]{8,63}$/.test(c.password) || /^ | $/.test(c.password))
    throw Error("Brug 8–63 synlige ASCII-tegn uden æ, ø eller å. Mellemrum må kun stå inde i kodeordet.");
  if (!/^[a-zA-Z0-9.-]{0,100}$/.test(c.apn))
    throw Error("APN må højst fylde 100 tegn og kun indeholde a–z, A–Z, tal, punktum og bindestreg.");
  if (!["1","6","11"].includes(c.channel) || !["1","2","3","4"].includes(c.clients))
    throw Error("Vælg en gyldig kanal og et antal enheder mellem 1 og 4.");
  return enc.encode(keys.map(k => k + "=" + c[k] + "\n").join(""));
}

export async function flash(loader, image, config, update, progress) {
  await loader.main();
  if (loader.chip.CHIP_NAME !== "ESP32-S3") throw Error("Porten tilhører ikke en ESP32-S3.");
  const security = await loader.getSecurityInfo();
  if (loader.secureDownloadMode || security.parsedFlags.SECURE_BOOT_EN || security.flashCryptCnt)
    throw Error("Boardet har aktiv flashbeskyttelse. Installationen er stoppet.");
  if (await loader.detectFlashSize() !== "16MB") throw Error("Forventer et board med 16 MB flash.");
  const fileArray = [];
  if (update) {
    // Match the exact partition table and app descriptor before writing only settings.
    for (const addr of [0x8000, 0x10000]) {
      const current = await loader.readFlash(addr, 256);
      if (current.length !== 256 || !current.every((v,i) => v === image[addr+i]))
        throw Error("Denne firmware blev ikke fundet. Vælg Ny installation først.");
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
