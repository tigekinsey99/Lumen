/*
 * xitest: load an xinput DLL by path and print XInputGetState for slot 0.
 *   xitest.exe <path\to\xinput1_4.dll> [seconds=10] [slot=0]
 * Also prints the Guide-inclusive buttons from ordinal 100 (XInputGetStateEx).
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
  DWORD dwPacketNumber;
  WORD wButtons;
  BYTE bLeftTrigger, bRightTrigger;
  SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY;
} xstate;

typedef DWORD(WINAPI *getstate_fn)(DWORD, xstate *);
typedef DWORD(WINAPI *getcaps_fn)(DWORD, DWORD, void *);

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "usage: %s <xinput dll path> [seconds] [slot]\n", argv[0]);
    return 2;
  }
  int seconds = argc > 2 ? atoi(argv[2]) : 10;
  DWORD slot = argc > 3 ? (DWORD) atoi(argv[3]) : 0;

  HMODULE h = LoadLibraryA(argv[1]);
  if (!h) {
    fprintf(stderr, "LoadLibrary(%s) failed: %lu\n", argv[1], GetLastError());
    return 1;
  }
  getstate_fn get = (getstate_fn) GetProcAddress(h, "XInputGetState");
  getstate_fn getex = (getstate_fn) GetProcAddress(h, (LPCSTR) 100);
  getcaps_fn caps = (getcaps_fn) GetProcAddress(h, "XInputGetCapabilities");
  if (!get || !getex || !caps) {
    fprintf(stderr, "missing export (get=%p ex=%p caps=%p)\n", (void *) get, (void *) getex, (void *) caps);
    return 1;
  }
  char path[MAX_PATH];
  GetModuleFileNameA(h, path, sizeof(path));
  printf("loaded %s\n", path);

  int iterations = seconds * 5;
  int caps_printed = 0;
  for (int i = 0; i < iterations; i++) {
    xstate s = {0}, e = {0};
    DWORD r = get(slot, &s);
    DWORD re = getex(slot, &e);
    if (r == ERROR_SUCCESS) {
      if (!caps_printed) {
        BYTE c[20] = {0};
        DWORD rc = caps(slot, 1, c);
        printf("caps ret=%lu type=%u subtype=%u buttons=0x%04X\n", rc, c[0], c[1], c[4] | (c[5] << 8));
        caps_printed = 1;
      }
      printf("t=%4.1f ret=0 pkt=%lu buttons=0x%04X ex_buttons=0x%04X lt=%u rt=%u lx=%d ly=%d rx=%d ry=%d\n",
             i / 5.0, s.dwPacketNumber, s.wButtons, re == ERROR_SUCCESS ? e.wButtons : 0xFFFF,
             s.bLeftTrigger, s.bRightTrigger, s.sThumbLX, s.sThumbLY, s.sThumbRX, s.sThumbRY);
    } else {
      printf("t=%4.1f ret=%lu (%s)\n", i / 5.0, r, r == ERROR_DEVICE_NOT_CONNECTED ? "DEVICE_NOT_CONNECTED" : "?");
    }
    fflush(stdout);
    Sleep(200);
  }
  return 0;
}
