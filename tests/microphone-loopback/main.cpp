// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include "MicrophoneSession.h"
#include "core/ConfiguredTlsProbe.h"
#include <QCoreApplication>
#include <QFile>

namespace deskflow::gui {
#ifdef SENDER
static bool capturing = false;
static int starts = 0;
struct MicrophoneCapture::State
{
};
MicrophoneCapture::MicrophoneCapture() = default;
MicrophoneCapture::~MicrophoneCapture() = default;
bool MicrophoneCapture::start()
{
  capturing = true;
  ++starts;
  return true;
}
void MicrophoneCapture::stop()
{
  capturing = false;
}
bool MicrophoneCapture::read(QByteArray &bytes)
{
  bytes = QByteArray(960, '\x21');
  return true;
}
#else
static bool playing = false;
static int samples = 0;
struct MicrophoneOutput::State
{
};
MicrophoneOutput::MicrophoneOutput() = default;
MicrophoneOutput::~MicrophoneOutput() = default;
bool MicrophoneOutput::available()
{
  return true;
}
bool MicrophoneOutput::start()
{
  playing = true;
  return true;
}
void MicrophoneOutput::stop()
{
  playing = false;
}
void MicrophoneOutput::write(const QByteArray &pcm)
{
  samples += pcm.size() / 2;
}
#endif
ProbeIdentity configuredProbeIdentity()
{
  QFile key(qEnvironmentVariable("DF_MIC_TEST_KEY"));
  if (!key.open(QIODevice::ReadOnly))
    return {};
  return {QSslCertificate::fromPath(qEnvironmentVariable("DF_MIC_TEST_CERT")), QSslKey(key.readAll(), QSsl::Rsa)};
}
bool pinsCertificate(const QSslCertificate &cert, const QString &pin)
{
  const auto now = QDateTime::currentDateTimeUtc();
  return !pin.isEmpty() && !cert.isNull() && cert.effectiveDate() <= now && now < cert.expiryDate() &&
         QString::fromLatin1(cert.digest(QCryptographicHash::Sha256).toHex()) == pin;
}
bool isPinnedCertificateErrorList(const QList<QSslError> &errors)
{
  for (const auto &error : errors) {
    switch (error.error()) {
    case QSslError::SelfSignedCertificate:
    case QSslError::SelfSignedCertificateInChain:
    case QSslError::UnableToGetLocalIssuerCertificate:
    case QSslError::UnableToVerifyFirstCertificate:
    case QSslError::CertificateUntrusted:
    case QSslError::HostNameMismatch:
      break;
    default:
      return false;
    }
  }
  return true;
}
} // namespace deskflow::gui

#include <QFileInfo>
#include <QSslSocket>
#include <QTextStream>
#include <QTimer>
int main(int argc, char **argv)
{
  QCoreApplication app(argc, argv);
  using namespace deskflow::gui;
  const auto args = app.arguments();
  int port = args.at(1).toInt();
  QString pin = args.at(2);
  auto session = new MicrophoneSession(&app);
  session->configureRecovery(args[3] + ".profile");
  auto say = [&] {
    QTextStream(stdout) << int(session->state()) << ' '
#if defined(SENDER)
                        << starts << ' ' << capturing
#else
                        << samples << ' ' << playing
#endif
                        << Qt::endl;
  };
  QObject::connect(session, &MicrophoneSession::changed, &app, say);
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, &app, [&] {
    QFile in(args[3]);
    if (!in.exists() || !in.open(QIODevice::ReadOnly))
      return;
    auto cmd = in.readAll().trimmed();
    in.close();
    if (cmd == "begin") {
#ifdef SENDER
      session->share(port, pin);
#else
   session->receive("127.0.0.1",port,pin);
#endif
    } else if (cmd == "drop") {
      for (auto sock : session->findChildren<QSslSocket *>())
        if (sock->isEncrypted())
          sock->abort();
    } else if (cmd == "offline" || cmd == "online")
      session->setPeerOnline(
          cmd == "online", port,
#ifdef SENDER
          {}
#else
   "127.0.0.1"
#endif
      );
    else if (cmd == "sleep" || cmd == "wake")
      session->setSleeping(cmd == "sleep");
    else if (cmd == "stop")
      session->stop();
    else if (cmd == "status")
      say();
    else if (cmd == "exit")
      app.quit();
    in.remove();
  });
  timer.start(15);
  QTimer::singleShot(180000, &app, &QCoreApplication::quit);
  return app.exec();
}
