// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT
#pragma once

#include <QByteArray>
#include <memory>

namespace deskflow::gui {

inline constexpr int microphoneRate = 48000;
inline constexpr int microphoneSampleBytes = 2;
inline constexpr char microphoneDeviceUid[] = "org.deskflow.enhanced.microphone.v1";

#ifdef Q_OS_WIN
class MicrophoneCapture
{
public:
  MicrophoneCapture();
  ~MicrophoneCapture();
  bool start();
  void stop();
  // Returns false when the selected Windows input has failed or disappeared.
  bool read(QByteArray &pcm);

private:
  struct State;
  std::unique_ptr<State> m_state;
};
#endif

#ifdef Q_OS_MACOS
class MicrophoneOutput
{
public:
  MicrophoneOutput();
  ~MicrophoneOutput();
  static bool available();
  bool start();
  void stop();
  void write(const QByteArray &pcm);

private:
  struct State;
  std::unique_ptr<State> m_state;
};
#endif

} // namespace deskflow::gui
