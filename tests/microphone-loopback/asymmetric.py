# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT
"""Only one process observes sleep/link loss; the other must use its own timers."""
from endpoints import ok, paired, r, s, same, time

try:
    paired()
    for endpoint in (s, r):
        for off, on in (("offline", "online"), ("sleep", "wake")):
            endpoint.cmd(off)
            same(3)
            time.sleep(0.8)
            same(3)
            endpoint.cmd(on)
            same(2, 10)
            size = r.status()[1]
            time.sleep(0.2)
            assert r.status()[1] > size
            ok(endpoint.side + " only " + off + " and " + on + " with fresh media")

    for first, second in ((s, r), (r, s)):
        first.cmd("offline")
        second.cmd("offline")
        same(3)
        first.cmd("online")
        time.sleep(1.1)
        same(3)
        second.cmd("online")
        same(2, 10)
        ok("both offline; " + first.side + " first online")
    s.cmd("stop")
    same(0)
    r.cmd("begin")
    r.wait(1)
    r.wait(4, 100)
    s.cmd("begin")
    time.sleep(2)
    assert s.status()[2] == 0 and r.status()[0] == 4
    ok("expired local request does not use a late sender invitation")
finally:
    s.close()
    r.close()
