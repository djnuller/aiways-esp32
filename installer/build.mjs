import { build } from "esbuild";
import { readFileSync as read, writeFileSync, mkdirSync } from "node:fs";
import { createHash } from "node:crypto";
const firmware = read("firmware/firmware.bin");
// The ESP-IDF app descriptor starts 32 bytes into the factory app partition.
const descriptor = 0x10000 + 32;
if (firmware.readUInt32LE(descriptor) !== 0xabcd5432) throw Error("Missing ESP-IDF app descriptor");
const version = firmware.toString("utf8", descriptor + 16, descriptor + 48).split("\0")[0];
if (!/^\d+\.\d+\.\d+$/.test(version)) throw Error("Invalid firmware version");
const js = (
  await build({
    entryPoints: ["installer/app.mjs"],
    write: false,
    bundle: true,
    platform: "browser",
    target: "es2022",
    minify: true,
    legalComments: "inline",
    define: { FIRMWARE_B64: JSON.stringify(firmware.toString("base64")) },
  })
).outputFiles[0].text;

let doc = read("installer/index.html", "utf8");
for (const [k, v] of Object.entries({
  VERSION: version,
  CSS: read("installer/style.css", "utf8"),
  BOARD: read("installer/board.svg", "utf8"),

  JS: js,
}))
  doc = doc.replaceAll("@@" + k + "@@", () => v);
// CSP hashes include the whitespace around the inline script.
const inlineScript = doc.split("<script>")[1].split("</script>")[0];
const hash = createHash("sha256").update(inlineScript).digest("base64");
doc = doc.replace("@@HASH@@", hash);
mkdirSync("dist", { recursive: true });
writeFileSync("dist/index.html", doc);
console.log("firmware.bin SHA-256", createHash("sha256").update(firmware).digest("hex"));
