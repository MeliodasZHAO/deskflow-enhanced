# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT
"""Terminate each endpoint in turn. Keep both certificate files across restart."""
import endpoints as e


def restart(which):
    old = getattr(e, which)
    old.close()
    new = e.Endpoint(old.side, "sender" if which == "r" else "receiver")
    setattr(e, which, new)
    assert new.status() == (0, 0, 0)


try:
    e.paired()
    restart("s")
    e.r.wait(3)
    e.s.cmd("begin")
    e.s.wait(1)
    e.r.wait(0, 10)
    assert e.s.status() == (1, 0, 0)
    e.r.cmd("begin")
    e.same(2)
    e.ok("sender restart rejects old session, fresh invitation remains usable")

    restart("r")
    e.s.wait(3)
    count = e.s.status()[1]
    e.r.cmd("begin")
    e.s.wait(0, 10)
    assert e.s.status() == (0, count, 0)
    e.r.wait(1)
    e.s.cmd("begin")
    e.same(2, 10)
    e.ok("receiver restart retires stale sender, one new action on each end")

    restart("r")
    restart("s")
    e.r.cmd("begin")
    e.time.sleep(1.7)
    assert e.r.status() == (1, 0, 0)
    e.s.cmd("begin")
    e.same(2, 10)
    e.ok("both restart, receiver first, no capture until sender opts in")

    e.r.cmd("stop")
    e.same(0)
    e.r.cmd("begin")
    e.time.sleep(0.6)
    e.r.cmd("stop")
    e.s.cmd("begin")
    e.time.sleep(1.6)
    assert e.r.status()[0] == 0 and e.s.status()[2] == 0
    e.ok("cancel while sender unavailable prevents late capture")
finally:
    e.s.close()
    e.r.close()
