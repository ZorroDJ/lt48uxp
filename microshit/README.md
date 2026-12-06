# Installer media inspector

`istool` is a small C99 command-line tool used by the Free48 installer.
It scans InstallShield `ISc(` media records for file sizes, offsets and content
MD5s. It never runs the input executable and does not extract cabinet payloads.
The installer currently accepts the pinned LabTool-48UXP 14.40 distribution.

```sh
make -C microshit
microshit/istool map /path/to/installer.exe
microshit/istool has-md5 /path/to/installer.exe EXPECTED_MD5
```

`has-md5` succeeds when that digest appears in the inspected records. The setup
script separately pins the complete installer with SHA-256 and checks staged
files before copying them. The compiled `istool` binary is not tracked.
