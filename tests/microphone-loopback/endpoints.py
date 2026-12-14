# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

import hashlib
import os
import socket
import ssl
import subprocess as sp
import sys
import tempfile
import time
from pathlib import Path
from threading import Thread

base = Path(__file__).parent
tmp = tempfile.TemporaryDirectory()
d = Path(tmp.name)
pins = {}
for k in ["sender", "receiver", "other"]:
    sp.run(
        [
            "openssl",
            "req",
            "-x509",
            "-newkey",
            "rsa:2048",
            "-nodes",
            "-days",
            "1",
            "-subj",
            "/CN=Test",
            "-keyout",
            d / (k + ".key"),
            "-out",
            d / (k + ".pem"),
        ],
        stderr=sp.DEVNULL,
        check=True,
    )
    pins[k] = hashlib.sha256(
        ssl.PEM_cert_to_DER_cert((d / (k + ".pem")).read_text())
    ).hexdigest()
with socket.socket() as port:
    port.bind(("127.0.0.1", 0))
    n = port.getsockname()[1] - 1


class Endpoint:
    def __init__(self, side, peer, cert=None):
        cert = cert or side
        self.path = d / (cert + ".cmd")
        self.side = side
        self.events = []
        self.ps = sp.Popen(
            [base / "test-build" / ("test-" + side), str(n), pins[peer], self.path],
            env=dict(
                os.environ,
                DF_MIC_TEST_KEY=str(d / (cert + ".key")),
                DF_MIC_TEST_CERT=str(d / (cert + ".pem")),
            ),
            stdout=sp.PIPE,
            text=True,
        )

        def record():
            for line in self.ps.stdout:
                v = tuple(map(int, line.split()))
                self.events.append(v)
                if "verbose" in sys.argv:
                    print(cert, v, flush=True)

        Thread(target=record, daemon=True).start()

    def cmd(self, c):
        assert self.ps.poll() is None, (self.side, self.ps.poll())
        p = self.path.with_suffix(".new")
        p.write_text(c)
        p.rename(self.path)
        for i in range(200):
            if not self.path.exists():
                return
            time.sleep(0.01)
        raise AssertionError((self.side, c, self.events[-5:]))

    def status(self):
        size = len(self.events)
        self.cmd("status")
        for i in range(100):
            if len(self.events) > size:
                return self.events[-1]
            time.sleep(0.01)
        raise AssertionError(self.events)

    def wait(self, state, sec=5):
        until = time.monotonic() + sec
        while time.monotonic() < until:
            if self.events and self.events[-1][0] == state:
                return
            time.sleep(0.025)
        raise AssertionError((self.side, state, self.events[-9:]))

    def close(self):
        self.ps.terminate()
        self.ps.wait(timeout=5)


s = Endpoint("sender", "receiver")
r = Endpoint("receiver", "sender")


def same(state, sec=5):
    for e in [s, r]:
        e.wait(state, sec)
        assert e.status()[2] == int(state == 2), (e.side, e.events[-4:])


def paired():
    s.cmd("begin")
    s.wait(1)
    r.cmd("begin")
    same(2)


def ok(x):
    print("PASS", x, flush=True)
