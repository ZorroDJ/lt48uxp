# Build and install Free48

Run from the repository root:

```sh
./install/labtool-setup.sh
```

This checks the Debian/Ubuntu build dependencies, offers to install missing
packages, builds Free48 and installs it under `~/.local/opt/labtool48-uxp`.
It also installs and checks the GNOME/Wayland launcher and SVG icon.

## Device resources (14.40)

Copy your Windows installer into `install/` as `LT48UXP_1440_WIN10.exe`.
You also need the files from an **already extracted 14.40 installation**,
including `dev48uxp.rez`, the other REZ files and `WLT48UXP.exe`:

```sh
./install/labtool-setup.sh all --stage "/path/to/extracted/LabTool-48UXP"
```

Use `--exe /path/to/installer.exe` if the installer is elsewhere.
The helper in `microshit/` is built automatically. It inspects the installer
media records to check the extracted files; **it does not unpack the installer**.
No vendor files are distributed with Free48.

The script checks all 46 REZ files, builds the runtime cache with the Free48
CLI, verifies the copied files and registers the database. Existing shared
data under `/opt/labtool48` is reused by default; otherwise data is stored in
`~/.local/share/labtool48`. The data and application prefixes can be overridden
with `LT48_DATA_PREFIX` and `LT48_PREFIX`.

## Useful commands

```sh
./install/labtool-setup.sh --help
./install/labtool-setup.sh status
./install/labtool-setup.sh build
./install/labtool-setup.sh verify-data --stage "/path/to/extracted/files"
./install/labtool-setup.sh --clean-all
```

`verify-data` makes no installation or configuration changes. `--clean-all`
removes the Free48 application prefix, user launcher and icon; vendor data and
preferences are kept. For unattended builds use `APT_CONFIRM=yes`; use
`APT_CHECK=no` when dependencies are managed separately.

The launcher is named `com.labtool48uxp.LabTool48.desktop`, matching the running
application ID. The theme icon is `labtool48-uxp.svg`. An existing old launcher
for the same executable remains hidden for shortcut compatibility.
