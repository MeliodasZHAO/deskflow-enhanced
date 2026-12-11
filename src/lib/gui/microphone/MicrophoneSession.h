// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT
#pragma once

#include "MicrophoneAudio.h"
#include <QObject>
#include <QTimer>

class QSslSocket;
class QTcpServer;

namespace deskflow::gui {

// One side connection for one user-selected, live Deskflow peer.
// Audio has its own bounded buffers and never enters the key/mouse protocol.
class MicrophoneSession : public QObject
{
  Q_OBJECT
public:
  explicit MicrophoneSession(QObject *parent);
  ~MicrophoneSession() override;

  enum class State { Off, Waiting, Active, Failed, CaptureFailed };
  State state() const { return m_state; }
  QString peer() const { return m_peer; }
  bool running() const { return m_state == State::Waiting || m_state == State::Active; }

#ifdef Q_OS_WIN
  void share(int inputPort, const QString &trustedPeer);
#endif
#ifdef Q_OS_MACOS
  void receive(const QString &host, int inputPort, const QString &trustedPeer);
#endif
  void stop();

Q_SIGNALS:
  void changed();

private:
  void finish(State);
  void setState(State);
  bool prepareSocket(QSslSocket *);
  void socketFailed();
  void releaseSocket();
  void readStream();
#ifdef Q_OS_WIN
  void accept(qintptr descriptor);
  void sendAudio();
  MicrophoneCapture m_capture;
  QTimer m_captureTimer, m_acceptDeadline;
#endif
#ifdef Q_OS_MACOS
  MicrophoneOutput m_output;
#endif
  QTcpServer *m_server = nullptr;
  QSslSocket *m_socket = nullptr;
  QTimer m_deadline;
  QByteArray m_pending;
  QString m_peer;
  State m_state = State::Off;
  bool m_helloReceived = false;
  bool m_verified = false;
};

} // namespace deskflow::gui
