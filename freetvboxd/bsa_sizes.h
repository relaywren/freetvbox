#ifndef BSA_SIZES_H
#define BSA_SIZES_H

enum bsa_part { BSA_PART_CORE, BSA_PART_BLE, BSA_PART_SOUND };

int bsa_sizes_fit(enum bsa_part part);

#endif
