# Lumen XInput bridge

Gets gamepads streamed into Lumen (from Moonlight) into Windows games running
under Wine/Whisky on the same Mac, **without disabling SIP**.

Lumen publishes each controller's state over localhost UDP; this replacement
`xinput1_4.dll` / `xinput1_3.dll` / `xinput9_1_0.dll` subscribes to it from
inside the Wine bottle and serves it to the game through the normal XInput API.

```
                                      <-- LXS1 subscribe (every 1 s) --
Moonlight -> Lumen (listens 127.0.0.1:47600)                            xinput DLL (ephemeral port) -> game
                                      --- LXI1 state (to every subscriber) -->
```

Every process that loads the DLL (the game, `steam.exe`, launchers) is its
own subscriber, so they all see the same controllers at the same time.

## Build

Requires mingw-w64 (`brew install mingw-w64`).

```sh
cd tools/xinput-bridge
make          # out/x64/*.dll, and out/x86/*.dll if i686-w64-mingw32-gcc exists
make test     # also builds out/{x64,x86}/xitest.exe
```

The DLL is freestanding: it imports only `KERNEL32.dll` and `WS2_32.dll`
(no C runtime). All three names in `out/<arch>/` are identical copies.

## Install into a Whisky bottle

Whisky bottles live under
`~/Library/Containers/com.isaacmarovitz.Whisky/Bottles/<bottle-id>/`
(right-click the bottle in Whisky -> *Open C: Drive* to find it).

1. Copy the DLLs (64-bit prefix layout: `system32` = 64-bit, `syswow64` = 32-bit):

   ```sh
   B=~/Library/Containers/com.isaacmarovitz.Whisky/Bottles/<bottle-id>/drive_c/windows
   cp out/x64/xinput1_4.dll out/x64/xinput1_3.dll out/x64/xinput9_1_0.dll "$B/system32/"
   cp out/x86/xinput1_4.dll out/x86/xinput1_3.dll out/x86/xinput9_1_0.dll "$B/syswow64/"
   ```

   Alternative that leaves the prefix untouched: copy the matching-arch DLLs
   next to the game's executable (for UE5 games like Palworld that's
   `Pal/Binaries/Win64/`). The override in step 2 is still required.

2. Tell Wine to prefer the native (our) DLLs over its builtin ones. Either:

   - **Registry** (persistent; run via Whisky's *Command Prompt*, or `wine reg` with `WINEPREFIX` set to the bottle):

     ```bat
     reg add "HKCU\Software\Wine\DllOverrides" /v xinput1_3   /d native /f
     reg add "HKCU\Software\Wine\DllOverrides" /v xinput1_4   /d native /f
     reg add "HKCU\Software\Wine\DllOverrides" /v xinput9_1_0 /d native /f
     ```

   - **winecfg** (Whisky: *Bottle Configuration -> Open Wine Configuration*) ->
     *Libraries* tab -> add `xinput1_3`, `xinput1_4`, `xinput9_1_0`, each set
     to *Native (Windows)*.

   - **Environment variable** for a single launch:
     `WINEDLLOVERRIDES="xinput1_3,xinput1_4,xinput9_1_0=n"`

3. Optional: if you change the port in Lumen, set `LUMEN_XINPUT_PORT=<port>` in
   the game's environment too (default `47600`). This is the port Lumen listens on.

**Upgrading from the first (fixed-port) DLL:** replace the DLLs and quit every Wine
process in the bottle (including `steam.exe`) before restarting Lumen. The old DLL
bound 127.0.0.1:47600 itself, which stops Lumen from binding it; Lumen logs
`cannot bind UDP 127.0.0.1:47600` when that happens.

To uninstall, delete the override entries (or set them back to *Builtin*) and
remove the copied DLLs.

## Enable in Lumen

In the web UI: *Configuration -> Input -> Gamepad Backend -> XInput Bridge*
(the port field appears below it). Or in `~/.config/sunshine/sunshine.conf`:

```
gamepad_backend = xinput_bridge
# xinput_bridge_port = 47600
```

Lumen reads this when it starts, so restart Lumen after changing it.
`gamepad_backend` values:

| value | behaviour |
|-|-|
| `auto` (default) | virtual HID gamepad if available (SIP disabled), else keyboard/mouse emulation |
| `hid` | virtual HID gamepad; logs a warning and falls back to keyboard/mouse if unavailable |
| `keyboard_mouse` | always keyboard/mouse emulation (`gamepad_mapping`) |
| `xinput_bridge` | send state to this DLL over UDP; no keyboard/mouse emulation |

## Behaviour

- The receiver thread starts on the first XInput call (nothing runs in `DllMain`),
  binds an ephemeral UDP port on 127.0.0.1, and sends an LXS1 subscribe to
  `127.0.0.1:<LUMEN_XINPUT_PORT or 47600>` right away and then every 1 s. It
  accepts state packets only from 127.0.0.1.
- Lumen binds `127.0.0.1:<xinput_bridge_port>` and keeps up to 16 subscribers,
  keyed by source port. A subscriber drops off if it hasn't re-subscribed for 5 s.
  A new subscriber is sent the current state of every connected slot immediately.
- A slot counts as connected if its last packet said `connected=1` and arrived
  less than 3 s ago. Lumen re-sends every 500 ms as a heartbeat, so an idle
  controller stays connected and a crashed Lumen drops out after 3 s.
- `dwPacketNumber` changes only when the state changes.
- `XInputGetState` masks out Guide (0x0400); `XInputGetStateEx` (ordinal 100) includes it.
- `XInputGetCapabilities` reports a wired Xbox 360 gamepad.
- Any number of processes can load the DLL at once. Lumen is the only thing
  that binds the fixed port.
- Rumble (`XInputSetState`) is accepted but not forwarded yet. Only games that
  read controllers through XInput are covered (not DirectInput, RawInput or
  Windows.Gaming.Input).

## Protocol

Subscribe (DLL -> Lumen, 8 bytes; longer packets are accepted):

```c
struct lumen_xinput_sub {
  char    magic[4];     // "LXS1"
  uint8_t version;      // 1
  uint8_t reserved[3];
};
```

State (Lumen -> each subscriber), little-endian, packed, 28 bytes, one packet per slot:

```c
struct lumen_xinput_pkt {
  char     magic[4];        // "LXI1"
  uint8_t  index;           // 0-3 controller slot
  uint8_t  connected;       // 1 = present, 0 = unplugged
  uint16_t buttons;         // XInput wButtons (XINPUT_GAMEPAD_*), incl. 0x0400 = Guide
  uint8_t  lt, rt;          // triggers 0-255
  int16_t  lx, ly, rx, ry;  // XInput convention: +Y is up
  uint32_t seq;             // increments per packet per slot
  uint8_t  reserved[6];
};
```

Packets with the wrong magic, a size other than 28, or an index above 3 are ignored.
Lumen converts Moonlight's `buttonFlags` by keeping the low 16 bits, which
match XInput one for one (HOME = Guide). Paddles, the touchpad button and the misc/Share
button have no Xbox 360 equivalent, so they are dropped. Stick values pass through
unchanged because Moonlight already sends +Y up.

## Testing without a game

```sh
make test
export WINEPREFIX=/tmp/xinput-test-prefix WINEDLLOVERRIDES="xinput1_4=n"
# mini-Lumen: listens on 47600, waits for 2 subscribers, then runs the script
# (A, left stick, RT, Guide, disconnect, reconnect, then stops -> 3 s timeout)
python3 test/send.py --wait-subs 2 &
wine out/x64/xitest.exe 'Z:\path\to\tools\xinput-bridge\out\x64\xinput1_4.dll' 18 &
wine out/x86/xitest.exe 'Z:\path\to\tools\xinput-bridge\out\x86\xinput1_4.dll' 18
```
