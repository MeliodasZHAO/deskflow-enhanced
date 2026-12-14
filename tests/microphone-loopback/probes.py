# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

import sys
from pathlib import Path

root = Path(sys.argv[1])
d = Path(__file__).parent
mic = root / "src/lib/gui/microphone"
for role in ["sender", "receiver"]:
    out = d / role
    out.mkdir(exist_ok=True)
    for f in ["MicrophoneSession.cpp", "MicrophoneSession.h", "MicrophoneAudio.h"]:
        s = (mic / f).read_text()
        if role == "sender":
            s = s.replace("#ifdef Q_OS_WIN", "#if 1").replace(
                "#ifdef Q_OS_MACOS", "#if 0"
            )
        if f == "MicrophoneSession.cpp" and role == "sender":
            assert "listen(QHostAddress::Any," in s
            s = s.replace(
                "listen(QHostAddress::Any,", "listen(QHostAddress::LocalHost,"
            )
        (out / f).write_text(s)
