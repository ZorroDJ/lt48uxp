# Version history

Release packages contain only project-created software and documentation.
Vendor databases, Windows executables, USB firmware and vendor FPGA/app-let
payloads remain bring-your-own. Device counts include aliases/package variants;
audit qualification does not mean every device was physically tested.

## 0.1.0-test.20261205.1 — 2026-12-05

- Check both pin rows before EPROM Auto-ID applies signature voltage. Stop on
  missing contacts and list actual ZIF positions, with singular/plural wording.
- Distinguish an empty socket from a missing programmer; preserve timeout and
  cleanup error reporting.
- Honor the explicit session fixture override for generic Auto-ID contacts.
  Empty-socket, placement and resource checks remain enforced.
- Real UXP empty-socket regression passed with no signature-read attempt,
  successful cleanup and USB interface release. Offline native and GTK tests
  passed. No device admissions, programming changes or adapter changes.

## 0.1.0-test.20261203.1 — 2026-12-03

- Publish project-authored code and documentation under the MIT License,
  including its explicit AS IS warranty and liability disclaimers. Include the
  license in the repository, source archive, portable archive and Debian package.
  Vendor resources remain bring-your-own and are not licensed by this project.

- Match ST/SGS-Thomson M27C160 DIP-42 Auto-ID using the lower20/B1 bytes
  across documented upper-byte variants. Preserve full raw words and existing
  package/category constraints. No programming algorithm change; the historical
  10µs and later50µs programming specifications are not treated as identical.

- Accept the documented ST M27C800 DIP-42 mirrored Auto-ID signature
  `2020/B2B2` when matching its byte-valued catalogue identity. Preserve the raw
  words and restrict the exception to that exact device/pair; M27C160's reported
  `2020/B1B0` remains unresolved and is not accepted or rewritten.

- Replace the top toolbar's text-only buttons with project-authored coloured
  vector icons and visible captions, following the approved modernized classic
  design. Keep the existing command order, callbacks, keyboard shortcuts and
  device-dependent enabled states. Bottom controls remain text based.
- Draw icons in C with Cairo for display scaling and independence from installed
  icon themes. Preserve button accessibility names, explanatory tooltips and
  muted disabled icons. No vendor artwork or new runtime dependency is included.

## 0.1.0-test.20261202.1 — 2026-12-02

- Initialize/renew the FX2 watchdog for every Auto-ID exchange and cleanup,
  independently of previous operations or communication tests.
- Restore the shared contact gate to the separate legacy EPROM Read worker.
  Failed contacts stop arming; the intentional fixture override remains available.
- Audit EPROM identity detection: reject shifted insertion before signature
  voltage setup, reset between retry patterns and restore A0 low before sampling.
- Constrain hardware EPROM Auto-ID candidates to compatible carrier pin counts
  and the original memory category. Preserve rejected raw IDs in GUI feedback.
- Require verified bring-your-own idle FPGA loading before Auto-ID on the same
  owned handle; missing or altered resources stop execution.
- Add explicit 40-pin JEDEC/ROM pinout selection; automatic mode applies no
  signature voltage to an ambiguous 40-pin socket.
- Correct M27C160 word identification: VPP=VCC=5 V, independent A9 signature
  voltage, released rail/data pads and explicit address/control levels.
- Reject invalid manufacturer signatures00/FF/FFFF before automatic catalogue
  matching. Raw IDs remain unmodified; no physical M27C160 retest is claimed.

Offline native/GUI contact-gate tests and the identity acquisition suite passed:
120 resource/fault cases, four GUI workers and 2,752 structural FPGA pad checks,
plus owner/core/legacy regressions. See docs/EPROM_IDENTITY_RESOLUTION.md.
Live Intel 27128A/B Auto-ID, repeated Auto-ID after 15 seconds without Comm Test,
and the selected-profile contact check passed. The M27C160 and 40-pin changes
remain qualified offline; contributor retesting is requested.

## 0.1.0-test.20261130.1 — 2026-11-30

- Renew the serial Page engine's bridge watchdog between complete data blocks,
  allowing long reads on slower bridges without removing timeout protection.
- Initialize the bridge watchdog for LED commands, including after a previous
  communication test has expired.
- Finish the GUI LED test with green Good on success and red Error on failure;
  cancellation leaves the indicators off.
- Investigated the MX25L8005/MX25L8006E ID report: both parts have the same
  documented IDs. Existing mismatched-ID rejection and explicit Ignore were
  exercised; no identification bypass was added.

Custom firmware approval remains a proposed extension; the original-image
verification policy is unchanged. Offline tests passed; contributor hardware
retesting is requested.

## 0.1.0-test.20261124.1 — 2026-11-24

### Added

- Default-on socket contact checking before normal GUI device operations.
  Failed contacts stop dispatch and report ZIF pin numbers.
- Explicit session-only fixture override under Options → Socket contact check.
  Restart restores checking. Direct low-level/debug paths retain their own policy.
- Portable C, CLI and GUI communication echo and empty-socket digital tests.
  Live programmer qualification passed 260 echo comparisons and 672 pin comparisons
  across 14 patterns, with successful cleanup. LEDs remain visually confirmed.
- Verified private-cache extraction of the alternate contact dispatcher from
  the user's original runtime. Old caches needing this helper require reimport.
- Packaging check for missing/untracked production source inputs.

### Fixed

- Public Git source omission of `c/src/core.c` caused by the `core.*` ignore
  rule. It existed in the working tree but was missing from Git downloads.
- Repeated catalogue hashing for source identification: compute once per open
  installation and reuse its immutable identity.
- Prepared-read wording now says “READY and plan prepared; no USB opened yet”.

### Unchanged and deferred

- NewDeviceLib 1.0.710 and 15,768 supported union entries; no device additions.
- Extra AEC 14.40 executable/FX2 firmware variants are not admitted without bytes
  and audit evidence. Existing source-specific support still applies.
- Digital readback is at the FPGA pad; it does not certify continuity through
  the protection network/ZIF contact or beyond an adapter.
- RAM, fixture, DAC measurement and fault-protection self-tests are deferred.
- Ubuntu 26.04 amd64 target; other releases/architectures are not binary-qualified.

Source-profile caching and prepared-read wording follow review of
[ZorroDJ's fork](https://github.com/ZorroDJ/lt48uxp). Additional folder/last-device
persistence features are not included in this release.

## 0.1.0-test.20261123.1 — 2026-11-23

- Published Ubuntu 26.04 amd64 Debian/portable packages and production C/GTK
  source, with project-authored NewDeviceLib 1.0.710.
- Added editor workspace fixes, asynchronous progress polling, full-image
  editor navigation and persistent catalogue/support-filter caching.
- Included LED-only diagnostic, FX2 HEX parser/loading feedback improvements,
  and the audited AEC 14.40 additions.
- Known publication defect: Git omitted `core.c`; corrected in 20261124.1.

## 0.1.0-test.20261004.1 — 2026-10-04

- Earlier limited-test Ubuntu 24.04 x86-64 binary release.
- Public repository was initially documentation-oriented; it did not provide
  the later complete native source distribution.
