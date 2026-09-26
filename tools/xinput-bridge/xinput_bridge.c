/*
 * Lumen XInput bridge DLL.
 *
 * Drop-in replacement for xinput1_4.dll / xinput1_3.dll / xinput9_1_0.dll for
 * Windows games running under Wine/Whisky on macOS. Controller state is
 * received from Lumen over localhost UDP (see README.md for the protocol).
 *
 * No socket or thread work is done in DllMain: the receiver thread is started
 * lazily on the first XInput call. Each loaded instance binds its own
 * ephemeral localhost port and subscribes to Lumen, so several processes in
 * one bottle (steam.exe, the game, ...) all receive the same state.
 */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>

#include <stdint.h>

/*
 * Built with -nostdlib (no C runtime import at all): the DLL only imports
 * kernel32 and ws2_32. Provide the few mem* routines the compiler may emit.
 */
void *memset(void *dst, int c, size_t n) {
  unsigned char *d = dst;
  while (n--) {
    *d++ = (unsigned char) c;
  }
  return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
  unsigned char *d = dst;
  const unsigned char *s = src;
  while (n--) {
    *d++ = *s++;
  }
  return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
  const unsigned char *x = a, *y = b;
  for (; n; n--, x++, y++) {
    if (*x != *y) {
      return *x - *y;
    }
  }
  return 0;
}

/* ---- XInput definitions (declared locally to avoid xinput.h dllimport clashes) ---- */

#define XUSER_MAX_COUNT 4
#define XUSER_INDEX_ANY 0x000000FF

#define XINPUT_DEVTYPE_GAMEPAD 0x01
#define XINPUT_DEVSUBTYPE_GAMEPAD 0x01

#define BATTERY_DEVTYPE_GAMEPAD 0x00
#define BATTERY_TYPE_DISCONNECTED 0x00
#define BATTERY_TYPE_WIRED 0x01
#define BATTERY_LEVEL_EMPTY 0x00
#define BATTERY_LEVEL_FULL 0x03

#define XINPUT_GAMEPAD_GUIDE 0x0400
#ifndef ERROR_DEVICE_NOT_CONNECTED
  #define ERROR_DEVICE_NOT_CONNECTED 1167L
#endif
#ifndef ERROR_EMPTY
  #define ERROR_EMPTY 4306L
#endif

typedef struct {
  WORD wButtons;
  BYTE bLeftTrigger;
  BYTE bRightTrigger;
  SHORT sThumbLX;
  SHORT sThumbLY;
  SHORT sThumbRX;
  SHORT sThumbRY;
} LXI_GAMEPAD;

typedef struct {
  DWORD dwPacketNumber;
  LXI_GAMEPAD Gamepad;
} LXI_STATE;

typedef struct {
  WORD wLeftMotorSpeed;
  WORD wRightMotorSpeed;
} LXI_VIBRATION;

typedef struct {
  BYTE Type;
  BYTE SubType;
  WORD Flags;
  LXI_GAMEPAD Gamepad;
  LXI_VIBRATION Vibration;
} LXI_CAPABILITIES;

typedef struct {
  BYTE BatteryType;
  BYTE BatteryLevel;
} LXI_BATTERY_INFORMATION;

typedef struct {
  WORD VirtualKey;
  WCHAR Unicode;
  WORD Flags;
  BYTE UserIndex;
  BYTE HidCode;
} LXI_KEYSTROKE;

/* ---- wire protocol ---- */

#define LXI_PACKET_SIZE 28
#define LXI_DEFAULT_PORT 47600
#define LXI_TIMEOUT_MS 3000

#define LXS_PACKET_SIZE 8     /* subscribe: "LXS1" | version u8 | reserved[3] */
#define LXS_VERSION 1
#define LXS_INTERVAL_MS 1000  /* re-subscribe period; Lumen expires after 5 s */

#define LXI_SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)

typedef struct {
  BOOL connected;
  ULONGLONG last_rx;  /* GetTickCount64 of last packet */
  LXI_GAMEPAD pad;
  DWORD packet_number;
} slot_t;

static slot_t g_slots[XUSER_MAX_COUNT];
static SRWLOCK g_lock = SRWLOCK_INIT;
static volatile LONG g_started = 0;
static volatile LONG g_enabled = 1;
static HANDLE g_first_rx;              /* signalled when the first state packet arrives */
static volatile LONG g_conn_changed;   /* set when any slot's connected flag flips */

#define LXI_FIRST_WAIT_MS 500
#define LXI_WM_DEVICECHANGE 0x0219
#define LXI_DBT_DEVNODES_CHANGED 0x0007

static uint16_t rd16(const unsigned char *p) {
  return (uint16_t) (p[0] | (p[1] << 8));
}

static void handle_packet(const unsigned char *b, int len) {
  if (len != LXI_PACKET_SIZE || memcmp(b, "LXI1", 4) != 0) {
    return;
  }
  unsigned idx = b[4];
  if (idx >= XUSER_MAX_COUNT) {
    return;
  }

  LXI_GAMEPAD pad;
  pad.wButtons = rd16(b + 6);
  pad.bLeftTrigger = b[8];
  pad.bRightTrigger = b[9];
  pad.sThumbLX = (SHORT) rd16(b + 10);
  pad.sThumbLY = (SHORT) rd16(b + 12);
  pad.sThumbRX = (SHORT) rd16(b + 14);
  pad.sThumbRY = (SHORT) rd16(b + 16);
  BOOL connected = b[5] == 1;
  if (!connected) {
    memset(&pad, 0, sizeof(pad));
  }

  AcquireSRWLockExclusive(&g_lock);
  slot_t *s = &g_slots[idx];
  if (s->connected != connected) {
    InterlockedExchange(&g_conn_changed, 1);
  }
  if (s->connected != connected || memcmp(&s->pad, &pad, sizeof(pad)) != 0) {
    s->packet_number++;
  }
  s->connected = connected;
  s->pad = pad;
  s->last_rx = GetTickCount64();
  ReleaseSRWLockExclusive(&g_lock);
  if (g_first_rx) {
    SetEvent(g_first_rx);
  }
}

/*
 * Engines such as Unreal only re-enumerate XInput controllers at startup or on
 * WM_DEVICECHANGE, which Wine never sends for this virtual pad. Post one to
 * this process's top-level windows whenever a controller connects/disconnects.
 * user32 is resolved dynamically so the DLL keeps importing only kernel32/ws2_32.
 */
typedef BOOL(WINAPI *enum_windows_fn)(WNDENUMPROC, LPARAM);
typedef DWORD(WINAPI *get_window_pid_fn)(HWND, LPDWORD);
typedef BOOL(WINAPI *post_message_fn)(HWND, UINT, WPARAM, LPARAM);
static get_window_pid_fn p_get_window_pid;
static post_message_fn p_post_message;

static BOOL CALLBACK notify_window(HWND hwnd, LPARAM lparam) {
  DWORD pid = 0;
  p_get_window_pid(hwnd, &pid);
  if (pid == (DWORD) lparam) {
    p_post_message(hwnd, LXI_WM_DEVICECHANGE, LXI_DBT_DEVNODES_CHANGED, 0);
  }
  return TRUE;
}

static void notify_device_change(void) {
  HMODULE user32 = GetModuleHandleA("user32.dll");
  if (!user32) {
    return; /* no windows in this process */
  }
  enum_windows_fn p_enum_windows = (enum_windows_fn) (void *) GetProcAddress(user32, "EnumWindows");
  p_get_window_pid = (get_window_pid_fn) (void *) GetProcAddress(user32, "GetWindowThreadProcessId");
  p_post_message = (post_message_fn) (void *) GetProcAddress(user32, "PostMessageW");
  if (p_enum_windows && p_get_window_pid && p_post_message) {
    p_enum_windows(notify_window, (LPARAM) GetCurrentProcessId());
  }
}

static unsigned short get_port(void) {
  char buf[16];
  DWORD n = GetEnvironmentVariableA("LUMEN_XINPUT_PORT", buf, sizeof(buf));
  if (n > 0 && n < sizeof(buf)) {
    long v = 0;
    DWORD i;
    for (i = 0; i < n && buf[i] >= '0' && buf[i] <= '9' && v < 65536; i++) {
      v = v * 10 + (buf[i] - '0');
    }
    if (i == n && v > 0 && v < 65536) {
      return (unsigned short) v;
    }
  }
  return LXI_DEFAULT_PORT;
}

static void send_subscribe(SOCKET sock, const struct sockaddr_in *lumen) {
  unsigned char pkt[LXS_PACKET_SIZE];
  memset(pkt, 0, sizeof(pkt));
  memcpy(pkt, "LXS1", 4);
  pkt[4] = LXS_VERSION;
  sendto(sock, (const char *) pkt, sizeof(pkt), 0, (const struct sockaddr *) lumen, sizeof(*lumen));
}

/*
 * Subscriber model: bind an ephemeral 127.0.0.1 port (so any number of
 * processes, e.g. steam.exe and the game, coexist), subscribe to Lumen every
 * second and receive LXI1 state packets on the same socket.
 */
static DWORD WINAPI receiver_thread(LPVOID arg) {
  (void) arg;
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    return 1;
  }

  struct sockaddr_in lumen;
  memset(&lumen, 0, sizeof(lumen));
  lumen.sin_family = AF_INET;
  lumen.sin_port = htons(get_port());
  lumen.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

  for (;;) {
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
      Sleep(1000);
      continue;
    }
    struct sockaddr_in local;
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_port = 0; /* ephemeral */
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(sock, (struct sockaddr *) &local, sizeof(local)) != 0) {
      closesocket(sock);
      Sleep(1000);
      continue;
    }
    /* Don't let ICMP port-unreachable (Lumen not running) surface as WSAECONNRESET */
    {
      DWORD bytes = 0;
      BOOL off = FALSE;
      WSAIoctl(sock, LXI_SIO_UDP_CONNRESET, &off, sizeof(off), NULL, 0, &bytes, NULL, NULL);
    }

    ULONGLONG next_sub = 0;
    int fatal = 0;
    while (!fatal) {
      ULONGLONG now = GetTickCount64();
      if (now >= next_sub) {
        send_subscribe(sock, &lumen);
        next_sub = now + LXS_INTERVAL_MS;
      }

      fd_set rfds;
      FD_ZERO(&rfds);
      FD_SET(sock, &rfds);
      ULONGLONG wait_ms = next_sub > now ? next_sub - now : 0;
      struct timeval tv;
      tv.tv_sec = (long) (wait_ms / 1000);
      tv.tv_usec = (long) ((wait_ms % 1000) * 1000);
      int r = select(0, &rfds, NULL, NULL, &tv);
      if (r == SOCKET_ERROR) {
        fatal = 1;
        break;
      }
      if (r == 0) {
        continue;
      }

      unsigned char buf[64];
      struct sockaddr_in from;
      int fromlen = sizeof(from);
      int n = recvfrom(sock, (char *) buf, sizeof(buf), 0, (struct sockaddr *) &from, &fromlen);
      if (n == SOCKET_ERROR) {
        int err = WSAGetLastError();
        if (err == WSAEMSGSIZE || err == WSAECONNRESET || err == WSAEINTR || err == WSAEWOULDBLOCK) {
          continue; /* oversized packet / ICMP noise: ignore */
        }
        fatal = 1;
        break;
      }
      if (from.sin_family != AF_INET || from.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) {
        continue; /* only accept state from localhost */
      }
      handle_packet(buf, n);
      if (InterlockedExchange(&g_conn_changed, 0)) {
        notify_device_change();
      }
    }
    closesocket(sock);
    Sleep(500);
  }
}

static void ensure_started(void) {
  if (g_started || InterlockedCompareExchange(&g_started, 1, 0) != 0) {
    return;
  }
  /* Pin the module so FreeLibrary can never unload code the thread is running. */
  HMODULE pinned;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                     (LPCWSTR) (void *) &ensure_started, &pinned);
  g_first_rx = CreateEventW(NULL, TRUE, FALSE, NULL);
  HANDLE h = CreateThread(NULL, 0, receiver_thread, NULL, 0, NULL);
  if (h) {
    CloseHandle(h);
    /*
     * Games often enumerate controllers once, on their first XInput call.
     * Lumen answers a new subscription with the current state immediately,
     * so wait briefly for it instead of reporting "not connected".
     */
    if (g_first_rx) {
      WaitForSingleObject(g_first_rx, LXI_FIRST_WAIT_MS);
    }
  }
}

/* Snapshot a slot. Returns TRUE if connected (and fresh). */
static BOOL get_slot(DWORD idx, LXI_GAMEPAD *pad, DWORD *packet) {
  ensure_started();
  if (idx >= XUSER_MAX_COUNT) {
    return FALSE;
  }
  AcquireSRWLockShared(&g_lock);
  slot_t s = g_slots[idx];
  ReleaseSRWLockShared(&g_lock);

  if (!s.connected || GetTickCount64() - s.last_rx >= LXI_TIMEOUT_MS) {
    return FALSE;
  }
  if (pad) {
    *pad = s.pad;
  }
  if (packet) {
    *packet = s.packet_number;
  }
  return TRUE;
}

static DWORD get_state(DWORD idx, LXI_STATE *state, BOOL with_guide) {
  if (!state) {
    return ERROR_BAD_ARGUMENTS;
  }
  LXI_GAMEPAD pad;
  DWORD packet;
  if (!get_slot(idx, &pad, &packet)) {
    return ERROR_DEVICE_NOT_CONNECTED;
  }
  if (!g_enabled) {
    memset(&pad, 0, sizeof(pad)); /* XInputEnable(FALSE): neutral state */
  }
  if (!with_guide) {
    pad.wButtons &= (WORD) ~XINPUT_GAMEPAD_GUIDE;
  }
  state->dwPacketNumber = packet;
  state->Gamepad = pad;
  return ERROR_SUCCESS;
}

/* ---- exports ---- */

DWORD WINAPI XInputGetState(DWORD dwUserIndex, LXI_STATE *pState) {
  return get_state(dwUserIndex, pState, FALSE);
}

DWORD WINAPI XInputGetStateEx(DWORD dwUserIndex, LXI_STATE *pState) {
  return get_state(dwUserIndex, pState, TRUE);
}

DWORD WINAPI XInputSetState(DWORD dwUserIndex, LXI_VIBRATION *pVibration) {
  (void) pVibration; /* rumble is not forwarded (yet) */
  return get_slot(dwUserIndex, NULL, NULL) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI XInputGetCapabilities(DWORD dwUserIndex, DWORD dwFlags, LXI_CAPABILITIES *pCaps) {
  (void) dwFlags;
  if (!pCaps) {
    return ERROR_BAD_ARGUMENTS;
  }
  if (!get_slot(dwUserIndex, NULL, NULL)) {
    return ERROR_DEVICE_NOT_CONNECTED;
  }
  memset(pCaps, 0, sizeof(*pCaps));
  pCaps->Type = XINPUT_DEVTYPE_GAMEPAD;
  pCaps->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
  pCaps->Flags = 0;
  pCaps->Gamepad.wButtons = 0xF3FF; /* all standard buttons (Guide is not reported here) */
  pCaps->Gamepad.bLeftTrigger = 0xFF;
  pCaps->Gamepad.bRightTrigger = 0xFF;
  pCaps->Gamepad.sThumbLX = (SHORT) 0xFFC0;
  pCaps->Gamepad.sThumbLY = (SHORT) 0xFFC0;
  pCaps->Gamepad.sThumbRX = (SHORT) 0xFFC0;
  pCaps->Gamepad.sThumbRY = (SHORT) 0xFFC0;
  pCaps->Vibration.wLeftMotorSpeed = 0xFFFF;
  pCaps->Vibration.wRightMotorSpeed = 0xFFFF;
  return ERROR_SUCCESS;
}

void WINAPI XInputEnable(BOOL enable) {
  ensure_started();
  InterlockedExchange(&g_enabled, enable ? 1 : 0);
}

DWORD WINAPI XInputGetBatteryInformation(DWORD dwUserIndex, BYTE devType, LXI_BATTERY_INFORMATION *pInfo) {
  if (!pInfo) {
    return ERROR_BAD_ARGUMENTS;
  }
  if (!get_slot(dwUserIndex, NULL, NULL)) {
    return ERROR_DEVICE_NOT_CONNECTED;
  }
  if (devType == BATTERY_DEVTYPE_GAMEPAD) {
    pInfo->BatteryType = BATTERY_TYPE_WIRED;
    pInfo->BatteryLevel = BATTERY_LEVEL_FULL;
  } else {
    pInfo->BatteryType = BATTERY_TYPE_DISCONNECTED; /* no headset */
    pInfo->BatteryLevel = BATTERY_LEVEL_EMPTY;
  }
  return ERROR_SUCCESS;
}

DWORD WINAPI XInputGetKeystroke(DWORD dwUserIndex, DWORD dwReserved, LXI_KEYSTROKE *pKeystroke) {
  (void) dwReserved;
  if (pKeystroke) {
    memset(pKeystroke, 0, sizeof(*pKeystroke));
  }
  if (dwUserIndex == XUSER_INDEX_ANY) {
    ensure_started();
    return ERROR_EMPTY;
  }
  return get_slot(dwUserIndex, NULL, NULL) ? ERROR_EMPTY : ERROR_DEVICE_NOT_CONNECTED;
}

DWORD WINAPI XInputGetDSoundAudioDeviceGuids(DWORD dwUserIndex, GUID *pRender, GUID *pCapture) {
  if (!get_slot(dwUserIndex, NULL, NULL)) {
    return ERROR_DEVICE_NOT_CONNECTED;
  }
  if (pRender) {
    memset(pRender, 0, sizeof(*pRender));
  }
  if (pCapture) {
    memset(pCapture, 0, sizeof(*pCapture));
  }
  return ERROR_SUCCESS;
}

DWORD WINAPI XInputGetAudioDeviceIds(DWORD dwUserIndex, LPWSTR pRenderId, UINT *pRenderCount, LPWSTR pCaptureId, UINT *pCaptureCount) {
  if (!get_slot(dwUserIndex, NULL, NULL)) {
    return ERROR_DEVICE_NOT_CONNECTED;
  }
  if (pRenderId && pRenderCount && *pRenderCount) {
    pRenderId[0] = 0;
  }
  if (pCaptureId && pCaptureCount && *pCaptureCount) {
    pCaptureId[0] = 0;
  }
  if (pRenderCount) {
    *pRenderCount = 0;
  }
  if (pCaptureCount) {
    *pCaptureCount = 0;
  }
  return ERROR_SUCCESS;
}

/* Ordinal 101 */
DWORD WINAPI XInputWaitForGuideButton(DWORD dwUserIndex, DWORD dwFlag, LPVOID pVoid) {
  (void) dwFlag;
  (void) pVoid;
  return get_slot(dwUserIndex, NULL, NULL) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

/* Ordinal 102 */
DWORD WINAPI XInputCancelGuideButtonWait(DWORD dwUserIndex) {
  return get_slot(dwUserIndex, NULL, NULL) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

/* Ordinal 103 */
DWORD WINAPI XInputPowerOffController(DWORD dwUserIndex) {
  return get_slot(dwUserIndex, NULL, NULL) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID reserved) {
  (void) reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(hinst);
  }
  return TRUE;
}
