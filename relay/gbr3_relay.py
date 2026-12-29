#!/usr/bin/env python3
"""
Copyright (c) 2026 chr5122
GBARunner3 Online UDP Relay Server v2
- 100% backward-compatible with legacy v1.4/v1.5/v1.6 2-player RFU & Cable clients
- Adds RS4 2-4 player lockstep Cable aggregator (zero ARM7 changes on DS!)
- Rate-limited, NAT-deduped, 32-round retransmit ring buffer, zero external deps (Python 3 stdlib only)
Original project: https://github.com/chr5122/GBARunner3-Slot2-Online
"""
import argparse
import socket
import struct
import time
from typing import Dict, List, Optional, Tuple

# ---- G3 outer UDP envelope ----
MAGIC, VERSION = b"G3", 1
HDR_FMT = "<2sBBIHH"
HDR_LEN = struct.calcsize(HDR_FMT)
MSG_ECHO_REQ, MSG_ECHO_ACK, MSG_DATA, MSG_PING, MSG_PONG = 1, 2, 3, 4, 5

# ---- Inner Wire + Message envelope (matches RfuMailbox.h / RfuRadio.cpp) ----
WIRE_MAGIC = 0x31524647  # "GFR1"
WIRE_MSG_FMT = "<IIIIII"  # wire.magic, wire.seq, msg.type, msg.sender, msg.recipient, msg.length
WIRE_MSG_LEN = struct.calcsize(WIRE_MSG_FMT)  # 24 bytes
MSG_TYPE_ADV = 1
MSG_TYPE_JOIN = 2
MSG_TYPE_JOINED = 3
MSG_TYPE_PAYLOAD = 4
MSG_TYPE_LEAVE = 5
MAX_MSG_WORDS = 24

# ---- RS4 2-4 Player Cable Aggregator protocol (rides inside G3 MSG_DATA -> Wire -> Message) ----
# Relay sender ID has non-zero upper 16 bits so (sender & ~15) can never collide with DS 16-bit endpoint.
RELAY_SENDER_ID = 0x524C0000  # "RL\0\0"
RS_ADV_MAGIC = 0x52534C4B     # "RSLK" (words[1] == 2 for legacy 2P, words[1] == 4 for RS4 2-4P)
RS4_TX_MAGIC = 0x54345352     # "RS4T": [magic, epoch, seq, w0, w1, w2, w3]
RS4_CTL_MAGIC = 0x43345352    # "RS4C": [magic, epoch, cmd, (optional arg)]
RS4_STATE_MAGIC = 0x53345352  # "RS4S": [magic, epoch, flags|(seat<<8)|(players<<12)|(ready_mask<<16), completed_seq]
RS4_FRAME_MAGIC = 0x46345352  # "RS4F": [magic, epoch, seq, p0_w0..p0_w3, ..., p{N-1}_w0..p{N-1}_w3]

RS4_CTL_JOIN = 1
RS4_CTL_START = 2
RS4_CTL_LEAVE = 3
RS4_CTL_SYNC = 4  # words[3] = desired seq (0 = request latest RS4_STATE)

RS4_FLAG_LOBBY = 0x01
RS4_FLAG_RUNNING = 0x02
RS4_FLAG_STOPPED = 0x04

# ---- Server limits & timeouts ----
PEER_TIMEOUT = 30.0
RS4_LOBBY_TIMEOUT = 8.0
RS4_ACTIVE_TIMEOUT = 15.0
RS4_STOPPED_GRACE = 3.0
RS4_HISTORY_SIZE = 32
RS4_MAX_AHEAD = 8

MAX_PEERS = 4
MAX_ROOMS = 30
MAX_PKT = 540
MAX_PPS = 1000
MAX_TOTAL_PPS = 5000


def pack_wire_payload(
    room_id: int,
    target_cid: int,
    g3_seq: int,
    wire_seq: int,
    msg_type: int,
    sender: int,
    recipient: int,
    words: Tuple[int, ...],
) -> bytes:
    """Pack a relay-originated Wire+Message inside a G3 MSG_DATA packet."""
    # LinkWifi.c drops G3_DATA when header cid == client's own sClientId.
    relay_cid = 0 if target_cid != 0 else 1
    g3_hdr = struct.pack(HDR_FMT, MAGIC, VERSION, MSG_DATA, room_id, relay_cid, g3_seq & 0xFFFF)
    w_hdr = struct.pack(WIRE_MSG_FMT, WIRE_MAGIC, wire_seq, msg_type, sender, recipient, len(words))
    body = struct.pack(f"<{len(words)}I", *words) if words else b""
    return g3_hdr + w_hdr + body


def parse_wire_message(payload: bytes) -> Optional[Tuple[int, int, int, int, Tuple[int, ...]]]:
    """Parse Wire+Message from G3 MSG_DATA payload. Returns (msg_type, sender, recipient, length, words) or None."""
    if len(payload) < WIRE_MSG_LEN:
        return None
    w_magic, w_seq, m_type, sender, recipient, length = struct.unpack_from(WIRE_MSG_FMT, payload, 0)
    if w_magic != WIRE_MAGIC or w_seq == 0 or length > MAX_MSG_WORDS:
        return None
    expected = WIRE_MSG_LEN + length * 4
    if len(payload) != expected:
        return None
    words = struct.unpack_from(f"<{length}I", payload, WIRE_MSG_LEN) if length else ()
    return m_type, sender, recipient, length, words


class Rs4Member:
    __slots__ = ("cid", "addr", "sender_id", "seat", "last_seen", "wire_seq", "g3_seq", "last_seq")

    def __init__(self, cid: int, addr: Tuple[str, int], sender_id: int, seat: int, now: float):
        self.cid = cid
        self.addr = addr
        self.sender_id = sender_id
        self.seat = seat
        self.last_seen = now
        self.wire_seq = 0
        self.g3_seq = 0
        self.last_seq = 0

    def next_seqs(self) -> Tuple[int, int]:
        self.g3_seq = (self.g3_seq + 1) & 0xFFFF
        self.wire_seq = 1 if self.wire_seq >= 0xFFFFFFFF else self.wire_seq + 1
        return self.g3_seq, self.wire_seq


class Rs4Room:
    """2-4 player lockstep Cable aggregator for a single room_id."""

    def __init__(self, room_id: int):
        self.room_id = room_id
        self.state = RS4_FLAG_LOBBY  # LOBBY / RUNNING / STOPPED
        self.epoch = 1
        self.members: List[Rs4Member] = []  # ordered by seat 0..N-1
        self.locked_players = 0
        self.completed_seq = 0
        self.pending: Dict[int, Dict[int, Tuple[int, int, int, int]]] = {}  # seq -> {seat: 4 words}
        self.history: Dict[int, Tuple[int, ...]] = {}  # seq -> flat 4*N words
        self.stopped_at = 0.0
        self.legacy_seen_at = 0.0

    def is_legacy_active(self, now: float) -> bool:
        return self.legacy_seen_at > 0.0 and (now - self.legacy_seen_at) <= RS4_LOBBY_TIMEOUT

    def find_by_cid(self, cid: int) -> Optional[Rs4Member]:
        for m in self.members:
            if m.cid == cid:
                return m
        return None

    def find_by_sender(self, sender_id: int) -> Optional[Rs4Member]:
        for m in self.members:
            if m.sender_id == sender_id:
                return m
        return None

    def _next_epoch(self) -> int:
        self.epoch = 1 if self.epoch >= 0xFFFFFFFF else self.epoch + 1
        return self.epoch

    def reset_to_lobby(self) -> None:
        self.state = RS4_FLAG_LOBBY
        self._next_epoch()
        self.members.clear()
        self.locked_players = 0
        self.completed_seq = 0
        self.pending.clear()
        self.history.clear()
        self.stopped_at = 0.0

    def _repack_seats(self) -> None:
        for idx, m in enumerate(self.members):
            m.seat = idx

    def _ready_mask(self) -> int:
        mask = 0
        for m in self.members:
            mask |= 1 << m.seat
        return mask

    def _make_state_pkt(self, m: Rs4Member) -> bytes:
        players = self.locked_players if self.state == RS4_FLAG_RUNNING else len(self.members)
        meta = (
            (self.state & 0xFF)
            | ((m.seat & 0x0F) << 8)
            | ((players & 0x0F) << 12)
            | ((self._ready_mask() & 0x0F) << 16)
        )
        g3_seq, wire_seq = m.next_seqs()
        return pack_wire_payload(
            self.room_id,
            m.cid,
            g3_seq,
            wire_seq,
            MSG_TYPE_PAYLOAD,
            RELAY_SENDER_ID,
            m.sender_id,
            (RS4_STATE_MAGIC, self.epoch, meta, self.completed_seq),
        )

    def _make_frame_pkt(self, m: Rs4Member, seq: int, flat_words: Tuple[int, ...]) -> bytes:
        g3_seq, wire_seq = m.next_seqs()
        return pack_wire_payload(
            self.room_id,
            m.cid,
            g3_seq,
            wire_seq,
            MSG_TYPE_PAYLOAD,
            RELAY_SENDER_ID,
            m.sender_id,
            (RS4_FRAME_MAGIC, self.epoch, seq) + flat_words,
        )

    def _broadcast_state(self, send_fn) -> None:
        for m in self.members:
            send_fn(self._make_state_pkt(m), m.addr)

    def update_member_addr(self, cid: int, addr: Tuple[str, int], now: float) -> None:
        m = self.find_by_cid(cid)
        if m is not None:
            m.addr = addr
            m.last_seen = now

    def gc(self, now: float, send_fn, log_fn=None) -> bool:
        """Prune timed-out members. Returns True if room is now completely empty and idle."""
        if self.state == RS4_FLAG_STOPPED:
            if not self.members or (now - self.stopped_at) >= RS4_STOPPED_GRACE:
                self.reset_to_lobby()
            return not self.members

        if not self.members:
            return True

        timeout = RS4_ACTIVE_TIMEOUT if self.state == RS4_FLAG_RUNNING else RS4_LOBBY_TIMEOUT
        expired = [m for m in self.members if (now - m.last_seen) > timeout]
        if not expired:
            return False

        if self.state == RS4_FLAG_LOBBY:
            for m in expired:
                if log_fn:
                    log_fn(f"[rs4-timeout] room={self.room_id} lobby seat={m.seat} cid={m.cid}")
                self.members.remove(m)
            self._repack_seats()
            if self.members:
                self._broadcast_state(send_fn)
            else:
                self.reset_to_lobby()
        elif self.state == RS4_FLAG_RUNNING:
            for m in expired:
                if log_fn:
                    log_fn(f"[rs4-timeout] room={self.room_id} active seat={m.seat} cid={m.cid}")
                self.members.remove(m)
            self.state = RS4_FLAG_STOPPED
            self.stopped_at = now
            self._broadcast_state(send_fn)
        return not self.members

    def handle_join(self, cid: int, addr: Tuple[str, int], sender_id: int, req_epoch: int, now: float, send_fn, log_fn=None) -> None:
        # If previous session is stopped, a fresh join resets cleanly into a new lobby epoch.
        if self.state == RS4_FLAG_STOPPED:
            if req_epoch == 0 or req_epoch != self.epoch:
                self.reset_to_lobby()
            else:
                m = self.find_by_cid(cid)
                if m is not None:
                    m.addr = addr
                    m.last_seen = now
                    send_fn(self._make_state_pkt(m), m.addr)
                return

        existing = self.find_by_cid(cid)
        if self.state == RS4_FLAG_RUNNING:
            if existing is not None:
                existing.addr = addr
                existing.last_seen = now
                # Same DS re-entering lobby with a new sender_id means it exited and reopened.
                if existing.sender_id != sender_id:
                    self.members.remove(existing)
                    self.state = RS4_FLAG_STOPPED
                    self.stopped_at = now
                    self._broadcast_state(send_fn)
                    if not self.members:
                        self.reset_to_lobby()
                        self.handle_join(cid, addr, sender_id, 0, now, send_fn, log_fn)
                    return
                # Missed RUNNING notification: resend state immediately.
                send_fn(self._make_state_pkt(existing), existing.addr)
            return

        # LOBBY state
        if existing is not None:
            existing.addr = addr
            existing.sender_id = sender_id
            existing.last_seen = now
            send_fn(self._make_state_pkt(existing), existing.addr)
            return

        if len(self.members) >= MAX_PEERS:
            return

        seat = len(self.members)
        m = Rs4Member(cid, addr, sender_id, seat, now)
        self.members.append(m)
        if log_fn:
            log_fn(f"[rs4-join] room={self.room_id} epoch={self.epoch} seat={seat} cid={cid} players={len(self.members)}")
        self._broadcast_state(send_fn)

    def handle_start(self, cid: int, addr: Tuple[str, int], sender_id: int, req_epoch: int, now: float, send_fn, log_fn=None) -> None:
        m = self.find_by_cid(cid)
        if m is None or m.sender_id != sender_id:
            return
        m.addr = addr
        m.last_seen = now
        if req_epoch and req_epoch != self.epoch:
            send_fn(self._make_state_pkt(m), m.addr)
            return
        if self.state == RS4_FLAG_RUNNING:
            send_fn(self._make_state_pkt(m), m.addr)
            return
        if self.state != RS4_FLAG_LOBBY:
            return
        # Only seat 0 (Host) starts the match, and at least 2 players must be present.
        if m.seat != 0 or len(self.members) < 2:
            send_fn(self._make_state_pkt(m), m.addr)
            return
        self.state = RS4_FLAG_RUNNING
        self.locked_players = len(self.members)
        self.completed_seq = 0
        self.pending.clear()
        self.history.clear()
        if log_fn:
            log_fn(f"[rs4-start] room={self.room_id} epoch={self.epoch} players={self.locked_players}")
        self._broadcast_state(send_fn)

    def handle_leave(self, cid: int, sender_id: int, now: float, send_fn, log_fn=None) -> None:
        m = self.find_by_cid(cid)
        if m is None or (sender_id and m.sender_id != sender_id):
            return
        if log_fn:
            log_fn(f"[rs4-leave] room={self.room_id} epoch={self.epoch} state={self.state} seat={m.seat} cid={cid}")
        self.members.remove(m)
        if self.state == RS4_FLAG_LOBBY:
            self._repack_seats()
            if self.members:
                self._broadcast_state(send_fn)
            else:
                self.reset_to_lobby()
        elif self.state == RS4_FLAG_RUNNING:
            self.state = RS4_FLAG_STOPPED
            self.stopped_at = now
            if self.members:
                self._broadcast_state(send_fn)
            else:
                self.reset_to_lobby()
        elif not self.members:
            self.reset_to_lobby()

    def handle_sync(self, cid: int, addr: Tuple[str, int], sender_id: int, req_epoch: int, want_seq: int, now: float, send_fn, stats: dict) -> None:
        m = self.find_by_cid(cid)
        if m is None or m.sender_id != sender_id:
            return
        m.addr = addr
        m.last_seen = now
        if self.state != RS4_FLAG_RUNNING or (req_epoch and req_epoch != self.epoch) or want_seq == 0:
            send_fn(self._make_state_pkt(m), m.addr)
            return
        cached = self.history.get(want_seq)
        if cached is not None:
            stats["rs4_retx"] += 1
            send_fn(self._make_frame_pkt(m, want_seq, cached), m.addr)

    def handle_tx(
        self,
        cid: int,
        addr: Tuple[str, int],
        sender_id: int,
        req_epoch: int,
        seq: int,
        words4: Tuple[int, int, int, int],
        now: float,
        send_fn,
        stats: dict,
    ) -> None:
        m = self.find_by_cid(cid)
        if m is None or m.sender_id != sender_id:
            return
        m.addr = addr
        m.last_seen = now

        if self.state != RS4_FLAG_RUNNING or req_epoch != self.epoch:
            send_fn(self._make_state_pkt(m), m.addr)
            return
        if seq == 0:
            return

        # Retransmit request for an already-completed round: serve directly from history ring.
        if seq <= self.completed_seq:
            cached = self.history.get(seq)
            if cached is not None:
                stats["rs4_retx"] += 1
                send_fn(self._make_frame_pkt(m, seq, cached), m.addr)
            return

        # Reject rounds too far ahead of completed_seq.
        if seq > self.completed_seq + RS4_MAX_AHEAD:
            return

        slot = self.pending.setdefault(seq, {})
        slot[m.seat] = words4
        if seq > m.last_seq:
            m.last_seq = seq

        # Seal and broadcast contiguous completed rounds in order.
        while True:
            next_seq = self.completed_seq + 1
            cur = self.pending.get(next_seq)
            if cur is None or len(cur) < self.locked_players:
                break
            flat: List[int] = []
            for s in range(self.locked_players):
                flat.extend(cur[s])
            flat_tuple = tuple(flat)
            del self.pending[next_seq]
            self.completed_seq = next_seq
            self.history[next_seq] = flat_tuple
            if len(self.history) > RS4_HISTORY_SIZE:
                oldest = next_seq - RS4_HISTORY_SIZE
                self.history.pop(oldest, None)
            stats["rs4_frames"] += 1
            for member in self.members:
                send_fn(self._make_frame_pkt(member, next_seq, flat_tuple), member.addr)


class RelayCore:
    """Testable, socket-agnostic relay engine supporting both legacy passthrough and RS4 2-4P aggregation."""

    def __init__(self, verbose: bool = False):
        self.verbose = verbose
        self.rooms: Dict[int, Dict[Tuple[str, int], Tuple[int, float]]] = {}
        self.rs4_rooms: Dict[int, Rs4Room] = {}
        self.rates: Dict[str, Tuple[float, int]] = {}
        now = time.monotonic()
        self.last_gc = now
        self.last_stats = now
        self.total_win_t = now
        self.total_cnt = 0
        self.log_window = now
        self.log_count = 0
        self.first_send_error: Optional[str] = None
        self.stats = dict(
            received=0,
            invalid=0,
            limited=0,
            sent=0,
            send_errors=0,
            logs_suppressed=0,
            rs4_frames=0,
            rs4_retx=0,
        )

    def log_event(self, message: str, now: float) -> None:
        if not self.verbose:
            return
        if now - self.log_window >= 1.0:
            self.log_window, self.log_count = now, 0
        if self.log_count < 10:
            print(message, flush=True)
            self.log_count += 1
        else:
            self.stats["logs_suppressed"] += 1

    def gc(self, now: float, send_fn) -> None:
        for rid in list(self.rooms.keys()):
            peers = self.rooms[rid]
            for a in [k for k, (_, ts) in peers.items() if now - ts > PEER_TIMEOUT]:
                self.log_event(f"[timeout] room={rid} cid={peers[a][0]} addr={a}", now)
                del peers[a]
            if not peers:
                del self.rooms[rid]
        for rid in list(self.rs4_rooms.keys()):
            r4 = self.rs4_rooms[rid]
            empty = r4.gc(now, send_fn, (lambda msg: self.log_event(msg, now)) if self.verbose else None)
            if empty and not r4.is_legacy_active(now) and rid not in self.rooms:
                del self.rs4_rooms[rid]
        for ip in [k for k, (t, _) in self.rates.items() if now - t > 5.0]:
            del self.rates[ip]

    def process_packet(self, data: bytes, addr: Tuple[str, int], now: float, send_fn) -> None:
        self.stats["received"] += 1
        if len(data) < HDR_LEN or len(data) > MAX_PKT:
            self.stats["invalid"] += 1
            return

        if now - self.total_win_t >= 1.0:
            self.total_win_t, self.total_cnt = now, 0
        self.total_cnt += 1
        if self.total_cnt > MAX_TOTAL_PPS:
            self.stats["limited"] += 1
            return

        ip = addr[0]
        win_t, cnt = self.rates.get(ip, (now, 0))
        if now - win_t >= 1.0:
            win_t, cnt = now, 0
        cnt += 1
        self.rates[ip] = (win_t, cnt)
        if cnt > MAX_PPS:
            self.stats["limited"] += 1
            return

        magic, ver, mtype, room_id, cid, seq = struct.unpack_from(HDR_FMT, data, 0)
        if magic != MAGIC or ver != VERSION or mtype not in (MSG_ECHO_REQ, MSG_PING, MSG_DATA):
            self.stats["invalid"] += 1
            return
        # Launcher probe. Apply normal rate limits but never join or move a player.
        if (mtype == MSG_ECHO_REQ and room_id == (0xF0000000 | cid)
                and data[HDR_LEN:] == b"WT"):
            ack = struct.pack(HDR_FMT, MAGIC, VERSION, MSG_ECHO_ACK, room_id, cid, seq)
            send_fn(ack + b"\x00WT", addr)
            return
        if room_id not in self.rooms and len(self.rooms) >= MAX_ROOMS:
            return

        peers = self.rooms.setdefault(room_id, {})
        is_new = addr not in peers
        moved = False
        for old_addr in [k for k, (old_cid, _) in peers.items() if old_cid == cid and k != addr]:
            del peers[old_addr]
            moved = True
            self.log_event(f"[address-change] room={room_id} cid={cid} old={old_addr} new={addr}", now)
        if addr not in peers and len(peers) >= MAX_PEERS:
            evicted = min(peers.items(), key=lambda kv: kv[1][1])[0]
            self.log_event(
                f"[room-full-evict] room={room_id} cid={peers[evicted][0]} addr={evicted} incoming={addr}",
                now,
            )
            del peers[evicted]
        peers[addr] = (cid, now)
        n = len(peers)
        if is_new and not moved:
            self.log_event(f"[join] room={room_id} cid={cid} addr={addr} peers={n}", now)

        # Keep NAT-roamed address fresh in RS4 room too.
        r4_existing = self.rs4_rooms.get(room_id)
        if r4_existing is not None:
            r4_existing.update_member_addr(cid, addr, now)

        if mtype == MSG_ECHO_REQ:
            send_fn(
                struct.pack(HDR_FMT, MAGIC, VERSION, MSG_ECHO_ACK, room_id, cid, seq) + bytes([n]) + data[HDR_LEN:],
                addr,
            )
            self.log_event(f"[echo] room={room_id} from={addr} peers={n}", now)
            return

        if mtype == MSG_PING:
            send_fn(struct.pack(HDR_FMT, MAGIC, VERSION, MSG_PONG, room_id, cid, seq) + bytes([n]), addr)
            return

        # MSG_DATA: inspect inner Wire+Message to route RS4 vs legacy passthrough.
        parsed = parse_wire_message(data[HDR_LEN:])
        if parsed is not None:
            w_type, w_sender, w_recipient, w_len, words = parsed
            log_cb = (lambda msg: self.log_event(msg, now)) if self.verbose else None

            # 1) Legacy 2P Cable Advertisement (words = [RSLK, 2]): mark legacy peer active and passthrough.
            if w_type == MSG_TYPE_ADV and w_len == 2 and words[0] == RS_ADV_MAGIC and words[1] == 2:
                r4 = self.rs4_rooms.setdefault(room_id, Rs4Room(room_id))
                r4.legacy_seen_at = now
                for p in list(peers.keys()):
                    if p != addr:
                        send_fn(data, p)
                return

            # 2) RS4-capable Cable Advertisement (words = [RSLK, 4]): join/heartbeat RS4 lobby.
            #    If a legacy 2P peer is also active in the same room, still forward raw Adv so 2P fallback works!
            if w_type == MSG_TYPE_ADV and w_len == 2 and words[0] == RS_ADV_MAGIC and words[1] == 4:
                r4 = self.rs4_rooms.setdefault(room_id, Rs4Room(room_id))
                if r4.is_legacy_active(now):
                    for p in list(peers.keys()):
                        if p != addr:
                            send_fn(data, p)
                    return
                r4.handle_join(cid, addr, w_sender, 0, now, send_fn, log_cb)
                return

            # 3) Explicit RS4 control packets (RS4C)
            if w_type == MSG_TYPE_PAYLOAD and w_recipient == RELAY_SENDER_ID and w_len >= 3 and words[0] == RS4_CTL_MAGIC:
                r4 = self.rs4_rooms.setdefault(room_id, Rs4Room(room_id))
                req_epoch, cmd = words[1], words[2]
                if cmd == RS4_CTL_JOIN:
                    r4.handle_join(cid, addr, w_sender, req_epoch, now, send_fn, log_cb)
                elif cmd == RS4_CTL_START:
                    r4.handle_start(cid, addr, w_sender, req_epoch, now, send_fn, log_cb)
                elif cmd == RS4_CTL_LEAVE:
                    r4.handle_leave(cid, w_sender, now, send_fn, log_cb)
                elif cmd == RS4_CTL_SYNC:
                    want_seq = words[3] if w_len >= 4 else 0
                    r4.handle_sync(cid, addr, w_sender, req_epoch, want_seq, now, send_fn, self.stats)
                return

            # 4) RS4 lockstep round payload (RS4T)
            if w_type == MSG_TYPE_PAYLOAD and w_recipient == RELAY_SENDER_ID and w_len == 7 and words[0] == RS4_TX_MAGIC:
                r4 = self.rs4_rooms.setdefault(room_id, Rs4Room(room_id))
                r4.handle_tx(
                    cid,
                    addr,
                    w_sender,
                    words[1],
                    words[2],
                    (words[3], words[4], words[5], words[6]),
                    now,
                    send_fn,
                    self.stats,
                )
                return

            # 5) Leave addressed to relay
            if w_type == MSG_TYPE_LEAVE and w_recipient == RELAY_SENDER_ID:
                if r4_existing is not None:
                    r4_existing.handle_leave(cid, w_sender, now, send_fn, log_cb)
                return

        # Default: 100% legacy passthrough broadcast to all other peers in room
        for p in list(peers.keys()):
            if p != addr:
                send_fn(data, p)


def run_server(host: str, port: int, verbose: bool) -> None:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind((host, port))
    sock.settimeout(1.0)
    print(
        f"[gbr3-relay] UDP v2 {host}:{port} ready "
        f"(max_rooms={MAX_ROOMS}, max_peers={MAX_PEERS}, max_pps={MAX_PPS}, max_total_pps={MAX_TOTAL_PPS}, rs4=on)",
        flush=True,
    )
    core = RelayCore(verbose=verbose)

    def send_packet(payload: bytes, destination: Tuple[str, int]) -> None:
        try:
            sock.sendto(payload, destination)
            core.stats["sent"] += 1
        except OSError as exc:
            core.stats["send_errors"] += 1
            if core.first_send_error is None:
                core.first_send_error = f"errno={exc.errno}"

    while True:
        now = time.monotonic()
        if now - core.last_stats >= 60.0:
            print(
                f"[stats] rooms={len(core.rooms)} peers={sum(map(len, core.rooms.values()))} "
                f"rs4_rooms={len(core.rs4_rooms)} "
                + " ".join(f"{k}={v}" for k, v in core.stats.items())
                + (f" first_send_error={core.first_send_error}" if core.first_send_error else ""),
                flush=True,
            )
            core.stats = dict.fromkeys(core.stats, 0)
            core.first_send_error = None
            core.last_stats = now
        if now - core.last_gc >= 2.0:
            core.last_gc = now
            core.gc(now, send_packet)
        try:
            data, addr = sock.recvfrom(1500)
        except socket.timeout:
            continue
        except KeyboardInterrupt:
            break
        core.process_packet(data, addr, time.monotonic(), send_packet)


def run_test(server_ip: str, port: int, room_id: int) -> None:
    # Test 1 & 2: Legacy ECHO + 2P DATA passthrough
    s1 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s2 = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s1.settimeout(3.0)
    s2.settimeout(3.0)
    t0 = time.monotonic()
    s1.sendto(struct.pack(HDR_FMT, MAGIC, VERSION, MSG_ECHO_REQ, room_id, 0x1111, 1) + b"HI", (server_ip, port))
    ack, _ = s1.recvfrom(1500)
    print(f"[test 1/3] ECHO OK RTT={(time.monotonic()-t0)*1000:.1f} ms peers={ack[HDR_LEN]}")
    s2.sendto(struct.pack(HDR_FMT, MAGIC, VERSION, MSG_PING, room_id, 0x2222, 1), (server_ip, port))
    s2.recvfrom(1500)
    t1 = time.monotonic()
    pkt = struct.pack(HDR_FMT, MAGIC, VERSION, MSG_DATA, room_id, 0x1111, 42) + b"GBR3_LINK_FRAME"
    s1.sendto(pkt, (server_ip, port))
    got, _ = s2.recvfrom(1500)
    assert got == pkt
    print(f"[test 2/3] LEGACY RELAY OK RTT={(time.monotonic()-t1)*1000:.1f} ms")
    s1.close()
    s2.close()

    # Test 3: RS4 4-player lobby -> start -> round aggregation -> retransmit
    rs4_room = room_id + 1
    socks = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(4)]
    for s in socks:
        s.settimeout(3.0)
    cids = [0x3101, 0x3102, 0x3103, 0x3104]
    sids = [0xA010, 0xA020, 0xA030, 0xA040]
    wseq = [0, 0, 0, 0]

    def send_rs4(i: int, mtype: int, recip: int, words: Tuple[int, ...]) -> None:
        wseq[i] += 1
        g3 = struct.pack(HDR_FMT, MAGIC, VERSION, MSG_DATA, rs4_room, cids[i], wseq[i])
        wh = struct.pack(WIRE_MSG_FMT, WIRE_MAGIC, wseq[i], mtype, sids[i], recip, len(words))
        body = struct.pack(f"<{len(words)}I", *words)
        socks[i].sendto(g3 + wh + body, (server_ip, port))

    def recv_latest_words(i: int) -> Tuple[int, ...]:
        raw, _ = socks[i].recvfrom(1500)
        parsed = parse_wire_message(raw[HDR_LEN:])
        assert parsed is not None
        return parsed[4]

    # All 4 join
    epoch = 0
    for i in range(4):
        send_rs4(i, MSG_TYPE_ADV, 0, (RS_ADV_MAGIC, 4))
        for j in range(i + 1):
            w = recv_latest_words(j)
            assert w[0] == RS4_STATE_MAGIC
            epoch = w[1]
            meta = w[2]
            assert (meta & 0xFF) == RS4_FLAG_LOBBY
            assert ((meta >> 8) & 0xF) == j
            assert ((meta >> 12) & 0xF) == i + 1

    # Host (seat 0) starts
    send_rs4(0, MSG_TYPE_PAYLOAD, RELAY_SENDER_ID, (RS4_CTL_MAGIC, epoch, RS4_CTL_START))
    for i in range(4):
        w = recv_latest_words(i)
        assert w[0] == RS4_STATE_MAGIC and (w[2] & 0xFF) == RS4_FLAG_RUNNING and ((w[2] >> 12) & 0xF) == 4

    # All 4 send round 1
    t2 = time.monotonic()
    for i in range(4):
        send_rs4(i, MSG_TYPE_PAYLOAD, RELAY_SENDER_ID, (RS4_TX_MAGIC, epoch, 1, 0x100 + i, 0x200 + i, 0x300 + i, 0x400 + i))
    for i in range(4):
        w = recv_latest_words(i)
        assert w[0] == RS4_FRAME_MAGIC and w[1] == epoch and w[2] == 1 and len(w) == 19
        for p in range(4):
            assert w[3 + p * 4 : 7 + p * 4] == (0x100 + p, 0x200 + p, 0x300 + p, 0x400 + p)

    # Seat 2 requests retransmit of round 1
    send_rs4(2, MSG_TYPE_PAYLOAD, RELAY_SENDER_ID, (RS4_TX_MAGIC, epoch, 1, 0x102, 0x202, 0x302, 0x402))
    w_retx = recv_latest_words(2)
    assert w_retx[0] == RS4_FRAME_MAGIC and w_retx[2] == 1 and len(w_retx) == 19

    # Clean leave
    for i in range(4):
        send_rs4(i, MSG_TYPE_PAYLOAD, RELAY_SENDER_ID, (RS4_CTL_MAGIC, epoch, RS4_CTL_LEAVE))
    for s in socks:
        s.close()
    print(f"[test 3/3] RS4 4P AGGREGATION + RETX OK RTT={(time.monotonic()-t2)*1000:.1f} ms")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="0.0.0.0")
    ap.add_argument("--port", type=int, default=37373)
    ap.add_argument("-v", "--verbose", action="store_true")
    ap.add_argument("--test", metavar="SERVER_IP")
    ap.add_argument("--room", type=int, default=1234)
    a = ap.parse_args()
    if a.test:
        run_test(a.test, a.port, a.room)
    else:
        run_server(a.host, a.port, a.verbose)
