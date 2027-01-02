"""Send HTTP over the simulated LAN to the real ESP-IDF server, even without PPP."""

import json
import struct
import time
from itertools import count

from clients import AP, GW, ip, lease, recv_lan, tcp

PORTS = count(41000)
MAC = bytes.fromhex("020000000009")


def request(
    guest, address, path, body=None, origin="http://192.168.4.1", host="192.168.4.1"
):
    port = next(PORTS)
    seq, ack = 100, 0

    def send(flags, data=b""):
        packet = tcp(address, GW, port, 80, seq, ack, flags, data)
        guest.send("L" + (AP + MAC + b"\x08\x00" + packet).hex())

    def receive():
        for _ in range(10):
            packet = recv_lan(guest, MAC, address, raw=True)
            if packet[9] == 6 and packet[20:24] == struct.pack("!HH", 80, port):
                assert packet[12:20] == GW + address
                return packet
        raise AssertionError("Missing server response")

    send(2)
    reply = receive()
    assert reply[33] & 18 == 18
    ack = int.from_bytes(reply[24:28], "big") + 1
    seq += 1
    send(16)
    method = "POST" if body is not None else "GET"
    body = body or b""
    query = (
        f"{method} {path} HTTP/1.1\r\nHost: {host}\r\nOrigin: {origin}\r\n"
        f"X-Aiways: save\r\nContent-Length: {len(body)}\r\n\r\n"
    ).encode() + body
    send(24, query)
    seq += len(query)
    response = b""
    for _ in range(80):
        packet = receive()
        assert not packet[33] & 4
        payload = packet[20 + (packet[32] >> 4) * 4 :]
        if not payload:
            continue
        if int.from_bytes(packet[24:28], "big") == ack:
            response += payload
            ack += len(payload)
        send(16)
        if b"\r\n\r\n" in response:
            headers, data = response.split(b"\r\n\r\n", 1)
            length = int(
                headers.lower().split(b"content-length: ")[1].split(b"\r\n")[0]
            )
            if len(data) == length:
                send(20)  # close this synthetic client
                code = int(headers.split()[1])
                print("HTTP", method, path, code, file=guest.log)
                return code, data
    raise AssertionError("Incomplete HTTP response")


def status(guest, address):
    code, data = request(guest, address, "/status")
    assert code == 200 and b"example-only" not in data
    return json.loads(data)


def connect(guest, dns="1.1.1.1"):
    return lease(guest, MAC, ip(dns))


def check_apn(guest):
    address = connect(guest)
    state = status(guest, address)
    assert state["apn"] == "test.example" and state["stage"] == "usb"
    assert request(guest, address, "/apn", b"bredband.oister.dk")[0] == 403
    guest.send("B1")
    guest.wait("Button updated")
    assert (
        request(guest, address, "/apn", b"wrong", origin="http://other.invalid")[0]
        == 403
    )
    assert request(guest, address, "/apn", b"bad\napn")[0] == 400
    assert request(guest, address, "/apn", b"bredband.oister.dk") == (200, b"saved")
    time.sleep(2.5)
    pending = status(guest, address)
    assert pending["restart"] and pending["boot"] == state["boot"]
    guest.send("B0")
    guest.wait("Waiting for A7670E", 10)
    address = connect(guest)
    assert status(guest, address)["apn"] == "bredband.oister.dk"
    guest.modem("ok", reconnect=True, apn="bredband.oister.dk")
    guest.ppp("ok")
    assert status(guest, address)["stage"] == "online"
    guest.send("B1")
    guest.wait("Button updated")
    assert request(guest, address, "/apn", b"") == (200, b"saved")
    guest.send("B0")
    guest.wait("Waiting for A7670E", 10)
    assert status(guest, connect(guest))["apn"] == "test.example"
    guest.modem("ok", reconnect=True)
    guest.ppp("ok")
    assert status(guest, connect(guest, "203.0.113.53"))["stage"] == "online"
