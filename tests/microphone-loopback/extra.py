# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

from endpoints import ok, os, paired, r, s, same, time

try:
    import signal

    paired()
    os.kill(r.ps.pid, signal.SIGSTOP)
    try:
        s.wait(3, 5)
        assert s.status()[2] == 0
        ok("receiver process stall stops capture")
    finally:
        os.kill(r.ps.pid, signal.SIGCONT)
    same(2, 8)
    ok("recovery after heartbeat timeout")
    s.cmd("offline")
    r.cmd("offline")
    same(3)
    r.cmd("online")
    s.cmd("online")
    r.cmd("stop")
    s.cmd("stop")
    same(0)
    time.sleep(1.2)
    same(0)
    ok("cancel pending backoff without reopening socket")
    paired()
    r.cmd("offline")
    s.cmd("offline")
    same(3)
    s.cmd("stop")
    s.wait(0)
    r.cmd("online")
    time.sleep(0.9)
    r.wait(3)
    s.cmd("begin")
    s.wait(1)
    r.wait(0, 7)
    assert s.status()[0] == 1 and s.status()[2] == 0
    ok("retired session cannot start capture on a new invitation")
    r.cmd("begin")
    same(2)
    ok("manual re-pair with fresh consent succeeds")
    s.cmd("offline")
    s.wait(3)
    r.wait(3)
    r.wait(4, 99)
    assert r.status()[2] == 0
    ok("90-second online retry budget ends without another attempt")
finally:
    s.close()
    r.close()
