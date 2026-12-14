# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

from endpoints import ok, paired, r, s, same, time

try:
    for i in range(24):
        paired()
        time.sleep(0.04 + (i % 4) * 0.017)
        active = r if i % 2 == 0 else s
        active.cmd("stop")
        same(0, 2)
        time.sleep(0.05)
        same(0, 1)
        ok("manual stop cycle " + str(i + 1) + " " + active.side)
finally:
    s.close()
    r.close()
