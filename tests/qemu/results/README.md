# Aiways ESP32 test report · v1.0.4

2 January 2027 · [Reproduce the tests](../README.md) · [Danish guide](../../../README.da.md) · [v1.0.3 report](1.0.3.md)

**51 instrumented cases passed.** The three unmodified release boots are observations. QEMU cannot verify RF visibility, real USB, SIM names, provider acceptance, antennas, power or the DIP switches.

**Dansk** — 51 scenarier bestod med simuleret modem og Wi-Fi. Tre opstarter med den udgivne firmware nåede grænsen for QEMUs hardwareunderstøttelse. Det fysiske board, radiodækningen og de faktiske SIM-kort mangler stadig afprøvning.

## Startup and local control

| Evidence | What the test checks |
|---|---|
| [No settings](v1.0.4/release-empty.log) · [Invalid](v1.0.4/release-invalid.log) · [Valid](v1.0.4/release-valid.log) | Unmodified image takes the expected configuration path and reaches the Wi-Fi PHY before modem initialization. |
| [Locked fallback](v1.0.4/locked.log) | Missing configuration selects Aiways-Setup-USB with WPA2 and skips the modem. |
| [No modem](v1.0.4/offline.log) | DHCP, status JSON and HTTP page work before modem attachment. A foreign Host is refused. Later attachment leads to PPP and forwarded traffic. |
| [Three minutes offline](v1.0.4/timeout.log) | Status is still available with the same boot ID after 180 seconds. Late attachment and packet checks pass. |
| [APN changes](v1.0.4/apn-save.log) | Rejects missing physical confirmation, foreign origin and invalid input. Waits for BOOT release, persists the override, sends the new APN, removes it on blank input and sends the original APN on the next boot. |

## Automatic APN selection

The tests use synthetic SIM names and network codes. Each recognized profile must send the expected PDP command, negotiate PPP and show the selected provider and APN on the page. These are examples of SIM responses, not a registry of carrier identifiers.

| Evidence | Expected selection |
|---|---|
| [3](v1.0.4/detect-3.log) · [OiSTER](v1.0.4/detect-oister.log) | Same simulated network, different APNs. 3 selects `data.tre.dk` and OiSTER selects `bredband.oister.dk`. |
| [Call me](v1.0.4/detect-callme.log) · [Norlys](v1.0.4/detect-norlys.log) | Same network, `websp` and `www.internet.mtelia.dk` respectively. |
| [CBB](v1.0.4/detect-cbb.log) · [TDC](v1.0.4/detect-tdc.log) | Both select `internet`. |
| [Greentel](v1.0.4/detect-greentel.log) · [Lyca Mobile](v1.0.4/detect-lyca.log) | Select `websp` and `data.lycamobile.dk` respectively. |
| [YouSee](v1.0.4/detect-yousee.log) · [Telenor](v1.0.4/detect-telenor.log) · [Telenor DK](v1.0.4/detect-telenor-dk.log) | Extra spaces, different case and an explicit alias all lead to `internet`. |
| [Telmore](v1.0.4/detect-telmore.log) · [Altibox](v1.0.4/detect-altibox.log) · [UnoTel](v1.0.4/detect-unotel.log) · [Relatel](v1.0.4/detect-relatel.log) | Each selects `internet`. |
| [GreenSpeak](v1.0.4/detect-greenspeak.log) · [Lebara](v1.0.4/detect-lebara.log) · [Waoo Mobil](v1.0.4/detect-waoo.log) | The first two select `internet`. Waoo Mobil selects `websp`. |
| [eesy](v1.0.4/label-eesy.log) · [Nettalk](v1.0.4/label-nettalk.log) · [HALLO](v1.0.4/label-hallo.log) · [Duka](v1.0.4/label-duka.log) · [dukaTALE](v1.0.4/label-dukatale.log) · [Flexii](v1.0.4/label-flexii.log) | Name displayed. No APN write before dialing. |
| [YouSee suffix](v1.0.4/unknown-yousee.log) · [Telenor suffix](v1.0.4/unknown-telenor.log) | Unlisted names containing a known brand must never trigger a prefix match. |
| [Unknown SIM](v1.0.4/unknown-sim.log) · [Provider command rejected](v1.0.4/no-provider-name.log) · [Foreign network](v1.0.4/foreign-network.log) | No profile write. The simulated peer accepts the existing profile. An actual subscription may require a manual APN. |

## APN search, internet check and SIM memory

The test modem sends artificial card numbers. TCP traffic is routed to a synthetic peer in the emulator. No public host is contacted. The application uses the real lwIP stack and NVS storage.

| Evidence | What the test checks |
|---|---|
| [Saved choice](v1.0.4/search-cache.log) | Both endpoints refuse the first profile after PPP comes up. A fallback works, takes priority after restart and stays separate from a second SIM with the same provider. |
| [Stale choice](v1.0.4/search-stale.log) | A saved profile fails on the next boot. Another APN passes and replaces it. |
| [Unknown SIM](v1.0.4/search-unknown.log) · [No card number](v1.0.4/search-no-id.log) | Fall back after the modem profile fails. The second probe can confirm a working route without saving when ICCID is unavailable. |
| [Profile rejected](v1.0.4/search-reject.log) · [PPP silent](v1.0.4/search-no-ppp.log) | Rejected PDP command, rejected dial and PPP negotiation timeout all advance to another candidate. |
| [USB removal during probe](v1.0.4/search-unplug.log) | Interrupted check is not saved. Reattach and verify a new session without rebooting Wi-Fi. |
| [Last candidate](v1.0.4/search-last.log) | The first 11 TCP handshakes fail. The twelfth passes on profile six. DHCP and bidirectional traffic still work. |
| [Exhaustion](v1.0.4/search-exhaust.log) | Six rejected dials trigger a restore command for the original simple IPv4 profile, no cache write and a stopped status with Wi-Fi active. |

An earlier development build crashed when reporting a recognized SIM with no fixed APN. The status reporter now handles the provider name and selected APN separately. All six label-only cases above cover this regression.

## Routing and recovery

| Evidence | What the test checks |
|---|---|
| [Manual](v1.0.4/ok.log) · [Blank](v1.0.4/auto.log) · [DNS fallback](v1.0.4/fallback.log) | No automatic provider queries. WPA2 configuration, USB IDs, AT, PPP, three DHCP leases, concurrent UDP translations and bidirectional TCP/HTTP. No external traffic. |
| [PIN required](v1.0.4/pin.log) · [Unknown signal](v1.0.4/signal.log) · [Roaming](v1.0.4/roaming.log) | Expected stage on the local page at first retry. These tests stop before retry exhaustion. |
| [PPP closed](v1.0.4/drop.log) · [USB absent for two seconds](v1.0.4/usb-fast.log) · [USB absent for 17 seconds](v1.0.4/usb-absent.log) | Same boot ID, one Wi-Fi start, fresh PPP negotiation and packet delivery. The earlier stale-IP readiness issue did not recur. |

## Build and verification

- ESP-IDF 5.5.7, Espressif QEMU 9.2.2 (esp_develop_9.2.2_20260417), simulated ESP32-S3 revision 0.3, 16 MiB flash. Credentials and packets are synthetic. Test clients close HTTP sockets with TCP resets, which can produce receive error 104 in the logs.
- Release SHA-256 `6bc1679eb094069a50c90dd188b5b6546306969a67bf5b82389d73fb820cd848`. A separate clean build matched byte for byte.
- Instrumented SHA-256 `803b9ac4021faef88da17a257e0ad9797856b85bccd827433c519a59c0f9bf5b`. This image is for QEMU only.
- Nine Node tests, the C parser with Clang address and undefined-behavior sanitizers, and both Chromium tests passed. Browser checks cover installer requests, storage, files, switches, local page updates, APN edits, loss of contact and restart. Real USB flashing remains untested.
- GCC analysis covered application and simulator C sources and all 11 vendored C files. The existing allocation warning in esp_modem_dte_new remains. The embedded interface is returned via ret_handle, and the owner is released during deinitialization. A second warning flags the inline lwIP socket wrapper at its return statement. The caller closes each opened socket, and the twelve-probe scenario checks repeated use. Runtime memory behaviour on hardware is unverified. See [NOTICE](../../../NOTICE).
