/* MODS: Steam launcher stub.
 *
 * Steam starts <steam>\steamapps\common\Aseprite\Aseprite.exe and counts play
 * time for as long as that process tree lives. Put this stub there in place of
 * the official exe: it starts our build and waits for it to exit, so Steam
 * keeps counting.
 *
 * Where our build lives is remembered in aseprite-mods.txt next to the stub
 * (or, if that folder is not writable, in %LOCALAPPDATA%). When it is not set
 * yet, or the path no longer exists, a file picker asks for it again.
 * See docs/MODDING_NOTES.md section 41. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <wchar.h>
#include <string.h>

#define PATHMAX (MAX_PATH * 2)

/* Found by the modded Aseprite (src/app/mods/steam/steam_relaunch.cpp) to tell
 * this stub from the official exe. volatile keeps the linker from dropping it. */
static volatile const char kMarker[] = "AsepriteModsLauncher-stub";

static void fail(const wchar_t* msg)
{
  MessageBoxW(NULL, msg, L"Aseprite (mods) launcher", MB_OK | MB_ICONERROR);
}

/* Skips the program name at the start of a command line. */
static const wchar_t* skip_argv0(const wchar_t* p)
{
  if (*p == L'"') {
    ++p;
    while (*p && *p != L'"') ++p;
    if (*p) ++p;
  }
  else {
    while (*p && *p != L' ' && *p != L'\t') ++p;
  }
  while (*p == L' ' || *p == L'\t') ++p;
  return p;
}

static int exists(const wchar_t* p)
{
  DWORD a = GetFileAttributesW(p);
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* Reads the first line of a UTF-8 file as a path. */
static int read_path(const wchar_t* file, wchar_t* out)
{
  HANDLE f = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  if (f == INVALID_HANDLE_VALUE) return 0;
  char buf[2048];
  DWORD got = 0;
  ReadFile(f, buf, sizeof(buf) - 1, &got, NULL);
  CloseHandle(f);
  buf[got] = 0;

  char* s = buf;
  if ((unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF)
    s += 3;
  for (char* e = s; *e; ++e)
    if (*e == '\r' || *e == '\n') { *e = 0; break; }
  while (*s == ' ' || *s == '\t' || *s == '"') ++s;
  for (size_t i = strlen(s); i > 0 && (s[i-1] == ' ' || s[i-1] == '\t' || s[i-1] == '"'); --i)
    s[i-1] = 0;
  if (!*s) return 0;
  return MultiByteToWideChar(CP_UTF8, 0, s, -1, out, PATHMAX) > 1;
}

static int write_path(const wchar_t* file, const wchar_t* path)
{
  char u8[PATHMAX * 3];
  int n = WideCharToMultiByte(CP_UTF8, 0, path, -1, u8, sizeof(u8), NULL, NULL);
  if (n <= 1) return 0;
  HANDLE f = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  if (f == INVALID_HANDLE_VALUE) return 0;
  DWORD w = 0;
  int ok = WriteFile(f, u8, (DWORD)(n - 1), &w, NULL) && w == (DWORD)(n - 1);
  CloseHandle(f);
  return ok;
}

static int same_file(const wchar_t* a, const wchar_t* b)
{
  wchar_t fa[PATHMAX], fb[PATHMAX];
  if (!GetFullPathNameW(a, PATHMAX, fa, NULL)) return 0;
  if (!GetFullPathNameW(b, PATHMAX, fb, NULL)) return 0;
  return _wcsicmp(fa, fb) == 0;
}

/* Asks for the modded aseprite.exe. Returns 0 if the user cancelled. */
static int pick(wchar_t* out, const wchar_t* why)
{
  wchar_t msg[512];
  wcscpy_s(msg, 512, why);
  wcscat_s(msg, 512, L"\n\nChoose the aseprite.exe of the modded build.");
  if (MessageBoxW(NULL, msg, L"Aseprite (mods) launcher",
                  MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
    return 0;

  out[0] = 0;
  OPENFILENAMEW ofn;
  ZeroMemory(&ofn, sizeof(ofn));
  ofn.lStructSize = sizeof(ofn);
  ofn.lpstrFilter = L"aseprite.exe\0aseprite.exe\0Programs (*.exe)\0*.exe\0\0";
  ofn.lpstrFile = out;
  ofn.nMaxFile = PATHMAX;
  ofn.lpstrTitle = L"Select the modded aseprite.exe";
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  return GetOpenFileNameW(&ofn) != 0;
}

int WINAPI wWinMain(HINSTANCE h, HINSTANCE hp, LPWSTR cmd, int show)
{
  wchar_t self[MAX_PATH], cfg[MAX_PATH], cfg2[PATHMAX], target[PATHMAX], dir[PATHMAX];
  (void)h; (void)hp; (void)cmd; (void)show;

  (void)kMarker[0];
  DWORD n = GetModuleFileNameW(NULL, self, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) { fail(L"Cannot find my own path."); return 1; }

  wcscpy_s(cfg, MAX_PATH, self);
  wchar_t* slash = wcsrchr(cfg, L'\\');
  if (!slash) { fail(L"Bad path."); return 1; }
  slash[1] = 0;
  wcscat_s(cfg, MAX_PATH, L"aseprite-mods.txt");

  /* fallback location when the Steam folder is not writable */
  cfg2[0] = 0;
  wchar_t la[MAX_PATH];
  if (GetEnvironmentVariableW(L"LOCALAPPDATA", la, MAX_PATH)) {
    wcscpy_s(cfg2, PATHMAX, la);
    wcscat_s(cfg2, PATHMAX, L"\\AsepriteModsLauncher");
    CreateDirectoryW(cfg2, NULL);
    wcscat_s(cfg2, PATHMAX, L"\\aseprite-mods.txt");
  }

  const wchar_t* why = NULL;
  target[0] = 0;
  if (read_path(cfg, target) || (cfg2[0] && read_path(cfg2, target))) {
    if (!exists(target))
      why = L"The modded Aseprite was not found at the saved location.";
    else if (same_file(target, self))
      why = L"The saved location points at this launcher itself.";
  }
  else {
    why = L"The modded Aseprite has not been set up yet.";
  }

  while (why) {
    if (!pick(target, why)) return 1;
    if (same_file(target, self)) {
      why = L"That is the launcher itself.";
      continue;
    }
    if (!write_path(cfg, target) && !(cfg2[0] && write_path(cfg2, target)))
      fail(L"Could not remember the location; you will be asked again next time.");
    why = NULL;
  }

  wcscpy_s(dir, PATHMAX, target);
  wchar_t* ds = wcsrchr(dir, L'\\');
  if (ds) *ds = 0;

  const wchar_t* args = skip_argv0(GetCommandLineW());
  size_t len = wcslen(target) + wcslen(args) + 8;
  wchar_t* line = (wchar_t*)HeapAlloc(GetProcessHeap(), 0, len * sizeof(wchar_t));
  if (!line) return 1;
  wcscpy_s(line, len, L"\"");
  wcscat_s(line, len, target);
  wcscat_s(line, len, L"\" ");
  wcscat_s(line, len, args);

  /* tells the modded Aseprite it was started through Steam: do not hand over again */
  SetEnvironmentVariableW(L"ASEPRITE_MODS_STEAM", L"1");

  STARTUPINFOW si;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi;
  if (!CreateProcessW(target, line, NULL, NULL, FALSE, 0, NULL,
                      ds ? dir : NULL, &si, &pi)) {
    fail(L"Could not start the modded Aseprite.");
    return 1;
  }
  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 0;
  GetExitCodeProcess(pi.hProcess, &code);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return (int)code;
}
