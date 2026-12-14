// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include "MicrophoneAudio.h"

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <wrl/client.h>

namespace deskflow::gui {
using Microsoft::WRL::ComPtr;

struct MicrophoneCapture::State
{
  ~State()
  {
    if (started)
      client->Stop();
    capture.Reset();
    client.Reset();
    if (releaseCom)
      CoUninitialize();
  }

  ComPtr<IAudioClient> client;
  ComPtr<IAudioCaptureClient> capture;
  bool releaseCom = false;
  bool started = false;
};

MicrophoneCapture::MicrophoneCapture() = default;
MicrophoneCapture::~MicrophoneCapture() = default;

bool MicrophoneCapture::start()
{
  stop();
  auto state = std::make_unique<State>();
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (FAILED(com) && com != RPC_E_CHANGED_MODE)
    return false;
  state->releaseCom = SUCCEEDED(com);

  ComPtr<IMMDeviceEnumerator> devices;
  ComPtr<IMMDevice> input;
  if (FAILED(CoCreateInstance(
          __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(devices.GetAddressOf())
      )) ||
      FAILED(devices->GetDefaultAudioEndpoint(eCapture, eMultimedia, input.GetAddressOf())) ||
      FAILED(input->Activate(
          __uuidof(IAudioClient), CLSCTX_INPROC_SERVER, nullptr,
          reinterpret_cast<void **>(state->client.GetAddressOf())
      )))
    return false;

  WAVEFORMATEX pcm{};
  pcm.wFormatTag = WAVE_FORMAT_PCM;
  pcm.nChannels = 1;
  pcm.nSamplesPerSec = microphoneRate;
  pcm.wBitsPerSample = 8 * microphoneSampleBytes;
  pcm.nBlockAlign = microphoneSampleBytes;
  pcm.nAvgBytesPerSec = microphoneRate * microphoneSampleBytes;
  constexpr REFERENCE_TIME bufferDuration = 1000000; // 100 ms in 100 ns units.
  if (FAILED(state->client->Initialize(
          AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
          bufferDuration, 0, &pcm, nullptr
      )) ||
      FAILED(state->client->GetService(IID_PPV_ARGS(state->capture.GetAddressOf()))) || FAILED(state->client->Start()))
    return false;

  state->started = true;
  m_state = std::move(state);
  return true;
}

void MicrophoneCapture::stop()
{
  m_state.reset();
}

bool MicrophoneCapture::read(QByteArray &pcm)
{
  if (!m_state)
    return false;

  // A stalled desktop recovers with fresh microphone samples and a bounded buffer.
  constexpr qsizetype maxBytes = microphoneRate * microphoneSampleBytes / 5;
  auto &capture = *m_state->capture.Get();
  for (int packets = 0; packets < 64; ++packets) {
    UINT32 available = 0;
    if (FAILED(capture.GetNextPacketSize(&available)))
      return false;
    if (available == 0)
      return true;

    BYTE *data = nullptr;
    UINT32 frames = 0;
    DWORD flags = 0;
    if (FAILED(capture.GetBuffer(&data, &frames, &flags, nullptr, nullptr)))
      return false;
    const qsizetype bytes = qsizetype(frames) * microphoneSampleBytes;
    const qsizetype kept = qMin(bytes, maxBytes);
    if (pcm.size() + kept > maxBytes)
      pcm.remove(0, pcm.size() + kept - maxBytes);
    if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) || data == nullptr)
      pcm.append(kept, '\0');
    else
      pcm.append(reinterpret_cast<const char *>(data) + bytes - kept, kept);
    if (FAILED(capture.ReleaseBuffer(frames)))
      return false;
  }
  return true;
}

} // namespace deskflow::gui
