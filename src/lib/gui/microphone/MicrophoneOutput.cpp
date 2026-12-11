// SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
// SPDX-License-Identifier: MIT

#include "MicrophoneAudio.h"

#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/CoreAudio.h>
#include <QtEndian>
#include <array>
#include <mutex>

namespace deskflow::gui {
namespace {
constexpr AudioObjectPropertyAddress defaultInput{
    kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
};

AudioDeviceID deviceForUid()
{
  const auto uid = CFStringCreateWithCString(nullptr, microphoneDeviceUid, kCFStringEncodingUTF8);
  if (!uid)
    return kAudioObjectUnknown;
  AudioDeviceID device = kAudioObjectUnknown;
  constexpr AudioObjectPropertyAddress lookup{
      kAudioHardwarePropertyTranslateUIDToDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
  };
  UInt32 size = sizeof(device);
  const auto status = AudioObjectGetPropertyData(kAudioObjectSystemObject, &lookup, sizeof(uid), &uid, &size, &device);
  CFRelease(uid);
  return status == noErr ? device : kAudioObjectUnknown;
}

AudioDeviceID currentInput()
{
  AudioDeviceID input = kAudioObjectUnknown;
  UInt32 size = sizeof(input);
  AudioObjectGetPropertyData(kAudioObjectSystemObject, &defaultInput, 0, nullptr, &size, &input);
  return input;
}
} // namespace

struct MicrophoneOutput::State
{
  static constexpr size_t capacity = microphoneRate / 4;
  static constexpr size_t prebuffer = microphoneRate / 25;

  ~State()
  {
    if (started)
      AudioOutputUnitStop(unit);
    if (unit)
      AudioComponentInstanceDispose(unit);
    if (changedInput && currentInput() == device)
      AudioObjectSetPropertyData(kAudioObjectSystemObject, &defaultInput, 0, nullptr, sizeof(previousInput), &previousInput);
  }

  static OSStatus render(
      void *context, AudioUnitRenderActionFlags *, const AudioTimeStamp *, UInt32, UInt32, AudioBufferList *out
  )
  {
    auto &state = *static_cast<State *>(context);
    if (!out)
      return noErr;
    for (UInt32 i = 0; i < out->mNumberBuffers; ++i) {
      auto &buffer = out->mBuffers[i];
      if (buffer.mData)
        memset(buffer.mData, 0, buffer.mDataByteSize);
    }
    if (out->mNumberBuffers != 1 || out->mBuffers[0].mNumberChannels != 1 || !out->mBuffers[0].mData)
      return noErr;

    const std::unique_lock lock(state.mutex, std::try_to_lock);
    if (!lock.owns_lock())
      return noErr;

    const size_t frames = out->mBuffers[0].mDataByteSize / sizeof(float);
    if (state.buffering && state.size < prebuffer)
      return noErr;
    auto *samples = static_cast<float *>(out->mBuffers[0].mData);
    const size_t count = std::min(frames, state.size);
    for (size_t i = 0; i < count; ++i)
      samples[i] = state.buffer[(state.head + i) % capacity];
    state.head = (state.head + count) % capacity;
    state.size -= count;
    state.buffering = count < frames;
    return noErr;
  }

  AudioDeviceID device = kAudioObjectUnknown;
  AudioDeviceID previousInput = kAudioObjectUnknown;
  AudioUnit unit = nullptr;
  bool started = false;
  bool changedInput = false;
  std::mutex mutex;
  std::array<float, capacity> buffer{};
  size_t head = 0;
  size_t size = 0;
  bool buffering = true;
};

MicrophoneOutput::MicrophoneOutput() = default;
MicrophoneOutput::~MicrophoneOutput() = default;

bool MicrophoneOutput::available()
{
  return deviceForUid() != kAudioObjectUnknown;
}

bool MicrophoneOutput::start()
{
  stop();
  auto state = std::make_unique<State>();
  state->device = deviceForUid();
  constexpr AudioComponentDescription output{
      kAudioUnitType_Output, kAudioUnitSubType_HALOutput, kAudioUnitManufacturer_Apple, 0, 0
  };
  const auto component = AudioComponentFindNext(nullptr, &output);
  if (state->device == kAudioObjectUnknown || !component || AudioComponentInstanceNew(component, &state->unit) != noErr)
    return false;

  constexpr UInt32 disabled = 0;
  const AudioStreamBasicDescription pcm{
      microphoneRate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked, 4, 1, 4, 1, 32, 0
  };
  const AURenderCallbackStruct callback{State::render, state.get()};
  // This app writes to the virtual device. The receiving app (e.g. Dictation)
  // is the only Core Audio client that needs to open its microphone stream.
  if (AudioUnitSetProperty(
          state->unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1, &disabled, sizeof(disabled)
      ) != noErr ||
      AudioUnitSetProperty(
          state->unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, &state->device,
          sizeof(state->device)
      ) != noErr ||
      AudioUnitSetProperty(state->unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &pcm, sizeof(pcm)) !=
          noErr ||
      AudioUnitSetProperty(
          state->unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &callback, sizeof(callback)
      ) != noErr ||
      AudioUnitInitialize(state->unit) != noErr || AudioOutputUnitStart(state->unit) != noErr)
    return false;
  state->started = true;
  state->previousInput = currentInput();
  if (state->previousInput != state->device) {
    state->changedInput = AudioObjectSetPropertyData(
                              kAudioObjectSystemObject, &defaultInput, 0, nullptr, sizeof(state->device), &state->device
                          ) == noErr;
  }
  m_state = std::move(state);
  return true;
}

void MicrophoneOutput::stop()
{
  m_state.reset();
}

void MicrophoneOutput::write(const QByteArray &pcm)
{
  if (!m_state)
    return;
  auto &state = *m_state;
  const std::lock_guard lock(state.mutex);
  for (qsizetype pos = 0; pos + microphoneSampleBytes <= pcm.size(); pos += microphoneSampleBytes) {
    if (state.size == State::capacity) {
      state.head = (state.head + 1) % State::capacity;
      --state.size;
    }
    const auto sample = qFromLittleEndian<qint16>(pcm.constData() + pos);
    state.buffer[(state.head + state.size) % State::capacity] = float(sample) / 32768.0f;
    ++state.size;
  }
}

} // namespace deskflow::gui
