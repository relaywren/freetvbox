#include <string.h>
#include "maker_code.h"

#define REGISTERS 16
#define PC 15
#define LINK 14
#define STACK 13
#define CALL_REGISTERS 4
#define SCRATCH 12
#define LITERAL_LIMIT 192
#define FUNCTION_LIMIT 16384
#define THIRD_ARGUMENT 2

enum value_state { UNKNOWN, KNOWN, INDEXED, ARGUMENT };

struct value {
  enum value_state state;
  uint32_t number;
};

struct walk {
  const struct maker_image *image;
  struct maker_reading *reading;
  struct value registers[REGISTERS];
  uint32_t literals[LITERAL_LIMIT];
  int literal_count;
  uint32_t address;
  uint32_t last_compared;
  int calls;
  int overflow;
};

struct memory_use {
  unsigned base;
  unsigned target;
  int32_t offset;
  int bytes;
  int store;
};

static int read_halfword(const struct maker_image *image, uint32_t address, uint16_t *value);
static int is_literal(const struct walk *walk, uint32_t address);
static uint32_t step_narrow(struct walk *walk, uint16_t code);
static uint32_t step_wide(struct walk *walk, uint16_t first, uint16_t second);
static void step_low_operations(struct walk *walk, uint16_t code);
static void step_high_registers(struct walk *walk, uint16_t code);
static void step_wide_memory(struct walk *walk, uint16_t first, uint16_t second);
static void step_wide_number(struct walk *walk, uint16_t first, uint16_t second);
static void step_wide_registers(struct walk *walk, uint16_t first, uint16_t second);
static uint32_t skip_table(const struct walk *walk, uint16_t second);
static void use_memory(struct walk *walk, struct memory_use use);
static void load_pair(struct walk *walk, unsigned target, struct value base, struct value index);
static void load_literal(struct walk *walk, unsigned target, uint32_t address);
static void load_from(struct walk *walk, unsigned target, uint32_t address);
static void note_call(struct walk *walk);
static void note_answer(struct walk *walk, uint32_t offset);
static void set_known(struct walk *walk, unsigned target, uint32_t number);
static void forget(struct walk *walk, unsigned target);
static void forget_listed(struct walk *walk, unsigned list);
static struct value sum(struct value left, struct value right);
static int in_settop(const struct walk *walk, uint32_t address);
static uint32_t widened_number(uint32_t packed);

int maker_code_read(const struct maker_image *image, const char *name,
  struct maker_reading *reading) {
  memset(reading, 0, sizeof *reading);
  uint32_t start = 0;
  uint32_t size = 0;
  if (image->function(image, name, &start, &size)) return -1;
  const int is_thumb = start & 1;
  if (!is_thumb || !size || size > FUNCTION_LIMIT) return -1;
  struct walk walk = {.image = image, .reading = reading, .address = start & ~1u};
  walk.registers[0].state = ARGUMENT;
  const uint32_t end = walk.address + size;
  while (walk.address < end) {
    if (is_literal(&walk, walk.address)) {
      walk.address += 4;
      continue;
    }
    uint16_t first = 0;
    uint16_t second = 0;
    if (read_halfword(image, walk.address, &first)) return -1;
    const int is_wide = (first >> 11) >= 0x1d;
    if (is_wide && read_halfword(image, walk.address + 2, &second)) return -1;
    walk.address += is_wide ? step_wide(&walk, first, second) : step_narrow(&walk, first);
  }
  return walk.overflow ? -1 : reading->count;
}

static int read_halfword(const struct maker_image *image, uint32_t address, uint16_t *value) {
  uint32_t word = 0;
  if (image->word(image, address & ~3u, &word)) return -1;
  *value = (uint16_t)(address & 2 ? word >> 16 : word);
  return 0;
}

static int is_literal(const struct walk *walk, uint32_t address) {
  for (int i = 0; i < walk->literal_count; i++) if (walk->literals[i] == address) return 1;
  return 0;
}

static uint32_t step_narrow(struct walk *walk, uint16_t code) {
  const unsigned top = code >> 11;
  const unsigned target = code & 7;
  const unsigned base = (code >> 3) & 7;
  const int32_t small = (code >> 6) & 0x1f;
  if (top <= 7) step_low_operations(walk, code);
  else if (top == 8 && (code & 0x400)) step_high_registers(walk, code);
  else if (top == 8) forget(walk, target);
  else if (top == 9) {
    load_literal(walk, (code >> 8) & 7, ((walk->address + 4) & ~3u) + (code & 0xffu) * 4);
  } else if ((code & 0xfe00) == 0x5800) {
    load_pair(walk, target, walk->registers[base], walk->registers[(code >> 6) & 7]);
  } else if (top == 10 || top == 11) forget(walk, target);
  else if (top == 12 || top == 13) {
    use_memory(walk, (struct memory_use){base, target, small * 4, 4, top == 12});
  } else if (top == 14 || top == 15) {
    use_memory(walk, (struct memory_use){base, target, small, 1, top == 14});
  } else if (top == 16 || top == 17) {
    use_memory(walk, (struct memory_use){base, target, small * 2, 2, top == 16});
  } else if (top == 19 || top == 20 || top == 21) forget(walk, (code >> 8) & 7);
  else if (top == 25) forget_listed(walk, code & 0xff);
  return 2;
}

static void step_low_operations(struct walk *walk, uint16_t code) {
  const unsigned top = code >> 11;
  const unsigned target = code & 7;
  const unsigned wide_target = (code >> 8) & 7;
  const struct value base = walk->registers[(code >> 3) & 7];
  const uint32_t small = (code >> 6) & 7;
  if (top == 4) set_known(walk, wide_target, code & 0xff);
  else if (top == 5) walk->last_compared = code & 0xff;
  else if (top == 6) {
    walk->registers[wide_target] = sum(walk->registers[wide_target],
      (struct value){KNOWN, code & 0xff});
  } else if (top == 7) forget(walk, wide_target);
  else if ((code & 0xfe00) == 0x1800) {
    walk->registers[target] = sum(base, walk->registers[small]);
  } else if ((code & 0xfe00) == 0x1c00) {
    walk->registers[target] = sum(base, (struct value){KNOWN, small});
  } else forget(walk, target);
}

static void step_high_registers(struct walk *walk, uint16_t code) {
  const unsigned kind = (code >> 8) & 3;
  const unsigned target = (code & 7) | ((code >> 4) & 8);
  const unsigned source = (code >> 3) & 0xf;
  const struct value program = {KNOWN, walk->address + 4};
  const struct value from = source == PC ? program : walk->registers[source];
  if (kind == 0) walk->registers[target] = sum(walk->registers[target], from);
  if (kind == 2) walk->registers[target] = from;
  const int is_call = kind == 3 && (code & 0x80);
  if (is_call) note_call(walk);
}

static uint32_t step_wide(struct walk *walk, uint16_t first, uint16_t second) {
  const int is_call = (first & 0xf800) == 0xf000 && (second & 0xc000) == 0xc000;
  const int is_branch = (first & 0xf800) == 0xf000 && (second & 0x8000);
  const int is_table = (first & 0xfff0) == 0xe8d0 && (second & 0xffe0) == 0xf000;
  if (is_table) return 4 + skip_table(walk, second);
  if (is_call) note_call(walk);
  else if (is_branch) return 4;
  else if ((first & 0xf800) == 0xf000) step_wide_number(walk, first, second);
  else if ((first & 0xfe00) == 0xf800) step_wide_memory(walk, first, second);
  else if ((first & 0xfe00) == 0xea00) step_wide_registers(walk, first, second);
  else if ((first & 0xfe50) == 0xe810 && (first & 0xf) != STACK) forget_listed(walk, second);
  else {
    forget(walk, second >> 12);
    forget(walk, (second >> 8) & 0xf);
  }
  return 4;
}

static uint32_t skip_table(const struct walk *walk, uint16_t second) {
  const uint32_t entries = walk->last_compared + 1;
  const int is_halfwords = second & 0x10;
  return is_halfwords ? entries * 2 : (entries + 1) & ~1u;
}

static void step_wide_memory(struct walk *walk, uint16_t first, uint16_t second) {
  static const int widths[4] = {1, 2, 4, 0};
  const unsigned base = first & 0xf;
  const unsigned target = second >> 12;
  const int bytes = widths[(first >> 5) & 3];
  const int is_store = !(first & 0x10);
  const int has_long_offset = first & 0x80;
  if (base == PC && !is_store) {
    const uint32_t from = (walk->address + 4) & ~3u;
    const uint32_t offset = second & 0xfff;
    if (bytes == 4) load_literal(walk, target, has_long_offset ? from + offset : from - offset);
    else forget(walk, target);
    return;
  }
  if (has_long_offset) {
    use_memory(walk, (struct memory_use){base, target, second & 0xfff, bytes, is_store});
    return;
  }
  const int has_short_offset = second & 0x800;
  if (has_short_offset) {
    const int adds = second & 0x200;
    const int before = second & 0x400;
    const int writes_back = second & 0x100;
    const int32_t offset = adds ? second & 0xff : -(int32_t)(second & 0xff);
    const struct value moved = sum(walk->registers[base],
      (struct value){KNOWN, (uint32_t)offset});
    use_memory(walk, (struct memory_use){base, target, before ? offset : 0, bytes, is_store});
    if (writes_back) walk->registers[base] = moved;
    return;
  }
  const struct value from = walk->registers[base];
  const struct value index = walk->registers[second & 0xf];
  const int is_plain = !((second >> 4) & 3);
  if (is_store) return;
  if (bytes == 4 && is_plain) load_pair(walk, target, from, index);
  else forget(walk, target);
}

static void step_wide_number(struct walk *walk, uint16_t first, uint16_t second) {
  const unsigned base = first & 0xf;
  const unsigned target = (second >> 8) & 0xf;
  const uint32_t packed = ((first & 0x400u) << 1) | ((second >> 4) & 0x700u) | (second & 0xffu);
  const uint32_t plain = packed | ((uint32_t)base << 12);
  const unsigned operation = (first >> 4) & 0x3f;
  const struct value from = walk->registers[base];
  if (operation == 0x24) set_known(walk, target, plain);
  else if (operation == 0x2c && walk->registers[target].state == KNOWN) {
    set_known(walk, target, (walk->registers[target].number & 0xffff) | plain << 16);
  } else if (operation == 0x20) {
    walk->registers[target] = sum(from, (struct value){KNOWN, packed});
  } else if ((operation & 0x3e) == 0x04 && base == PC) {
    set_known(walk, target, widened_number(packed));
  } else if ((operation & 0x3e) == 0x10 && target != PC) {
    walk->registers[target] = sum(from, (struct value){KNOWN, widened_number(packed)});
  } else if (target == PC) walk->last_compared = widened_number(packed);
  else forget(walk, target);
}

static void step_wide_registers(struct walk *walk, uint16_t first, uint16_t second) {
  const unsigned target = (second >> 8) & 0xf;
  const int is_add = (first & 0xffe0) == 0xeb00;
  const int is_move = (first & 0xffef) == 0xea4f && !(second & 0x70f0);
  if (target == PC) return;
  if (is_move) {
    walk->registers[target] = walk->registers[second & 0xf];
    return;
  }
  const struct value base = walk->registers[first & 0xf];
  const int adds_an_index = is_add && base.state == KNOWN && in_settop(walk, base.number);
  if (adds_an_index) walk->registers[target] = (struct value){INDEXED, base.number};
  else forget(walk, target);
}

static void use_memory(struct walk *walk, struct memory_use use) {
  const struct value base = walk->registers[use.base];
  const uint32_t address = base.number + (uint32_t)use.offset;
  if (use.store && base.state == ARGUMENT) note_answer(walk, (uint32_t)use.offset);
  const int is_place = base.state == KNOWN || base.state == INDEXED;
  const int is_ours = is_place && in_settop(walk, base.number) &&
    in_settop(walk, address);
  if (is_ours) {
    struct maker_reading *reading = walk->reading;
    if (reading->count == MAKER_ACCESS_LIMIT) {
      walk->overflow = 1;
      return;
    }
    reading->accesses[reading->count++] = (struct maker_access){address - walk->image->settop,
      (uint8_t)(use.bytes | (use.store ? MAKER_STORE : 0) |
        (base.state == INDEXED ? MAKER_INDEXED : 0))};
  }
  if (use.store) return;
  if (base.state == KNOWN && !is_ours && use.bytes == 4) load_from(walk, use.target, address);
  else forget(walk, use.target);
}

static void load_pair(struct walk *walk, unsigned target, struct value base, struct value index) {
  if (base.state == KNOWN && index.state == KNOWN) {
    load_from(walk, target, base.number + index.number);
  } else forget(walk, target);
}

static void load_literal(struct walk *walk, unsigned target, uint32_t address) {
  uint32_t number = 0;
  if (walk->image->word(walk->image, address, &number)) {
    forget(walk, target);
    return;
  }
  if (!is_literal(walk, address)) {
    if (walk->literal_count == LITERAL_LIMIT) walk->overflow = 1;
    else walk->literals[walk->literal_count++] = address;
  }
  set_known(walk, target, number);
}

static void load_from(struct walk *walk, unsigned target, uint32_t address) {
  uint32_t number = 0;
  const int is_settop = !(address & 3) && !walk->image->word(walk->image, address, &number) &&
    number == walk->image->settop;
  if (is_settop) set_known(walk, target, number);
  else forget(walk, target);
}

static void note_call(struct walk *walk) {
  const struct value bytes = walk->registers[THIRD_ARGUMENT];
  const struct value copied_to = walk->registers[0];
  const int copies_the_argument = !walk->calls++ && walk->registers[1].state == ARGUMENT &&
    bytes.state == KNOWN && copied_to.state == KNOWN && in_settop(walk, copied_to.number);
  if (copies_the_argument) walk->reading->copied_bytes = bytes.number;
  for (unsigned i = 0; i < CALL_REGISTERS; i++) forget(walk, i);
  forget(walk, SCRATCH);
  forget(walk, LINK);
}

static void note_answer(struct walk *walk, uint32_t offset) {
  struct maker_reading *reading = walk->reading;
  if (reading->answer_count < MAKER_ANSWER_LIMIT) reading->answers[reading->answer_count] = offset;
  reading->answer_count++;
}

static void set_known(struct walk *walk, unsigned target, uint32_t number) {
  walk->registers[target] = (struct value){KNOWN, number};
}

static void forget(struct walk *walk, unsigned target) {
  walk->registers[target] = (struct value){UNKNOWN, 0};
}

static void forget_listed(struct walk *walk, unsigned list) {
  for (unsigned i = 0; i < PC; i++) if (list >> i & 1) forget(walk, i);
}

static struct value sum(struct value left, struct value right) {
  const int is_known = left.state != UNKNOWN && right.state != UNKNOWN &&
    left.state != ARGUMENT && right.state != ARGUMENT;
  if (!is_known) return (struct value){UNKNOWN, 0};
  const int is_indexed = left.state == INDEXED || right.state == INDEXED;
  return (struct value){is_indexed ? INDEXED : KNOWN, left.number + right.number};
}

static int in_settop(const struct walk *walk, uint32_t address) {
  return address - walk->image->settop < walk->image->settop_size;
}

static uint32_t widened_number(uint32_t packed) {
  const uint32_t byte = packed & 0xff;
  const uint32_t kind = packed >> 8;
  if (kind == 0) return byte;
  if (kind == 1) return byte | byte << 16;
  if (kind == 2) return byte << 8 | byte << 24;
  if (kind == 3) return byte * 0x01010101u;
  const uint32_t turn = packed >> 7;
  const uint32_t value = byte | 0x80;
  return value >> turn | value << (32 - turn);
}
