# Hotspot test report · v1.0.1

30 December 2026 · [Run the tests](../README.md) · [Dansk vejledning](../../../README.da.md)

**12 checks passed and one hardware boundary was observed.** The two-second USB reconnect now leads to a controlled reboot and restored traffic. It briefly disconnects all clients. Physical validation is still required.

**Dansk** — Ved hurtig gentilslutning af det simulerede USB-modem genstartede ESP32 efter fem sekunder. Efter genstart og ny modemtilslutning kunne tre klienter igen sende og modtage data. Testen bekræfter softwarens reaktion. Fysisk USB, Wi-Fi, SIM-kort, LTE og DIP-kontakter mangler stadig afprøvning.

## Evidence

| Scenario and logs | Result |
|---|---|
| [Missing config](v1.0.1/release-empty.log) · [Short password](v1.0.1/release-invalid.log) | Both rejected by the release binary with Wi-Fi disabled. |
| [Valid config](v1.0.1/release-valid.log) | Release reached USB CDC initialization. No hotspot within the five-second observation. QEMU lacks USB and Wi-Fi. |
| [Manual APN](v1.0.1/ok.log) · [Default APN](v1.0.1/auto.log) | Wrong USB ID rejected. The synthetic A7670E on interface 5 negotiated PPP. The AP received the expected SSID, password, WPA2, channel and client limit. Three DHCP leases, three simultaneous UDP mappings and bidirectional TCP/HTTP passed. |
| [DNS fallback](v1.0.1/fallback.log) | Clients received 1.1.1.1 when the PPP peer declined DNS options. No public DNS queries were sent. |
| [PIN](v1.0.1/pin.log) · [Unknown signal](v1.0.1/signal.log) · [Roaming](v1.0.1/roaming.log) | Driver retried the expected command without starting Wi-Fi. These cases stop at the first retry. |
| [PPP closed](v1.0.1/drop.log) | Reboot, fresh PPP negotiation and packet tests passed. |
| [USB back after 2 seconds](v1.0.1/usb-fast.log) | Recovery passed. The driver still logged a temporary PPP start error before the scheduled restart. New PPP, DHCP, UDP and HTTP were verified after restart. |
| [USB absent until restart](v1.0.1/usb-absent.log) | Restart occurred without the modem. Reattachment and traffic passed. |
| [No modem at startup](v1.0.1/timeout.log) | After the full 180 seconds the device rebooted and waited for the modem again. |

### Why the restart matters

With [1.0.0](v1.0.0/usb-long.log), the modem reported running while the preceding PPP session was still closing. After shutdown there was no new modem traffic for 60 seconds. A [17-second delay](v1.0.0/usb-slow.log) worked in that run. Timing on a real board can differ. The [historical logs](v1.0.0/) include different test builds and the separate pre-release experiment named usb-candidate.

The [firmware](../../../main/main.c) now also listens for IOT_ETH_EVENT_DISCONNECTED. A local PPP shutdown can skip the lost-IP event in [ESP-IDF](https://github.com/espressif/esp-idf/blob/v5.5.7/components/esp_netif/lwip/esp_netif_lwip_ppp.c#L77-L83). During recovery the simulator reattaches the modem after reboot. Test actual re-enumeration, network access with mobile data disabled on the phone and repeated outages before unattended use.

## Build and review

ESP-IDF v5.5.7, Espressif QEMU 9.2.2 (esp_develop_9.2.2_20260417), ESP32-S3 revision 0.3 and 16 MiB flash. The first line of each log identifies the actual image. All credentials and packets are synthetic. Emulator calibration and interface warnings are visible in the logs.

- Release SHA-256 `30507c8a94966817b22bddc064a2c5e7cb2966472e95a0beac471765dcaf5e0c`. A separate clean build produced the same bytes.
- Instrumented SHA-256 `0ae58acada82c7cf51f8b550dd0657517c08ed9c70493da1140cb686e5e707a9`.
- Seven Node tests and the C parser tests passed. Clang address and undefined-behavior sanitizers passed on the host parser. Chromium checked all 16 switch positions, local import/export, the downloaded firmware bytes, mobile width and the absence of additional requests, cookies and web storage.
- GCC static analysis covered the application, simulator adapter and all 11 vendored C sources. One allocation warning remains in esp_modem_dte_new. The driver returns its embedded interface through ret_handle and frees the owner in usbh_ppp_deinit. This looks like an ownership tracking limitation. Physical USB fault handling and leak-free runtime operation remain unverified. Local component changes are listed in [NOTICE](../../../NOTICE).
