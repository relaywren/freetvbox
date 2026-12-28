#ifndef TUNER_LAYOUT_H
#define TUNER_LAYOUT_H
#include <stdint.h>

#define TUNER_LAYOUT_TUNERS 4
#define TUNER_LAYOUT_SHIFT_LIMIT 16

struct tuner_facts {
  int known;
  uint32_t bus;
  uint32_t input_band;
  uint32_t demodulator;
};

struct tuner_request_words {
  int frequency;
  int bandwidth;
};

int tuner_layout_read_facts(const char *path, struct tuner_facts facts[TUNER_LAYOUT_TUNERS]);
int tuner_layout_find(uint32_t *const modules[TUNER_LAYOUT_TUNERS],
  const struct tuner_facts facts[TUNER_LAYOUT_TUNERS]);
int tuner_layout_read_tune_code(const uint16_t *code, struct tuner_request_words *words);
void tuner_layout_use(uint32_t *const modules[TUNER_LAYOUT_TUNERS], const char *config_path,
  uint32_t lock_call);
int tuner_layout_is_lost(void);
void tuner_layout_set_frequency(uint32_t *module, uint32_t kilohertz, uint32_t bandwidth_mhz);
uint32_t tuner_layout_parser_band(const uint32_t *module);
uint32_t tuner_layout_bus(const uint32_t *module);
uint32_t tuner_layout_demodulator(const uint32_t *module);
uint32_t tuner_layout_tuner_address(const uint32_t *module);
int tuner_layout_uses_lock_call(const uint32_t *module, uint32_t lock_call);

#endif
