#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tuner_layout.h"

#define BUS 4
#define INPUT_BAND 5
#define PARSER_BAND 11
#define HIGHEST_BAND 31
#define DEMODULATOR 12
#define TUNER_ADDRESS 13
#define LOCK_CALL 26
#define TUNE_CALL 25
#define FIRST_CALL 21
#define TUNE_CODE_HALFWORDS 40
#define BANDWIDTH_AFTER_FREQUENCY 2
#define WORDS_SHOWN 35

static const struct tuner_request_words usual_request = {14, 16};
static const struct tuner_request_words leading_request = {0, 2};
static struct tuner_request_words request = {14, 16};
static int shift;
static int is_lost;

static int fits(const uint32_t *module, const struct tuner_facts *facts, int candidate);
static int no_tuner_has_a_band(uint32_t *const modules[TUNER_LAYOUT_TUNERS]);
static int find_request_words(const uint32_t *module, uint32_t lock_call);
static int is_wide_instruction(uint16_t halfword);
static int loads_from_first_argument(uint16_t halfword);
static int read_setting(const char *line, const char *name, uint32_t *value);
static void show_words(int tag, const uint32_t *module);

int tuner_layout_read_facts(const char *path, struct tuner_facts facts[TUNER_LAYOUT_TUNERS]) {
  memset(facts, 0, TUNER_LAYOUT_TUNERS * sizeof *facts);
  FILE *file = fopen(path, "r");
  if (!file) return 0;
  struct tuner_facts *current = NULL;
  char line[256];
  int found = 0;
  while (fgets(line, sizeof line, file)) {
    uint32_t value = 0;
    if (!strncmp(line, "tunerName=", 10)) current = NULL;
    if (read_setting(line, "tunerTag", &value)) {
      current = value >= 1 && value <= TUNER_LAYOUT_TUNERS ? &facts[value - 1] : NULL;
      if (current && !current->known) found++;
      if (current) current->known = 1;
    }
    if (!current) continue;
    read_setting(line, "I2Cport", &current->bus);
    read_setting(line, "inputBand", &current->input_band);
    read_setting(line, "DemodulatorAdd", &current->demodulator);
  }
  fclose(file);
  return found;
}

int tuner_layout_find(uint32_t *const modules[TUNER_LAYOUT_TUNERS],
  const struct tuner_facts facts[TUNER_LAYOUT_TUNERS]) {
  for (int candidate = 0; candidate <= TUNER_LAYOUT_SHIFT_LIMIT; candidate++) {
    int matches = 0;
    for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) {
      matches += facts[i].known && fits(modules[i], &facts[i], candidate);
    }
    if (matches == TUNER_LAYOUT_TUNERS) return candidate;
  }
  return -1;
}

int tuner_layout_read_tune_code(const uint16_t *code, struct tuner_request_words *words) {
  int loaded[2];
  int loads = 0;
  for (int i = 0; i < TUNE_CODE_HALFWORDS && loads < 2; i++) {
    if (is_wide_instruction(code[i])) {
      const int is_call = (code[i] & 0xf800) == 0xf000 && (code[i + 1] & 0xc000) == 0xc000;
      if (is_call) return 0;
      i++;
      continue;
    }
    if (loads_from_first_argument(code[i])) loaded[loads++] = (code[i] >> 6) & 0x1f;
  }
  if (loads < 2 || loaded[1] - loaded[0] != BANDWIDTH_AFTER_FREQUENCY) return 0;
  if (loaded[1] >= FIRST_CALL) return 0;
  words->frequency = loaded[0];
  words->bandwidth = loaded[1];
  return 1;
}

void tuner_layout_use(uint32_t *const modules[TUNER_LAYOUT_TUNERS], const char *config_path,
  uint32_t lock_call) {
  struct tuner_facts facts[TUNER_LAYOUT_TUNERS];
  const int read = tuner_layout_read_facts(config_path, facts);
  const int found = tuner_layout_find(modules, facts);
  shift = found > 0 ? found : 0;
  is_lost = found < 0 && read == TUNER_LAYOUT_TUNERS && no_tuner_has_a_band(modules);
  const int from_code = find_request_words(modules[0], lock_call);
  printf("FREETVBOXD TUNER_LAYOUT SHIFT=%d FOUND=%d CONFIGURED=%d FREQUENCY=%d BANDWIDTH=%d "
    "FROM_CODE=%d LOST=%d\n", shift, found >= 0, read, request.frequency, request.bandwidth,
    from_code, is_lost);
  for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) show_words(i + 1, modules[i]);
}

int tuner_layout_is_lost(void) { return is_lost; }

void tuner_layout_set_frequency(uint32_t *module, uint32_t kilohertz, uint32_t bandwidth_mhz) {
  if (is_lost) return;
  module[request.frequency] = kilohertz;
  module[request.bandwidth] = bandwidth_mhz;
}

uint32_t tuner_layout_parser_band(const uint32_t *module) { return module[PARSER_BAND + shift]; }

uint32_t tuner_layout_bus(const uint32_t *module) { return module[BUS + shift]; }

uint32_t tuner_layout_demodulator(const uint32_t *module) { return module[DEMODULATOR + shift]; }

uint32_t tuner_layout_tuner_address(const uint32_t *module) {
  return module[TUNER_ADDRESS + shift];
}

int tuner_layout_uses_lock_call(const uint32_t *module, uint32_t lock_call) {
  return module[LOCK_CALL] == lock_call;
}

static int fits(const uint32_t *module, const struct tuner_facts *facts, int candidate) {
  return module[BUS + candidate] == facts->bus &&
    module[INPUT_BAND + candidate] == facts->input_band &&
    module[PARSER_BAND + candidate] == facts->input_band + 1 &&
    module[DEMODULATOR + candidate] == facts->demodulator;
}

static int no_tuner_has_a_band(uint32_t *const modules[TUNER_LAYOUT_TUNERS]) {
  for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) {
    const uint32_t band = modules[i][PARSER_BAND];
    if (band && band <= HIGHEST_BAND) return 0;
  }
  return 1;
}

static int find_request_words(const uint32_t *module, uint32_t lock_call) {
  request = shift ? leading_request : usual_request;
  const uint32_t tune = module[TUNE_CALL];
  const int is_thumb_code = lock_call && module[LOCK_CALL] == lock_call && (tune & 1);
  if (!is_thumb_code) return 0;
  return tuner_layout_read_tune_code((const uint16_t *)(uintptr_t)(tune & ~1u), &request);
}

static int is_wide_instruction(uint16_t halfword) { return (halfword >> 11) >= 0x1d; }

static int loads_from_first_argument(uint16_t halfword) {
  return (halfword & 0xf800) == 0x6800 && ((halfword >> 3) & 7) == 0;
}

static int read_setting(const char *line, const char *name, uint32_t *value) {
  const size_t length = strlen(name);
  if (strncmp(line, name, length) || line[length] != '=') return 0;
  char *end = NULL;
  const unsigned long parsed = strtoul(line + length + 1, &end, 0);
  if (end == line + length + 1) return 0;
  *value = (uint32_t)parsed;
  return 1;
}

static void show_words(int tag, const uint32_t *module) {
  char text[WORDS_SHOWN * 9 + 1];
  size_t used = 0;
  for (int i = 0; i < WORDS_SHOWN && used < sizeof text; i++) {
    used += (size_t)snprintf(text + used, sizeof text - used, " %x", (unsigned)module[i]);
  }
  printf("FREETVBOXD TUNER_WORDS TAG=%d%s\n", tag, text);
}
