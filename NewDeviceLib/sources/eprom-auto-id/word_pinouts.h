#ifndef LT48_EPROM_AUTO_ID_WORD_PINOUTS_H
#define LT48_EPROM_AUTO_ID_WORD_PINOUTS_H
/* Authored ID-only profiles. Bottom-aligned DIP/socket coordinates, zero-based.
 * Macronix PM0197 (MX27C4100 / MX27C4096) and ST M27C160 Rev5.
 * VPP/BYTE is powered from the same 5 V bank as VCC, never guessed by retry.
 * Historical automatic tables remain available for source comparison. */
static const lt48_auto_id_eprom_recipe lt48_id_rom40 =
 {40,500,1200,24,14,33,42,12,34,16,
  {64,72,80,88,100,108,116,124,68,76,84,92,104,112,120,128},0,{0}};
static const lt48_auto_id_eprom_recipe lt48_id_jedec40 =
 {40,500,1200,43,14,33,34,24,4,16,
  {88,84,80,76,72,68,64,60,52,48,44,40,36,32,28,24},0,{0}};
static const lt48_auto_id_eprom_recipe lt48_id_word42 =
 {42,500,1200,24,14,33,42,12,34,16,
  {64,72,80,88,100,108,116,124,68,76,84,92,104,112,120,128},0,{0}};
#endif
