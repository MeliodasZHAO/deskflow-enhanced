# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT
import json
import endpoints as e


def folder(endpoint):
    return e.d / (endpoint.side + ".cmd.profile")


def ticket(endpoint):
    return folder(endpoint) / "microphone-resume.json"


def start(which):
    local, peer = ("sender", "receiver") if which == "s" else ("receiver", "sender")
    setattr(e, which, e.Endpoint(local, peer))
    getattr(e, which).status()
    return getattr(e, which)


def restart(which, graceful=False):
    old = getattr(e, which)
    if graceful:
        old.cmd("exit")
        old.ps.wait(timeout=5)
    else:
        old.close()
    new = start(which)
    assert new.status() == (3, 0, 0)
    return new


try:
    for device, peer in [(e.s, e.r), (e.r, e.s)]:
        device.close()
        folder(device).mkdir()
        (folder(device) / "microphone-pair.json").write_text(json.dumps(
            {"local": e.pins[device.side], "peer": e.pins[peer.side]}))
    start("s")
    start("r")
    e.s.cmd("begin")
    e.s.wait(1)
    assert not ticket(e.s).exists() and not ticket(e.r).exists()
    e.r.cmd("begin")
    e.same(2)
    for endpoint in (e.s, e.r):
        assert ticket(endpoint).exists() and ticket(endpoint).stat().st_mode & 0o077 == 0
    e.ok("only acknowledged media saves owner-only tickets")
    for which in ("s", "r"):
        peer = e.r if which == "s" else e.s
        peer.cmd("offline")
        peer.wait(3)
        new = restart(which, graceful=which == "r")
        peer.cmd("online")
        e.time.sleep(1.0)
        e.same(3)
        new.cmd("online")
        e.same(2, 10)
        size = e.r.status()[1]
        e.time.sleep(0.2)
        assert e.r.status()[1] > size
        e.ok("auto-resume after " + new.side + " process restart, gated by verified input")
    e.s.close()
    e.r.close()
    start("s")
    start("r")
    e.same(3)
    e.r.cmd("online")
    e.time.sleep(1)
    e.same(3)
    e.s.cmd("online")
    e.same(2, 10)
    e.ok("simultaneous restart, receiver online first")
    for which in ("r", "s"):
        getattr(e, which).cmd("stop")
        e.same(0)
        assert not ticket(e.s).exists() and not ticket(e.r).exists()
        for item in ("s", "r"):
            getattr(e, item).close()
            start(item).cmd("online")
        e.same(0)
        e.ok("stop on " + which + " survives both restarts")
        e.paired()
    e.s.cmd("offline")
    e.r.cmd("offline")
    e.same(3)
    e.r.cmd("stop")
    e.r.wait(0)
    assert not ticket(e.r).exists() and ticket(e.s).exists()
    e.s.close()
    e.r.close()
    start("s").cmd("online")
    start("r").cmd("online")
    e.time.sleep(1.2)
    assert e.r.status() == (0, 0, 0) and e.s.status() == (3, 0, 0)
    e.ok("offline stop followed by both restarts cannot start capture")
    e.s.cmd("stop")
    e.paired()
    e.s.close()
    e.r.close()
    stale = json.loads(ticket(e.r).read_text())
    stale["session"] = "01" * 16
    ticket(e.r).write_text(json.dumps(stale))
    start("s").cmd("online")
    start("r").cmd("online")
    e.same(0, 10)
    assert e.s.status() == (0, 0, 0)
    assert not ticket(e.s).exists() and not ticket(e.r).exists()
    e.ok("disagreement between two persisted sessions starts no capture")
    e.paired()
    e.s.close()
    e.r.close()
    policy = folder(e.s) / "microphone-pair.json"
    policy.write_text(json.dumps({"local": e.pins["sender"], "peer": e.pins["other"]}))
    ticket(e.r).write_text('{"session":"bad"}')
    start("s").cmd("online")
    start("r").cmd("online")
    e.same(0)
    e.ok("changed authorized peer and corrupt ticket fail closed")
finally:
    e.s.close()
    e.r.close()
