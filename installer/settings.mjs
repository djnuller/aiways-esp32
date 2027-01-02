export const keys = ["ssid", "password", "apn", "channel", "clients"];
const encoder = new TextEncoder();
export function parse(text) {
  if (encoder.encode(text).length > 512 || text.includes("\0"))
    throw Error("Choose a UTF-8 text file of 512 bytes or less.");
  const settings = Object.create(null);
  for (const line of text.replace(/^\uFEFF/, "").split(/[\r\n]/)) {
    if (!line || line.startsWith("#")) continue;
    const separator = line.indexOf("=");
    const key = line.slice(0, separator);
    if (separator < 1 || !keys.includes(key) || key in settings)
      throw Error("Unknown or duplicate field in config.txt.");
    settings[key] = line.slice(separator + 1);
  }
  return { ssid: "", password: "", apn: "", channel: "6", clients: "4", ...settings };
}

export function validate(settings, { allowBlankPassword = false } = {}) {
  const size = encoder.encode(settings.ssid).length;
  if (!size || size > 32 || /[\x00-\x1f\x7f]|^ | $/.test(settings.ssid))
    throw Error("Use a network name of 1–32 bytes with no leading or trailing spaces.");
  if (
    (!allowBlankPassword || settings.password) &&
    (!/^[\x20-\x7e]{8,63}$/.test(settings.password) || /^ | $/.test(settings.password))
  )
    throw Error(
      "Use 8–63 printable ASCII characters. Spaces are allowed only inside the password.",
    );
  if (settings.apn !== "@auto" && !/^[a-zA-Z0-9.-]{0,100}$/.test(settings.apn))
    throw Error("Use up to 100 letters (A–Z), digits, dots or hyphens for the APN.");
  if (
    !["1", "6", "11"].includes(settings.channel) ||
    !["1", "2", "3", "4"].includes(settings.clients)
  )
    throw Error("Choose a valid channel and a device limit from 1 to 4.");
}

export function encode(settings) {
  validate(settings);
  return encoder.encode(keys.map((key) => key + "=" + settings[key] + "\n").join(""));
}
