# Intel 27128A/B — live identification and socket check, 2026-12-02

User authorized Auto-ID and pin connectivity testing of an unidentified EPROM
already inserted in the powered programmer. No programming, erase, blank check
or memory read was performed. The part marking has not been supplied; the name
below is the electronic-ID catalogue result, not visual confirmation.

## Results

- USB bus7/address6, 11b5:2004. Initial bridge initialization timed out.
  The existing verified `analysis/software-v13.10/fx2-13.10.hex` was uploaded to
  volatile FX2 RAM through the normal native loader. Initialization then passed.
- Production resource-owning C Auto-ID loaded the verified BYO idle FPGA and
  detected a bottom-aligned 28-pin device, first half-position1, last14.
- Raw manufacturer/device IDs: `0089/0089`. Exactly one compatible catalogue
  entry: Intel `27128A/B`, index5034 in the 13.10 installation used here.
- Selected-definition contact profile: required003FFF/003FFF,
  forbiddenFFC000/FFC000. Captured raw `00FCFFFF3F00000480002000`.
  Check passed; missing000000/000000 and unexpected000000/000000.
  This is the recovered digital contact check, not a resistance measurement or
  proof of contact integrity under programming current.
- A second independent Auto-ID, after the contact check and interface release,
  returned the same IDs and unique candidate. The earlier repeated-run failure
  did not occur in these two live executions.
- Both ID finalizers succeeded and released the interface. Contact-check cleanup
  completed. The native Good LED command succeeded after the final check.

## Evidence and scope

Local helper `analysis/eprom-live-20261202/check.c` calls the compiled production
C APIs; it does not implement its own pin commands or identify from a supplied
part name. Build links `build-desktop/liblabtool48.so`, implementation commit
`b24cdccb`. All live helper runs used the serial default 1GiB resource guard.

Retained run directories under `analysis/simulation-runs/`:

- `1796208670227924062-eprom-live-auto-id`: initial initialization timeout,
  before FPGA or socket commands; not a passing run.
- `1796208701948662367-eprom-live-auto-id-loaded`: first successful Auto-ID.
- `1796208718224228282-eprom-live-contacts`: selected-definition connectivity.
- `1796208733168721602-eprom-live-auto-id-repeat`: repeated Auto-ID.

No new device admission, complete device-operation qualification, original
Windows execution, release upload or GitHub update is claimed by this report.
This does not physically qualify the unrelated M27C160/40-pin word profiles.

## Watchdog idle-delay follow-up

User specifically asked about Auto-ID only working shortly after Comm Test.
Without running Comm Test, the live helper waited 15 seconds (longer than the
10-second exchange watchdog) before opening/initializing and executing modern
Auto-ID. It passed, returning the same28-pin `0089/0089`, unique Intel27128A/B,
successful finalizer and released interface. Final Good LED command succeeded.
Evidence: `analysis/simulation-runs/1796208880949651657-eprom-live-auto-id-after-idle/output.log`.

This confirms the corrected C owner works after idle on this programmer; it
supports the watchdog fix without claiming reproduction on the contributor's
unit. Normal transport initialization still occurs, as it does in the GUI;
no diagnostic echo/Comm Test or firmware reload was used in this follow-up.
