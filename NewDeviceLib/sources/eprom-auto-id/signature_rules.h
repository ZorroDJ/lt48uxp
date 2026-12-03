#ifndef LT48_EPROM_AUTO_ID_SIGNATURE_RULES_H
#define LT48_EPROM_AUTO_ID_SIGNATURE_RULES_H
/* Authored matching exception, not an acquisition/voltage recipe.
 * ST M27C800 January 2000, Table 4: each signature bit appears on Qn AND
 * Q(n+8). The catalogue stores byte identifiers 20/B2. Preserve the raw words;
 * accept only this documented complete pair for the specific 5 V DIP device.
 * M27C160 has its own revision-aware lower-byte rule below. */
static int eprom_m27c800_mirrored_signature(
    const lt48_catalogue_entry *entry, const lt48_auto_id_observation *sample
) {
    static const char name[] = "M27C800";
    return sample->has_pin_count_hint && sample->pin_count_hint == 42u &&
        sample->has_manufacturer_id && sample->has_device_id &&
        sample->manufacturer_id == 0x2020u && sample->device_id == 0xb2b2u &&
        entry->device_class == 2004u && entry->unknown3 == 0u &&
        entry->manufacturer_id == 0x20u && entry->device_id == 0xb2u &&
        !strcmp(entry->vendor, "ST") &&
        entry->device_name_length == sizeof(name) - 1u &&
        !memcmp(entry->device_name, name, sizeof(name) - 1u);
}
/* Owner-requested M27C160 identification rule. SGS-Thomson 1992 Table 4
 * exposes 20/B1 on either byte; later ST Rev5 exposes it on Q7..Q0 only.
 * Only the low-byte pair identifies the part. Keep the unmodified raw words.
 * This does not select or claim equivalence of silicon programming revisions:
 * the early document specifies 10 us pulses, the later document 50 us. */
static int eprom_m27c160_lower_signature(
    const lt48_catalogue_entry *entry, const lt48_auto_id_observation *sample
) {
    static const char name[] = "M27C160";
    return sample->has_pin_count_hint && sample->pin_count_hint == 42u &&
        sample->has_manufacturer_id && sample->has_device_id &&
        (sample->manufacturer_id & 0xffu) == 0x20u &&
        (sample->device_id & 0xffu) == 0xb1u &&
        entry->device_class == 2004u && entry->unknown3 == 0u &&
        entry->manufacturer_id == 0x20u && entry->device_id == 0xb1u &&
        !strcmp(entry->vendor, "ST") &&
        entry->device_name_length == sizeof(name) - 1u &&
        !memcmp(entry->device_name, name, sizeof(name) - 1u);
}
#endif
