"""Run one or more local hotspot scenarios. Never opens a physical serial port."""

import argparse
import subprocess
import time

from clients import DNS, ip, roundtrip
from dashboard import check_apn, connect, request, status
from guest import CFG, QEMU, boot, ctrl

RELEASE_CONFIGS = {
    "release-empty": b"",
    "release-invalid": CFG.replace(b"example-only", b"short"),
    "release-valid": CFG,
}
RETRY_CASES = ("pin", "signal", "roaming")
# Synthetic service provider names. Network codes are test inputs, not a routing table.
PROFILES = {
    "detect-3": ("238-06", "3", "data.tre.dk"),
    "detect-oister": ("238-06", "oister", "bredband.oister.dk"),
    "detect-callme": ("238-20", "CALL ME", "websp"),
    "detect-norlys": ("238-20", "Norlys", "www.internet.mtelia.dk"),
    "detect-cbb": ("238-02", "CBB Mobil", "internet"),
    "detect-tdc": ("238-01", "TDC", "internet"),
    "detect-greentel": ("238-20", "Greentel", "websp"),
    "detect-lyca": ("238-12", "Lycamobile", "data.lycamobile.dk"),
    "detect-yousee": ("238-01", "  YouSee  ", "internet"),
    "detect-telenor": ("238-02", "TELENOR", "internet"),
    "detect-telenor-dk": ("238-02", "Telenor DK", "internet"),
    "detect-telmore": ("238-01", "Telmore", "internet"),
    "detect-altibox": ("238-01", "Altibox", "internet"),
    "detect-unotel": ("238-01", "UnoTel", "internet"),
    "detect-relatel": ("238-01", "Relatel", "internet"),
    "detect-greenspeak": ("238-02", "GreenSpeak", "internet"),
    "detect-lebara": ("238-02", "Lebara", "internet"),
    "detect-waoo": ("238-20", "Waoo Mobil", "websp"),
}
# The page can identify a label without making a profile write.
LABELS_ONLY = {
    "label-eesy": ("238-01", "eesy", ""),
    "label-nettalk": ("238-01", "NETTALK", ""),
    "label-hallo": ("238-01", "HALLO", ""),
    "label-duka": ("238-02", "Duka", ""),
    "label-dukatale": ("238-02", "dukaTALE", ""),
    "label-flexii": ("238-06", "Flexii", ""),
}
UNMATCHED = {
    "unknown-yousee": ("238-01", "YouSee Business", ""),
    "unknown-telenor": ("238-02", "Telenor reseller", ""),
    "unknown-sim": ("238-06", "3 Business Example", ""),
    "no-provider-name": ("238-06", None, ""),
    "foreign-network": ("240-01", "", ""),
}
DETECTION_CASES = {**PROFILES, **LABELS_ONLY, **UNMATCHED}
DEFAULT_CASES = [
    *DETECTION_CASES,
    *RELEASE_CONFIGS,
    "apn-save",
    "offline",
    "locked",
    "ok",
    "auto",
    "fallback",
    *RETRY_CASES,
    "drop",
    "usb-fast",
    "usb-absent",
]


def check_release(case):
    """Observe the unchanged image until the unsupported Wi-Fi radio boundary."""
    with boot(case, production=True, cfg=RELEASE_CONFIGS[case]) as guest:
        guest.wait("App version:      1.0.3")
        guest.wait("phy_init: phy_version")
        invalid = any("Missing or invalid config" in line for line in guest.trace)
        assert invalid == (case != "release-valid")
        assert not any("USBH_CDC" in line for line in guest.trace)


def check_recovery(guest, case):
    address = connect(guest, "203.0.113.53")
    before = status(guest, address)
    assert before["stage"] == "online"
    if case == "drop":
        guest.sendppp(0xC021, ctrl(5, 113, b"shutdown"))
        guest.wait("LTE link lost", 15)
        guest.modem("ok", reconnect=True, attached=True)
    else:
        guest.send("U")
        guest.wait("DTE disconnected")
        guest.wait("Modem DTE loss")
        assert status(guest, address)["stage"] == "usb"
        time.sleep(2 if case == "usb-fast" else 17)
        guest.modem("ok", reconnect=True)

    guest.ppp("ok")
    after = status(guest, address)
    assert before["boot"] == after["boot"] and after["stage"] == "online"
    assert sum("Wi-Fi ready." in line for line in guest.trace) == 1
    assert not any("PPP connection cannot be started" in line for line in guest.trace)
    roundtrip(guest, DNS)


def check_detection(case):
    network, brand, apn = DETECTION_CASES[case]
    with boot(case, cfg=CFG.replace(b"test.example", b"@auto")) as guest:
        guest.wait("Status page ready")
        guest.modem("ok" if apn else "auto", network=network, brand=brand, apn=apn)
        guest.ppp("ok")
        state = status(guest, connect(guest, "203.0.113.53"))
        assert state["apn"] == "@auto" and state["stage"] == "online"
        assert state["network"] == network and state["checked"]
        assert state["selected"] == apn
        expected = "" if case in UNMATCHED else brand.strip().lower()
        assert state["carrier"].lower() == expected
        assert "0x1234" not in str(state) and "555" not in state["network"]


def check_simulation(case):
    config = CFG.replace(b"test.example", b"") if case == "auto" else CFG
    with boot(case, cfg=b"" if case == "locked" else config) as guest:
        if case == "locked":
            guest.wait("Locked setup SSID checked")
            guest.wait("Returned from app_main")
            assert not any("USBH_CDC" in line for line in guest.trace)
            return
        guest.wait("SIM AP settings checked")
        guest.wait("Status page ready")
        if case in ("apn-save", "offline", "timeout"):
            guest.wait("Waiting for A7670E")
            if case == "apn-save":
                check_apn(guest)
                return
            address = connect(guest)
            initial = status(guest, address)
            assert initial["stage"] == "usb"
            if case == "timeout":
                guest.wait("No LTE address", 230)
                assert status(guest, address)["boot"] == initial["boot"]
            else:
                code, page = request(guest, address, "/")
                assert (
                    code == 200
                    and b"Hotspot status" in page
                    and b"example-only" not in page
                )
                assert (
                    request(guest, address, "/status", host="other.invalid")[0] == 403
                )
            guest.modem("ok", reconnect=True)
            guest.ppp("ok")
            assert status(guest, address)["stage"] == "online"
            roundtrip(guest, DNS)
            return
        if case in RETRY_CASES:
            guest.modem(case)
            stage = {"pin": "sim", "signal": "signal", "roaming": "network"}[case]
            assert status(guest, connect(guest))["stage"] == stage
            return

        guest.modem("auto" if case == "auto" else "ok")
        guest.ppp(case)
        assert any("SIM AP settings checked" in line for line in guest.trace)
        if case in ("drop", "usb-fast", "usb-absent"):
            check_recovery(guest, case)
        else:
            roundtrip(guest, ip("1.1.1.1") if case == "fallback" else DNS)


def main():
    if not __debug__:
        raise SystemExit("Run without -O so packet assertions are enabled.")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cases", nargs="*", help=", ".join([*DEFAULT_CASES, "timeout"]))
    args = parser.parse_args()
    print(subprocess.check_output([QEMU, "--version"], text=True).splitlines()[0])
    for case in args.cases or DEFAULT_CASES:
        if case in RELEASE_CONFIGS:
            check_release(case)
        elif case in DETECTION_CASES:
            check_detection(case)
        elif case in DEFAULT_CASES or case == "timeout":
            check_simulation(case)
        else:
            parser.error(f"Unknown test: {case}")
        print("OBSERVED" if case in RELEASE_CONFIGS else "PASS", case, flush=True)


if __name__ == "__main__":
    main()
