# ESP32-S3 hotspot simulator

[Results for v1.0.4](results/README.md) · [Raw logs](results/v1.0.4/) · [Earlier observations](results/v1.0.0/)

Run on Linux without a board, SIM or public internet connection once the tools are installed. **Never flash sim.bin.** The three release cases use the unmodified firmware/firmware.bin. The remaining cases compile the same application with synthetic peripherals.

## Run from the repository root

Use ESP-IDF v5.5.7 for ESP32-S3 with the IDF Python environment (tested with Python 3.11 and esptool 4.14), CMake, Ninja, Git and Espressif QEMU for Xtensa. Set IDF_PATH to the installed IDF checkout. To add the emulator to an existing installation, run the following in Bash.

```sh
python3 "$IDF_PATH/tools/idf_tools.py" install qemu-xtensa
. "$IDF_PATH/export.sh"
qemu-system-xtensa --version
# With CMake 4 use export CMAKE_POLICY_VERSION_MINIMUM=3.5
sh tests/qemu/build.sh
python tests/qemu/run.py
python tests/qemu/run.py timeout
```

For a quick regression check, use `python tests/qemu/run.py usb-fast`. For release boot checks alone, skip building the simulator and run `python tests/qemu/run.py release-empty release-invalid release-valid`.

Keep Python assertions enabled. Each case starts QEMU with disposable flash, test credentials, no network interface and the timer watchdog disabled. Fresh logs go to `.build/sim/<case>.log`. The committed results stay unchanged. Unexpected responses, missing recovery and failed assertions stop the runner. OBSERVED marks the Wi-Fi PHY boundary of the unmodified image.

## Where to start reading

- [run.py](run.py) defines the scenarios and success criteria.
- [guest.py](guest.py) boots QEMU, reads the serial log and answers modem commands and PPP frames.
- [clients.py](clients.py) handles DHCP, ARP, UDP port translation checks and a TCP/HTTP exchange.
- [dashboard.py](dashboard.py) drives the real HTTP server over a synthetic TCP connection and checks APN writes against an emulated BOOT button.
- [main/sim.c](main/sim.c) connects those test messages to the drivers. HOST and WIRE records travel over QEMU UART0. The virtual serial channel is independent of the physical board's USB routing.

## Boundaries

Espressif [lists Wi-Fi and USB as unavailable on the S3](https://github.com/espressif/esp-toolchain-docs/blob/main/qemu/README.md#supported-features). Linker wrappers in main/sim.c supply CDC callbacks and a synthetic AP interface. The Python peer implements a subset of A7670E AT responses and PPP. The real application, modem state machine, AT parser, ESP-NETIF and lwIP process these inputs. The tests do not model SIMCom firmware, radio hardware, USB enumeration, board switches, power, WPA2 authentication, carrier service, roaming policy or real throughput.

The PPP peer uses [RFC 1662](https://www.rfc-editor.org/rfc/rfc1662), [IPCP](https://www.rfc-editor.org/rfc/rfc1332) and [IPCP DNS options](https://www.rfc-editor.org/rfc/rfc1877). The client tests implement selected [DHCP](https://www.rfc-editor.org/rfc/rfc2131) exchanges. These are targeted regression checks and provide no general protocol certification.

## Local page and reconnect checks

Use `python tests/qemu/run.py offline locked apn-save` to test startup without LTE and APN changes. The longer `timeout` scenario waits three minutes with the modem absent, checks the same boot ID, then connects the modem and passes traffic. The `drop`, `usb-fast` and `usb-absent` scenarios verify that the board stays up while the modem reconnects.

For the views, install Playwright for Python with Chromium. From the project root run `npm ci`, `npm test`, `npm run build`, `python tests/browser.py` and `python tests/status.py`. Set CHROME to your browser executable when using an existing Chrome installation. The local page test intercepts all requests and supplies synthetic states. No board is needed.

Use `python tests/qemu/run.py detect-yousee detect-telenor label-flexii detect-3 detect-oister unknown-sim no-provider-name foreign-network` for APN selection. Both 3 and OiSTER use the same synthetic serving network here. The test verifies the actual PDP command sent before dialing. Unknown names and rejected provider queries first try the modem profile. A foreign network skips the Danish search entirely. The older case named `auto` tests an empty APN, which preserves the modem profile without querying the provider.

## APN retries and local memory

Run `python tests/qemu/run.py search-cache search-stale search-unknown search-reject search-no-id search-no-ppp search-unplug search-exhaust search-last` to cover all retry cases. The fake SIM numbers consist of zeros followed by a 1 or 2. They appear in the synthetic serial input only. The guest runs the production socket and storage code. The Python peer inspects TCP SYN packets, checks their destination and absence of payload and returns TCP acknowledgements or resets. The virtual machine has no external network interface.
