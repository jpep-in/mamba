# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks a capture of the DaynaPORT card (snow-runner --pcap) after a
network bench: every TCP open of the Macintosh, whether it was answered and
whether its local port had been used by a connection closed shortly before;
then every NTLMSSP AUTHENTICATE, whose NTLMv2 response is computed again on
the host (MS-NLMP 3.3.2) and compared with the one sent.

Usage: python3 -I scripts/pcap-smb-check.py capture.pcap account.env
account.env defines MAMBA_SMB_USER and MAMBA_SMB_PASSWORD (never committed).
Neither the password nor any hash is printed."""
import hmac
import struct
import sys


def md4(data):
    """RFC 1320; hashlib often lacks MD4 with OpenSSL 3."""
    def rol(v, s):
        v &= 0xffffffff
        return ((v << s) | (v >> (32 - s))) & 0xffffffff
    rounds = (
        (lambda x, y, z: (x & y) | (~x & z), 0, range(16), (3, 7, 11, 19)),
        (lambda x, y, z: (x & y) | (x & z) | (y & z), 0x5a827999,
         [(i % 4) * 4 + i // 4 for i in range(16)], (3, 5, 9, 13)),
        (lambda x, y, z: x ^ y ^ z, 0x6ed9eba1,
         (0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15), (3, 9, 11, 15)),
    )
    msg = bytearray(data) + b'\x80'
    msg += bytes((56 - len(msg)) % 64) + struct.pack('<Q', len(data) * 8)
    h = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476]
    for off in range(0, len(msg), 64):
        x = struct.unpack('<16I', msg[off:off + 64])
        a, b, c, d = h
        for f, k, order, shifts in rounds:
            for i, j in enumerate(order):
                a = rol(a + f(b, c, d) + x[j] + k, shifts[i % 4])
                a, b, c, d = d, a, b, c
        h = [(v + w) & 0xffffffff for v, w in zip(h, (a, b, c, d))]
    return struct.pack('<4I', *h)


def read_account(path):
    values = {}
    for line in open(path):
        if '=' in line:
            key, value = line.strip().split('=', 1)
            values[key] = value.strip('"\'')
    return values['MAMBA_SMB_USER'], values['MAMBA_SMB_PASSWORD']


def tcp_segments(path):
    """(time, src, sport, dst, dport, flags, seq, payload) of each segment."""
    data = open(path, 'rb').read()
    endian = '<' if data[:4] in (b'\xd4\xc3\xb2\xa1', b'\x4d\x3c\xb2\xa1') else '>'
    pos = 24
    while pos + 16 <= len(data):
        sec, usec, length, _ = struct.unpack(endian + 'IIII', data[pos:pos + 16])
        frame = data[pos + 16:pos + 16 + length]
        pos += 16 + length
        if frame[12:14] != b'\x08\x00' or frame[23] != 6:
            continue
        ip = frame[14:]
        ihl = (ip[0] & 15) * 4
        tcp = ip[ihl:struct.unpack('>H', ip[2:4])[0]]
        sport, dport, seq = struct.unpack('>HHI', tcp[:8])
        yield (sec + usec / 1e6, ip[12:16], sport, ip[16:20], dport, tcp[13], seq,
               tcp[(tcp[12] >> 4) * 4:])


def check_opens(segments, client):
    """Opens of the Macintosh (client address), answered or not, and reuse of
    a local port after the close (RST or FIN) of its previous connection."""
    opens, answered, closed = {}, set(), {}
    for t, src, sport, dst, dport, flags, seq, _ in segments:
        if src == client and flags & 0x02 and not flags & 0x10:
            opens.setdefault((sport, seq), (t, closed.get(sport)))
        elif dst == client and flags & 0x12 == 0x12:
            answered.add(dport)
        elif src == client and flags & 0x05:
            closed[sport] = t
    ports = [port for port, _ in opens]
    print('%d TCP opens, local ports %d to %d, %d distinct' %
          (len(opens), min(ports), max(ports), len(set(ports))))
    for (port, seq), (t, previous) in sorted(opens.items(), key=lambda o: o[1][0]):
        if previous is not None:
            print('  port %d used again %.1f s after its previous close' % (port, t - previous))


def streams(segments):
    """Payload of each direction of each connection, in sequence order."""
    flows = {}
    for _, src, sport, dst, dport, _, seq, payload in segments:
        if payload:
            flows.setdefault((src, sport, dst, dport), {}).setdefault(seq, payload)
    out = {}
    for key, parts in flows.items():
        buf, end = b'', None
        for seq in sorted(parts):
            part = parts[seq] if end is None or seq >= end else parts[seq][end - seq:]
            buf += part
            end = max(end or 0, seq + len(parts[seq]))
        out[key] = buf
    return out


def smb2_session_setups(buf):
    """(status, NTLMSSP message) of each SMB2 SESSION_SETUP in a stream."""
    pos = 0
    while pos + 4 <= len(buf):
        length = struct.unpack('>I', buf[pos:pos + 4])[0] & 0xffffff
        msg = buf[pos + 4:pos + 4 + length]
        pos += 4 + length
        if msg[:4] == b'\xfeSMB' and struct.unpack('<H', msg[12:14])[0] == 1:
            i = msg.find(b'NTLMSSP\x00')
            yield struct.unpack('<I', msg[8:12])[0], msg[i:] if i >= 0 else b''


def field(message, offset):
    length, _, start = struct.unpack('<HHI', message[offset:offset + 8])
    return message[start:start + length]


def check_ntlmv2(flows, account):
    user, password = read_account(account)
    nt_hash = md4(password.encode('utf-16-le'))
    count = 0
    for (src, sport, dst, dport), buf in flows.items():
        replies = list(smb2_session_setups(flows.get((dst, dport, src, sport), b'')))
        challenges = [m for _, m in replies if m[8:12] == b'\x02\x00\x00\x00']
        for _, auth in smb2_session_setups(buf):
            if auth[8:12] != b'\x03\x00\x00\x00' or not challenges:
                continue
            count += 1
            response = field(auth, 20)
            domain = field(auth, 28).decode('utf-16-le')
            name = field(auth, 36).decode('utf-16-le')
            key = hmac.new(nt_hash, (name.upper() + domain).encode('utf-16-le'), 'md5').digest()
            proof = hmac.new(key, challenges[-1][24:32] + response[16:], 'md5').digest()
            final = ['%08x' % status for status, _ in replies][-1:]
            print('  port %d: user %s, NTLMv2 response %s, server status %s' % (
                sport, 'as expected' if name == user else 'DIFFERENT',
                'correct' if proof == response[:16] else 'WRONG', ' '.join(final)))
    print('%d NTLMSSP AUTHENTICATE' % count)


def main():
    segments = list(tcp_segments(sys.argv[1]))
    syns = [s for s in segments if s[5] & 0x12 == 0x02]
    if syns:
        check_opens(segments, syns[0][1])
    check_ntlmv2(streams(segments), sys.argv[2])


if __name__ == '__main__':
    main()
