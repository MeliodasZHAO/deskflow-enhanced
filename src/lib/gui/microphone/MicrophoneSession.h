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

  enum class State { Off, Waiting, Active, Restoring, Failed, CaptureFailed };
  State state() const { return m_state; }
  QString peer() const { return m_peer; }
  bool running() const { return m_state == State::Waiting || m_state == State::Active || m_state == State::Restoring; }

#ifdef Q_OS_WIN
  void share(int inputPort, const QString &trustedPeer);
#endif
#ifdef Q_OS_MACOS
  void receive(const QString &host, int inputPort, const QString &trustedPeer);
#endif
  // Call once during startup. No policy file means process-local consent.
  void configureRecovery(const QString &directory);
  void stop();
  void setSleeping(bool sleeping);
  void setPeerOnline(bool online, int inputPort, const QString &host);

Q_SIGNALS:
  void changed();

private:
  void finish(State);
  void closeTransport();
  void interrupt();
  void retry();
  void beginTransport();
  void acknowledge();
  void sendStop();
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
  void waitForInvitation();
  MicrophoneOutput m_output;
#endif
  QTcpServer *m_server = nullptr;
  QSslSocket *m_socket = nullptr;
  QTimer m_deadline, m_retry, m_recoveryDeadline;
  void saveRecovery();
  void forgetRecovery();
  QString m_recoveryPath;
  QString m_permittedPeer;
  QByteArray m_localPin;
  // A fresh invitation never satisfies an old resume request.
  QByteArray m_sessionId;
  QByteArray m_handshakeId;
  QString m_host;
  int m_port = 0;
  int m_delay = 500;
  bool m_sleeping = false;
  bool m_online = false;
  QByteArray m_pending;
  QString m_peer;
  State m_state = State::Off;
  bool m_helloReceived = false;
  bool m_verified = false;
};

} // namespace deskflow::gui
