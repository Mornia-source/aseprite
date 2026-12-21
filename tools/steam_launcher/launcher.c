/* MODS: Steam launcher stub.
 *
 * Steam starts <steam>\steamapps\common\Aseprite\Aseprite.exe and counts play
 * time for as long as that process tree lives. Put this stub there in place of
 * the official exe: it starts our build (path read from aseprite-mods.txt next
 * to it) and waits for it to exit, so Steam keeps counting.
 * See docs/MODDING_NOTES.md section 41. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#include <string.h>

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

int WINAPI wWinMain(HINSTANCE h, HINSTANCE hp, LPWSTR cmd, int show)
{
  wchar_t self[MAX_PATH], cfg[MAX_PATH], target[MAX_PATH * 2], dir[MAX_PATH * 2];
  (void)h; (void)hp; (void)cmd; (void)show;

  DWORD n = GetModuleFileNameW(NULL, self, MAX_PATH);
  if (n == 0 || n >= MAX_PATH) { fail(L"Cannot find my own path."); return 1; }

  wcscpy_s(cfg, MAX_PATH, self);
  wchar_t* slash = wcsrchr(cfg, L'\\');
  if (!slash) { fail(L"Bad path."); return 1; }
  slash[1] = 0;
  wcscat_s(cfg, MAX_PATH, L"aseprite-mods.txt");

  HANDLE f = CreateFileW(cfg, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL, NULL);
  if (f == INVALID_HANDLE_VALUE) {
    fail(L"aseprite-mods.txt was not found next to this launcher.\n\n"
         L"Put the full path of the modded aseprite.exe on its first line.");
    return 1;
  }
  char buf[2048];
  DWORD got = 0;
  ReadFile(f, buf, sizeof(buf) - 1, &got, NULL);
  CloseHandle(f);
  buf[got] = 0;

  /* first line only; skip a UTF-8 BOM */
  char* s = buf;
  if ((unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF)
    s += 3;
  for (char* e = s; *e; ++e)
    if (*e == '\r' || *e == '\n') { *e = 0; break; }
  while (*s == ' ' || *s == '\t' || *s == '"') ++s;
  for (size_t i = strlen(s); i > 0 && (s[i-1] == ' ' || s[i-1] == '\t' || s[i-1] == '"'); --i)
    s[i-1] = 0;

  int wl = MultiByteToWideChar(CP_UTF8, 0, s, -1, target, MAX_PATH * 2);
  if (wl <= 1) { fail(L"aseprite-mods.txt is empty."); return 1; }

  if (GetFileAttributesW(target) == INVALID_FILE_ATTRIBUTES) {
    fail(L"The aseprite.exe named in aseprite-mods.txt does not exist.");
    return 1;
  }
  wchar_t full[MAX_PATH * 2];
  if (GetFullPathNameW(target, MAX_PATH * 2, full, NULL) &&
      _wcsicmp(full, self) == 0) {
    fail(L"aseprite-mods.txt points at this launcher itself.");
    return 1;
  }

  wcscpy_s(dir, MAX_PATH * 2, target);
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

  STARTUPINFOW si = { sizeof(si) };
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
