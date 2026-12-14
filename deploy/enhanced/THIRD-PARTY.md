<!-- SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors -->
<!-- SPDX-License-Identifier: MIT -->

# Third-party notices

The source tree keeps licenses for bundled runtimes in `deploy/enhanced/runtime/LICENSES`. The packaging scripts combine these with the project's own license texts in `LICENSES` in the distribution.

The optional Mac microphone driver uses [libASPL](https://github.com/gavv/libASPL/tree/633e0f70203edd87d320fc5a3cae901e1363aac5). Its MIT notice and the two Apple notices are included in the driver bundle under `Contents/Resources`.

Deskflow Enhanced derives from Deskflow and retains its GPL-2.0 and OpenSSL exception notices. The corresponding application source and build instructions are attached to the same GitHub release by its source tag. See `LICENSE.txt` and `LICENSES`.

The packages dynamically link Qt 6.10.3. Qt is available under LGPL-3.0, GPL and commercial terms. The LGPL terms apply to the distributable Qt libraries here. The [corresponding Qt source](https://download.qt.io/archive/qt/6.10/6.10.3/single/qt-everywhere-src-6.10.3.tar.xz) includes the Qt module notices and detailed terms. Users may replace the Qt libraries with compatible modified builds. A changed Mac bundle needs a new local signature to run. The packages include `LICENSES/LGPL-3.0-only.txt` and `LICENSES/GPL-3.0-only.txt`. See the [LGPL-3.0 text](https://www.gnu.org/licenses/lgpl-3.0.html) and [GPL-3.0 text](https://www.gnu.org/licenses/gpl-3.0.html).

OpenSSL is licensed under Apache-2.0. Its license is included as `LICENSES/Apache-2.0.txt`; the Windows package also includes the notice file from the bundled build. The OpenSSL source is available from the [OpenSSL project](https://github.com/openssl/openssl/releases). The Windows package includes Microsoft Visual C++ redistributable runtime files.
