# Aiways ESP32 · Dansk

[English guide](README.md) · **Dansk vejledning**

[Åbn USB-installationen](https://aiways-esp32.jesperdsj.dk) · [Hent offlinepakken](https://github.com/djnuller/aiways-esp32/releases/latest) · [Firmwarekode](main/) · [Hjemmeside](installer/) · [Drift](compose.yaml)

Et 2,4 GHz WPA2-hotspot til **Waveshare ESP32-S3-A7670E-4G med 16 MB flash**. USB forbinder A7670E til ESP32-S3 via PPP. Boardet deler IPv4 med DHCP og NAPT til 1–4 enheder. Wi-Fi-navnet er synligt før mobilforbindelsen er klar, også uden SIM-kort.

**Beta.** Koden er bygget, og filformatet og installationslogikken er testet i software. Der mangler en fysisk test af USB-overførsel, modem og internetdeling. Dette er selvstændig firmware uden Waveshares adminside og RGB-status. Den er ikke til SIM7670G.

## Version 1.0.4

**Opgradering fra en tidligere version** kræver **Full install**. Hav SSID, kodeord og APN klar, eller indlæs en gemt config.txt. **100 % · Transfer verified** bekræfter, at overførslen via USB er kontrolleret. Følg vejledningen til kontakterne og tilslut telefonen til dit Wi-Fi, også hvis den melder, at der mangler internet.

### Lokal status og APN

1. Åbn [http://192.168.4.1/](http://192.168.4.1/) på boardets Wi-Fi. Siden opdateres hvert tredje sekund. Du kan se modem, SIM-kort, signal ved opstart, registrering og mobildata. **4G sharing ready** betyder, at PPP er forbundet, og at IPv4-deling er slået til. Test internet ved at slå mobildata fra på telefonen og åbne en hjemmeside.
2. Brug `@auto`, skriv dit SIM-korts **internet-APN**, eller vælg et forslag under feltet. Tjek abonnementet, især til routere og private APN'er. Man kan ikke udlede APN alene af mobilnettet. Du skal hverken angive MMS, proxy, MCC eller MNC.
3. Hold **BOOT** nede på det tændte board, mens du vælger **Save APN & restart**. Slip knappen, når siden bekræfter, at ændringen er gemt. Undlad at trykke RESET. Wi-Fi afbrydes kortvarigt. Tilslut igen og se status.
4. Ryd feltet og gem for at vende tilbage til USB-indstillingen. Et tomt USB-felt lader modemets gemte profil være i fred. Ændringen bevares efter genstart og ved USB-opdatering med samme APN. En anden APN via USB eller Full install fjerner ændringen.

Alle på hotspottet kan se netkode, eventuelt genkendt udbydernavn og APN via lokal HTTP. Siden viser aldrig Wi-Fi-kodeordet og kommunikerer kun med boardet. APN kan optræde i den lokale USB-log. Hold loggen privat.

### Danske APN-forslag

**Automatisk søgning** er standard for nye installationer. Vælg `@auto` i APN-feltet. Boardet søger ved opkobling og genopkobling efter tab af mobilforbindelsen. Det tester ikke løbende en etableret forbindelse.

1. Efter registrering på et dansk LTE-hjemmenet (238) prøver boardet først den APN, som virkede med samme SIM-kort sidst. Ellers bruger det en af [17 lokale udbyderprofiler](main/carrier.c) eller modemets nuværende profil ved ukendt SIM-navn.
2. Ved afvist opsætning, mislykket opkald, manglende PPP-forbindelse eller fejlet internettest prøver det næste APN. Der er seks forskellige standardværdier i tabellen. Hver prøves højst én gang pr. søgning. På et ukendt net, ved roaming eller uden registrering starter boardet ingen dansk APN-søgning.
3. På [statussiden](http://192.168.4.1/) kan du følge forsøgsnummer, APN og resultat. **Saved** viser et tidligere gemt valg, **SIM** et opslag på udbydernavn, **Modem** den nuværende profil og **Fallback** et alternativ. **Verified · saved for this SIM** bekræfter en vellykket test og lokal lagring. Uden læsbart kortnummer, navngivet APN eller tilgængelig lagring kan forbindelsen stadig bruges.
4. Søgningen kan tage flere minutter. Hvis alle forsøg fejler, forsøger boardet at gendanne en aflæselig, enkel IPv4-profil. Modemmet kan ellers beholde den sidst afprøvede indstilling. Wi-Fi og statussiden forbliver tilgængelige. Indtast udbyderens internet-APN manuelt eller gem `@auto` igen for at starte forfra.

En manuel APN har forrang og bevares ved SIM-skift. En tom APN i USB-konfigurationen lader modemets egen profil stå. Begge valg slår søgning, kortopslag og forbindelsestest fra. Sluk helt før skift af SIM.

#### Privatliv og datatrafik

I automatisk tilstand læser boardet netkode, udbydernavn og SIM-kortnummer (ICCID) lokalt med [SIMComs AT-kommandoer](https://files.waveshare.com/wiki/A7670E-Cat-1-GNSS-HAT/A76XX_Series_AT_Command_Manual_V1.09.pdf#page=154). Det gemmer en lokalt saltet hashværdi og en fungerende APN for op til fire kort i ESP32-flash. Kortnummeret vises ikke på siden og sendes ikke til en server. En ny **Full install** fjerner historikken fra ESP32.

Efter PPP-opkobling prøver boardet en TCP-forbindelse til Cloudflare (1.1.1.1) og ved behov Google (8.8.8.8) på port 443. Det bruger lidt mobildata. Tjenesterne kan se mobilforbindelsens offentlige IP-adresse. Der sendes ingen forespørgsel til en hjemmeside, DNS-opslag eller andre applikationsdata. Testen bekræfter, at mindst én adresse svarer. Den kan fejle på private net eller lykkes, selvom DNS eller en bestemt hjemmeside ikke virker.

eesy, Nettalk, HALLO, Duka/dukaTALE og Flexii genkendes på navnet uden fast APN. Et SIM-kort kan vise værtsnettets navn. Tjek altid abonnementet, hvis automatisk valg fejler.

Kilderne til YouSee, Telenor og UnoTel er tredjepartsoplysninger. Flere kilder gælder telefoner. OiSTER-forslaget er til routere. Brug altid udbyderens vejledning til netop dit abonnement.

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

[Simulator og vejledning](tests/qemu/) · [Testresultater og logfiler](tests/qemu/results/)

## Installation

1. Tag sikkerhedskopi af det eksisterende program og data, hvis de skal bevares. Full install overskriver ESP32-program, partitionstabel og indstillinger.
2. Sluk boardet. Montér LTE-antennen og et aktivt SIM-kort med mobildata og uden PIN-lås. Sæt **CAM OFF, HUB ON, 4G ON, USB OFF**. Tilslut et USB-C-datakabel til en computer.
3. Åbn installationssiden i Chrome eller Edge. Vælg et unikt Wi-Fi-kodeord. Brug `@auto` til danske SIM-kort, lad APN være tomt for at beholde modemets indstilling, eller indtast udbyderens APN. Et tidligere sat APN kan ligge i modemets hukommelse.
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
apn=@auto
channel=6
clients=4
```

Udfyld password før brug. SSID må fylde 1–32 byte og kodeordet skal være 8–63 ASCII-tegn. Brug ingen mellemrum først eller sidst. En manuel APN på højst 100 tegn kan indeholde bogstaverne A–Z og a–z, tal, bindestreg og punktum. Kanal kan være 1, 6 eller 11. Vælg 1–4 enheder. Ved fejl eller manglende konfiguration vises det låste **Aiways-Setup-USB** med et tilfældigt kodeord. Ret indstillingerne via USB. Dette net har hverken statusside eller mobildata.

Manuel installation med esptool 5 efter kontrol af model og port, fra den udpakkede mappe med udfyldt config.txt:

```sh
esptool --chip esp32s3 --port PORT write-flash 0x0 firmware.bin 0x300000 config.txt
```

ESP32 læser filens rå bytes ved opstart. Ændringer på computeren kræver ny overførsel. Enheden har ikke brug for et SD-kort.

### Fejlfinding

- Ingen port? Kontrollér datakabel, USB-UART-driver, HUB-kontakt og eventuelle åbne serielle terminaler. Hold BOOT nede, tryk og slip RESET og slip så BOOT.
- Intet Wi-Fi? Tjek strøm, version, 2,4 GHz og den serielle log. Se efter Aiways-Setup-USB.
- Wi-Fi uden internet? Åbn statussiden. Kontrollér SIM-kortet på en telefon, dækning, APN og kontakter. USB-modemmet skal bruge VID/PID 1e0e:9011 og interface 5. Driveren forventer registrering på hjemmenetværket. Roaming og særskilt login til APN understøttes ikke.
- Seriel log er på 115200 baud. Wi-Fi forbliver tændt, mens boardet venter på eller genopretter modemforbindelsen. Hvis forsøgene stopper, så ret den viste fejl og sluk og tænd igen. Læs [Waveshares hardwarevejledning](https://docs.waveshare.com/ESP32-S3-A7670E-4G/FAQ) og [vejledning til deres oprindelige firmware](https://docs.waveshare.com/ESP32-S3-A7670E-4G/Firmware).

## Privatliv

Installationssiden består af én HTML-fil. Der er ingen konti, analyseværktøjer, cookies, eksterne scripts, formularafsendelser eller web-lagring. Browseren overfører via Web Serial. En CSP blokerer netværkskald fra JavaScript. Kontrollér selv i browserens netværkspanel, eller brug siden offline.

Serveren behandler din IP-adresse for at levere siden. Nginx-adgangslog, containerlog og Traefiks adgangslog, metrics og tracing er deaktiveret for sidens ruter. DNS-udbydere og besøg på eksterne links som GitHub ligger uden for projektets kontrol. Din browser kan have egne funktioner til historik og kodeord. Felterne og flashområdet er ikke en krypteret adgangskodeboks. Både en gemt config.txt og konfigurationsområdet indeholder kodeordet i klartekst. Send kun den tomme skabelon videre.

Firmwaren har ingen telemetri, opdateringsserver eller indbygget hastighedstest. Hotspottets internettrafik går via dit mobilabonnement. DHCP udleverer 1.1.1.1, indtil operatøren leverer en DNS-adresse. Tilslut Wi-Fi igen efter opkobling for at få operatørens DNS, hvis den findes.

## Byg og test

- [ESP-IDF v5.5.7](https://github.com/espressif/esp-idf/releases/tag/v5.5.7), ESP32-S3, Python 3.11 og esptool 4.14 til build-scriptet. Aktivér ESP-IDF-miljøet, og kør `./firmware/build.sh` fra et rent checkout. Det genererer det samlede image i `firmware/firmware.bin`. ESP-IDF bruger valget for reproducerbare builds. ESP-komponenterne til USB og modem er med i [components](components/). CMake-afhængigheder er angivet eksplicit.
- Med Node.js 22 køres `npm ci`, `npm test` og `npm run build`. Åbn `dist/index.html`. Firmware, styles, illustration og JavaScript indlejres ved build. Docker bygger hjemmesiden med den versionsstyrede .bin-fil.
- Test firmwareparseren på værtsmaskinen med `cc -std=c17 -Wall -Wextra -Werror -I main main/config.c tests/config.c -o /tmp/aiways-config-test && /tmp/aiways-config-test`.
- Dokploy bruger [compose.yaml](compose.yaml), [Dockerfile](Dockerfile) og [nginx.conf](nginx.conf). Ved selvhosting ændres domæne og netværk. Sørg for HTTPS for Web Serial.

## Licens

Projektets egen firmwarekode, illustration og hjemmeside er åben kildekode under [Apache 2.0](LICENSE). Se [NOTICE](NOTICE) og [tredjepartslicenser](THIRD_PARTY.txt). Espressif leverer dele af [Wi-Fi](https://github.com/espressif/esp32-wifi-lib) og [PHY](https://github.com/espressif/esp-phy-lib) som kompilerede biblioteker. SIMCom-modemmets interne firmware følger med hardwaren. Disse dele har vi ikke kildekoden til.

Lavet med Astra 6.3-high
