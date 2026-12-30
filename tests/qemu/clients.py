"""Synthetic LAN clients and remote UDP/HTTP endpoints."""

import struct
import time
from ipaddress import IPv4Address


def ip(s):
    return IPv4Address(s).packed


WAN = ip("10.23.0.2")
DNS = ip("203.0.113.53")

AP = bytes.fromhex("020000000001")
GW = ip("192.168.4.1")
EXT = ip("198.51.100.10")
BCAST = b"\xff" * 6


def checksum(msg):
    msg += bytes(len(msg) % 2)
    s = sum(x for (x,) in struct.iter_unpack("!H", msg))
    while s >> 16:
        s = (s & 65535) + (s >> 16)
    return 65535 - s


def udp(src, dst, sport, dport, msg):
    body = struct.pack("!HHHH", sport, dport, len(msg) + 8, 0) + msg
    head = (
        struct.pack("!BBHHHBBH", 0x45, 0, 20 + len(body), 123, 0, 64, 17, 0) + src + dst
    )
    return head[:10] + struct.pack("!H", checksum(head)) + head[12:] + body


def read_udp(pkt):
    assert checksum(pkt[:20]) == 0 and pkt[9] == 17 and pkt[0] == 69
    assert len(pkt) == int.from_bytes(pkt[2:4], "big")
    sport, dport, size, cs = struct.unpack("!HHHH", pkt[20:28])
    assert size == len(pkt) - 20
    if cs:
        assert checksum(pkt[12:20] + struct.pack("!HH", 17, size) + pkt[20:]) == 0
    return pkt[12:16], pkt[16:20], sport, dport, pkt[28:]


def recv_lan(g, mac, client_ip=None, raw=False):
    """Answer ARP for this client while waiting for an IPv4 packet."""
    end = time.monotonic() + 5
    while True:
        line = g.line(end)
        if "WIRE L" not in line:
            continue
        frame = bytes.fromhex(line.split("WIRE L")[1])
        if frame[12:14] == b"\x08\x06":
            if client_ip and frame[-4:] == client_ip:
                g.send(
                    "L"
                    + (
                        AP
                        + mac
                        + b"\x08\x06"
                        + frame[14:20]
                        + b"\x00\x02"
                        + mac
                        + client_ip
                        + AP
                        + GW
                    ).hex()
                )
            continue
        if frame[12:14] == b"\x08\x00":
            assert frame[:6] in (mac, BCAST)
            return frame[14:] if raw else read_udp(frame[14:])


def lease(g, mac, dns):
    """DHCP Discover/Offer, then Request/Ack. Check the gateway and DNS."""
    xid = b"\x01\x02\x03" + mac[-1:]
    req = (
        b"\x01\x01\x06\x00"
        + xid
        + b"\x00\x00\x80\x00"
        + bytes(16)
        + mac
        + bytes(202)
        + b"\x63\x82\x53\x63"
    )
    assert len(req) == 240
    addr = None
    for msgtype, reply in [(1, 2), (3, 5)]:
        opt = bytes([53, 1, msgtype])
        if addr:
            opt += b"\x32\x04" + addr + b"\x36\x04" + GW
        packet = (req + opt + b"\x37\x03\x01\x03\x06\xff").ljust(300, b"\0")
        g.send(
            "L"
            + (
                BCAST
                + mac
                + b"\x08\x00"
                + udp(bytes(4), bytes([255]) * 4, 68, 67, packet)
            ).hex()
        )
        src, _dest, sport, dport, ans = recv_lan(g, mac)
        assert (src, sport, dport) == (GW, 67, 68)
        assert ans[4:8] == xid and ans[28:34] == mac and ans[0] == 2
        if addr:
            assert addr == ans[16:20]
        addr = ans[16:20]
        assert addr[:3] == GW[:3] and 1 < addr[-1] < 255
        data = ans[240:]
        opts = {}
        while data and data[0] != 255:
            if not data[0]:
                data = data[1:]
                continue
            k, n = data[:2]
            opts[k] = data[2 : 2 + n]
            data = data[2 + n :]
        print(
            "DHCP",
            reply,
            IPv4Address(addr),
            "DNS",
            IPv4Address(opts[6][:4]),
            file=g.log,
            flush=True,
        )
        assert (
            opts[53] == bytes([reply]) and opts[3][:4] == GW and opts[6][:4] == dns
        ), opts
    return addr


def roundtrip(g, dns):
    """Three clients share one source port. Return replies in reverse order."""
    ports = {}
    for i in [2, 3, 4]:
        mac = bytes([2, 0, 0, 0, 0, i])
        addr = lease(g, mac, dns)
        msg = b"local-test-" + bytes([i])
        g.send("L" + (AP + mac + b"\x08\x00" + udp(addr, EXT, 15888, 9000, msg)).hex())
        end = time.monotonic() + 6
        found = False
        while not found:
            line = g.line(end)
            if "WIRE M" not in line:
                continue
            for proto, payload in g.decode(bytes.fromhex(line.split("WIRE M")[1])):
                if proto != 0x21:
                    continue
                src, dst, sport, dport, body = read_udp(payload)
                assert (src, dst, dport, body) == (WAN, EXT, 9000, msg)
                assert sport not in ports
                ports[sport] = (addr, mac, msg)
                found = True
        print(
            "NAT",
            IPv4Address(addr),
            15888,
            "->",
            IPv4Address(WAN),
            sport,
            file=g.log,
            flush=True,
        )
    assert len({value[0] for value in ports.values()}) == 3
    for port, (addr, mac, msg) in reversed(ports.items()):
        g.sendppp(0x21, udp(EXT, WAN, 9000, port, b"reply-" + msg))
        reply = recv_lan(g, mac, addr)
        assert reply == (EXT, addr, 9000, 15888, b"reply-" + msg), reply
        print("RETURN verified", port, IPv4Address(addr), file=g.log, flush=True)
    print("3 mapped clients OK")
    client_ip, client_mac, _ = next(iter(ports.values()))
    tcp_test(g, client_ip, client_mac)


def tcp(src, dst, sport, dport, seq, ack, flags, msg):
    body = (
        struct.pack("!HHIIBBHHH", sport, dport, seq, ack, 80, flags, 8192, 0, 0) + msg
    )
    cs = checksum(src + dst + struct.pack("!HH", 6, len(body)) + body)
    head = (
        struct.pack("!BBHHHBBH", 0x45, 0, 20 + len(body), 123, 0, 64, 6, 0) + src + dst
    )
    return (
        head[:10]
        + struct.pack("!H", checksum(head))
        + head[12:]
        + body[:16]
        + struct.pack("!H", cs)
        + body[18:]
    )


def tcp_test(g, addr, mac):
    mapped = None

    def verify(pkt, src, dst, sport, dport, seq, ack, flags, body):
        assert pkt[12:20] == src + dst and pkt[9] == 6 and checksum(pkt[:20]) == 0
        assert (
            checksum(src + dst + struct.pack("!HH", 6, len(pkt) - 20) + pkt[20:]) == 0
        )
        assert struct.unpack("!HHIIBB", pkt[20:34]) == (
            sport,
            dport,
            seq,
            ack,
            80,
            flags,
        )
        assert pkt[40:] == body

    def outbound(seq, ack, flags, msg=b""):
        nonlocal mapped
        g.send(
            "L"
            + (
                AP + mac + b"\x08\x00" + tcp(addr, EXT, 44000, 80, seq, ack, flags, msg)
            ).hex()
        )
        end = time.monotonic() + 6
        while True:
            line = g.line(end)
            if "WIRE M" not in line:
                continue
            for proto, pkt in g.decode(bytes.fromhex(line.split("WIRE M")[1])):
                if proto != 0x21:
                    continue
                if mapped is None:
                    mapped = int.from_bytes(pkt[20:22], "big")
                verify(pkt, WAN, EXT, mapped, 80, seq, ack, flags, msg)
                return

    def inbound(seq, ack, flags, msg=b""):
        g.sendppp(0x21, tcp(EXT, WAN, 80, mapped, seq, ack, flags, msg))
        pkt = recv_lan(g, mac, addr, raw=True)
        verify(pkt, EXT, addr, 80, 44000, seq, ack, flags, msg)

    outbound(100, 0, 2)
    inbound(900, 101, 18)
    outbound(101, 901, 16)
    request = b"GET /check HTTP/1.1\r\nHost: test.invalid\r\n\r\n"
    response = b"HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK"
    outbound(101, 901, 24, request)
    inbound(901, 101 + len(request), 24, response)
    outbound(101 + len(request), 901 + len(response), 16)
    print("TCP handshake + HTTP request and reply payloads verified", file=g.log)
    print("TCP and HTTP payload OK")
