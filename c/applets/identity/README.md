# ZAPPLET identity banner

`identity48_applet.asm` is the project-authored 8051 implementation of the
private `LTID`/`LTRS` BANNER protocol described in `ZAPPLET-SPECS.md`.
The 629-byte `identity48_applet.bin` is built from that source and embedded
in the native library at CMake configure time. Neither the original vendor
executable nor the original security-info applet is required by the default
build.

The entry saves IRAM `00..2F`, ACC, B, DPTR and PSW on the monitor stack,
selects register bank zero, and restores them on every response return path.
This includes the monitor's pin/voltage shadow bytes: leaving the request
at `20..28` used to corrupt later chip operations despite a valid banner.
The applet relies on the resident monitor's stack starting above `2F` with
room for the saved state and nested calls within the 128-byte internal RAM.

Run `make verify` here to assemble, compare the binary byte-for-byte, and
verify its SHA-256. This requires `as31` and Python 3; the normal project
build requires neither assembler nor the original executable.

With `-DORIGINAL_IDENTITY_APPLET=ON`, the library retains the previous
verified read-only U62 serial applet path. The local build script still
extracts that original applet from the owned executable for this mode.
