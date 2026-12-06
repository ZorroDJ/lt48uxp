<p align="center">
  <img src="custom/Free48.png" alt="Free48" width="240">
</p>

# Super fast how to

* Clone it:
```bash
git clone https://github.com/ZorroDJ/lt48uxp.git
cd lt48uxp
```
* Copy the Windows installer to the install directory (just an example)
```bash
cp /mnt/Windows/.../LT48UXP_1440_WIN10.exe install/
```
* Run install
```bash
./install/labtool-setup.sh
```
* Finally search on your desktop for the **Free48** icon and run it!

The script checks build dependencies and installs Free48 for your user. Run
`./install/labtool-setup.sh --help` for options, or `status` to check the desktop
launcher and device resources.

For device resources, you also need an **extracted 14.40 vendor installation**.
The helper verifies its files against the installer; it does not yet unpack the
installer itself. If the extracted directory is not detected, supply it with:

```bash
./install/labtool-setup.sh all --stage "/path/to/extracted/LabTool-48UXP"
```

See [installation details](install/README.md) for paths and cleanup options.

# Free48 0.8.13

Free48 is a Linux programmer application for **LabTool-48 and LabTool-48UXP**,
maintained by **ZorroDJ, Northern Italy**. It started as a collection of patches
to [LT48UXP](https://github.com/ashurbanipal-labs/lt48uxp), the native C/GTK
project written by **Ashurbanipal Labs**, and now adds classic and bidirectional
parallel-port support alongside USB.

**[Download published packages from Releases](https://github.com/ZorroDJ/lt48uxp/releases)**
· [Build from source](#build-from-source)
· [Upstream LT48UXP](https://github.com/ashurbanipal-labs/lt48uxp)

Version **0.8.13** reworks EPROM Auto-ID and contact diagnostics using the
original LabTool 14.40 behaviour and REZ pin definitions. It preserves shared-ID
catalogue aliases and distinguishes missing contacts, empty adapters and shifted
insertion. The previous signature policy is excluded from the default build.
AMD-compatible P5/TSOP48/x16 flash also has a separate software-ID path at 3.3 V;
select a compatible device/adapter profile before using it.

Additional news:

Free48 supports USB, classic nibble and UXP byte parallel connections.
**USB and parallel share device engines; available operations depend on the
selected device definition and the programmer hardware, including LV support.**
Now **Pin Check** is done immediately before **Read**: you can bypass it by depressing the button:

![Free48 0.8.7 — Pixel toolbar and parallel LabTool-48](docs/images/free48-0.8.7.png)

Version 0.8.6 imports lt48uxp's serial/page watchdog renewal and LED
status/watchdog fixes, with matching GUI status text.

Version 0.8.5 keeps repeated form hints out of the operation log, makes the
large Selected device text selectable and copyable, and confirms programmer
selection on double-click or Enter.

Version 0.8.4 fixes parallel EPROM Auto-ID routing and reports SPI/page transfer
progress in bytes. These paths have offline regression coverage; further
parallel Auto-ID and SPI/page progress hardware coverage is welcome.

This is an **open hardware-testing beta**. In particular, owners of classic
LabTool-48 2.x programmers are invited to try devices supported by Free48's
current source engines but missing from the old Windows software. There is no
two-EPROM test whitelist: read, program and electrical erase use the selected
device's available source-defined operations on either parallel transport.

## What Free48 adds

- **USB LabTool-48UXP**, **parallel-only LabTool-48 firmware 2.20** through
  the classic nibble protocol, and **LabTool-48UXP firmware 4.10** through
  bidirectional byte/SPP parallel transfers.
- Parallel discovery tries **bidirectional first, then nibble**, reads the
  actual programmer identity and selects the detected transport.
- Source-bound parallel operations use explicit per-opcode transfer cycles,
  without a session-wide first-byte skip. Checked Verify transfers propagate
  real comparison failures rather than substituting a successful ACK.
- Source-bound parallel READ uses the shared device-plan engine. Results are
  retained in the device buffer; use **Save** to keep an image. An existing
  output file does not block the parallel READ or get silently overwritten.
- Keyboard-friendly device selection: focus starts in the device-name field;
  double-clicking a result confirms it and closes the selector.
- Enter confirms the default OK/Apply button in the buffer dialogs; Escape
  closes them, Statistics Configuration and Select Contact Check. The GNOME
  launcher now associates running windows with the Free48 SVG icon.
- Auto-ID uses the selected USB or parallel transport and resumes after a
  successful connection. SPI/page data progress is measured in bytes rather
  than displaying an unknown `0/0` transaction count throughout the transfer.
- A project-authored USB identity applet that preserves the monitor's internal
  RAM and registers, avoiding corruption of subsequent device operations.
- Free48 branding and About dialog, plus the earlier file-dialog, last-device,
  catalogue caching and AEC 14.40 source-profile improvements.

Parallel hardware checks include complete 27128/27512 READ comparisons against
independent known-good images. This does **not** mean every catalogue entry or
operation has been physically qualified. The parallel GUI exposes operations
admitted by the selected source and device, including **Program** and **Erase**
where those operations exist. Parallel READ and classic 2.20/27512 Verify have been checked on hardware;
parallel programming/erasure still requires hardware qualification. Operation
availability remains specific to the selected device and resource version.
UV EPROMs such as 27128/27512 cannot be electrically erased by software.
See [supported devices](docs/SUPPORTED_DEVICES.md) for the inherited engine
coverage and per-entry qualification attributes.

## Install the `.deb`

Download `free48_0.8.7_amd64.deb` from the
[Free48 release page](https://github.com/ZorroDJ/lt48uxp/releases), then run:

```bash
sudo apt install ./free48_0.8.7_amd64.deb
```

Launch **Free48** from the application menu, or run `labtool48-gtk`.
The CLI keeps its existing name, `labtool48`, for compatibility with scripts.

The candidate binaries are built on **Ubuntu 26.10 amd64**. Their runtime
dependencies are derived from the actual ELF binaries and declared in the
package. They are not advertised as compatible with older Ubuntu versions or
other architectures; build from source there with GTK **4.10 or newer**.

The `free48` package replaces `lt48uxp`, since both install the same executable
and library paths. It installs USB udev rules; reconnect the programmer after
installation and run the application as your normal desktop user.

To uninstall:

```bash
sudo apt remove free48
```

### Parallel-port access

Free48 uses Linux `ppdev` (`/dev/parportN`). If your distribution assigns the
device to group `lp`, give your desktop user access with:

```bash
sudo usermod -aG lp "$USER"
```

Log out and back in for group membership to take effect. Free48 reports missing
permissions in its machine selector. Connect the programmer to a real supported
parallel port; ordinary USB-to-printer adapters are not equivalent.

### Portable archive

An extract-and-run archive is also generated, named
`free48-0.8.7-ubuntu26.10-amd64.tar.gz` for the Ubuntu 26.10 build:

```bash
tar -xzf free48-0.8.7-ubuntu26.10-amd64.tar.gz
cd free48
./start-free48
./free48-cli version --json
```

Install the runtime dependencies listed in `BUILD-INFO.json`, and keep `bin`,
`lib` and `share` together. For USB access without the `.deb`:

```bash
sudo install -m 0644 lib/udev/rules.d/70-labtool48.rules /etc/udev/rules.d/70-labtool48.rules
sudo udevadm control --reload-rules
```

Reconnect USB afterwards. Compare downloads with the release's `SHA256SUMS`.

## Supply your own device resources

**Original vendor databases, Windows executables, USB firmware, vendor FPGA
bitstreams and private caches are not included.**

Use **Manage Device Databases** to import a complete matching extracted vendor
installation, or select an existing verified private cache. `.rez` files are read
directly; no JSON conversion or Windows VM is needed. Keep files from each
resource version together. The application does not unpack Windows installers.

```bash
labtool48 cache import /path/to/definitions /path/to/new-private-cache \
  --runtime-source /path/to/original-installation
labtool48 cache verify /path/to/new-private-cache
```

USB-bridge firmware must also be supplied and validated separately through
**Import FX2 HEX…**. Importing a database does not load that firmware.
Optional startup overrides:

```bash
LABTOOL48_INSTALLATION=/path/to/private-cache labtool48-gtk
LABTOOL48_FX2_FIRMWARE=/path/to/verified-fx2.hex labtool48-gtk
```

See [importing devices](docs/IMPORTING-DEVICES.md) for source-profile details.
The **Supported** filter describes admitted native operations, not a guarantee
that every physical chip has been tested.

## Build from source

```bash
sudo apt install build-essential cmake pkg-config libgtk-4-dev libusb-1.0-0-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr/local -DCMAKE_INSTALL_LIBDIR=lib
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
sudo cmake --install build --component Unspecified
sudo ldconfig
labtool48-gtk
```

For a user-local install, choose a prefix such as
`-DCMAKE_INSTALL_PREFIX="$HOME/.local/opt/free48"`, omit `sudo`, and launch
`"$HOME/.local/opt/free48/bin/labtool48-gtk"`.

The normal build uses native C, GTK 4 and libusb. No Windows VM, Ghidra or 8051
assembler is required. The authored identity applet includes its assembly,
binary and optional `as31` rebuild instructions in
[`c/applets/identity`](c/applets/identity/README.md).

To generate packages without installing them on the build host:

```bash
sudo apt install python3 dpkg-dev
python3 packaging/build-packages.py
```

The script uses a separate `build-package/` directory and writes the `.deb`,
portable archive, `SHA256SUMS` and `PACKAGE-CHECKS.json` to `dist/`. It builds,
runs the offline tests, validates the installed library and checks the contents
of the finished `.deb`. Packaging performs no programmer operations.

## Diagnostics and documentation

**Diagnostics → Self Test** provides echo, LED and empty-socket digital tests.
Remove every chip and adapter before running the empty-socket test. Full
parallel pin-test regression remains pending; successful digital readback does
not measure analogue voltages or prove socket/fixture continuity.

Dedicated EPROM Read checks socket contacts on the same connection before
reading, unless Pin Check is explicitly bypassed. A completed READ or an all-FF
image alone does not prove that a chip is present or that its data is correct.

**Help → Help Topics (F1)** follows the active GTK light/dark theme and opens
without automatically selecting and highlighting the whole help text.

### Help test the beta

Please [report bugs](https://github.com/ZorroDJ/lt48uxp/issues) with the Free48
version, programmer model/firmware, USB or parallel transport, selected device,
adapter, database/source version, requested operation and exact error/cleanup
result. Mention whether readback agrees with an independent known-good image.
Include a sanitized execution report when available; private ROM dumps and
vendor files are not required for a public issue.

- [Hardware self-test](docs/HARDWARE_SELF_TEST.md)
- [Socket contact checking](docs/SOCKET_CONTACT_CHECK.md)
- [Testing and reporting](docs/TESTING.md)

## Credits

<p align="center">
  <img src="custom/Laboratorio di Ashurbanipal.png" alt="Ashurbanipal Labs" width="160">
</p>

Free48 is based on **LT48UXP by Ashurbanipal Labs**. The original native engine,
device-library work and reverse engineering remain the foundation of this fork.
For the upstream project and its detailed documentation, visit
[Ashurbanipal Labs](https://github.com/ashurbanipal-labs/lt48uxp).

For the wider reverse-engineering effort, see the
[EEVblog discussion](https://www.eevblog.com/forum/reviews/chipmaster-6000-aka-labtool-48-dataman-48-48lv-48xp-teardown-a-request/?all).
Original project notices and attributions are retained; no license for vendor
materials is conveyed by Free48.
