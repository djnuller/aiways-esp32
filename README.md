# Aiways ESP32

**English guide** · [Dansk vejledning](README.da.md)

[Open the installer](https://aiways-esp32.jesperdsj.dk) · [Download the offline kit](https://github.com/djnuller/aiways-esp32/releases/latest) · [Firmware source](main/) · [Website source](installer/) · [Hosting](compose.yaml)

Turn a **Waveshare ESP32-S3-A7670E-4G with 16 MB of flash** into a portable Wi-Fi hotspot. The ESP32 connects to the A7670E modem over USB using PPP. It shares the mobile IPv4 connection with up to four devices over 2.4 GHz WPA2 Wi-Fi using DHCP and NAPT. The network appears once the modem receives an IP address.

**Beta.** This project has been built and tested in software. USB flashing, modem behaviour and internet sharing still need testing on a physical board. This independent firmware has no Waveshare admin page or RGB status indicator. It does not support SIM7670G.

## Version 1.0.1

If the USB modem disconnects while the hotspot is running, the ESP32 schedules a restart after five seconds. This restores service in the simulated fast reconnect case. Wi-Fi clients briefly lose connectivity.

**Upgrading from 1.0.0** requires **Full install**. Have your SSID, password and APN ready or load your saved config.txt before installing. Settings only requires a matching firmware version.

[Simulator and instructions](tests/qemu/) · [Test report and logs](tests/qemu/results/)

## Installation

1. Back up the current firmware and any settings you need. **Full install** overwrites the ESP32 program, partition table and settings.
2. Power down the board, including any battery. Connect the LTE antenna and insert an active data SIM with the PIN lock disabled. Set the physical switches to the **USB installation** column below. Connect the computer using a USB-C data cable.
3. Open the installer in desktop Chrome or Edge. Choose your network name and a unique password. Leave the APN blank to keep the current modem setting, or enter your carrier’s APN. An earlier APN may remain in modem memory.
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
apn=
channel=6
clients=4
```

Set a password before installation. The SSID must be 1–32 bytes. Use 8–63 printable ASCII characters for the password. Neither field accepts leading or trailing spaces. APN accepts up to 100 letters A–Z, digits, dots and hyphens. Choose channel 1, 6 or 11 and 1–4 clients. Invalid or missing settings keep Wi-Fi off.

For manual installation with esptool 5, verify the board model and replace PORT with the serial port. Run this from the extracted folder after filling in config.txt.

```sh
esptool --chip esp32s3 --port PORT write-flash 0x0 firmware.bin 0x300000 config.txt
```

The bootloader, partition table and app are combined in firmware.bin. At startup the app reads the text from the separate 4 KiB settings partition. Editing a local file requires another transfer. No SD card is needed.

### Troubleshooting

- **No serial port?** Check HUB ON, the USB data cable, the USB-to-UART driver and other open serial programs. Hold BOOT, press and release RESET, then release BOOT.
- **No Wi-Fi?** Check the SIM in a phone, signal, APN, antenna and the switches. The modem driver expects USB VID/PID 1e0e:9011 on interface 5 and home network registration. Roaming and APNs requiring separate login credentials are unsupported.
- **Lost connection?** The ESP32 restarts on a lost PPP connection or after three minutes without a mobile IP address. For diagnostic output, enable HUB, connect UART at 115200 baud and restart. [Waveshare’s original firmware](https://docs.waveshare.com/ESP32-S3-A7670E-4G/Firmware) is available separately.

## Privacy

The installer is one HTML file. It uses no accounts, analytics, cookies, external scripts, form submissions or browser storage. Settings go to the board over Web Serial. A Content Security Policy blocks JavaScript network requests. Inspect the Network tab in your browser or run the offline kit.

The server processes your IP address to deliver the page. Nginx access logs and container logging are disabled. The site's HTTP and HTTPS routers disable Traefik access logs, metrics and tracing. External services such as DNS and links you choose to open on GitHub are outside the project's control. Your browser may keep history or offer to save passwords. Both the local config.txt and the board’s configuration partition contain the password in plain text. Share the blank template only.

The firmware has no analytics, update server or automatic speed test. Internet usage counts against your mobile plan. DHCP provides the carrier’s DNS server, with 1.1.1.1 as a fallback if no address is provided.

## Build and test

- Use [ESP-IDF v5.5.7](https://github.com/espressif/esp-idf/releases/tag/v5.5.7) for ESP32-S3, Python 3.11 and esptool 4.14 for the firmware build. Activate the ESP-IDF environment and run `./firmware/build.sh` from a clean checkout. It writes the merged image to `firmware/firmware.bin`. The IDF reproducible build setting is enabled. [Components](components/) contains the USB and modem dependencies with explicit CMake requirements.
- With Node.js 22, run `npm ci`, `npm test` and `npm run build`. Open `dist/index.html`. The build embeds the firmware, styles, illustration and JavaScript. Docker uses the checked-in binary.
- Test the firmware settings parser on the host with `cc -std=c17 -Wall -Wextra -Werror -I main main/config.c tests/config.c -o /tmp/aiways-config-test && /tmp/aiways-config-test`.
- Dokploy uses [compose.yaml](compose.yaml), [Dockerfile](Dockerfile) and [nginx.conf](nginx.conf). Set your own domain and network if self-hosting. Web Serial requires a secure context.

## License

The project's firmware source, illustration and website are open source under [Apache 2.0](LICENSE). See [NOTICE](NOTICE) and [third-party licenses](THIRD_PARTY.txt). Espressif distributes parts of its [Wi-Fi](https://github.com/espressif/esp32-wifi-lib) and [PHY](https://github.com/espressif/esp-phy-lib) software as compiled libraries. SIMCom’s internal modem firmware comes with the hardware. Source for these parts is unavailable here.

Made with Astra 6.3-high
