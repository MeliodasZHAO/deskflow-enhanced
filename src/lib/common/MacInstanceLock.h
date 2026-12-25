// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT
#pragma once

#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace deskflow {

// A SysV shared-memory ID is derived from a key file in TMPDIR. Cleanup can
// unlink that file while its owner is alive. Keep an additional, non-temporary
// lock for the process lifetime. Never unlink it: the inode must stay stable.
class MacInstanceLock final
{
public:
  enum class Result { Acquired, Busy, Error };

  Result acquire(const QString &name)
  {
    const auto root = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (root.isEmpty() || name.isEmpty() || name.contains('/') || m_fd >= 0)
      return Result::Error;
    const QDir dir(root + "/Deskflow/InstanceLocks");
    if (!dir.mkpath("."))
      return Result::Error;
    m_fd = ::open(QFile::encodeName(dir.filePath(name + ".lock")).constData(),
                  O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (m_fd < 0)
      return Result::Error;
    if (::flock(m_fd, LOCK_EX | LOCK_NB) == 0)
      return Result::Acquired;
    return errno == EWOULDBLOCK ? Result::Busy : Result::Error;
  }

  MacInstanceLock() = default;
  MacInstanceLock(const MacInstanceLock &) = delete;
  MacInstanceLock &operator=(const MacInstanceLock &) = delete;
  ~MacInstanceLock()
  {
    if (m_fd >= 0)
      ::close(m_fd);
  }

private:
  int m_fd = -1;
};

} // namespace deskflow
