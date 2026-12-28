#include <stdio.h>
#include <string.h>
#include "tuner_layout.h"

#define WORDS 64
#define LOCK_CALL 0x17590u
#define NOT_ON_THIS_COMPUTER 0

static int failures;
static uint32_t words[TUNER_LAYOUT_TUNERS][WORDS];
static uint32_t *const modules[TUNER_LAYOUT_TUNERS] = {words[0], words[1], words[2], words[3]};
static const uint32_t bus[] = {2, 3, 3, 2};
static const uint32_t band[] = {0, 1, 2, 10};
static const uint32_t demodulator[] = {0x62, 0x61, 0x63, 0x63};
static const uint32_t factory_3261[TUNER_LAYOUT_TUNERS][35] = {
  {0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 2, 0, 0, 0x10101, 0x1000000, 0xff00, 0xffffffff, 1, 0x62, 0,
    0xb5f95e99, 0xb5f95f1d, 0xb5f96039, 0xb5f9603d, 0xb5f960cd, LOCK_CALL, 0xb5f961cd, 0xb5f96249},
  {0, 0, 0, 0, 0, 0, 0, 1, 0, 2, 1, 3, 1, 0, 0x10101, 0x1000000, 0xff00, 0xffffffff, 2, 0x61, 0,
    0xb5f95e99, 0xb5f95f1d, 0xb5f96039, 0xb5f9603d, 0xb5f960cd, LOCK_CALL, 0xb5f961cd, 0xb5f96249},
  {0, 0, 0, 0, 0, 0, 0, 1, 0, 3, 1, 3, 2, 0, 0x10101, 0x1000000, 0xff00, 0xffffffff, 3, 0x63, 0,
    0xb5f95e99, 0xb5f95f1d, 0xb5f96039, 0xb5f9603d, 0xb5f960cd, LOCK_CALL, 0xb5f961cd, 0xb5f96249},
  {0, 0, 0, 0, 0, 0, 0, 1, 0, 4, 1, 2, 10, 1, 0xff0100, 0xffff00ff, 0x1ff00, 0xffffffff, 11, 0x63, 0,
    0xb5f95e99, 0xb5f95f1d, 0xb5f96039, 0xb5f9603d, 0xb5f960cd, LOCK_CALL, 0xb5f961cd, 0xb5f96249},
};
static const uint16_t tune_code_1832[40] = {0xb530, 0x4604, 0xb087, 0xb388, 0x6b82, 0xf248, 0x639f,
  0xf2c0, 0x0301, 0x6c01, 0x429a, 0xf04f, 0x0500, 0xbf8c, 0xf44f, 0x737a, 0xf242, 0x7310, 0xfb03,
  0xf202, 0xf88d, 0x100c, 0x9202, 0xf7ff, 0xfe99};

static void expect(int ok, const char *what) {
  if (ok) return;
  failures++;
  printf("FAILED %s\n", what);
}

static void fill_1832(void) {
  memset(words, 0, sizeof words);
  for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) {
    words[i][0] = 1;
    words[i][4] = bus[i];
    words[i][5] = band[i];
    words[i][11] = band[i] + 1;
    words[i][12] = demodulator[i];
    words[i][26] = LOCK_CALL;
  }
}

static void fill_3261(void) {
  memset(words, 0, sizeof words);
  for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) memcpy(words[i], factory_3261[i], sizeof factory_3261[i]);
}

static const char *config(int tuners) {
  static const char path[] = "tuner-layout-test.cfg";
  FILE *file = fopen(path, "w");
  for (int i = 0; i < tuners; i++) {
    fprintf(file, "\n# tuner %d\ntunerName=DVBT_MXL101FS_%d\ntunerTag=%d\ntunerType=1 #\tDVB_T 1\n"
      "DriverID=1\nI2Cport=%u\ninputBand=%u\nparallelInput=0\nparserBand=5\nDemodulatorAdd=0x%x\n"
      "TunerAdd=0\n", i + 1, i + 1, i + 1, bus[i], band[i], demodulator[i]);
  }
  fclose(file);
  return path;
}

static void check_facts(void) {
  expect(tuner_layout_parser_band(modules[3]) == 11, "parser band of tuner 4");
  expect(tuner_layout_bus(modules[1]) == 3, "bus of tuner 2");
  expect(tuner_layout_demodulator(modules[0]) == 0x62, "demodulator of tuner 1");
  expect(tuner_layout_tuner_address(modules[0]) == 0, "tuner address of tuner 1");
  expect(tuner_layout_uses_lock_call(modules[2], LOCK_CALL), "lock call");
}

static void only_the_request_changes(int frequency, int bandwidth, const char *what) {
  uint32_t before[WORDS];
  memcpy(before, words[0], sizeof before);
  tuner_layout_set_frequency(modules[0], 177500, 7);
  before[frequency] = 177500;
  before[bandwidth] = 7;
  expect(!memcmp(before, words[0], sizeof before), what);
}

static void check_tune_code(void) {
  struct tuner_request_words found = {-1, -1};
  expect(tuner_layout_read_tune_code(tune_code_1832, &found) && found.frequency == 14 &&
    found.bandwidth == 16, "the places in the tune code of 1.0.1832");
  uint16_t code[40];
  memcpy(code, tune_code_1832, sizeof code);
  code[4] = 0x6802;
  code[9] = 0x6881;
  expect(tuner_layout_read_tune_code(code, &found) && found.frequency == 0 && found.bandwidth == 2,
    "the same code with the request at the front");
  code[9] = 0x68c1;
  found = (struct tuner_request_words){14, 16};
  expect(!tuner_layout_read_tune_code(code, &found) && found.frequency == 14, "another distance");
  code[4] = 0xbf00;
  expect(!tuner_layout_read_tune_code(code, &found), "one load before the first call");
  memset(code, 0, sizeof code);
  expect(!tuner_layout_read_tune_code(code, &found), "no code");
}

int main(void) {
  struct tuner_facts facts[TUNER_LAYOUT_TUNERS];
  expect(tuner_layout_read_facts(config(4), facts) == 4, "four tuners in the file");
  expect(facts[3].bus == 2 && facts[3].input_band == 10 && facts[3].demodulator == 0x63,
    "settings of tuner 4");
  fill_1832();
  tuner_layout_use(modules, config(4), NOT_ON_THIS_COMPUTER);
  check_facts();
  only_the_request_changes(14, 16, "1.0.1832: only the frequency and bandwidth change");
  fill_3261();
  expect(tuner_layout_find(modules, facts) == 7, "1.0.3261: the settings are 7 places further");
  tuner_layout_use(modules, config(4), NOT_ON_THIS_COMPUTER);
  check_facts();
  only_the_request_changes(0, 2, "1.0.3261: only the frequency and bandwidth change");
  words[2][12 + 7] = 0;
  expect(tuner_layout_find(modules, facts) == -1, "one tuner that differs is no match");
  fill_1832();
  for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) words[i][11] = 40;
  tuner_layout_use(modules, config(4), NOT_ON_THIS_COMPUTER);
  uint32_t before[WORDS];
  memcpy(before, words[0], sizeof before);
  tuner_layout_set_frequency(modules[0], 177500, 7);
  expect(tuner_layout_is_lost() && !memcmp(before, words[0], sizeof before),
    "nothing is written when no tuner has its own settings");
  for (int i = 0; i < TUNER_LAYOUT_TUNERS; i++) words[i][11] = 7;
  tuner_layout_use(modules, config(4), NOT_ON_THIS_COMPUTER);
  expect(!tuner_layout_is_lost(), "other bands do not stop the tuners");
  fill_1832();
  words[1][12] = 0x70;
  tuner_layout_use(modules, config(4), NOT_ON_THIS_COMPUTER);
  expect(!tuner_layout_is_lost(), "one other address alone does not stop the tuners");
  tuner_layout_use(modules, "no-such-file.cfg", NOT_ON_THIS_COMPUTER);
  expect(tuner_layout_parser_band(modules[1]) == 2, "usual places without the file");
  expect(tuner_layout_read_facts(config(3), facts) == 3 &&
    tuner_layout_find(modules, facts) == -1, "three tuners are not enough");
  tuner_layout_use(modules, config(3), NOT_ON_THIS_COMPUTER);
  expect(!tuner_layout_is_lost(), "an unread file does not stop the tuners");
  check_tune_code();
  remove("tuner-layout-test.cfg");
  if (!failures) printf("tuner_layout_test ok\n");
  return failures ? 1 : 0;
}
