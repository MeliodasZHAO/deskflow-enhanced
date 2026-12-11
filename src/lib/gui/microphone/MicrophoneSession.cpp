// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include "MicrophoneSession.h"
#include "core/ConfiguredTlsProbe.h"

#include <QNetworkProxy>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTcpServer>
#include <QtEndian>
#include <algorithm>
#include <utility>

namespace deskflow::gui {
namespace {
constexpr QByteArrayView hello("DESKFLOW-MIC/1\n");
constexpr int maxPacket = 4096;
constexpr int maxPendingBytes = 24576;
constexpr int idleTimeout = 3000;

quint16 audioPort(int inputPort)
{
  if (inputPort < 1 || inputPort > 65535)
    return 0;
  return quint16(inputPort < 65535 ? inputPort + 1 : inputPort - 1);
}

#ifdef Q_OS_WIN
class MicrophoneListener : public QTcpServer
{
public:
  MicrophoneListener(QObject *parent, std::function<void(qintptr)> accept)
      : QTcpServer(parent), m_accept(std::move(accept))
  {
    setProxy(QNetworkProxy::NoProxy);
  }

protected:
  void incomingConnection(qintptr descriptor) override
  {
    m_accept(descriptor);
  }

private:
  std::function<void(qintptr)> m_accept;
};
#endif
} // namespace

MicrophoneSession::MicrophoneSession(QObject *parent) : QObject(parent)
{
  m_deadline.setSingleShot(true);
  connect(&m_deadline, &QTimer::timeout, this, &MicrophoneSession::socketFailed);
#ifdef Q_OS_WIN
  m_acceptDeadline.setSingleShot(true);
  connect(&m_acceptDeadline, &QTimer::timeout, this, [this] { finish(State::Failed); });
  m_captureTimer.setInterval(10);
  m_captureTimer.setTimerType(Qt::PreciseTimer);
  connect(&m_captureTimer, &QTimer::timeout, this, &MicrophoneSession::sendAudio);
#endif
}

MicrophoneSession::~MicrophoneSession()
{
  blockSignals(true);
  stop();
}

void MicrophoneSession::setState(State state)
{
  if (m_state == state)
    return;
  m_state = state;
  Q_EMIT changed();
}

void MicrophoneSession::finish(State state)
{
  m_deadline.stop();
#ifdef Q_OS_WIN
  m_captureTimer.stop();
  m_acceptDeadline.stop();
  m_capture.stop();
#endif
#ifdef Q_OS_MACOS
  m_output.stop();
#endif
  releaseSocket();
  if (auto *server = std::exchange(m_server, nullptr)) {
    server->close();
    server->deleteLater();
  }
  m_peer.clear();
  setState(state);
}

void MicrophoneSession::releaseSocket()
{
  if (auto *socket = std::exchange(m_socket, nullptr)) {
    disconnect(socket, nullptr, this, nullptr);
    socket->abort();
    socket->deleteLater();
  }
  m_pending.clear();
  m_helloReceived = false;
  m_verified = false;
}

void MicrophoneSession::socketFailed()
{
#ifdef Q_OS_WIN
  // An unverified connection can never start capture or cancel the local
  // user's invitation. The invitation keeps its original expiration.
  if (m_state == State::Waiting && m_server && m_server->isListening()) {
    m_deadline.stop();
    releaseSocket();
    return;
  }
#endif
  finish(State::Failed);
}

void MicrophoneSession::stop()
{
  finish(State::Off);
}

bool MicrophoneSession::prepareSocket(QSslSocket *socket)
{
  const auto identity = configuredProbeIdentity();
  if (!identity.valid() || !QSslSocket::supportsSsl())
    return false;

  auto tls = QSslConfiguration::defaultConfiguration();
  tls.setProtocol(QSsl::TlsV1_2OrLater);
  tls.setPeerVerifyMode(QSslSocket::VerifyPeer);
  tls.setLocalCertificateChain(identity.certificates);
  tls.setPrivateKey(identity.key);
  socket->setSslConfiguration(tls);
  socket->setProxy(QNetworkProxy::NoProxy);
  socket->setReadBufferSize(maxPendingBytes);

  connect(socket, &QSslSocket::sslErrors, this, [this, socket](const QList<QSslError> &errors) {
    if (pinsCertificate(socket->peerCertificate(), m_peer) && isPinnedCertificateErrorList(errors))
      socket->ignoreSslErrors(errors);
    else
      socketFailed();
  });
  connect(socket, &QSslSocket::encrypted, this, [this, socket] {
    if (!pinsCertificate(socket->peerCertificate(), m_peer)) {
      socketFailed();
      return;
    }
    m_verified = true;
    socket->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    m_deadline.start(idleTimeout);
#ifdef Q_OS_MACOS
    socket->write(hello.data(), hello.size());
#endif
  });
  connect(socket, &QSslSocket::readyRead, this, &MicrophoneSession::readStream);
  connect(socket, &QSslSocket::disconnected, this, [this] {
    if (m_state == State::Active)
      stop();
    else
      socketFailed();
  });
  connect(socket, &QSslSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
    if (error != QAbstractSocket::RemoteHostClosedError || m_state != State::Active)
      socketFailed();
  });
  return true;
}

#ifdef Q_OS_WIN
void MicrophoneSession::share(int inputPort, const QString &trustedPeer)
{
  stop();
  if (audioPort(inputPort) == 0 || trustedPeer.isEmpty() || !configuredProbeIdentity().valid()) {
    finish(State::Failed);
    return;
  }
  m_peer = trustedPeer;
  m_server = new MicrophoneListener(this, [this](qintptr descriptor) { accept(descriptor); });
  if (!m_server->listen(QHostAddress::Any, audioPort(inputPort))) {
    finish(State::Failed);
    return;
  }
  m_acceptDeadline.start(90000);
  setState(State::Waiting);
}

void MicrophoneSession::accept(qintptr descriptor)
{
  auto *socket = new QSslSocket(this);
  if (!socket->setSocketDescriptor(descriptor) || m_socket) {
    socket->abort();
    socket->deleteLater();
    return;
  }
  m_socket = socket;
  if (!prepareSocket(socket)) {
    finish(State::Failed);
    return;
  }
  m_deadline.start(idleTimeout);
  socket->startServerEncryption();
}

void MicrophoneSession::sendAudio()
{
  QByteArray pcm;
  if (!m_capture.read(pcm)) {
    finish(State::CaptureFailed);
    return;
  }
  if (pcm.isEmpty())
    return;
  // Drop fresh data during a brief stall and close a persistently stalled path.
  // The audio queue cannot delay the independent input channel.
  if (m_socket->bytesToWrite() + m_socket->encryptedBytesToWrite() >= maxPendingBytes)
    return;
  for (qsizetype offset = 0; offset < pcm.size(); offset += maxPacket) {
    const auto length = quint16(qMin<qsizetype>(maxPacket, pcm.size() - offset));
    QByteArray packet(length + sizeof(length), Qt::Uninitialized);
    qToBigEndian(length, packet.data());
    std::copy_n(pcm.constData() + offset, length, packet.data() + sizeof(length));
    if (m_socket->write(packet) != packet.size() || !m_socket) {
      finish(State::Failed);
      return;
    }
  }
}
#endif

#ifdef Q_OS_MACOS
void MicrophoneSession::receive(const QString &host, int inputPort, const QString &trustedPeer)
{
  stop();
  if (audioPort(inputPort) == 0 || host.isEmpty() || trustedPeer.isEmpty() || !MicrophoneOutput::available()) {
    finish(State::Failed);
    return;
  }
  m_peer = trustedPeer;
  m_socket = new QSslSocket(this);
  if (!prepareSocket(m_socket)) {
    finish(State::Failed);
    return;
  }
  m_deadline.start(8000);
  setState(State::Waiting);
  m_socket->connectToHostEncrypted(host, audioPort(inputPort));
}
#endif

void MicrophoneSession::readStream()
{
  if (!m_verified) {
    socketFailed();
    return;
  }
  m_pending.append(m_socket->readAll());
  if (m_pending.size() > maxPendingBytes + maxPacket) {
    finish(State::Failed);
    return;
  }
  if (!m_helloReceived) {
    if (m_pending.size() < hello.size())
      return;
    if (!m_pending.startsWith(hello)) {
      socketFailed();
      return;
    }
    m_pending.remove(0, hello.size());
    m_helloReceived = true;
#ifdef Q_OS_WIN
    if (!m_pending.isEmpty()) {
      finish(State::Failed);
      return;
    }
    if (!m_capture.start()) {
      finish(State::CaptureFailed);
      return;
    }
    m_server->close();
    m_acceptDeadline.stop();
    m_socket->write(hello.data(), hello.size());
    m_captureTimer.start();
    m_deadline.start(idleTimeout);
    setState(State::Active);
#endif
  }

#ifdef Q_OS_WIN
  // The receiver sends one heartbeat per second so capture stops promptly
  // when a sleeping or disconnected Mac cannot close the socket cleanly.
  for (const char heartbeat : std::as_const(m_pending)) {
    if (heartbeat != '\0') {
      finish(State::Failed);
      return;
    }
  }
  if (!m_pending.isEmpty()) {
    m_deadline.start(idleTimeout);
    m_pending.clear();
  }
#endif

#ifdef Q_OS_MACOS
  qsizetype offset = 0;
  while (m_pending.size() - offset >= 2) {
    const auto length = qFromBigEndian<quint16>(m_pending.constData() + offset);
    if (length == 0 || length > maxPacket || length % microphoneSampleBytes != 0) {
      finish(State::Failed);
      return;
    }
    if (m_pending.size() - offset < 2 + length)
      break;
    if (m_state == State::Waiting) {
      if (!m_output.start()) {
        finish(State::Failed);
        return;
      }
      auto *keepAlive = new QTimer(m_socket);
      connect(keepAlive, &QTimer::timeout, m_socket, [socket = m_socket] {
        if (socket->bytesToWrite() < 4)
          socket->write("\0", 1);
      });
      keepAlive->start(1000);
      setState(State::Active);
      if (!m_socket)
        return;
    }
    m_output.write(QByteArray::fromRawData(m_pending.constData() + offset + 2, length));
    m_deadline.start(idleTimeout);
    offset += 2 + length;
  }
  m_pending.remove(0, offset);
#endif
}

} // namespace deskflow::gui
