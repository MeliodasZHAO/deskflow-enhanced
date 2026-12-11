// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include <aspl/Driver.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace {
constexpr int kSampleRate = 48000;
constexpr size_t kBufferFrames = 16384;
// The HAL supplies playback timestamps ahead of and recording timestamps
// behind the current device clock. Publish recent playback as mic input.
constexpr int kDelayFrames = 2048;

class MicrophoneIO : public aspl::IORequestHandler
{
public:
  void OnWriteMixedOutput(
      const std::shared_ptr<aspl::Stream> &, Float64, Float64 timestamp, const void *data, UInt32 bytes
  ) override
  {
    const std::unique_lock lock(m_mutex, std::try_to_lock);
    if (!lock.owns_lock() || !std::isfinite(timestamp) || timestamp < 0)
      return;

    const int64_t first = int64_t(timestamp);
    if (first < m_lastOutput)
      m_buffer.fill({});
    m_lastOutput = first;
    const auto *samples = static_cast<const Float32 *>(data);
    for (size_t i = 0; i < bytes / sizeof(Float32); ++i) {
      const int64_t frame = first + int64_t(i);
      m_buffer[size_t(frame) % kBufferFrames] = {frame, samples[i]};
    }
  }

  void OnReadClientInput(
      const std::shared_ptr<aspl::Client> &, const std::shared_ptr<aspl::Stream> &, Float64, Float64 timestamp,
      void *data, UInt32 bytes
  ) override
  {
    auto *samples = static_cast<Float32 *>(data);
    const size_t count = bytes / sizeof(Float32);
    std::fill_n(samples, count, 0.0f);
    const std::unique_lock lock(m_mutex, std::try_to_lock);
    if (!lock.owns_lock() || !std::isfinite(timestamp) || timestamp < kDelayFrames)
      return;

    const int64_t first = int64_t(timestamp) - kDelayFrames;
    for (size_t i = 0; i < count; ++i) {
      const int64_t frame = first + int64_t(i);
      const auto &entry = m_buffer[size_t(frame) % kBufferFrames];
      if (entry.timestamp == frame)
        samples[i] = entry.sample;
    }
  }

private:
  struct Entry
  {
    int64_t timestamp = -1;
    Float32 sample = 0;
  };

  std::mutex m_mutex;
  std::array<Entry, kBufferFrames> m_buffer{};
  int64_t m_lastOutput = -1;
};

std::shared_ptr<aspl::Driver> createDriver()
{
  const auto tracer = std::make_shared<aspl::Tracer>(aspl::Tracer::Mode::Noop);
  const auto context = std::make_shared<aspl::Context>(tracer);
  aspl::DeviceParameters deviceInfo;
  deviceInfo.Name = "Deskflow Microphone";
  deviceInfo.Manufacturer = "Deskflow Enhanced";
  deviceInfo.DeviceUID = "org.deskflow.enhanced.microphone.v1";
  deviceInfo.ModelUID = deviceInfo.DeviceUID;
  deviceInfo.SampleRate = kSampleRate;
  deviceInfo.ChannelCount = 1;
  deviceInfo.EnableMixing = true;
  deviceInfo.CanBeDefaultForSystemSounds = false;
  deviceInfo.ZeroTimeStampPeriod = 512;

  const auto device = std::make_shared<aspl::Device>(context, deviceInfo);
  aspl::StreamParameters stream;
  stream.Format = {kSampleRate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked, 4, 1, 4, 1, 32, 0};
  stream.Direction = aspl::Direction::Input;
  device->AddStreamAsync(stream);
  stream.Direction = aspl::Direction::Output;
  device->AddStreamAsync(stream);
  device->SetIOHandler(std::make_shared<MicrophoneIO>());

  const auto plugin = std::make_shared<aspl::Plugin>(context);
  plugin->AddDevice(device);
  return std::make_shared<aspl::Driver>(context, plugin);
}
} // namespace

extern "C" __attribute__((visibility("default"))) void *DeskflowMicrophoneFactory(CFAllocatorRef, CFUUIDRef type)
{
  if (!CFEqual(type, kAudioServerPlugInTypeUUID))
    return nullptr;
  static const auto driver = createDriver();
  return driver->GetReference();
}
