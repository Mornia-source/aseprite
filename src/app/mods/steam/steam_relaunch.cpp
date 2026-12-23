// Aseprite (private fork)
// Copyright (C) 2026 MorniaOwO
//
// This program is distributed under the terms of
// the End-User License Agreement for Aseprite.

#ifdef HAVE_CONFIG_H
  #include "config.h"
#endif

#include "app/mods/steam/steam_relaunch.h"

#ifdef _WIN32

  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>

  #include <string>
  #include <vector>

  #pragma comment(lib, "advapi32.lib")

namespace app { namespace mods {

namespace {

constexpr const wchar_t* kSteamAppId = L"431730"; // Aseprite on Steam
constexpr const char* kLauncherMarker = "AsepriteModsLauncher-stub";

bool file_exists(const std::wstring& p)
{
  const DWORD a = GetFileAttributesW(p.c_str());
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool read_all(const std::wstring& p, std::string& out)
{
  HANDLE f =
    CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE)
    return false;
  LARGE_INTEGER sz;
  bool ok = GetFileSizeEx(f, &sz) && sz.QuadPart < (64LL << 20);
  if (ok) {
    out.resize(size_t(sz.QuadPart));
    DWORD got = 0;
    ok = out.empty() || (ReadFile(f, &out[0], DWORD(out.size()), &got, nullptr) &&
                         got == out.size());
  }
  CloseHandle(f);
  return ok;
}

bool write_all(const std::wstring& p, const std::string& data)
{
  HANDLE f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE)
    return false;
  DWORD w = 0;
  const bool ok = WriteFile(f, data.data(), DWORD(data.size()), &w, nullptr) && w == data.size();
  CloseHandle(f);
  return ok;
}

std::string to_utf8(const std::wstring& s)
{
  if (s.empty())
    return std::string();
  const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
  std::string r(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &r[0], n, nullptr, nullptr);
  return r;
}

std::wstring from_utf8(const std::string& s)
{
  if (s.empty())
    return std::wstring();
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
  std::wstring r(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &r[0], n);
  return r;
}

std::wstring reg_string(const wchar_t* name)
{
  wchar_t buf[MAX_PATH * 2];
  DWORD size = sizeof(buf);
  if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", name, RRF_RT_REG_SZ, nullptr, buf, &size) !=
      ERROR_SUCCESS)
    return std::wstring();
  std::wstring s(buf);
  for (auto& c : s)
    if (c == L'/')
      c = L'\\';
  return s;
}

// Value of the quoted string after `"key"` in a Valve KeyValues text, with
// "\\" unescaped. Returns false when the key is absent.
bool vdf_value(const std::string& text, const std::string& key, size_t& pos, std::string& out)
{
  const std::string needle = "\"" + key + "\"";
  const size_t k = text.find(needle, pos);
  if (k == std::string::npos)
    return false;
  size_t i = k + needle.size();
  while (i < text.size() && text[i] != '"')
    ++i;
  if (i >= text.size())
    return false;
  ++i;
  out.clear();
  while (i < text.size() && text[i] != '"') {
    if (text[i] == '\\' && i + 1 < text.size())
      ++i;
    out.push_back(text[i]);
    ++i;
  }
  pos = i;
  return true;
}

// Folder of the Steam copy of Aseprite, or empty.
std::wstring find_steam_game_dir(const std::wstring& steamPath)
{
  std::vector<std::wstring> libs;
  libs.push_back(steamPath);

  std::string vdf;
  if (read_all(steamPath + L"\\steamapps\\libraryfolders.vdf", vdf)) {
    size_t pos = 0;
    std::string v;
    while (vdf_value(vdf, "path", pos, v))
      libs.push_back(from_utf8(v));
  }

  for (const auto& lib : libs) {
    std::string acf;
    if (!read_all(lib + L"\\steamapps\\appmanifest_" + kSteamAppId + L".acf", acf))
      continue;
    size_t pos = 0;
    std::string dir;
    if (!vdf_value(acf, "installdir", pos, dir) || dir.empty())
      continue;
    const std::wstring game = lib + L"\\steamapps\\common\\" + from_utf8(dir);
    if (file_exists(game + L"\\Aseprite.exe"))
      return game;
  }
  return std::wstring();
}

bool is_our_launcher(const std::string& bytes)
{
  // tools/steam_launcher/launcher.c embeds this exact ASCII string.
  return bytes.find(kLauncherMarker) != std::string::npos;
}

// True when a Steam client is running right now. Steam records its process id
// in the registry but leaves it there after a crash, so check the process too.
bool steam_is_running()
{
  DWORD pid = 0;
  DWORD size = sizeof(pid);
  if (RegGetValueW(HKEY_CURRENT_USER,
                   L"Software\\Valve\\Steam\\ActiveProcess",
                   L"pid",
                   RRF_RT_REG_DWORD,
                   nullptr,
                   &pid,
                   &size) != ERROR_SUCCESS ||
      pid == 0)
    return false;

  HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (!proc)
    return false;
  wchar_t image[MAX_PATH * 2];
  DWORD len = MAX_PATH * 2;
  DWORD code = 0;
  bool running = GetExitCodeProcess(proc, &code) && code == STILL_ACTIVE &&
                 QueryFullProcessImageNameW(proc, 0, image, &len);
  CloseHandle(proc);
  if (!running)
    return false;

  const std::wstring path(image, len);
  const size_t slash = path.find_last_of(L'\\');
  return _wcsicmp(path.c_str() + (slash == std::wstring::npos ? 0 : slash + 1), L"steam.exe") == 0;
}

const wchar_t* skip_argv0(const wchar_t* p)
{
  if (*p == L'"') {
    ++p;
    while (*p && *p != L'"')
      ++p;
    if (*p)
      ++p;
  }
  else {
    while (*p && *p != L' ' && *p != L'\t')
      ++p;
  }
  while (*p == L' ' || *p == L'\t')
    ++p;
  return p;
}

} // namespace

bool steam_relaunch_if_needed()
{
  wchar_t tmp[8];
  if (GetEnvironmentVariableW(L"ASEPRITE_MODS_STEAM", tmp, 8) ||
      GetEnvironmentVariableW(L"ASEPRITE_MODS_NO_STEAM", tmp, 8))
    return false;

  wchar_t exeBuf[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
  if (n == 0 || n >= MAX_PATH)
    return false;
  const std::wstring exe(exeBuf);
  const size_t slash = exe.find_last_of(L'\\');
  if (slash == std::wstring::npos)
    return false;
  const std::wstring here = exe.substr(0, slash + 1);

  // Only a packaged build ships the stub; a development build never does.
  const std::wstring stub = here + L"AsepriteSteamLauncher.exe";
  if (!file_exists(stub) || file_exists(here + L"no-steam.txt"))
    return false;

  const std::wstring steamPath = reg_string(L"SteamPath");
  const std::wstring steamExe = reg_string(L"SteamExe");
  if (steamPath.empty() || steamExe.empty() || !file_exists(steamExe))
    return false;

  const std::wstring game = find_steam_game_dir(steamPath);
  if (game.empty())
    return false;

  // Make Steam's Aseprite.exe our stub.
  const std::wstring target = game + L"\\Aseprite.exe";
  std::string stubBytes, targetBytes;
  if (!read_all(stub, stubBytes) || !read_all(target, targetBytes))
    return false;
  if (targetBytes != stubBytes) {
    if (!is_our_launcher(targetBytes)) {
      // The official exe (Steam just installed or verified it): keep it.
      if (!file_exists(target + L".orig") && !write_all(target + L".orig", targetBytes))
        return false;
    }
    if (!write_all(target, stubBytes))
      return false;
  }

  // Tell the stub where this build lives (rewritten so a moved folder heals).
  const std::wstring cfg = game + L"\\aseprite-mods.txt";
  const std::string want = to_utf8(exe) + "\r\n";
  std::string have;
  if (!read_all(cfg, have) || have != want) {
    if (!write_all(cfg, want))
      return false;
  }

  // Only hand over to a Steam that is already open: never start Steam just to
  // open the editor. The stub above stays in place either way, so "Play" in
  // Steam still runs this build later.
  if (!steam_is_running())
    return false;

  // Ask Steam to run it.
  std::wstring cmd = L"\"" + steamExe + L"\" -applaunch " + kSteamAppId;
  const wchar_t* args = skip_argv0(GetCommandLineW());
  if (*args) {
    cmd += L" ";
    cmd += args;
  }
  std::vector<wchar_t> line(cmd.begin(), cmd.end());
  line.push_back(0);

  STARTUPINFOW si = {};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi = {};
  if (!CreateProcessW(steamExe.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
    return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

}} // namespace app::mods

#else // !_WIN32

namespace app { namespace mods {
bool steam_relaunch_if_needed()
{
  return false;
}
}} // namespace app::mods

#endif
