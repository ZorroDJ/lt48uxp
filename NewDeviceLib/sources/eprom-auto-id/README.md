# Authored EPROM identification profiles

Imported from lt48uxp 20261202.1. `word_pinouts.h` contains ID-only profiles for
40-pin JEDEC, 40-pin ROM and 42-pin word EPROM layouts. Coordinates are zero-based
ZIF indices; capture codes are four times the index. VPP/BYTE is powered from
the same nominal 5 V bank as VCC; A9 uses the independent signature source.

Primary sources are ST M27C160 Rev5 and Macronix PM0197; Toshiba sharing is
supported by its original selected-procedure binding. These profiles do not
admit new devices or change library version/counts. Manual device selection
continues to determine operation procedures. The baseline FPGA image is
verified from the owner's resources; vendor bytes are not included here.
