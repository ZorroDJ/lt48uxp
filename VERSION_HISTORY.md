# Version history

Release packages contain only project-created software and documentation.
Vendor databases, Windows executables, USB firmware and vendor FPGA/app-let
payloads remain bring-your-own. Device counts include aliases/package variants;
audit qualification does not mean every device was physically tested.

## Free48 0.8.7 — 2026-12-02 (open beta)

- Sync lt48uxp 20261202.1 Auto-ID changes: verified idle FPGA on the owned
  connection, watchdog renewal, shifted-insertion rejection and reset/A0 setup
  between attempts. Preserve Free48 USB/nibble/byte routing and reconnect logic.
- Add explicit 40-pin JEDEC/ROM selection and the corrected 42-pin word profile.
  Reject invalid manufacturer IDs and incompatible catalogue pin counts while
  retaining the measured raw IDs in feedback.
- Restore selected-profile contact checks in dedicated USB EPROM Read and add
  them to Free48's dedicated parallel Read, retaining the same ppdev claim.
  Failed or unavailable checks stop Read; the existing fixture bypass is
  captured with the request and reported explicitly.
- Reported upstream hardware results do not qualify every Free48 device or
  parallel path; broader hardware testing remains ongoing.
- Keep source-supported parallel actions available before connection and connect
  when requested, without requiring Auto-ID to unlock manual-device Read.
- Replace the text toolbar with square Pixel icon buttons and embedded light/
  dark variants following the GTK theme. Put the bistable Pin Check immediately
  before Read; pressed means checks enabled. Save its state in preferences and
  restore it at startup, synced with Options and locked during operations.
- Clarify that a socket-probe span alone is not chip identity.

## Free48 0.8.6 — 2026-11-30 (open beta)

- Imported from lt48uxp commit ae8fbd2: renew the FX2 watchdog between complete
  serial/page blocks and initialize it before LED commands.
- Update final LED status and GUI messages: Good on success, Error attempted
  on failure, off requested on cancellation. Include upstream's offline LED
  watchdog regression test.

## Free48 0.8.5 — 2026-11-30 (open beta)

- Keep repeated device-selection and settings-change hints out of the
  operation log, including startup guidance. Operation results, progress,
  warnings and errors remain logged; input changes still invalidate stale
  operation preparations.
- Make the large Selected device text selectable and copyable.
- Confirm programmer selection and close Select LabTool48 on double-click
  or Enter, without starting connection twice.

## Free48 0.8.4 — 2026-11-30 (open beta)

- Route EPROM Auto-ID through the selected USB, classic nibble or UXP byte
  programmer; resume pending Auto-ID after successful parallel discovery.
- Implement the bridge's `09` pin-vector sampling used by the Auto-ID
  signature reader, taking each actual sampled bit rather than cache data.
- Report failed connection attempts without leaving Auto-ID waiting in an
  empty "connecting" state, and avoid starting it during another operation.
- Publish SPI/page transfer progress after completed data blocks in bytes;
  suppress per-flush controller counts that previously replaced it with `0/0`.
- Keep initialization/cleanup indeterminate where no total exists, and only
  publish successful completion after a successful operation and cleanup.
- Dedicated EPROM Read results explicitly state when the shared contact
  precheck is not run. No timing or transport-speed optimization is included.

Offline coverage includes complete Auto-ID signatures on simulated nibble/byte
ports and SPI read/error/cancel/cleanup cases. Physical parallel Auto-ID and
SPI/page progress regression remain pending tester feedback.

## Free48 0.8.3 — 2026-11-29 (open beta)

- Fix parallel transfer ordering: read-before-advance now includes the final
  advance, without a first-byte flag leaking into a new stream in the session.
- Distinguish bus sampling, command/data grants and the counted `05`/`0F`
  write paths; return real controller status.
- Implement checked `47` transfers used by Verify, including comparison
  failure and cleanup handling instead of an unconditional successful ACK.
- Verified with 100 instruction-level FX2 comparisons on both build hosts;
  classic 2.20/27512 READ matches an independent image. Verify passed at
  requested 475/500/525 cV and rejected a deliberately wrong expected byte.

Other chips/operations and the changed byte-mode UXP path still need further
hardware regression; the release remains an open testing beta.

## Free48 0.8.2 — unreleased development build

- Distinguish counted data writes (`05`, FX2 helper031E) from counted address
  writes (`0F`, helper02D9); equal headers do not imply equal bus strobes.

## Free48 0.8.1 — unreleased development build

- Audit parallel transfer cycles against executed original FX2 1.14 handlers.
- Separate sampling the current nibble latch from the command-0 monitor grant.
- Implement explicit write-before-read and read-before-write cycles; `46`
  advances after every sample, including the final byte, without session-wide
  first-byte state leaking into a new stream.
- Correct scalar and block exchange translations and read controller status
  rather than substituting a successful ACK.
- Add checked `47` staging for source Verify/Program plans; preserve actual
  comparison failures and drain remaining host payload without driving it.

These intermediate builds were not published; their transfer fixes are
included in 0.8.3.

## Free48 0.7.8 — 2026-11-29 (open beta)

- Free48 branding, About dialog, project links and upstream attribution.
- Classic 2.20 nibble and UXP 4.10 bidirectional byte/SPP parallel discovery,
  using the shared source-bound device READ plans.
- Parallel READ retains the device buffer and reports real transaction and
  cleanup progress; existing output files no longer block the acquisition.
- Device-name focus and double-click acceptance in device selection.
- Help/F1 follows the active light/dark theme without automatic text highlighting.
- Parallel Program/Erase use the same per-device source admission as USB,
  rather than a blanket READ-only UI restriction.
- Correct byte-stream grants and initial EPROM sample, plus cleanup bookkeeping
  and the CLI's post-read device-name lifetime.
- Identity ZAPPLET preserves monitor IRAM and registers before returning,
  fixing USB READ corruption after reader identification.
- Project-only `free48` Debian package and portable archive, with generated
  dependency/build metadata and extraction checks.

The local candidate is built for Ubuntu 26.10 amd64. Hardware READ results do
not imply qualification of every chip or operation; parallel Program/Erase
hardware qualification and full parallel digital-pin regression remain pending.

## 0.1.0-test.20261124.1 — 2026-11-24 (upstream)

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
