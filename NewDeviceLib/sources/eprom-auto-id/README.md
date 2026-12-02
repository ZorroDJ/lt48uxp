# Authored EPROM identification profiles

`word_pinouts.h` contains project-authored portable C ID-only profiles for
40-pin JEDEC, 40-pin ROM and 42-pin word EPROM layouts. Coordinates are zero-based
ZIF indices; capture codes are four times the index. VPP/BYTE is powered from
the same nominal 5 V bank as VCC; A9 uses the independent signature source.

Evidence, exact pin tables, original preflight provenance, API requirements,
offline tests and their limits are in
[EPROM identity acquisition resolution](../../../docs/EPROM_IDENTITY_RESOLUTION.md).
Primary sources are ST M27C160 Rev5 and Macronix PM0197; Toshiba sharing is
supported by its exact original selected-procedure binding. No vendor bitstream
or applet is stored here. The verified idle image is bring-your-own.

These profiles do not admit new devices or change library version/counts.
They are identification aids; a manually accepted device controls operations.
