/*
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#ifndef _WINDOWS_PHYSICAL_DISPLAY_GUARD_H_
#define _WINDOWS_PHYSICAL_DISPLAY_GUARD_H_

#ifdef _WIN32

#include <Windows.h>

#include <string>

#include "rd_log.h"
#include "usbmmidd_virtual_display.h"

namespace crossdesk {

// Cleans up any orphaned usbmmidd virtual display left from earlier runs
// without switching display topology during live sessions (keeping DXGI
// hardware capture and native physical resolution intact).
class WindowsPhysicalDisplayGuard {
 public:
  WindowsPhysicalDisplayGuard() = default;
  ~WindowsPhysicalDisplayGuard() = default;

  WindowsPhysicalDisplayGuard(const WindowsPhysicalDisplayGuard&) = delete;
  WindowsPhysicalDisplayGuard& operator=(const WindowsPhysicalDisplayGuard&) =
      delete;

  bool IsIsolated() const { return false; }

  static void RecoverOrphanedDisplayTopology() {
    const int usb_count = CountUsbmmiddMonitors();
    if (usb_count <= 0) return;
    if (QueryAttachedPhysicalDisplayMode().width > 0) {
      std::string error;
      ReleaseUsbmmiddDisplays(usb_count, &error);
      return;
    }
    LOG_WARN(
        "Privacy physical display guard: recovering orphaned virtual-only "
        "display topology on startup");
    SetDisplayConfig(0, nullptr, 0, nullptr, SDC_APPLY | SDC_TOPOLOGY_EXTEND);
    std::string error;
    ReleaseUsbmmiddDisplays(usb_count, &error);
  }

  bool Engage() { return false; }
  void Release() {}
};

}  // namespace crossdesk

#endif  // _WIN32

#endif  // _WINDOWS_PHYSICAL_DISPLAY_GUARD_H_
