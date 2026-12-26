// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include "MicrophoneSession.h"
#include "core/ConfiguredTlsProbe.h"

#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QNetworkProxy>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QTcpServer>
#include <QtEndian>
#include <QUuid>
#include <algorithm>
#include <utility>

namespace deskflow::gui {
namespace {
// The mic channel is independent of the Deskflow keyboard/mouse protocol.
// After mutual TLS, HELLO carries 16 bytes: zero for an explicit invitation,
// otherwise the exact previous session id. Windows assigns the id, and the
// receiver acknowledges only after its first playable audio packet.
constexpr QByteArrayView hello("DESKFLOW-MIC/2\n");
constexpr int idSize = 16;
constexpr int recoveryWindow = 90000;
constexpr char ready = 'A';
constexpr char cancel = 'S';
constexpr int maxPacket = 4096;
constexpr int maxPendingBytes = 24576;
constexpr int idleTimeout = 3000;

QJsonObject recoveryRecord(const QString &path)
{
  const QFileInfo info(path);
  QFile file(path);
  if (info.isSymLink() || !info.isFile() || !file.open(QIODevice::ReadOnly) || file.size() > 1024)
    return {};
  return QJsonDocument::fromJson(file.read(1025)).object();
}

QByteArray localPin(const ProbeIdentity &identity)
{
  if (!identity.valid())
    return {};
  return identity.certificates.first().digest(QCryptographicHash::Sha256).toHex();
}

bool validHex(const QByteArray &text, int bytes)
{
  return text.size() == bytes * 2 && QByteArray::fromHex(text).toHex() == text;
}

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
  m_retry.setSingleShot(true);
  m_recoveryDeadline.setSingleShot(true);
  connect(&m_retry, &QTimer::timeout, this, &MicrophoneSession::retry);
  connect(&m_recoveryDeadline, &QTimer::timeout, this, [this] { finish(State::Failed); });
  m_deadline.setSingleShot(true);
  connect(&m_deadline, &QTimer::timeout, this, [this] {
#ifdef Q_OS_MACOS
    if (m_state == State::Waiting && !m_verified && m_socket &&
        m_socket->state() == QAbstractSocket::ConnectingState) {
      waitForInvitation();
      return;
    }
#endif
    socketFailed();
  });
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
  // A process shutdown is not a user clicking Stop. Never start a new
  // transport or erase a mutually acknowledged ticket during teardown.
  blockSignals(true);
  closeTransport();
}

void MicrophoneSession::configureRecovery(const QString &directory)
{
  if (running() || directory.isEmpty() || !m_recoveryPath.isEmpty())
    return;
  const auto policy = recoveryRecord(directory + "/microphone-pair.json");
  const auto peer = policy.value("peer").toString();
  const auto local = policy.value("local").toString().toLatin1();
  if (!validHex(local, 32) || !validHex(peer.toLatin1(), 32) || local == peer.toLatin1() ||
      localPin(configuredProbeIdentity()) != local)
    return;

  m_localPin = local;
  m_permittedPeer = peer;
  m_recoveryPath = directory + "/microphone-resume.json";
  const auto saved = recoveryRecord(m_recoveryPath);
  const auto id = saved.value("session").toString().toLatin1();
  if (saved.value("peer").toString() != peer || saved.value("local").toString().toLatin1() != local ||
      !validHex(id, idSize) || id == QByteArray(idSize * 2, '0'))
    return;

  // Remain offline. Only a fresh, verified keyboard workspace can call
  // setPeerOnline(true); no address or online status is read from disk.
  m_peer = peer;
  m_sessionId = QByteArray::fromHex(id);
  setState(State::Restoring);
}

void MicrophoneSession::forgetRecovery()
{
  if (!m_recoveryPath.isEmpty() && QFileInfo::exists(m_recoveryPath) && !QFile::remove(m_recoveryPath))
    qWarning("Could not clear saved microphone recovery");
}

void MicrophoneSession::saveRecovery()
{
  if (m_recoveryPath.isEmpty() || m_peer != m_permittedPeer || !m_socket ||
      m_socket->localCertificate().digest(QCryptographicHash::Sha256).toHex() != m_localPin)
    return;
  const QJsonObject saved{{"local", QString::fromLatin1(m_localPin)}, {"peer", m_peer},
                          {"session", QString::fromLatin1(m_sessionId.toHex())}};
  const auto bytes = QJsonDocument(saved).toJson(QJsonDocument::Compact);
  QSaveFile file(m_recoveryPath);
  if (!file.open(QIODevice::WriteOnly) ||
      !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) ||
      file.write(bytes) != bytes.size() || !file.commit()) {
    forgetRecovery();
    qWarning("Could not save microphone recovery");
  }
}

void MicrophoneSession::setState(State state)
{
  if (m_state == state)
    return;
  m_state = state;
  Q_EMIT changed();
}

void MicrophoneSession::closeTransport()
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
}

void MicrophoneSession::finish(State state)
{
  forgetRecovery();
  m_retry.stop();
  m_recoveryDeadline.stop();
  m_sessionId.clear();
  m_online = false;
  m_delay = 500;
  closeTransport();
  m_peer.clear();
  setState(state);
}

void MicrophoneSession::acknowledge()
{
  m_sessionId = m_handshakeId;
  saveRecovery();
  m_recoveryDeadline.stop();
  m_retry.stop();
  m_delay = 500;
  setState(State::Active);
}

void MicrophoneSession::interrupt()
{
  if (m_sessionId.isEmpty()) {
    finish(State::Failed);
    return;
  }
  closeTransport();
  m_retry.stop();
  if (!m_online || m_sleeping) {
    m_recoveryDeadline.stop();
    m_delay = 500;
  } else {
    if (!m_recoveryDeadline.isActive())
      m_recoveryDeadline.start(recoveryWindow);
    m_retry.start(m_delay);
    m_delay = std::min(8000, m_delay * 2);
  }
  setState(State::Restoring);
}

void MicrophoneSession::retry()
{
  if ((m_state == State::Restoring || m_state == State::Waiting) && m_online && !m_sleeping)
    beginTransport();
}

void MicrophoneSession::setSleeping(bool sleeping)
{
  if (m_sleeping == sleeping)
    return;
  m_sleeping = sleeping;
  if (running())
    interrupt();
}

void MicrophoneSession::setPeerOnline(bool online, int inputPort, const QString &host)
{
  if (!running())
    return;
  if (m_online == online && (!online || (inputPort == m_port && host == m_host)))
    return;
  m_online = online;
  if (online) {
    m_port = inputPort;
    m_host = host;
  }
  interrupt();
}

void MicrophoneSession::releaseSocket()
{
  if (auto *socket = std::exchange(m_socket, nullptr)) {
    disconnect(socket, nullptr, this, nullptr);
    socket->abort();
    socket->deleteLater();
  }
  m_handshakeId.clear();
  m_pending.clear();
  m_helloReceived = false;
  m_verified = false;
}

#ifdef Q_OS_MACOS
void MicrophoneSession::waitForInvitation()
{
  // A fresh local click can precede the sender opening its listener. Do
  // not convert a resume ticket into an invitation, or extend the deadline.
  releaseSocket();
  m_deadline.stop();
  m_retry.start(m_delay);
  m_delay = std::min(4000, m_delay * 2);
}
#endif

void MicrophoneSession::socketFailed()
{
#ifdef Q_OS_WIN
  // An unverified connection can never start capture or cancel the local
  // user's invitation. The invitation keeps its original expiration.
  if (m_server && m_server->isListening()) {
    m_deadline.stop();
    releaseSocket();
    return;
  }
#endif
  interrupt();
}

void MicrophoneSession::sendStop()
{
  if (!m_socket || !m_verified || !m_helloReceived)
    return;
  // Explicit revocation is an authenticated frame, not a TCP FIN. Detach
  // callbacks before flushing so the close cannot arm another retry.
  auto *socket = std::exchange(m_socket, nullptr);
  disconnect(socket, nullptr, this, nullptr);
  connect(socket, &QSslSocket::disconnected, socket, &QObject::deleteLater);
  // Closing while PCM is still arriving can cause a TCP reset before the
  // peer reads the stop frame. Let the peer close first, discarding any
  // in-flight bytes without delivering them to the stopped audio device.
  connect(socket, &QSslSocket::readyRead, socket, [socket] { socket->readAll(); });
  QTimer::singleShot(1500, socket, &QObject::deleteLater);
  socket->readAll();
#ifdef Q_OS_WIN
  socket->write("\0\0", 2); // reserved zero-length audio frame
#else
  socket->write(&cancel, 1);
#endif
  socket->flush();
}

void MicrophoneSession::stop()
{
  sendStop();
  finish(State::Off);
}

bool MicrophoneSession::prepareSocket(QSslSocket *socket)
{
  const auto identity = configuredProbeIdentity();
  if (!identity.valid() || !QSslSocket::supportsSsl() ||
      (!m_sessionId.isEmpty() && m_peer == m_permittedPeer && localPin(identity) != m_localPin))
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
    const auto id = m_sessionId.isEmpty() ? QByteArray(idSize, '\0') : m_sessionId;
    socket->write(hello.toByteArray() + id);
#endif
  });
  connect(socket, &QSslSocket::readyRead, this, &MicrophoneSession::readStream);
  connect(socket, &QSslSocket::disconnected, this, &MicrophoneSession::socketFailed);
  connect(socket, &QSslSocket::errorOccurred, this, [this](QAbstractSocket::SocketError error) {
#ifdef Q_OS_MACOS
    if (m_state == State::Waiting && m_sessionId.isEmpty() && !m_verified &&
        (error == QAbstractSocket::ConnectionRefusedError || error == QAbstractSocket::SocketTimeoutError ||
         error == QAbstractSocket::NetworkError || error == QAbstractSocket::HostNotFoundError)) {
      waitForInvitation();
      return;
    }
#endif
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
  m_port = inputPort;
  m_online = true;
  beginTransport();
}
#endif

void MicrophoneSession::beginTransport()
{
  if (m_sleeping || !m_online || !audioPort(m_port) || !configuredProbeIdentity().valid()) {
    interrupt();
    return;
  }
#ifdef Q_OS_WIN
  m_server = new MicrophoneListener(this, [this](qintptr descriptor) { accept(descriptor); });
  if (!m_server->listen(QHostAddress::Any, audioPort(m_port))) {
    interrupt();
    return;
  }
  if (m_sessionId.isEmpty()) {
    m_acceptDeadline.start(90000);
    setState(State::Waiting);
  }
#else
  m_socket = new QSslSocket(this);
  if (m_host.isEmpty() || !prepareSocket(m_socket)) {
    interrupt();
    return;
  }
  m_deadline.start(8000);
  if (m_sessionId.isEmpty()) {
    if (!m_recoveryDeadline.isActive())
      m_recoveryDeadline.start(recoveryWindow);
    setState(State::Waiting);
  }
  if (m_socket)
    m_socket->connectToHostEncrypted(m_host, audioPort(m_port));
#endif
}

#ifdef Q_OS_WIN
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
  if (!m_socket || !m_online || m_sleeping)
    return;
  if (!m_capture.read(pcm)) {
    if (!m_sessionId.isEmpty())
      interrupt();
    else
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
      if (m_socket)
        socketFailed();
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
  m_host = host;
  m_port = inputPort;
  m_online = true;
  beginTransport();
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
    if (m_pending.size() < hello.size() + idSize)
      return;
    if (!m_pending.startsWith(hello)) {
      socketFailed();
      return;
    }
    m_handshakeId = m_pending.mid(hello.size(), idSize);
    m_pending.remove(0, hello.size() + idSize);
    m_helloReceived = true;
    const QByteArray emptyId(idSize, '\0');
#ifdef Q_OS_WIN
    if (!m_pending.isEmpty()) {
      socketFailed();
      return;
    }
    if (m_handshakeId != (m_sessionId.isEmpty() ? emptyId : m_sessionId)) {
      // Reject a stale request before starting capture. A fresh invitation
      // remains available for a fresh request, never for a previous session.
      m_socket->write(hello.toByteArray() + emptyId);
      sendStop();
      if (!m_sessionId.isEmpty())
        finish(State::Off);
      else
        socketFailed();
      return;
    }
    if (m_sessionId.isEmpty())
      m_handshakeId = QUuid::createUuid().toRfc4122();
    if (!m_capture.start()) {
      if (m_sessionId.isEmpty())
        finish(State::CaptureFailed);
      else
        interrupt();
      return;
    }
    m_server->close();
    m_acceptDeadline.stop();
    m_deadline.start(idleTimeout);
    m_captureTimer.start();
    m_socket->write(hello.toByteArray() + m_handshakeId);
    return;
#else
    if (m_handshakeId == emptyId && m_sessionId.isEmpty()) {
      // The pinned sender retired its own stale session. Our explicit
      // request is still valid, but it must wait for fresh sender consent.
      waitForInvitation();
      return;
    }
    if (m_handshakeId == emptyId || (!m_sessionId.isEmpty() && m_handshakeId != m_sessionId)) {
      finish(State::Off);
      return;
    }
#endif
  }

#ifdef Q_OS_WIN
  for (const char message : std::exchange(m_pending, QByteArray{})) {
    if (message == cancel) {
      finish(State::Off);
      return;
    }
    if (message == ready && m_state != State::Active) {
      acknowledge();
      if (!m_socket)
        return;
    } else if (message != '\0' || m_state != State::Active) {
      finish(State::Failed);
      return;
    }
    m_deadline.start(idleTimeout);
  }
#endif

#ifdef Q_OS_MACOS
  qsizetype offset = 0;
  while (m_pending.size() - offset >= 2) {
    const auto length = qFromBigEndian<quint16>(m_pending.constData() + offset);
    if (length == 0) {
      finish(State::Off);
      return;
    }
    if (length > maxPacket || length % microphoneSampleBytes != 0) {
      finish(State::Failed);
      return;
    }
    if (m_pending.size() - offset < 2 + length)
      break;
    if (m_state != State::Active) {
      if (!m_output.start()) {
        interrupt();
        return;
      }
      auto *keepAlive = new QTimer(m_socket);
      connect(keepAlive, &QTimer::timeout, this, [this, socket = m_socket] {
        if (m_socket == socket && socket->state() == QAbstractSocket::ConnectedState && socket->bytesToWrite() < 4)
          socket->write("\0", 1);
      });
      keepAlive->start(1000);
      if (m_socket->write(&ready, 1) != 1 || !m_socket) {
        if (m_socket)
          socketFailed();
        return;
      }
      acknowledge();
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
