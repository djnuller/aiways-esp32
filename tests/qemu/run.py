"""Run one or more local hotspot scenarios. Never opens a physical serial port."""

import argparse
import subprocess
import time

from clients import DNS, ip, roundtrip
from guest import CFG, QEMU, boot, ctrl

RELEASE_CONFIGS = {
    "release-empty": b"",
    "release-invalid": CFG.replace(b"example-only", b"short"),
    "release-valid": CFG,
}
RETRY_CASES = ("pin", "signal", "roaming")
DEFAULT_CASES = [
    *RELEASE_CONFIGS,
    "ok",
    "auto",
    "fallback",
    *RETRY_CASES,
    "drop",
    "usb-fast",
    "usb-absent",
]


def check_release(case):
    """Boot the unchanged release image up to QEMU's USB boundary."""
    with boot(case, production=True, cfg=RELEASE_CONFIGS[case]) as guest:
        guest.wait("App version:      1.0.1")
        if case == "release-valid":
            guest.wait("USBH_CDC: iot usbh cdc version")
            try:
                guest.wait("Hotspot ready", 5)
            except TimeoutError:
                return
            raise AssertionError("Unexpected AP without modem")

        guest.wait("Missing or invalid config")
        guest.wait("Returned from app_main")
        assert not any("USBH_CDC" in line for line in guest.trace)


def check_restart(guest, case):
    if case == "drop":
        # Remote peer sends an LCP Terminate-Request.
        guest.sendppp(0xC021, ctrl(5, 113, b"shutdown"))
    else:
        guest.send("U")
        guest.wait("DTE disconnected")
        guest.wait("Modem DTE loss")
        if case == "usb-fast":
            time.sleep(2)
            guest.modem("ok", reconnect=True)

    # A previous PPP session may still be closing. Require a real reboot
    # and fresh data exchange, even when the modem already reports running.
    guest.wait("Waiting for A7670E", 18)
    assert any("LTE link lost" in line for line in guest.trace)
    guest.modem("ok", reconnect=True)
    guest.ppp("ok")
    roundtrip(guest, DNS)


def check_simulation(case):
    config = CFG.replace(b"test.example", b"") if case == "auto" else CFG
    with boot(case, cfg=config) as guest:
        if case == "timeout":
            guest.wait("Waiting for A7670E")
            guest.wait("No LTE address", 230)
            guest.wait("Waiting for A7670E", 10)
            return
        if case in RETRY_CASES:
            guest.modem(case)
            return

        guest.modem("auto" if case == "auto" else "ok")
        guest.ppp(case)
        assert any("SIM AP settings checked" in line for line in guest.trace)
        if case in ("drop", "usb-fast", "usb-absent"):
            check_restart(guest, case)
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
        elif case in DEFAULT_CASES or case == "timeout":
            check_simulation(case)
        else:
            parser.error(f"Unknown test: {case}")
        print("OBSERVED" if case == "release-valid" else "PASS", case, flush=True)


if __name__ == "__main__":
    main()
