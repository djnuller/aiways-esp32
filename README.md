# Aiways ESP32

**English guide** · [Dansk vejledning](README.da.md)

[Open the installer](https://aiways-esp32.jesperdsj.dk) · [Download the offline kit](https://github.com/djnuller/aiways-esp32/releases/latest) · [Firmware source](main/) · [Website source](installer/) · [Hosting](compose.yaml)

Turn a **Waveshare ESP32-S3-A7670E-4G with 16 MB of flash** into a portable Wi-Fi hotspot. The ESP32 connects to the A7670E modem over USB using PPP. It shares the mobile IPv4 connection with up to four devices over 2.4 GHz WPA2 Wi-Fi using DHCP and NAPT. The network name is visible before the modem connects, even without a SIM.

**Beta.** This project has been built and tested in software. USB flashing, modem behaviour and internet sharing still need testing on a physical board. This independent firmware has no Waveshare admin page or RGB status indicator. It does not support SIM7670G.

## Version 1.0.4

**Upgrading from an earlier version** requires **Full install**. Have the SSID, password and APN ready or load your saved config.txt. **100% · Transfer verified** means the USB writes passed verification. Follow the switch instructions and join your Wi-Fi, even if your phone warns about missing internet.

### Local status and APN

1. Visit [http://192.168.4.1/](http://192.168.4.1/) while connected to the board. The page checks the modem, SIM, signal at setup, registration and mobile link every three seconds. **4G sharing ready** means PPP is up and IPv4 forwarding is enabled. Check internet access by opening a website with phone data turned off.
2. Keep `@auto`, enter your SIM's **internet APN** or insert a suggestion below the field. Check the actual plan, especially for routers and private APNs. The host network alone cannot identify the correct profile. MMS, proxy, MCC and MNC fields are unused.
3. On the running board, hold **BOOT** while clicking **Save APN & restart**. Release it when the page confirms the save. Do not press RESET during this step. Wi-Fi drops briefly. Rejoin it and check the new status.
4. To remove an override, clear the field and save again. The board restores the USB APN. A blank USB APN leaves the modem's stored profile untouched. An override survives power cycles and USB settings changes with the same APN. A different USB APN or Full install clears it.

All connected clients can read the network code, recognized provider and APN over local HTTP. The page never returns the Wi-Fi password. Only the board receives requests from this page. The APN can also appear in the USB serial log. Keep logs private.

### Danish APN suggestions

**Automatic search** is the default for new installs. Select `@auto` in the APN field. The board searches on connection and when reconnecting after mobile link loss. There is no ongoing monitoring of an established link.

1. After Danish LTE home registration (238), try the last confirmed APN for this SIM first. Next, try the [local profile for one of 17 providers](main/carrier.c) or the modem's current profile if neither a saved APN nor a suggestion exists.
2. If setup, dial-up, PPP negotiation or the internet check fails, try the next APN. The table contains six distinct standard APNs. Each is tried at most once per search. The Danish search requires a confirmed network code and home registration.
3. The [local page](http://192.168.4.1/) shows attempt number, APN and result. **Saved** means a previously verified choice, **SIM** a provider match, **Modem** the current profile and **Fallback** another candidate. **Verified · saved for this SIM** confirms both the check and local storage. A working connection can still be used without a readable card number, named APN or writable storage.
4. A complete search may take several minutes. On exhaustion the board tries to restore a readable, simple IPv4 profile. The modem may otherwise retain the last attempt. Wi-Fi and local controls remain available. Enter the provider's APN or save `@auto` again to retry.

A manual APN takes priority and persists across SIM swaps. A blank USB APN keeps the modem profile. Both disable search, card lookup and connectivity checks. Power off before changing the SIM.

#### Privacy and data usage

In automatic mode the board reads the network code, provider label and SIM card number (ICCID) locally via [SIMCom AT commands](https://files.waveshare.com/wiki/A7670E-Cat-1-GNSS-HAT/A76XX_Series_AT_Command_Manual_V1.09.pdf#page=154). ESP32 flash holds a board-salted hash and working APN for up to four SIMs. The card number is never shown on the page or sent to a server. A new **Full install** clears the ESP32 history.

After PPP connects the board tries a TCP connection to Cloudflare (1.1.1.1) and if needed Google (8.8.8.8) on port 443. These checks use a small amount of mobile data and expose the mobile public IP address to the services. The board sends no HTTP request, DNS query or other application payload. Reaching either endpoint passes the check. Private networks may block both endpoints, and successful checks cannot guarantee DNS or any specific site works.

eesy, Nettalk, HALLO, Duka/dukaTALE and Flexii are recognized by name without a fixed APN. SIM labels can reflect the host network. Check your subscription if automatic selection fails.

YouSee, Telenor and UnoTel use third-party references. Some links below are mobile setup guides. The OiSTER suggestion is for routers. Confirm the APN for your subscription with the provider.

| SIM | Internet APN |
|---|---|
| [3](https://www.3.dk/business/hjalp/vejledninger/apple/iphone-13-pro-ios-18/netvaerk-og-forbindelser/opsaet-telefonen-til-internet/) | `data.tre.dk` |
| [Altibox](https://www.altibox.dk/kundeservice/telefoni/mobil) | `internet` |
| [Call me](https://www.callme.dk/kundeservice/din-mobiltablet/mms-problemer/) | `websp` |
| [CBB](https://www.cbb.dk/hjaelp/mobiltelefon/opsatning-og-funktioner/opsaet-mms-og-internet/apn-indstillinger-til-android) | `internet` |
| [GreenSpeak](https://greenspeak.dk/faq/apn-indstillinger-for-internet-og-mms/) | `internet` |
| [Greentel](https://www.greentel.dk/hjaelp-og-spoergsmaal/internet-opsaetning/opsaetningsguide-til-ios/) | `websp` |
| [Lebara](https://www.lebara.dk/da/help.html) | `internet` |
| [Lyca Mobile](https://www.lycamobile.dk/da/how-to/what-are-lycamobile-denmark-apn-settings/) | `data.lycamobile.dk` |
| [Norlys](https://norlys.dk/kundeservice/mobil/mms-problemer/) | `www.internet.mtelia.dk` |
| [OiSTER router](https://www.oister.dk/hjalp/internet-support/opsatning-af-router/) | `bredband.oister.dk` |
| [Relatel](https://www.relatel.dk/supportblog/opsaetning-mms-internet) | `internet` |
| [TDC](https://tdc.dk/da/kundeservice/mobil/opsaetning-af-mms-og-internet-apn) | `internet` |
| [Telenor](https://chromium.googlesource.com/chromiumos/platform/shill/+/master/mobile_operator_db/serviceproviders.prototxt#3893) | `internet` |
| [Telmore](https://www.telmore.dk/hjaelp/tekniske-problemer/mms-fejler) | `internet` |
| [UnoTel](https://chromium.googlesource.com/chromiumos/platform/shill/+/master/mobile_operator_db/serviceproviders.prototxt#3857) | `internet` |
| [Waoo Mobil](https://mobil.waoo.dk/hjaelp-og-spoergsmaal/internet-opsaetning/opsaetningsguide-til-android/) | `websp` |
| [YouSee](https://www.mxwiki.com/dk/apn-yousee-dk) | `internet` |

[Simulator and instructions](tests/qemu/) · [Test report and logs](tests/qemu/results/)

## Installation

1. Back up the current firmware and any settings you need. **Full install** overwrites the ESP32 program, partition table and settings.
2. Power down the board, including any battery. Connect the LTE antenna and insert an active data SIM with the PIN lock disabled. Set the physical switches to the **USB installation** column below. Connect the computer using a USB-C data cable.
3. Open the installer in desktop Chrome or Edge. Choose your network name and a unique password. Use `@auto` for Danish SIMs, leave the APN blank to keep the current modem setting, or enter your carrier’s APN. An earlier APN may remain in modem memory.
4. Choose **Full install → Install via USB** and select the ESP32 UART port. The installer checks the chip and flash size. Check the modem label yourself. Leave the cable connected until the transfer is verified.
5. Turn off all power. Set the switches to **Hotspot use** and power the board back on. Connect to the new Wi-Fi network. To test it, turn off mobile data on your phone and open a website.

Use **Settings only → Apply settings** to change the configuration later with the same firmware version. Use the USB installation switch positions for this step, then switch back to hotspot use. The board restarts. Enter the Wi-Fi password again, or load your saved file under **More settings**.

### DIP switches

With the ON marking at the top, move a switch **up toward ON** or **down away from ON**. Follow the labels on your board if the order differs.

| Physical switch | USB installation | Hotspot use |
|---|---|---|
| 1 · CAM | OFF ↓ | OFF ↓ |
| 2 · HUB | ON ↑ | OFF ↓ |
| 3 · 4G | ON ↑ | **ON ↑** |
| 4 · USB | OFF ↓ | OFF ↓ |

For standalone use, **only switch 3 is up**. HUB powers the USB hub used for installation. USB selects the modem connection. OFF lets the ESP32 use the modem. The interactive diagram gives local guidance only. The browser cannot move or sense the switches. No switch values are written to the board or saved in config.txt. See [Waveshare’s hardware FAQ](https://docs.waveshare.com/ESP32-S3-A7670E-4G/FAQ).

### Offline installation

Extract the ZIP file and open `Install.html` in desktop Chrome or Edge. The installer includes the firmware. Fill in the fields directly or edit `config.txt`, save as UTF-8 and choose **More settings → Load config.txt**.

```ini
ssid=Aiways-4G
password=
apn=@auto
channel=6
clients=4
```

Set a password before installation. The SSID must be 1–32 bytes. Use 8–63 printable ASCII characters for the password. Neither field accepts leading or trailing spaces. A manual APN accepts up to 100 letters A–Z, digits, dots and hyphens. Choose channel 1, 6 or 11 and 1–4 clients. Invalid or missing settings advertise a locked **Aiways-Setup-USB** with a random password. Use USB to repair the settings. This fallback has no local page or mobile connection.

For manual installation with esptool 5, verify the board model and replace PORT with the serial port. Run this from the extracted folder after filling in config.txt.

```sh
esptool --chip esp32s3 --port PORT write-flash 0x0 firmware.bin 0x300000 config.txt
```

The bootloader, partition table and app are combined in firmware.bin. At startup the app reads the text from the separate 4 KiB settings partition. Editing a local file requires another transfer. No SD card is needed.

### Troubleshooting

- **No serial port?** Check HUB ON, the USB data cable, the USB-to-UART driver and other open serial programs. Hold BOOT, press and release RESET, then release BOOT.
- **No Wi-Fi?** Check power, version, 2.4 GHz reception and the serial log. Look for Aiways-Setup-USB.
- **Wi-Fi without internet?** Visit the local status page. Check the SIM in a phone, signal, APN, antenna and the switches. The modem driver expects USB VID/PID 1e0e:9011 on interface 5 and home network registration. Roaming and APNs requiring separate login credentials are unsupported.
- **Lost connection?** Wi-Fi stays up while waiting for the modem and during modem recovery. If retries stop, fix the reported issue and power cycle. For diagnostic output, enable HUB, connect UART at 115200 baud and restart. [Waveshare’s original firmware](https://docs.waveshare.com/ESP32-S3-A7670E-4G/Firmware) is available separately.

## Privacy

The installer is one HTML file. It uses no accounts, analytics, cookies, external scripts, form submissions or browser storage. Settings go to the board over Web Serial. A Content Security Policy blocks JavaScript network requests. Inspect the Network tab in your browser or run the offline kit.

The server processes your IP address to deliver the page. Nginx access logs and container logging are disabled. The site's HTTP and HTTPS routers disable Traefik access logs, metrics and tracing. External services such as DNS and links you choose to open on GitHub are outside the project's control. Your browser may keep history or offer to save passwords. Both the local config.txt and the board’s configuration partition contain the password in plain text. Share the blank template only.

The firmware has no analytics, update server or automatic speed test. Internet usage counts against your mobile plan. DHCP offers 1.1.1.1 before mobile service is available or if the carrier supplies no DNS. Rejoin Wi-Fi after connection to receive the carrier DNS if available.

## Build and test

- Use [ESP-IDF v5.5.7](https://github.com/espressif/esp-idf/releases/tag/v5.5.7) for ESP32-S3, Python 3.11 and esptool 4.14 for the firmware build. Activate the ESP-IDF environment and run `./firmware/build.sh` from a clean checkout. It writes the merged image to `firmware/firmware.bin`. The IDF reproducible build setting is enabled. [Components](components/) contains the USB and modem dependencies with explicit CMake requirements.
- With Node.js 22, run `npm ci`, `npm test` and `npm run build`. Open `dist/index.html`. The build embeds the firmware, styles, illustration and JavaScript. Docker uses the checked-in binary.
- Test the firmware settings parser on the host with `cc -std=c17 -Wall -Wextra -Werror -I main main/config.c tests/config.c -o /tmp/aiways-config-test && /tmp/aiways-config-test`.
- Dokploy uses [compose.yaml](compose.yaml), [Dockerfile](Dockerfile) and [nginx.conf](nginx.conf). Set your own domain and network if self-hosting. Web Serial requires a secure context.

## License

The project's firmware source, illustration and website are open source under [Apache 2.0](LICENSE). See [NOTICE](NOTICE) and [third-party licenses](THIRD_PARTY.txt). Espressif distributes parts of its [Wi-Fi](https://github.com/espressif/esp32-wifi-lib) and [PHY](https://github.com/espressif/esp-phy-lib) software as compiled libraries. SIMCom’s internal modem firmware comes with the hardware. Source for these parts is unavailable here.

Made with Astra 6.3-high
