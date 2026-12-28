#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include "maker_codecs.h"

#define COUNT_OF(list) (sizeof(list) / sizeof(list)[0])
#define VIDEO "ys_changeto_brcm_videocodec"
#define AUDIO "ys_changeto_brcm_audiocodec"

typedef int (*codec_fn)(int codec);

static const struct {
  const char *name;
  const char *function;
  int number;
  int usual;
} codecs[] = {
  {"MPEG2VIDEO", VIDEO, 1, 2}, {"H264", VIDEO, 2, 5}, {"HEVC", VIDEO, 14, 19},
  {"MPEG2AUDIO", AUDIO, 1, 1}, {"AAC", AUDIO, 3, 3}, {"AAC-LATM", AUDIO, 4, 5},
  {"AC3", AUDIO, 5, 7}, {"EAC3", AUDIO, 6, 8},
};

int maker_codecs_report(void) {
  int differ = 0;
  for (size_t i = 0; i < COUNT_OF(codecs); i++) {
    const codec_fn change = (codec_fn)(uintptr_t)dlsym(RTLD_DEFAULT, codecs[i].function);
    const int answer = change ? change(codecs[i].number) : -1;
    if (answer == codecs[i].usual) continue;
    differ++;
    printf("FREETVBOXD MAKER_CODEC NAME=%s ANSWER=%d USUAL=%d\n", codecs[i].name, answer,
      codecs[i].usual);
  }
  printf("FREETVBOXD MAKER_CODECS ASKED=%u DIFFER=%d\n", (unsigned)COUNT_OF(codecs), differ);
  return differ;
}
