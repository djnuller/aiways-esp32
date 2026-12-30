# Aiways ESP32 · Dansk

[English guide](README.md) · **Dansk vejledning**

[Åbn USB-installationen](https://aiways-esp32.jesperdsj.dk) · [Hent offlinepakken](https://github.com/djnuller/aiways-esp32/releases/latest) · [Firmwarekode](main/) · [Hjemmeside](installer/) · [Drift](compose.yaml)

Et 2,4 GHz WPA2-hotspot til **Waveshare ESP32-S3-A7670E-4G med 16 MB flash**. USB forbinder A7670E til ESP32-S3 via PPP. Boardet deler IPv4 med DHCP og NAPT til 1–4 enheder. Det starter først Wi-Fi, når det har fået en mobil IP-adresse.

**Beta.** Koden er bygget, og filformatet og installationslogikken er testet i software. Der mangler en fysisk test af USB-overførsel, modem og internetdeling. Dette er selvstændig firmware uden Waveshares adminside og RGB-status. Den er ikke til SIM7670G.

## Version 1.0.1

Hvis USB-modemmet forsvinder under drift, genstarter ESP32 efter fem sekunder. Det fik forbindelsen tilbage i testen med hurtig gentilslutning. Wi-Fi afbrydes kortvarigt for alle enheder.

**Opgradering fra 1.0.0** kræver **Full install**. Hav SSID, kodeord og APN klar, eller indlæs en gemt config.txt før installationen. Settings only kræver samme firmwareversion.

[Simulator og vejledning](tests/qemu/) · [Testresultater og logfiler](tests/qemu/results/)

## Installation

1. Tag sikkerhedskopi af det eksisterende program og data, hvis de skal bevares. Full install overskriver ESP32-program, partitionstabel og indstillinger.
2. Sluk boardet. Montér LTE-antennen og et aktivt SIM-kort med mobildata og uden PIN-lås. Sæt **CAM OFF, HUB ON, 4G ON, USB OFF**. Tilslut et USB-C-datakabel til en computer.
3. Åbn installationssiden i Chrome eller Edge. Vælg et unikt Wi-Fi-kodeord. Lad APN være tomt for at beholde modemets indstilling, eller indtast udbyderens APN. Et tidligere sat APN kan ligge i modemets hukommelse.
4. Vælg **Full install → Install via USB**. Vælg UART-porten til ESP32. Chip og flashstørrelse kontrolleres, men browseren kan ikke identificere modemtypen. Hold kablet tilsluttet, indtil overførslen er bekræftet.
5. Afbryd strømmen helt, også et eventuelt batteri. Sæt **HUB på OFF**, så kun kontakt 3 er oppe, og tænd igen. Prøv at åbne en hjemmeside på telefonen med mobildata slået fra, når den har forbindelse til dit nye Wi-Fi.

Efterfølgende kan **Settings only** bruges med samme firmwareversion. Brug kontaktindstillingerne for USB-installation, og skift tilbage til hotspotdrift bagefter. Boardet genstarter. Wi-Fi-kodeordet skal indtastes igen. Under **More settings** kan du vælge kanal og antal enheder samt hente eller åbne en lokal `config.txt`.

### DIP-kontakter

Hold boardet, så ON-markeringen vender opad. Skub kontakten **op mod ON** for at tænde og **ned væk fra ON** for at slukke. Følg mærkningen på dit board, hvis rækkefølgen afviger.

| Fysisk kontakt | USB-installation | Hotspotdrift |
|---|---|---|
| 1 · CAM | OFF ↓ | OFF ↓ |
| 2 · HUB | ON ↑ | OFF ↓ |
| 3 · 4G | ON ↑ | **ON ↑** |
| 4 · USB | OFF ↓ | OFF ↓ |

Under normal hotspotdrift skal **kun kontakt 3 stå oppe**. HUB leverer strøm til USB-hubben under installation. USB på OFF lader ESP32 kommunikere med modemmet. Sluk boardet helt, før du flytter kontakterne.

Vælg **Hotspot use** eller **USB installation** i sidens diagram. Du kan også klikke på hver kontakt, så diagrammet svarer til det, du ser på boardet, og få vejledning om, hvad du skal ændre. Browseren kan hverken aflæse eller flytte de fysiske kontakter. Indstillingerne i diagrammet gemmes ikke i config.txt.

### Offline

Pak ZIP-filen ud. Åbn `Install.html` i Chrome eller Edge. Firmware og JavaScript følger med i filen. Du kan vælge værdierne direkte eller redigere `config.txt` og indlæse den. Gem som UTF-8. Sørg for, at filen kun indeholder disse felter.

```ini
ssid=Aiways-4G
password=
apn=
channel=6
clients=4
```

Udfyld password før brug. SSID må fylde 1–32 byte og kodeordet skal være 8–63 ASCII-tegn. Brug ingen mellemrum først eller sidst. APN kan indeholde bogstaverne A–Z og a–z, tal, bindestreg og punktum. Kanal kan være 1, 6 eller 11. Vælg 1–4 enheder. Ugyldig eller manglende konfiguration holder Wi-Fi slukket.

Manuel installation med esptool 5 efter kontrol af model og port, fra den udpakkede mappe med udfyldt config.txt:

```sh
esptool --chip esp32s3 --port PORT write-flash 0x0 firmware.bin 0x300000 config.txt
```

ESP32 læser filens rå bytes ved opstart. Ændringer på computeren kræver ny overførsel. Enheden har ikke brug for et SD-kort.

### Fejlfinding

- Ingen port? Kontrollér datakabel, USB-UART-driver, HUB-kontakt og eventuelle åbne serielle terminaler. Hold BOOT nede, tryk og slip RESET og slip så BOOT.
- Intet Wi-Fi? Kontrollér SIM-kortet på en telefon, dækning, APN og kontakter. USB-modemmet skal bruge VID/PID 1e0e:9011 og interface 5. Driveren forventer registrering på hjemmenetværket. Roaming og særskilt login til APN understøttes ikke.
- Seriel log er på 115200 baud. Efter tre minutter uden mobil IP forsøger ESP32 igen. Ved tab af PPP-forbindelsen genstarter boardet. Læs [Waveshares hardwarevejledning](https://docs.waveshare.com/ESP32-S3-A7670E-4G/FAQ) og [vejledning til deres oprindelige firmware](https://docs.waveshare.com/ESP32-S3-A7670E-4G/Firmware).

## Privatliv

Installationssiden består af én HTML-fil. Der er ingen konti, analyseværktøjer, cookies, eksterne scripts, formularafsendelser eller web-lagring. Browseren overfører via Web Serial. En CSP blokerer netværkskald fra JavaScript. Kontrollér selv i browserens netværkspanel, eller brug siden offline.

Serveren behandler din IP-adresse for at levere siden. Nginx-adgangslog, containerlog og Traefiks adgangslog, metrics og tracing er deaktiveret for sidens ruter. DNS-udbydere og besøg på eksterne links som GitHub ligger uden for projektets kontrol. Din browser kan have egne funktioner til historik og kodeord. Felterne og flashområdet er ikke en krypteret adgangskodeboks. Både en gemt config.txt og konfigurationsområdet indeholder kodeordet i klartekst. Send kun den tomme skabelon videre.

Firmwaren har ingen telemetri, opdateringsserver eller indbygget hastighedstest. Hotspottets internettrafik går via dit mobilabonnement. DHCP udleverer mobilnetværkets DNS eller 1.1.1.1, hvis der ikke fås en DNS-adresse.

## Byg og test

- [ESP-IDF v5.5.7](https://github.com/espressif/esp-idf/releases/tag/v5.5.7), ESP32-S3, Python 3.11 og esptool 4.14 til build-scriptet. Aktivér ESP-IDF-miljøet, og kør `./firmware/build.sh` fra et rent checkout. Det genererer det samlede image i `firmware/firmware.bin`. ESP-IDF bruger valget for reproducerbare builds. ESP-komponenterne til USB og modem er med i [components](components/). CMake-afhængigheder er angivet eksplicit.
- Med Node.js 22 køres `npm ci`, `npm test` og `npm run build`. Åbn `dist/index.html`. Firmware, styles, illustration og JavaScript indlejres ved build. Docker bygger hjemmesiden med den versionsstyrede .bin-fil.
- Test firmwareparseren på værtsmaskinen med `cc -std=c17 -Wall -Wextra -Werror -I main main/config.c tests/config.c -o /tmp/aiways-config-test && /tmp/aiways-config-test`.
- Dokploy bruger [compose.yaml](compose.yaml), [Dockerfile](Dockerfile) og [nginx.conf](nginx.conf). Ved selvhosting ændres domæne og netværk. Sørg for HTTPS for Web Serial.

## Licens

Projektets egen firmwarekode, illustration og hjemmeside er åben kildekode under [Apache 2.0](LICENSE). Se [NOTICE](NOTICE) og [tredjepartslicenser](THIRD_PARTY.txt). Espressif leverer dele af [Wi-Fi](https://github.com/espressif/esp32-wifi-lib) og [PHY](https://github.com/espressif/esp-phy-lib) som kompilerede biblioteker. SIMCom-modemmets interne firmware følger med hardwaren. Disse dele har vi ikke kildekoden til.

Lavet med Astra 6.3-high
