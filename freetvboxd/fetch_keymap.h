#ifndef FETCH_KEYMAP_H
#define FETCH_KEYMAP_H

struct fetch_keymap_paths {
  const char *maker_folder;
  const char *own;
};

const char *fetch_keymap_add(const struct fetch_keymap_paths *paths,
  int (*add_keymap)(const char *path));

#endif
