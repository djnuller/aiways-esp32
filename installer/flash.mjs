// Addresses are defined by the ESP-IDF bootloader and partitions.csv.
const PARTITION_TABLE = 0x8000;
const FACTORY_APP = 0x10000;
const SETTINGS = 0x300000;

async function connect(loader) {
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
  if ((await loader.detectFlashSize()) !== "16MB")
    throw Error("This installer requires a board with 16 MB of flash.");
}

// Compare the partition entries and app identity before a settings-only write.
async function checkInstalledVersion(loader, image) {
  for (const addr of [PARTITION_TABLE, FACTORY_APP]) {
    const current = await loader.readFlash(addr, 256);
    if (current.length !== 256 || !current.every((v, i) => v === image[addr + i]))
      throw Error("This firmware version was not found. Choose Full install first.");
  }
}

export async function flash(loader, image, config, settingsOnly, progress) {
  await connect(loader);
  const fileArray = [];
  if (settingsOnly) {
    await checkInstalledVersion(loader, image);
  } else {
    fileArray.push({ address: 0, data: image });
  }
  fileArray.push({ address: SETTINGS, data: config });
  await loader.writeFlash({
    fileArray,
    compress: true,
    eraseAll: false,
    flashSize: "keep",
    flashMode: "keep",
    flashFreq: "keep",
    reportProgress: (file, n, total) => {
      const part = fileArray[file].address === SETTINGS ? "settings" : "firmware";
      const percent = Math.round((100 * (file + n / total)) / fileArray.length);
      progress(Math.min(99, percent), (n >= total ? "Verifying " : "Writing ") + part);
    },
  });
  await loader.after("hard_reset");
}
