# InstallShield cabinet reader

`istool` is a small C99 command-line tool used by the Free48 installer. It
handles the InstallShield `ISc(` container found in LabTool-48UXP Windows
installers:

* `map`, `count`, `has-md5`, `identify` — read the installer's outer media
  map (per-file size, offset and content MD5) for verification.
* `extract DIR` — unpack every deployed file into `DIR`, inflating the
  per-chunk raw-deflate streams and undoing the optional obfuscation, while
  checking each file's expanded size and MD5. Files duplicated in the
  cabinet keep the latest entry, like a real installation.

It never runs the input executable. The cabinet work follows the documented
on-disk layout reused by David Eriksson's MIT-licensed `libunshield`; this is
an independent implementation tailored to the pinned LabTool-48UXP 14.40
media (file descriptors of 0x57 bytes, UTF-16 name pool, self-describing
cabinet descriptor). The setup script pins the full installer by SHA-256 and
cross-checks extracted bytes against the media map.

```sh
make -C microshit
microshit/istool extract /path/to/LT48UXP_1440_WIN10.exe outdir
microshit/istool has-md5 /path/to/installer.exe EXPECTED_MD5
```

The compiled `istool` binary is not tracked; `zlib1g-dev` is the only build
dependency beyond a C compiler.
