"""Black-box ESP32-S3 boot checks and instrumented USB/Wi-Fi simulation. No external network."""

import os
import re
import select
import shutil
import struct
import subprocess
import tempfile
import time
from contextlib import contextmanager
from hashlib import sha256
from pathlib import Path

from clients import DNS, WAN, ip, tcp

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = ROOT / ".build" / "sim"
OUT.mkdir(exist_ok=True, parents=True)
QEMU = shutil.which("qemu-system-xtensa")
if not QEMU:
    raise SystemExit("Install Espressif QEMU and source the ESP-IDF environment first.")
IMAGE = (ROOT / "firmware/firmware.bin").read_bytes()
CFG = (
    b"ssid=Simulated\npassword=example-only\napn=test.example\nchannel=11\nclients=3\n"
)


@contextmanager
def boot(case, production=False, cfg=CFG):
    image = IMAGE if production else (HERE / "sim.bin").read_bytes()
    with (
        tempfile.TemporaryDirectory() as work,
        (OUT / (case + ".log")).open("w") as log,
    ):
        flash = bytearray(b"\xff" * (16 << 20))
        flash[: len(image)] = image
        flash[0x300000 : 0x300000 + len(cfg)] = cfg
        Path(work, "flash.bin").write_bytes(flash)
        fuse = bytearray(1024)
        fuse[38] = 12  # IDF QEMU defaults, ESP32-S3 revision 0.3
        Path(work, "efuse.bin").write_bytes(fuse)
        command = [
            str(QEMU),
            "-M",
            "esp32s3",
            "-m",
            "32M",
            "-nographic",
            "-serial",
            "mon:stdio",
            "-nic",
            "none",
            "-drive",
            "file=flash.bin,if=mtd,format=raw",
            "-drive",
            "file=efuse.bin,if=none,format=raw,id=efuse",
            "-global",
            "driver=nvram.esp32s3.efuse,property=drive,value=efuse",
            "-global",
            "driver=timer.esp32s3.timg,property=wdt_disable,value=true",
        ]
        print(
            "CASE",
            case,
            "release" if production else "instrumented",
            sha256(image).hexdigest(),
            file=log,
        )
        p = subprocess.Popen(
            command,
            cwd=work,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            bufsize=0,
        )
        try:
            yield Guest(p, log)
            print("CHECKS COMPLETE", case, file=log)
        finally:
            p.terminate()
            try:
                p.wait(timeout=3)
            except subprocess.TimeoutExpired:
                p.kill()
                p.wait()


class Guest:
    def __init__(self, p, log):
        self.p = p
        self.log = log
        self.buf = b""
        self.trace = []
        self.pppstream = b""

    def send(self, s):
        print("HOST", s, file=self.log, flush=True)
        for i in range(0, len(s) + 1, 64):
            self.p.stdin.write((s + "\n")[i : i + 64].encode())
            time.sleep(0.003)

    def line(self, end):
        while b"\n" not in self.buf:
            left = end - time.monotonic()
            if left <= 0 or not select.select([self.p.stdout], [], [], left)[0]:
                raise TimeoutError(self.trace[-5:])
            b = os.read(self.p.stdout.fileno(), 8192)
            if not b:
                raise RuntimeError("Emulator stopped")
            self.buf += b
        raw, self.buf = self.buf.split(b"\n", 1)
        s = raw.decode(errors="replace").strip()
        print(s, file=self.log, flush=True)
        self.trace.append(s)
        if re.search(
            r"Guru Meditation|panic.ed|abort\(\)|assert failed|ESP_ERROR_CHECK failed|Stack canary",
            s,
            re.IGNORECASE,
        ):
            raise RuntimeError(s)
        return s

    def wait(self, match, timeout=8):
        end = time.monotonic() + timeout
        while True:
            s = self.line(end)
            if match in s:
                return s

    def modem(
        self,
        case,
        reconnect=False,
        attached=False,
        apn="test.example",
        network="",
        brand="",
        card="00000000000000000001",
        reject="",
    ):
        """Respond to the real driver until dial-up or the expected retry."""
        if not reconnect:
            self.wait("Waiting for A7670E")
            self.send("X")
            self.wait("No matched USB Modem")
        if not attached:
            self.send("D")
            self.wait("Matched USB Modem")
        context = "default"
        answers = {
            "AT": "",
            "ATE1": "",
            "AT+CGMI": "SIMCOM INCORPORATED",
            "AT+CGMM": "A7670E",
            "AT+CGMR": "A7670E-Test",
            "AT+CPIN?": "+CPIN: READY",
            "AT+CSQ": "+CSQ: 21,99",
            "AT+CEREG?": "+CEREG: 0,1",
        }
        if network.startswith("238-") and card:
            answers["AT+CICCID"] = f"+ICCID: {card}"
        if network:
            answers["AT+CPSI?"] = f"+CPSI: LTE,Online,{network},0x1234,555,0"
        if brand:
            answers["AT+CSPN?"] = f'+CSPN: "{brand}",1'
        if case == "pin":
            answers["AT+CPIN?"] = "+CPIN: SIM PIN"
        if case == "signal":
            answers["AT+CSQ"] = "+CSQ: 99,99"
        if case == "roaming":
            answers["AT+CEREG?"] = "+CEREG: 0,5"
        for i in range(35):
            line = self.wait("WIRE M", 20 if reconnect else 8)
            cmd = bytes.fromhex(line.split("WIRE M")[1]).decode().strip()
            print("AT request", cmd, file=self.log)
            if cmd == "AT+CICCID" and card is None:
                self.send("M" + (cmd + "\r\r\nERROR\r\n").encode().hex())
                continue
            if cmd == "AT+CSPN?" and brand is None:
                self.send("M" + (cmd + "\r\r\nERROR\r\n").encode().hex())
                continue
            if cmd == "ATD*99***1#":
                assert case in ("ok", "auto")
                assert context == ("default" if case == "auto" else apn)
                if reject == "dial":
                    self.send("M" + (cmd + "\r\r\nNO CARRIER\r\n").encode().hex())
                    return
                self.send("M" + (cmd + "\r\r\nCONNECT\r\n").encode().hex())
                return
            elif cmd == "AT+CGDCONT?":
                result = '+CGDCONT: 1,"IP","' + context + '","0.0.0.0",0,0'
            elif case != "auto" and cmd == f'AT+CGDCONT=1,"IP","{apn}"':
                result = ""
                if reject == "pdp":
                    self.send("M" + (cmd + "\r\r\nERROR\r\n").encode().hex())
                    return
                context = apn
            else:
                result = answers[cmd]
            response = (
                cmd + "\r\r\n" + (result + "\r\n\r\n" if result else "") + "OK\r\n"
            ).encode()
            self.send("M" + response.hex())
            if (case, cmd) in [
                ("pin", "AT+CPIN?"),
                ("signal", "AT+CSQ"),
                ("roaming", "AT+CEREG?"),
            ]:
                self.wait("Retry 1/")
                retry = (
                    bytes.fromhex(self.wait("WIRE M").split("WIRE M")[1])
                    .decode()
                    .strip()
                )
                assert retry == cmd and not any(
                    "Hotspot ready" in s for s in self.trace
                )
                return
        raise RuntimeError("Unexpected modem state")

    def sendppp(self, proto, data):
        body = b"\xff\x03" + struct.pack("!H", proto) + data
        body += struct.pack("<H", fcs(body) ^ 65535)
        wire = (
            b"\x7e"
            + b"".join(
                bytes([125, c ^ 32]) if c < 32 or c in (125, 126) else bytes([c])
                for c in body
            )
            + b"\x7e"
        )
        self.send("M" + wire.hex())

    def ppp(self, case, probe=None):
        """Negotiate PPP and respond to TCP handshakes entirely inside QEMU."""
        self.probes = []
        self.negotiate(case, probe)
        if probe is None:
            assert not self.probes
        else:
            assert self.probes == ["1.1.1.1"] + (
                [] if probe == "first" else ["8.8.8.8"]
            )

    def probe(self, packet, outcome):
        assert packet[9] == 6 and packet[12:16] == WAN
        dest = packet[16:20]
        port, target, seq = struct.unpack("!HHI", packet[20:28])
        assert target == 443
        assert len(packet) == 20 + (packet[32] >> 4) * 4
        if not packet[33] & 2:
            return
        assert dest in (ip("1.1.1.1"), ip("8.8.8.8"))
        self.probes.append(".".join(map(str, dest)))
        accept = outcome == "first" or (outcome == "second" and len(self.probes) == 2)
        print("TCP probe", self.probes[-1], accept, file=self.log)
        self.sendppp(
            0x21, tcp(dest, WAN, 443, port, 444, seq + 1, 18 if accept else 20, b"")
        )

    def negotiate(self, case, probe):
        """Negotiate LCP (0xc021), then IPCP (0x8021) with an IPv4 and optional DNS offer."""
        end = time.monotonic() + 10
        local = {0xC021: False, 0x8021: False}
        got_nak = False
        while True:
            s = self.line(end)
            if "Hotspot ready." in s:
                assert all(local.values()) and got_nak
                return
            if "WIRE M" not in s:
                continue
            frames = self.decode(bytes.fromhex(s.split("WIRE M")[1]))
            for proto, payload in frames:
                if proto == 0x21:
                    assert probe
                    if probe == "detach":
                        self.send("U")
                        return
                    self.probe(payload, probe)
                    continue
                code, seq, length = struct.unpack("!BBH", payload[:4])
                assert length == len(payload)
                data = payload[4:length]
                print(
                    "PPP", hex(proto), code, seq, data.hex(), file=self.log, flush=True
                )
                if proto == 0xC021 and code == 5 and probe == "fail":
                    assert all(local.values()) and got_nak
                    self.sendppp(proto, ctrl(6, seq, b""))
                    return
                if code == 2:
                    local[proto] = True
                    continue
                if proto == 0xC021 and code == 9:
                    self.sendppp(proto, ctrl(10, seq, bytes(4) + data[4:]))
                    continue
                if code != 1:
                    raise RuntimeError("Unexpected PPP packet " + s)
                if proto == 0xC021:
                    self.sendppp(proto, ctrl(1, 111, b"\x05\x06\x12\x34\x56\x78"))
                    self.sendppp(proto, ctrl(2, seq, data))
                elif proto == 0x8021:
                    if not local[proto]:
                        self.sendppp(proto, ctrl(1, 112, b"\x03\x06" + ip("10.23.0.1")))
                    opts = list(options(data))
                    bad = b"".join(
                        v
                        for k, v in opts
                        if k not in (3, 129, 131)
                        or (case == "fallback" and k in (129, 131))
                    )
                    if bad:
                        self.sendppp(proto, ctrl(4, seq, bad))
                        continue
                    desired = {3: WAN, 129: DNS, 131: ip("203.0.113.54")}
                    nak = b"".join(
                        bytes([k, 6]) + desired[k]
                        for k, v in opts
                        if v[2:] != desired[k]
                    )
                    if nak:
                        got_nak = True
                        self.sendppp(proto, ctrl(3, seq, nak))
                    else:
                        self.sendppp(proto, ctrl(2, seq, data))
                else:
                    raise RuntimeError("Unexpected protocol " + hex(proto))

    def decode(self, b):
        chunks = (self.pppstream + b).split(b"\x7e")
        self.pppstream = chunks.pop()
        for raw in chunks:
            if not raw:
                continue
            d = re.sub(
                b"\x7d(.)", lambda m: bytes([m[1][0] ^ 32]), raw, flags=re.DOTALL
            )
            assert fcs(d) == 0xF0B8
            if d.startswith(b"\xff\x03"):
                d = d[2:]
            length = 1 if d[0] & 1 else 2
            yield int.from_bytes(d[:length], "big"), d[length:-2]


def fcs(b):
    n = 65535
    for v in b:
        n ^= v
        for _ in range(8):
            n = (n >> 1) ^ (0x8408 if n & 1 else 0)
    return n


def options(data):
    while data:
        k, size = data[:2]
        assert 2 <= size <= len(data)
        yield k, data[:size]
        data = data[size:]


def ctrl(code, seq, data):
    return struct.pack("!BBH", code, seq, 4 + len(data)) + data
