/*
 * @Author: DI JUNKUN
 * @Date: 2026-10-25
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#include "screen_lock.h"
#include "service/interactive_desktop.h"

#include <windows.h>

#include <string>

#include "rd_log.h"

namespace crossdesk {

namespace {

bool LockActiveConsoleSessionFromService() {
  const DWORD console_session = WTSGetActiveConsoleSessionId();
  if (console_session == 0xFFFFFFFF) {
    LOG_WARN("LockScreen: no active console session");
    return false;
  }
  using WtsQueryUserTokenFn = BOOL(WINAPI*)(ULONG, PHANDLE);
  const HMODULE wtsapi = LoadLibraryW(L"wtsapi32.dll");
  const auto query_user_token =
      wtsapi ? reinterpret_cast<WtsQueryUserTokenFn>(
                   GetProcAddress(wtsapi, "WTSQueryUserToken"))
             : nullptr;
  HANDLE user_token = nullptr;
  const BOOL got_token =
      query_user_token ? query_user_token(console_session, &user_token) : FALSE;
  const DWORD token_err = got_token ? ERROR_SUCCESS : GetLastError();
  if (wtsapi) FreeLibrary(wtsapi);
  if (!got_token) {
    LOG_WARN("LockScreen: WTSQueryUserToken(session={}) failed: {}",
             console_session, token_err);
    return false;
  }
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  wchar_t desktop[] = L"winsta0\\default";
  si.lpDesktop = desktop;
  PROCESS_INFORMATION pi{};
  wchar_t cmd[] = L"rundll32.exe user32.dll,LockWorkStation";
  const BOOL created = CreateProcessAsUserW(
      user_token, nullptr, cmd, nullptr, nullptr, FALSE,
      CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, nullptr, nullptr, &si,
      &pi);
  const DWORD err = created ? ERROR_SUCCESS : GetLastError();
  CloseHandle(user_token);
  if (!created) {
    LOG_WARN("LockScreen: CreateProcessAsUserW failed: {}", err);
    return false;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

}  // namespace

ScreenLockState QueryScreenLock() {
  std::string reason;
  if (IsCurrentSessionUnlocked(&reason)) return ScreenLockState::unlocked;
  return reason.rfind("session_not_unlocked", 0) == 0 ? ScreenLockState::locked
                                                     : ScreenLockState::unknown;
}

bool LockScreen() {
  DWORD current_session = 0;
  if (ProcessIdToSessionId(GetCurrentProcessId(), &current_session) &&
      current_session == 0) {
    return LockActiveConsoleSessionFromService();
  }
  if (LockWorkStation()) return true;
  LOG_WARN("LockWorkStation failed: {}", GetLastError());
  return LockActiveConsoleSessionFromService();
}

}  // namespace crossdesk
