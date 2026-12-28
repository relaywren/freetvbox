#define _GNU_SOURCE
#include <link.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>
#include "crash_note.h"

#define PART_LIMIT 64
#define PART_NAME 32
#define PART_TEXT 64

struct part {
  char name[PART_NAME];
  uintptr_t base;
  uintptr_t start;
  uintptr_t end;
};

static struct part parts[PART_LIMIT];
static int part_count;
static pid_t noted_process;

static int note_parts(struct dl_phdr_info *info, size_t size, void *context);
static void note_crash(int signal, siginfo_t *info, void *context);
static struct crash_place place_of(const ucontext_t *context);
static void part_text(uintptr_t address, char *out, size_t size);

void crash_note_start(void) {
  static const int signals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
  noted_process = getpid();
  part_count = 0;
  dl_iterate_phdr(note_parts, NULL);
  struct sigaction action = {.sa_sigaction = note_crash,
    .sa_flags = (int)(SA_SIGINFO | SA_RESETHAND)};
  sigemptyset(&action.sa_mask);
  for (size_t i = 0; i < sizeof signals / sizeof signals[0]; i++) {
    sigaction(signals[i], &action, NULL);
  }
}

void crash_note_text(int signal, const struct crash_place *place, char *out, size_t size) {
  char at[PART_TEXT];
  char from[PART_TEXT];
  part_text(place->at, at, sizeof at);
  part_text(place->from, from, sizeof from);
  snprintf(out, size, "FREETVBOXD CRASH SIGNAL=%d AT=%s FROM=%s\n", signal, at, from);
}

static int note_parts(struct dl_phdr_info *info, size_t size, void *context) {
  (void)size;
  (void)context;
  const char *slash = strrchr(info->dlpi_name, '/');
  const char *name = slash ? slash + 1 : info->dlpi_name;
  for (int i = 0; i < info->dlpi_phnum && part_count < PART_LIMIT; i++) {
    const ElfW(Phdr) *header = &info->dlpi_phdr[i];
    if (header->p_type != PT_LOAD || !(header->p_flags & PF_X)) continue;
    struct part *part = &parts[part_count++];
    snprintf(part->name, sizeof part->name, "%s", *name ? name : "program");
    part->base = info->dlpi_addr;
    part->start = info->dlpi_addr + header->p_vaddr;
    part->end = part->start + header->p_memsz;
  }
  return 0;
}

static void note_crash(int signal, siginfo_t *info, void *context) {
  (void)info;
  if (getpid() != noted_process) return;
  const struct crash_place place = place_of(context);
  char text[CRASH_NOTE_TEXT];
  crash_note_text(signal, &place, text, sizeof text);
  if (write(STDOUT_FILENO, text, strlen(text)) < 0) return;
}

static struct crash_place place_of(const ucontext_t *context) {
#ifdef __arm__
  return (struct crash_place){context->uc_mcontext.arm_pc, context->uc_mcontext.arm_lr};
#else
  (void)context;
  return (struct crash_place){0, 0};
#endif
}

static void part_text(uintptr_t address, char *out, size_t size) {
  for (int i = 0; i < part_count; i++) {
    const struct part *part = &parts[i];
    if (address < part->start || address >= part->end) continue;
    snprintf(out, size, "%s+%lx", part->name, (unsigned long)(address - part->base));
    return;
  }
  snprintf(out, size, "%lx", (unsigned long)address);
}
