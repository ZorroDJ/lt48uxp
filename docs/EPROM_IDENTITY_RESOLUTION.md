# EPROM identity acquisition resolution — 2026-12-02

## Result

The three software gaps identified in the [earlier audit](EPROM_IDENTITY_AUDIT.md)
are corrected in the production C owner and normal GTK interface: mandatory
baseline FPGA loading, explicit selection between incompatible 40-pin layouts,
and a datasheet-based 42-pin word-mode identification sequence for M27C160.
Offline qualification passes. The user has no M27C160 and requested completion
without a physical retest. The contributor's actual `20/B0` observation has not
been reproduced on hardware or established to have one particular cause.
No returned ID is rewritten: `B0` remains `B0` and cannot become a guessed `B1`.

## FPGA ownership and original workflow

Original Windows preflight `004251A0`, reached by Auto-ID handler `00491350`,
resets outputs and conditionally loads its baseline through `0043D3F0`.
Pointer `0076CAF8` resolves to `009DB5E8`: 2,778 bytes, SHA-256
`1605d610bc48dc5a3878d0633eaaf3473bc01cedbfcf1cff0409d33ad08f0bab`.
The earlier audit retains the original x86 listings and source-table comparison.

The GUI now obtains and verifies that bring-your-own image before opening USB.
The native owner validates its exact size/hash, resets with `49 AA 55`, loads
`38 AA 55` plus the image, then probes with resident47 on the same owned handle.
It always reloads rather than trusting state from a previous operation.
Watchdog renewal and independent, noncancellable finalization remain in force.
A failed upload stops acquisition. A finalizer transfer failure is reported as
cleanup failure; successful transport acknowledgement alone cannot prove recovery
from an interrupted controller command or any physical rail state.

No vendor FPGA bytes are embedded in these changes or added to distribution.

## Authored word profiles

Profiles live in `NewDeviceLib/sources/eprom-auto-id/word_pinouts.h`.
These are identification profiles, not new device-operation admissions.
Coordinates below are physical ZIF pins for bottom-aligned DIP insertion.

| Profile | VCC | GND | Signature A9 | A0 | VPP/BYTE, tied to 5 V bank |
|---|---:|---|---:|---:|---:|
| 40-pin JEDEC: MX27C4096 | 44 | 15, 34 | 35 | 25 | 5 |
| 40-pin ROM: MX27C4100 / TC574200D source group | 25 | 15, 34 | 43 | 13 | 35 |
| 42-pin word: M27C160 | 25 | 15, 34 | 43 | 13 | 35 |

Operating supply and VPP/BYTE use the same nominal 5 V bottom-board bank.
A9 uses the independent nominal 12 V signature source. GPIO outputs establish
zero address/control levels while unpowered; power, ground, signature and data
pads are released before external sources or device outputs are enabled.
A0 is explicitly low for manufacturer sampling and high for device sampling.
There is no low-VPP trial that can terminate early on a plausible manufacturer.

The [ST M27C160 Rev5 datasheet](https://media.digikey.com/pdf/Data%20Sheets/ST%20Microelectronics%20PDFS/M27C160.pdf)
specifies VPP=VCC=5 V, A9 at VID, other address lines low, A0 selecting the two
signature words, and `0020/00B1` with upper data bits zero. The earlier recipe
could sample with BYTE/VPP low and stop without a valid word-mode retry. The
new profile establishes the documented conditions instead. This corrects an
acquisition defect; it does not prove which defect caused the contributor's B0.

[Macronix PM0197](https://www.wolfgangrobel.de/electronics/datasheets/eprom/MX27C4100.pdf)
distinguishes the ROM-compatible MX27C4100 (`00C2/B800`) and JEDEC-compatible
MX27C4096 (`00C2/0151`) pinouts and signatures. The original catalogue assigns
TC574200D (`0098/008F`) the exact same `GAAB___.rez:D2c`, M30/P15 selected
procedure as MX27C4100. Toshiba's ROM-layout classification agrees; the Toshiba
signature used by the fixture is catalogue evidence, not an independently
verified Toshiba signature table. Pin-count equality alone never proves pinout.

## Operator behavior and C API

Auto-ID now has a pinout selector. Automatic mode refuses a measured 40-pin
socket before signature voltage, asking for JEDEC or ROM selection and Identify
again. The operator must check the actual part pinout. Changing the selection
invalidates old candidates and acceptance. Other supported pin counts retain
their matching route; 42 pins uses the corrected word profile. This is a bounded
5 V EPROM detector, not universal identification for every memory in a package.
Manual device selection continues to determine operation procedures.

Native callers must use `lt48_auto_id_eprom_prepare_layout`, arm normally, then
`lt48_programmer_execute_auto_id_eprom_with_resources`. The preparation digest
binds layout, authored profiles and the required idle hash, without changing
its public structure layout. Legacy native execution without resources now
returns SAFETY_REJECTED before I/O. The low-level custom-transport function
`lt48_auto_id_eprom_execute` retains its inherited recipes and explicit
caller-owned baseline precondition for compatibility; it is not the modern
qualified GUI/native route. Legacy plan/table APIs remain source-audit helpers.

## Offline verification

Final run: `analysis/simulation-runs/1796204608313253714-eprom-id-qualified-final`.
All eight configure/build/test stages in
`analysis/eprom-identity-resolution-20261202/tests.json` exited zero.

- 120 native resource/transport cases: four positive profiles, timeout and short
  I/O at every physical transfer in those paths, ambiguous 40-pin refusal, and
  altered idle rejection before I/O. Failures injected into finalization must
  report cleanup failure; earlier failures must attempt independent cleanup.
- Four actual production GTK worker paths exercise BYO verification before USB,
  explicit layouts, catalogue ranking and layout-change invalidation, with USB
  boundaries mocked. They perform no physical operations.
- The C-generated transcripts are replayed through the fitted XC3030A structural
  idle Verilog and known board pad wiring: 2,752 pad checks across four profiles,
  including all address lines, A0 selection, controls and each data-bit route.
  The chip responses and analogue supply levels are declared fixture inputs.
  This checks actual FPGA routing; it does not simulate analogue calibration,
  contacts, a physical chip, or reproduce the contributor's B0 report.
- Native owner/watchdog/one-shot/failure tests, 44 inherited recipe regression
  cases and core tests pass. Production C, CLI and GTK build successfully.

The final serial guard sampled about 110 MiB peak audit memory and retained
more than 7 GiB host memory available. Earlier expanded fault-injection runs
exposed a fixture assertion that incorrectly demanded successful cleanup when
failure was injected into cleanup itself; this expectation was corrected and
all 120 cases rerun. No failing run is counted as passing evidence.

Receipt: [data/eprom_identity_resolution_20261202.json](data/eprom_identity_resolution_20261202.json).
There were no hardware commands, device admissions, release uploads or GitHub
messages. Library version and device counts are unchanged. Physical retest is
unclaimed, as requested; offline implementation and qualification are complete.
