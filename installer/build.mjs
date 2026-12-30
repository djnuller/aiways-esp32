import {build} from "esbuild";
import {readFileSync as read, writeFileSync, mkdirSync} from "node:fs";
import {createHash} from "node:crypto";
const firmware = read("firmware/firmware.bin");
const js = (await build({
  entryPoints:["installer/app.mjs"],write:false,bundle:true,platform:"browser",target:"es2022",
  minify:true,legalComments:"inline",define:{FIRMWARE_B64:JSON.stringify(firmware.toString("base64"))}
})).outputFiles[0].text;
const hash = createHash("sha256").update(js).digest("base64");
let doc = read("installer/index.html","utf8");
for (const [k,v] of Object.entries({CSS:read("installer/style.css","utf8"), BOARD:read("installer/board.svg","utf8"), HASH:hash, JS:js}))
  doc = doc.replace("@@"+k+"@@", () => v);
mkdirSync("dist",{recursive:true});
writeFileSync("dist/index.html",doc);
console.log("firmware.bin SHA-256",createHash("sha256").update(firmware).digest("hex"));
