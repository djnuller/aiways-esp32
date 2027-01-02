import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { flash } from "../installer/flash.mjs";
import { parse, encode, validate } from "../installer/settings.mjs";

const settings = {
  ssid: "Mit Ø-net",
  password: "Only=a#test",
  apn: "foo.bar",
  channel: "11",
  clients: "2",
};
const raw = encode(settings);
const fw = new Uint8Array(readFileSync("firmware/firmware.bin"));
test("Round trip, Windows, UTF-8 BOM, separators", () => {
  assert.deepEqual(
    parse("\uFEFF# comment\r\n" + new TextDecoder().decode(raw).replaceAll("\n", "\r\n")),
    settings,
  );
});
test("Invalid credentials and config syntax are rejected", () => {
  for (const bad of [
    { ssid: "ø".repeat(17) },
    { password: "" },
    { password: "1234567" },
    { password: "a".repeat(64) },
    { password: "testtestå" },
    { apn: "a\nb" },
    { clients: "9" },
    { channel: "12" },
  ])
    assert.throws(() => encode({ ...settings, ...bad }));
  for (const s of ["unknown=1", "ssid=x\nssid=y", "hello", "\0"]) assert.throws(() => parse(s));
});
function fake() {
  return {
    async detectChip() {},
    async runStub() {
      this.IS_STUB = true;
    },
    chip: { CHIP_NAME: "ESP32-S3", async postConnect() {} },
    async getSecurityInfo() {
      return { parsedFlags: {}, flashCryptCnt: 0 };
    },
    async detectFlashSize() {
      return "16MB";
    },
    async readFlash(a, n) {
      return fw.subarray(a, a + n);
    },
    async writeFlash(opts) {
      this.writes = opts.fileArray.map((f) => f.address);
      assert.equal(opts.eraseAll, false);
    },
    async after(mode) {
      assert.equal(mode, "hard_reset");
    },
  };
}
test("Firmware layout and target", () => {
  assert.equal(fw[0], 0xe9);
  assert.equal(fw[0x10000], 0xe9);
  assert.equal(fw[12], 9);
  assert.equal(fw[0x1000c], 9);
  assert.ok(fw.length < 0x300000);
  const t = new DataView(fw.buffer, 0x8060);
  assert.equal(t.getUint32(4, true), 0x300000);
  assert.equal(t.getUint32(8, true), 4096);
  assert.equal(new TextDecoder().decode(fw.slice(0x806c, 0x8073)), "hotspot");
});
test("Full and settings-only writes use independent sectors", async () => {
  for (const only of [true, false]) {
    const loader = fake();
    await flash(loader, fw, raw, only, () => {});
    assert.deepEqual(loader.writes, only ? [0x300000] : [0, 0x300000]);
  }
});
test("Wrong flash, wrong image or protected board stop before writing", async () => {
  for (const override of [
    { chip: { CHIP_NAME: "ESP32" } },
    { secureDownloadMode: true },
    {
      async readFlash() {
        return new Uint8Array(256);
      },
    },
    {
      async detectFlashSize() {
        return "4MB";
      },
    },
  ]) {
    const loader = { ...fake(), ...override };
    await assert.rejects(flash(loader, fw, raw, true, () => {}));
    assert.equal(loader.writes, undefined);
  }
});

test("The blank template can be loaded but never installed", () => {
  const template = parse(readFileSync("firmware/config.example.txt", "utf8"));
  validate(template, { allowBlankPassword: true });
  assert.throws(() => encode(template));
  assert.throws(() => validate({ ...template, password: "short" }, { allowBlankPassword: true }));
});

test("Settings only refuses a previous version even with a matching partition table", async () => {
  const loader = fake();
  const previous = fw.slice();
  previous.set(new TextEncoder().encode("1.0.3"), 0x10030);
  loader.readFlash = async (address, length) => previous.slice(address, address + length);
  await assert.rejects(
    flash(loader, fw, raw, true, () => {}),
    /Full install/,
  );
  assert.equal(loader.writes, undefined);
});

test("Both pages offer the same editable internet APNs", () => {
  function options(file) {
    const html = readFileSync(file, "utf8");
    const list = html.split('id="carrier"')[1].split("</select>")[0];
    return [...list.matchAll(/<option value="([^"]+)">([^<]+)<\/option>/g)].map(([, apn, label]) => {
      validate({ ...settings, apn });
      return [apn, label];
    });
  }
  const carriers = options("installer/index.html");
  assert.equal(carriers.length, 18);
  const profiles = readFileSync("main/carrier.c", "utf8");
  for (const [apn, label] of carriers) {
    if (apn === "@auto") continue;
    const name = label.split(" · ")[0].replace(" router", "");
    assert.ok(profiles.includes(`{"${name}", "${apn}"}`), label);
  }
  assert.deepEqual(options("main/status.html"), carriers);
});

test("Progress stays below 100 until flash verification and reset finish", async () => {
  const loader = fake();
  const updates = [];
  loader.writeFlash = async ({ reportProgress }) => {
    reportProgress(0, 1, 2);
    reportProgress(0, 2, 2);
    reportProgress(1, 1, 1);
    throw Error("Verification failed");
  };
  await assert.rejects(flash(loader, fw, raw, false, (...args) => updates.push(args)), /Verification/);
  assert.deepEqual(updates, [
    [25, "Writing firmware"],
    [50, "Verifying firmware"],
    [99, "Verifying settings"],
  ]);
});
