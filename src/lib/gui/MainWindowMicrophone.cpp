// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include "MainWindow.h"
#include "common/CandidatePolicy.h"
#include "core/PowerMonitor.h"
#include "TlsUtility.h"
#include "microphone/MicrophoneSession.h"
#include "widgets/ConnectionHome.h"
#include <QAction>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QFileInfo>
#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>

using deskflow::gui::MicrophoneSession;

void MainWindow::setupMicrophone()
{
  m_microphone = new MicrophoneSession(this);
  m_microphone->configureRecovery(Settings::settingsPath());
  m_stopMicrophone = new QAction(tr("Stop microphone sharing"), this);
  m_stopMicrophone->setVisible(false);
  if (auto *menu = m_trayIcon->contextMenu())
    menu->insertAction(m_actionMinimize, m_stopMicrophone);
  connect(m_stopMicrophone, &QAction::triggered, m_microphone, &MicrophoneSession::stop);
  connect(m_microphone, &MicrophoneSession::changed, this, &MainWindow::refreshMicrophone);
  connect(m_home, &deskflow::gui::ConnectionHome::microphoneRequested, this, &MainWindow::toggleMicrophone);
  connect(m_home, &deskflow::gui::ConnectionHome::microphoneSettingsRequested, this, [] {
#ifdef Q_OS_WIN
    QDesktopServices::openUrl(QUrl("ms-settings:privacy-microphone"));
#else
    QDesktopServices::openUrl(QUrl("x-apple.systempreferences:com.apple.Keyboard-Settings.extension?Dictation"));
#endif
  });
  connect(&m_coreProcess, &CoreProcess::connectionStateChanged, this, &MainWindow::refreshMicrophone);
  connect(&m_coreProcess, &CoreProcess::processStateChanged, this, &MainWindow::refreshMicrophone);
  connect(&m_coreProcess, &CoreProcess::workspaceSnapshotReceived, this, &MainWindow::refreshMicrophone);
  if (!m_powerMonitor)
    m_powerMonitor = new deskflow::gui::PowerMonitor(this);
  connect(m_powerMonitor, &deskflow::gui::PowerMonitor::sleepingChanged, m_microphone, &MicrophoneSession::setSleeping);
  connect(&m_coreProcess, &CoreProcess::powerStateChanged, m_microphone, &MicrophoneSession::setSleeping);
}

QMap<QString, QString> MainWindow::microphoneTargets() const
{
  if (!m_workspaceLive || !m_workspaceSnapshot || m_coreProcess.connectionState() != ConnectionState::Connected ||
      m_coreProcess.processState() != ProcessState::Started || !deskflow::gui::TlsUtility::isEnabled() ||
      !Settings::value(Settings::Security::CheckPeers).toBool())
    return {};

  QMap<QString, QString> targets;
#ifdef Q_OS_WIN
  if (m_coreProcess.mode() == CoreMode::Server) {
    const auto local = Settings::value(Settings::Core::ComputerName).toString();
    for (const auto &device : m_workspaceSnapshot->onlineDevices) {
      if (device == local)
        continue;
      const auto pin = m_workspaceSnapshot->identityReferences.value(device);
      if (!pin.isEmpty() && m_connectedClientNames.contains(device) && m_workspaceSnapshot->topologyCapable.contains(device))
        targets.insert(device, pin);
    }
  }
#else
  if (m_coreProcess.mode() == CoreMode::Client && !m_workspaceSourceFingerprint.isEmpty())
    targets.insert(m_workspaceController, m_workspaceSourceFingerprint);
#endif
  return targets;
}

void MainWindow::refreshMicrophone()
{
  if (!m_microphone)
    return;
  const auto targets = microphoneTargets();
  const bool online = targets.values().contains(m_microphone->peer());
  if (m_microphone->running()) {
    QString host;
    bool revoked = Settings::value(deskflow::candidate::pausedKey).toBool() ||
                   !deskflow::gui::TlsUtility::isEnabled() || !Settings::value(Settings::Security::CheckPeers).toBool();
#ifdef Q_OS_MACOS
    revoked |= (!targets.isEmpty() && !online) || m_coreProcess.mode() == CoreMode::Server;
    host = Settings::value(Settings::Client::RemoteHost).toString().trimmed();
    if (host.startsWith('[') && host.endsWith(']'))
      host = host.mid(1, host.size() - 2);
#else
    revoked |= m_coreProcess.mode() == CoreMode::Client;
#endif
    if (revoked)
      m_microphone->stop();
    else
      m_microphone->setPeerOnline(online, Settings::value(Settings::Core::Port).toInt(), host);
  }
  m_stopMicrophone->setVisible(m_microphone->running());

  if (targets.isEmpty() && !m_microphone->running()) {
    m_home->setMicrophoneText({});
    return;
  }

  QString label;
  QString detail;
  QString settingsAction;
#ifdef Q_OS_WIN
  label = tr("Share microphone");
#else
  label = deskflow::gui::MicrophoneOutput::available() ? tr("Use Windows microphone") : tr("Set up microphone");
#endif
  switch (m_microphone->state()) {
  case MicrophoneSession::State::Off:
    break;
  case MicrophoneSession::State::Waiting:
#ifdef Q_OS_WIN
    label = tr("Waiting for Mac · Cancel");
    detail = tr("Click Use Windows microphone in Deskflow on the selected Mac.");
#else
    label = tr("Connecting microphone · Cancel");
#endif
    break;
  case MicrophoneSession::State::Restoring:
    label = tr("Cancel microphone reconnect");
    detail = online ? tr("Reconnecting the microphone to the same computer.")
                    : tr("Microphone paused until the same computer reconnects.");
    break;
  case MicrophoneSession::State::Active:
    label = tr("Stop microphone sharing");
#ifdef Q_OS_MACOS
    detail = tr("In System Settings → Keyboard → Dictation, choose Deskflow Microphone or Automatic.");
    settingsAction = tr("Open Dictation settings");
#endif
    break;
  case MicrophoneSession::State::Failed:
    detail = tr("Microphone disconnected. Confirm sharing on both computers and try again.");
    break;
  case MicrophoneSession::State::CaptureFailed:
    detail = tr("Could not open the Windows microphone. Check the default input and desktop app microphone access.");
    settingsAction = tr("Open microphone permissions");
    break;
  }
  m_home->setMicrophoneText(label, detail, settingsAction);
}

void MainWindow::toggleMicrophone()
{
  if (m_microphone->running()) {
    m_microphone->stop();
    return;
  }

  const auto targets = microphoneTargets();
  if (targets.isEmpty())
    return;
  const int port = Settings::value(Settings::Core::Port).toInt();
#ifdef Q_OS_WIN
  auto selected = targets.firstKey();
  if (targets.size() > 1) {
    bool accepted = false;
    selected = QInputDialog::getItem(
        this, tr("Share microphone"), tr("Send microphone to"), targets.keys(), 0, false, &accepted
    );
    if (!accepted)
      return;
  }
  const auto pin = microphoneTargets().value(selected);
  if (!pin.isEmpty())
    m_microphone->share(port, pin);
#else
  if (!deskflow::gui::MicrophoneOutput::available()) {
    const auto package = QCoreApplication::applicationDirPath() + "/../Resources/deskflow-microphone.pkg";
    if (!QFileInfo(package).isFile() || !QDesktopServices::openUrl(QUrl::fromLocalFile(package))) {
      QMessageBox::warning(this, tr("Set up microphone"), tr("The Deskflow microphone installer could not be opened."));
      return;
    }
    // Poll only while Installer is open. A new or changed pairing needs a
    // new user action before receiving audio from that device.
    const auto expected = targets.first();
    auto *poll = new QTimer(this);
    connect(poll, &QTimer::timeout, this, [this, poll, expected] {
      if (!microphoneTargets().values().contains(expected) || deskflow::gui::MicrophoneOutput::available()) {
        poll->stop();
        poll->deleteLater();
        refreshMicrophone();
      }
    });
    QTimer::singleShot(180000, poll, &QObject::deleteLater);
    poll->start(1000);
    return;
  }
  auto host = Settings::value(Settings::Client::RemoteHost).toString().trimmed();
  if (host.startsWith('[') && host.endsWith(']'))
    host = host.mid(1, host.size() - 2);
  m_microphone->receive(host, port, targets.first());
#endif
}
