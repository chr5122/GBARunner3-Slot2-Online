#!/usr/bin/env python3
"""Comprehensive automated test suite for gbr3_relay.py v2 (legacy + RS4 2-4P)."""
import socket
import struct
import subprocess
import sys
import time

import gbr3_relay as r


def make_g3_wire(room_id, cid, g3_seq, wire_seq, msg_type, sender, recipient, words):
    g3 = struct.pack(r.HDR_FMT, r.MAGIC, r.VERSION, r.MSG_DATA, room_id, cid, g3_seq & 0xFFFF)
    wh = struct.pack(r.WIRE_MSG_FMT, r.WIRE_MAGIC, wire_seq, msg_type, sender, recipient, len(words))
    body = struct.pack(f"<{len(words)}I", *words) if words else b""
    return g3 + wh + body


def assert_arm7_valid(raw_udp, expected_room, target_cid, target_sender, prev_wire_seq):
    """Verify every packet emitted by the relay passes LinkWifi.c + RfuRadio.cpp checks verbatim."""
    assert len(raw_udp) <= 320
    magic, ver, mtype, room, cid, g3_seq = struct.unpack_from(r.HDR_FMT, raw_udp, 0)
    assert magic == r.MAGIC and ver == r.VERSION and mtype == r.MSG_DATA
    assert room == expected_room
    assert cid != target_cid, "LinkWifi.c drops packets where cid == sClientId!"
    wire_bytes = raw_udp[r.HDR_LEN :]
    assert r.WIRE_MSG_LEN <= len(wire_bytes) <= 120
    w_magic, w_seq, msg_type, sender, recipient, length = struct.unpack_from(r.WIRE_MSG_FMT, wire_bytes, 0)
    assert w_magic == r.WIRE_MAGIC
    assert w_seq > prev_wire_seq, f"non-monotonic wire_seq: {w_seq} <= {prev_wire_seq}"
    assert 1 <= msg_type <= 5
    assert length <= r.MAX_MSG_WORDS
    assert len(wire_bytes) == r.WIRE_MSG_LEN + length * 4
    assert (sender & ~15) != (target_sender & ~15), "RfuRadio.cpp rejects self-sender!"
    assert recipient == target_sender
    words = struct.unpack_from(f"<{length}I", wire_bytes, r.WIRE_MSG_LEN)
    return w_seq, msg_type, sender, words


def test_wifi_probe():
    core = r.RelayCore()
    addr = ("192.0.2.7", 40000)
    out = []
    def echo(room, cid, seq, body):
        req = struct.pack(r.HDR_FMT, r.MAGIC, r.VERSION, r.MSG_ECHO_REQ, room, cid, seq)
        core.process_packet(req + body, addr, 100.0, lambda p, dst: out.append((p, dst)))

    for cid in range(1, r.MAX_ROOMS + 2):
        room = 0xF0000000 | cid
        echo(room, cid, 1, b"WT")
        ack = struct.pack(r.HDR_FMT, r.MAGIC, r.VERSION, r.MSG_ECHO_ACK, room, cid, 1)
        assert out.pop() == (ack + b"\x00WT", addr)
    assert not core.rooms and not core.rs4_rooms
    echo(123, 1, 2, b"HI")
    echo(0xF0000001, 1, 3, b"WT")
    assert list(core.rooms) == [123]
    core.rates[addr[0]] = (100.0, r.MAX_PPS)
    out.clear()
    echo(0xF0000001, 1, 4, b"WT")
    assert not out
    print("PASS test_wifi_probe")


def test_legacy_passthrough():
    core = r.RelayCore()
    out = []
    send = lambda data, dst: out.append((data, dst))
    a1, a2 = ("10.0.0.1", 5001), ("10.0.0.2", 5002)
    t = 100.0
    # Legacy RFU & 2P Cable Advertisement (words[1] == 2)
    p1 = make_g3_wire(100, 0x1111, 1, 1, r.MSG_TYPE_ADV, 0xE4D0, 0, (r.RS_ADV_MAGIC, 2))
    p2 = make_g3_wire(100, 0x2222, 1, 1, r.MSG_TYPE_ADV, 0xF130, 0, (r.RS_ADV_MAGIC, 2))
    core.process_packet(p1, a1, t, send)
    assert out == []
    core.process_packet(p2, a2, t, send)
    assert out == [(p2, a1)]
    out.clear()
    # Legacy Payload passthrough
    pay = make_g3_wire(100, 0x1111, 2, 2, r.MSG_TYPE_PAYLOAD, 0xE4D0, 0xF130, (1, 0xAAAA, 0xBBBB, 0xCCCC, 0xDDDD))
    core.process_packet(pay, a1, t, send)
    assert out == [(pay, a2)]
    print("PASS test_legacy_passthrough")


def test_mixed_version_fallback():
    """1 legacy v1.5.8 client (adv[1]==2) + 1 new v1.7 client (adv[1]==4) fall back to 2P P2P."""
    core = r.RelayCore()
    out = []
    send = lambda data, dst: out.append((data, dst))
    a_old, a_new = ("10.0.0.1", 5001), ("10.0.0.2", 5002)
    t = 100.0
    p_old = make_g3_wire(200, 0x1111, 1, 1, r.MSG_TYPE_ADV, 0xE4D0, 0, (r.RS_ADV_MAGIC, 2))
    p_new = make_g3_wire(200, 0x2222, 1, 1, r.MSG_TYPE_ADV, 0xF130, 0, (r.RS_ADV_MAGIC, 4))
    core.process_packet(p_old, a_old, t, send)
    out.clear()
    core.process_packet(p_new, a_new, t, send)
    # Must forward p_new raw to a_old instead of swallowing into RS4!
    assert out == [(p_new, a_old)]
    print("PASS test_mixed_version_fallback")


def run_rs4_n_players(n_players):
    core = r.RelayCore()
    out = []
    send = lambda data, dst: out.append((data, dst))
    room = 300 + n_players
    addrs = [(f"10.0.0.{i+1}", 6000 + i) for i in range(n_players)]
    cids = [0x4000 + i for i in range(n_players)]
    sids = [0x8100 + i * 0x10 for i in range(n_players)]
    wseqs_in = [0] * n_players
    wseqs_out = [0] * n_players
    t = 1000.0

    def tx(i, mtype, recip, words):
        wseqs_in[i] += 1
        pkt = make_g3_wire(room, cids[i], wseqs_in[i], wseqs_in[i], mtype, sids[i], recip, words)
        core.process_packet(pkt, addrs[i], t, send)

    # 1. Join N players
    epoch = 0
    for i in range(n_players):
        out.clear()
        tx(i, r.MSG_TYPE_ADV, 0, (r.RS_ADV_MAGIC, 4))
        assert len(out) == i + 1
        for j, (raw, dst) in enumerate(out):
            assert dst == addrs[j]
            wseqs_out[j], _, _, words = assert_arm7_valid(raw, room, cids[j], sids[j], wseqs_out[j])
            assert words[0] == r.RS4_STATE_MAGIC
            epoch = words[1]
            meta = words[2]
            assert (meta & 0xFF) == r.RS4_FLAG_LOBBY
            assert ((meta >> 8) & 0xF) == j
            assert ((meta >> 12) & 0xF) == i + 1

    # 2. Non-host (seat 1) tries to start -> rejected (remains LOBBY)
    out.clear()
    tx(1, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_CTL_MAGIC, epoch, r.RS4_CTL_START))
    assert len(out) == 1
    wseqs_out[1], _, _, words = assert_arm7_valid(out[0][0], room, cids[1], sids[1], wseqs_out[1])
    assert (words[2] & 0xFF) == r.RS4_FLAG_LOBBY

    # 3. Host (seat 0) starts -> all N get RUNNING
    out.clear()
    tx(0, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_CTL_MAGIC, epoch, r.RS4_CTL_START))
    assert len(out) == n_players
    for j, (raw, dst) in enumerate(out):
        assert dst == addrs[j]
        wseqs_out[j], _, _, words = assert_arm7_valid(raw, room, cids[j], sids[j], wseqs_out[j])
        assert words[0] == r.RS4_STATE_MAGIC and (words[2] & 0xFF) == r.RS4_FLAG_RUNNING
        assert ((words[2] >> 12) & 0xF) == n_players

    # 4. Run 40 lockstep rounds (exceeds 32-entry history ring to test ring eviction)
    for seq in range(1, 41):
        out.clear()
        for i in range(n_players):
            tx(i, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_TX_MAGIC, epoch, seq, seq * 10 + i, 1, 2, 3))
        assert len(out) == n_players
        for j, (raw, dst) in enumerate(out):
            wseqs_out[j], _, _, words = assert_arm7_valid(raw, room, cids[j], sids[j], wseqs_out[j])
            assert words[0] == r.RS4_FRAME_MAGIC and words[1] == epoch and words[2] == seq
            assert len(words) == 3 + 4 * n_players
            for p in range(n_players):
                assert words[3 + p * 4 : 7 + p * 4] == (seq * 10 + p, 1, 2, 3)

    # 5. Retransmit from history (round 35 via duplicate RS4_TX, round 39 via RS4_CTL_SYNC)
    out.clear()
    tx(n_players - 1, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_TX_MAGIC, epoch, 35, 0, 0, 0, 0))
    assert len(out) == 1 and out[0][1] == addrs[-1]
    wseqs_out[-1], _, _, words = assert_arm7_valid(out[0][0], room, cids[-1], sids[-1], wseqs_out[-1])
    assert words[0] == r.RS4_FRAME_MAGIC and words[2] == 35 and words[3] == 350

    out.clear()
    tx(0, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_CTL_MAGIC, epoch, r.RS4_CTL_SYNC, 39))
    assert len(out) == 1 and out[0][1] == addrs[0]
    wseqs_out[0], _, _, words = assert_arm7_valid(out[0][0], room, cids[0], sids[0], wseqs_out[0])
    assert words[0] == r.RS4_FRAME_MAGIC and words[2] == 39 and words[3] == 390
    print(f"PASS test_rs4_{n_players}p_lifecycle_and_retx")


def test_pipelining_nat_roam_and_reopen():
    core = r.RelayCore()
    out = []
    send = lambda data, dst: out.append((data, dst))
    room = 444
    addrs = [("10.1.0.1", 7001), ("10.1.0.2", 7002), ("10.1.0.3", 7003)]
    cids = [0x5001, 0x5002, 0x5003]
    sids = [0x9010, 0x9020, 0x9030]
    wseq = [0, 0, 0]
    t = 2000.0

    def tx(i, mtype, recip, words, addr_override=None):
        wseq[i] += 1
        pkt = make_g3_wire(room, cids[i], wseq[i], wseq[i], mtype, sids[i], recip, words)
        core.process_packet(pkt, addr_override or addrs[i], t, send)

    # Seat 0, 1, 2 join -> Seat 0 leaves in lobby -> Seat 1 becomes new Host (seat 0)!
    for i in range(3):
        tx(i, r.MSG_TYPE_ADV, 0, (r.RS_ADV_MAGIC, 4))
    out.clear()
    tx(0, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_CTL_MAGIC, 1, r.RS4_CTL_LEAVE))
    assert len(out) == 2
    # Seat 1 is now seat 0, seat 2 is now seat 1
    assert ((r.parse_wire_message(out[0][0][r.HDR_LEN :])[4][2] >> 8) & 0xF) == 0
    assert ((r.parse_wire_message(out[1][0][r.HDR_LEN :])[4][2] >> 8) & 0xF) == 1

    # New host (idx 1) starts 2-player session
    out.clear()
    tx(1, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_CTL_MAGIC, 1, r.RS4_CTL_START))
    assert len(out) == 2

    # Pipelining: idx 1 sends rounds 1 AND 2 before idx 2 sends anything
    out.clear()
    tx(1, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_TX_MAGIC, 1, 1, 11, 0, 0, 0))
    tx(1, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_TX_MAGIC, 1, 2, 22, 0, 0, 0))
    assert out == []

    # NAT roam: idx 2 switches UDP port while sending round 2 BEFORE round 1!
    roamed_addr = ("10.1.0.3", 9999)
    tx(2, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_TX_MAGIC, 1, 2, 202, 0, 0, 0), addr_override=roamed_addr)
    assert out == []  # waiting for round 1
    tx(2, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_TX_MAGIC, 1, 1, 101, 0, 0, 0), addr_override=roamed_addr)
    # Both round 1 AND round 2 cascade immediately, delivered to roamed_addr!
    assert len(out) == 4
    seqs_sent = [r.parse_wire_message(pkt[r.HDR_LEN :])[4][2] for pkt, _ in out]
    dsts_sent = [dst for _, dst in out]
    assert seqs_sent == [1, 1, 2, 2]
    assert roamed_addr in dsts_sent and addrs[2] not in dsts_sent

    # Leave mid-match -> STOPPED -> fresh join opens epoch 2 cleanly
    out.clear()
    tx(2, r.MSG_TYPE_PAYLOAD, r.RELAY_SENDER_ID, (r.RS4_CTL_MAGIC, 1, r.RS4_CTL_LEAVE), addr_override=roamed_addr)
    assert len(out) == 1
    assert (r.parse_wire_message(out[0][0][r.HDR_LEN :])[4][2] & 0xFF) == r.RS4_FLAG_STOPPED

    out.clear()
    tx(1, r.MSG_TYPE_ADV, 0, (r.RS_ADV_MAGIC, 4))
    w = r.parse_wire_message(out[0][0][r.HDR_LEN :])[4]
    assert w[0] == r.RS4_STATE_MAGIC and w[1] == 2 and (w[2] & 0xFF) == r.RS4_FLAG_LOBBY
    print("PASS test_pipelining_nat_roam_and_reopen")


def test_live_udp_self_test():
    # Pick a free UDP port
    tmp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    tmp.bind(("127.0.0.1", 0))
    port = tmp.getsockname()[1]
    tmp.close()

    proc = subprocess.Popen(
        [sys.executable, "gbr3_relay.py", "--host", "127.0.0.1", "--port", str(port)],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
    )
    try:
        time.sleep(0.3)
        res = subprocess.run(
            [sys.executable, "gbr3_relay.py", "--test", "127.0.0.1", "--port", str(port), "--room", "7777"],
            capture_output=True,
            text=True,
            check=True,
            timeout=10,
        )
        print(res.stdout.strip())
        assert "[test 1/3] ECHO OK" in res.stdout
        assert "[test 2/3] LEGACY RELAY OK" in res.stdout
        assert "[test 3/3] RS4 4P AGGREGATION + RETX OK" in res.stdout
    finally:
        proc.terminate()
        proc.wait(timeout=5)
    print("PASS test_live_udp_self_test")


if __name__ == "__main__":
    test_wifi_probe()
    test_legacy_passthrough()
    test_mixed_version_fallback()
    for n in (2, 3, 4):
        run_rs4_n_players(n)
    test_pipelining_nat_roam_and_reopen()
    test_live_udp_self_test()
    print("ALL RELAY TESTS PASSED!")
