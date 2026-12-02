# Robot ⇄ computer protocol

USB serial (CDC), 115200 baud (the baud rate is ignored on the ESP32-C6's built-in USB), one message per line.
Values never contain spaces: `%` → `%25`, space → `%20`.

Only one program may hold the port: the app's background **bridge**. Everything else (Claude Code / Codex hooks,
`deskpet` commands) sends lines to the bridge on `127.0.0.1:47823` (TCP, one line per message) and the bridge
forwards them.

## Computer → robot

| Line | Meaning |
|---|---|
| `@hello` | robot answers `@deskpet id=<4 hex> fw=<version>` (used to find the robot) |
| `@cc s=<state> id=<session> tool=<name> kind=<q\|p\|w> src=<codex>` | AI agent state. `state`: `thinking`, `working`, `waiting`, `done`, `idle`. `kind` (with waiting): `q` question, `p` permission, `w` waiting for you to type. `src=codex` gives the light Codex face. Several sessions are merged by priority. |
| `@usage s5= r5= t5= s7= r7= t7= at= now=` | Claude plan usage: percent, reset time (unix), reset text, for the 5-hour (`5`) and weekly (`7`) windows; `at` when measured |
| `@sys cpu= ram= gpu= disk= up= dn= bat= chg= tc= idle= clk=` | computer stats every 2 s (`-1` = unknown); `idle` = seconds since the last keyboard/mouse input |

Plain text lines are commands (lower-case), e.g. `status`, `tap 3`, `pet`, `sleep`, `wake`, `vol 3`, `sing`,
`usage`, `demo`, `sys on|off`, `menu`, `game [hop|fly|stack|quick|fish|off]`, `focus [seconds]`, `settings`,
`breaknow`, `look <0-7>`, `ccreset`, `shot` / `shotr` (screenshots). Send `help` for the list.

## Robot → computer

Status and events as text, e.g. `cc_show=working`, `event=welcome_back`, `event=game_over score=12 best=40`,
`sys=on`, `volume=4/5`. The bridge logs lines that start with `cc_show=`, `usage `, `event=`, `sing=`, `sys=`.

## Firmware update

The app resets the ESP32-C6 into its ROM download mode over USB (RTS/DTR sequence for the USB-Serial/JTAG port)
and writes only the app image at `0x10000` with the ROM loader protocol (`app/flash.go`), then verifies it with
the ROM's MD5. The bootloader is never touched, so an interrupted update can always be retried.
