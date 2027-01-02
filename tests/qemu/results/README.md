# Aiways ESP32 test report · v1.0.3

2 January 2027 · [Reproduce the tests](../README.md) · [Danish guide](../../../README.da.md) · [v1.0.2 report](1.0.2.md)

**42 instrumented cases passed.** The three unmodified release boots are observations. QEMU cannot verify RF visibility, real USB, SIM names, provider acceptance, antennas, power or the DIP switches.

**Dansk** — 42 scenarier bestod med simuleret modem og Wi-Fi. Tre opstarter med den udgivne firmware nåede grænsen for QEMUs hardwareunderstøttelse. Det fysiske board, radiodækningen og de faktiske SIM-kort mangler stadig afprøvning.

## Startup and local control

| Evidence | What the test checks |
|---|---|
| [No settings](v1.0.3/release-empty.log) · [Invalid](v1.0.3/release-invalid.log) · [Valid](v1.0.3/release-valid.log) | Unmodified image takes the expected configuration path and reaches the Wi-Fi PHY before modem initialization. |
| [Locked fallback](v1.0.3/locked.log) | Missing configuration selects Aiways-Setup-USB with WPA2 and skips the modem. |
| [No modem](v1.0.3/offline.log) | DHCP, status JSON and HTTP page work before modem attachment. A foreign Host is refused. Later attachment leads to PPP and forwarded traffic. |
| [Three minutes offline](v1.0.3/timeout.log) | Status is still available with the same boot ID after 180 seconds. Late attachment and packet checks pass. |
| [APN changes](v1.0.3/apn-save.log) | Rejects missing physical confirmation, foreign origin and invalid input. Waits for BOOT release, persists the override, sends the new APN, removes it on blank input and sends the original APN on the next boot. |

## Automatic APN selection

The tests use synthetic SIM names and network codes. Each recognized profile must send the expected PDP command, negotiate PPP and show the selected provider and APN on the page. These are examples of SIM responses, not a registry of carrier identifiers.

| Evidence | Expected selection |
|---|---|
| [3](v1.0.3/detect-3.log) · [OiSTER](v1.0.3/detect-oister.log) | Same simulated network, different APNs. 3 selects `data.tre.dk` and OiSTER selects `bredband.oister.dk`. |
| [Call me](v1.0.3/detect-callme.log) · [Norlys](v1.0.3/detect-norlys.log) | Same network, `websp` and `www.internet.mtelia.dk` respectively. |
| [CBB](v1.0.3/detect-cbb.log) · [TDC](v1.0.3/detect-tdc.log) | Both select `internet`. |
| [Greentel](v1.0.3/detect-greentel.log) · [Lyca Mobile](v1.0.3/detect-lyca.log) | Select `websp` and `data.lycamobile.dk` respectively. |
| [YouSee](v1.0.3/detect-yousee.log) · [Telenor](v1.0.3/detect-telenor.log) · [Telenor DK](v1.0.3/detect-telenor-dk.log) | Extra spaces, different case and an explicit alias all lead to `internet`. |
| [Telmore](v1.0.3/detect-telmore.log) · [Altibox](v1.0.3/detect-altibox.log) · [UnoTel](v1.0.3/detect-unotel.log) · [Relatel](v1.0.3/detect-relatel.log) | Each selects `internet`. |
| [GreenSpeak](v1.0.3/detect-greenspeak.log) · [Lebara](v1.0.3/detect-lebara.log) · [Waoo Mobil](v1.0.3/detect-waoo.log) | The first two select `internet`. Waoo Mobil selects `websp`. |
| [eesy](v1.0.3/label-eesy.log) · [Nettalk](v1.0.3/label-nettalk.log) · [HALLO](v1.0.3/label-hallo.log) · [Duka](v1.0.3/label-duka.log) · [dukaTALE](v1.0.3/label-dukatale.log) · [Flexii](v1.0.3/label-flexii.log) | Name displayed. No APN write before dialing. |
| [YouSee suffix](v1.0.3/unknown-yousee.log) · [Telenor suffix](v1.0.3/unknown-telenor.log) | Unlisted names containing a known brand must never trigger a prefix match. |
| [Unknown SIM](v1.0.3/unknown-sim.log) · [Provider command rejected](v1.0.3/no-provider-name.log) · [Foreign network](v1.0.3/foreign-network.log) | No profile write. The simulated peer accepts the existing profile. An actual subscription may require a manual APN. |

## Routing and recovery

| Evidence | What the test checks |
|---|---|
| [Manual](v1.0.3/ok.log) · [Blank](v1.0.3/auto.log) · [DNS fallback](v1.0.3/fallback.log) | No automatic provider queries. WPA2 configuration, USB IDs, AT, PPP, three DHCP leases, concurrent UDP translations and bidirectional TCP/HTTP. No external traffic. |
| [PIN required](v1.0.3/pin.log) · [Unknown signal](v1.0.3/signal.log) · [Roaming](v1.0.3/roaming.log) | Expected stage on the local page at first retry. These tests stop before retry exhaustion. |
| [PPP closed](v1.0.3/drop.log) · [USB absent for two seconds](v1.0.3/usb-fast.log) · [USB absent for 17 seconds](v1.0.3/usb-absent.log) | Same boot ID, one Wi-Fi start, fresh PPP negotiation and packet delivery. The earlier stale-IP readiness issue did not recur. |

## Build and verification

- ESP-IDF 5.5.7, Espressif QEMU 9.2.2 (esp_develop_9.2.2_20260417), simulated ESP32-S3 revision 0.3, 16 MiB flash. Credentials and packets are synthetic. Test clients close HTTP sockets with TCP resets, which can produce receive error 104 in the logs.
- Release SHA-256 `3fc51d2546e1277a6a0e54e291f2f9300ad1e699a46741ca39d0e82991556596`. A separate clean build matched byte for byte.
- Instrumented SHA-256 `b8e732a3488999a11cc659c107d525a354e7aa57bbb1a69b58ab51e9f252ac72`. This image is for QEMU only.
- Nine Node tests, the C parser with Clang address and undefined-behavior sanitizers, and both Chromium tests passed. Browser checks cover installer requests, storage, files, switches, local page updates, APN edits, loss of contact and restart. Real USB flashing remains untested.
- GCC analysis covered application and simulator C sources and all 11 vendored C files. The existing allocation warning in esp_modem_dte_new remains. The embedded interface is returned via ret_handle, and the owner is released during deinitialization. Runtime memory behaviour on hardware is unverified. See [NOTICE](../../../NOTICE).
