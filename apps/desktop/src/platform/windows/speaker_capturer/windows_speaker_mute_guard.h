/*
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _WINDOWS_SPEAKER_MUTE_GUARD_H_
#define _WINDOWS_SPEAKER_MUTE_GUARD_H_

#ifdef _WIN32

#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <windows.h>

#include <mutex>

#include "rd_log.h"

namespace crossdesk {

// Mutes the default Windows render endpoint while remote audio anti-leak is
// active and restores the prior mute state on release or destruction.
class WindowsSpeakerMuteGuard {
 public:
  WindowsSpeakerMuteGuard() = default;
  ~WindowsSpeakerMuteGuard() { Release(); }

  WindowsSpeakerMuteGuard(const WindowsSpeakerMuteGuard&) = delete;
  WindowsSpeakerMuteGuard& operator=(const WindowsSpeakerMuteGuard&) = delete;

  void SetEngaged(bool engaged) {
    if (engaged)
      Engage();
    else
      Release();
  }

  void Engage() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (muted_by_us_) return;

    const HRESULT co_hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool need_uninit = (co_hr == S_OK || co_hr == S_FALSE);
    if (FAILED(co_hr) && co_hr != RPC_E_CHANGED_MODE) {
      LOG_WARN("Audio anti-leak: CoInitializeEx failed: 0x{:08X}",
               static_cast<unsigned>(co_hr));
      return;
    }

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioEndpointVolume* endpoint_volume = nullptr;

    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                  CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (SUCCEEDED(hr) && enumerator) {
      hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    }
    if (SUCCEEDED(hr) && device) {
      hr = device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                            reinterpret_cast<void**>(&endpoint_volume));
    }
    if (SUCCEEDED(hr) && endpoint_volume) {
      BOOL was_muted = FALSE;
      if (SUCCEEDED(endpoint_volume->GetMute(&was_muted))) {
        previous_mute_ = was_muted;
        if (!was_muted) {
          hr = endpoint_volume->SetMute(TRUE, nullptr);
          if (SUCCEEDED(hr)) {
            muted_by_us_ = true;
            LOG_INFO("Audio anti-leak: muted local speaker endpoint");
          } else {
            LOG_WARN("Audio anti-leak: SetMute(TRUE) failed: 0x{:08X}",
                     static_cast<unsigned>(hr));
          }
        }
      }
    } else {
      LOG_WARN("Audio anti-leak: failed to open default audio endpoint: 0x{:08X}",
               static_cast<unsigned>(hr));
    }

    if (endpoint_volume) endpoint_volume->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (need_uninit) CoUninitialize();
  }

  void Release() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!muted_by_us_) return;

    const HRESULT co_hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool need_uninit = (co_hr == S_OK || co_hr == S_FALSE);
    if (FAILED(co_hr) && co_hr != RPC_E_CHANGED_MODE) {
      muted_by_us_ = false;
      return;
    }

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioEndpointVolume* endpoint_volume = nullptr;

    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                  CLSCTX_ALL, IID_PPV_ARGS(&enumerator));
    if (SUCCEEDED(hr) && enumerator) {
      hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    }
    if (SUCCEEDED(hr) && device) {
      hr = device->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                            reinterpret_cast<void**>(&endpoint_volume));
    }
    if (SUCCEEDED(hr) && endpoint_volume) {
      hr = endpoint_volume->SetMute(previous_mute_, nullptr);
      if (SUCCEEDED(hr)) {
        LOG_INFO("Audio anti-leak: restored local speaker mute state ({})",
                 previous_mute_ ? "muted" : "unmuted");
      } else {
        LOG_WARN("Audio anti-leak: restore SetMute failed: 0x{:08X}",
                 static_cast<unsigned>(hr));
      }
    }

    muted_by_us_ = false;
    if (endpoint_volume) endpoint_volume->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (need_uninit) CoUninitialize();
  }

 private:
  std::mutex mutex_;
  bool muted_by_us_ = false;
  BOOL previous_mute_ = FALSE;
};

}  // namespace crossdesk

#endif  // _WIN32

#endif  // _WINDOWS_SPEAKER_MUTE_GUARD_H_
