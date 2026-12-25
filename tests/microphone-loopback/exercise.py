# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

from endpoints import Endpoint, ok, paired, r, s, same, time

try:
    s.cmd("begin")
    s.wait(1)
    bad = Endpoint("receiver", "sender", "other")
    try:
        bad.cmd("begin")
        bad.wait(4)
        assert s.status() == (1, 0, 0)
    finally:
        bad.close()
    ok("wrong certificate rejected, invitation retained, zero capture")
    r.cmd("begin")
    same(2)
    start = r.status()[1]
    time.sleep(0.15)
    assert r.status()[1] > start
    ok("first TLS handshake, media and acknowledgment")
    for e in (s, r):
        e.cmd("drop")
        same(3)
        same(2)
        ok("audio-only disconnect " + e.side)
    for c, b in [("offline", "online"), ("sleep", "wake")]:
        s.cmd(c)
        r.cmd(c)
        same(3)
        time.sleep(0.8)
        same(3)
        r.cmd(b)
        time.sleep(1.2)
        same(3)
        s.cmd(b)
        same(2)
        ok(c + " stops capture, waits for peer then reconnects")
    for e in (r, s):
        e.cmd("stop")
        same(0)
        time.sleep(1.1)
        same(0)
        paired()
        ok("authenticated stop " + e.side + " and manual restart")
    s.cmd("offline")
    r.cmd("offline")
    same(3)
    r.cmd("stop")
    r.wait(0)
    s.cmd("online")
    time.sleep(0.8)
    assert s.status()[2] == 0
    r.cmd("begin")
    s.wait(0)
    r.wait(1)
    assert s.status()[2] == 0 and r.status()[2] == 0
    r.cmd("stop")
    same(0)
    ok("lost stop while offline, new invitation cannot use old consent")
    paired()
    s.cmd("stop")
    same(0)
    ok("fresh sharing after expired session")
finally:
    s.close()
    r.close()
