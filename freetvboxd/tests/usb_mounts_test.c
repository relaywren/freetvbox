#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "usb_mounts.h"

#define PATH_TEXT 512

static int failures;
static char root[] = "/tmp/freetvbox-usb-mounts-test-XXXXXX";
static char mounts_file[PATH_TEXT];
static char devices_folder[PATH_TEXT];

static void expect(int condition, const char *name) {
  if (condition) return;
  printf("FAIL %s\n", name);
  failures++;
}

static void make_folder(const char *name) {
  char path[PATH_TEXT];
  snprintf(path, sizeof path, "%s/%s", root, name);
  if (mkdir(path, 0755)) expect(0, name);
}

static void plug_in(const char *device) {
  char path[PATH_TEXT];
  snprintf(path, sizeof path, "sys/%s", device);
  make_folder(path);
}

static void pull_out(const char *device) {
  char path[PATH_TEXT * 2];
  snprintf(path, sizeof path, "%s/%s", devices_folder, device);
  if (rmdir(path)) expect(0, device);
}

static void write_mounts(const char *box_disk, const char *sticks) {
  FILE *file = fopen(mounts_file, "w");
  fprintf(file, "rootfs / rootfs rw 0 0\ntmpfs /tmp tmpfs rw 0 0\n"
    "/dev/mmcblk0p11 /root ext4 rw 0 0\n%s /tmp/sda1 xfs rw 0 0\n%s", box_disk, sticks);
  fclose(file);
}

static void write_stick_mounts(void) {
  char text[PATH_TEXT * 8];
  snprintf(text, sizeof text,
    "/dev/sda1 %s/mnt/usb9 xfs rw 0 0\n"
    "/dev/sda2 %s/mnt/usb8 fuseblk rw 0 0\n"
    "/dev/sdb1 %s/mnt/usb1 vfat rw 0 0\n"
    "/dev/sdb1 %s/mnt/usb7 vfat rw 0 0\n"
    "/dev/sdc %s/mnt/usb2 fuseblk rw 0 0\n"
    "/dev/sdd1 %s/tmp/sdd1 vfat rw 0 0\n"
    "/dev/sdaa1 %s/mnt/usb3 vfat rw 0 0\n", root, root, root, root, root, root, root);
  write_mounts("/dev/sda1", text);
}

static struct usb_mount_sources test_sources(void) {
  return (struct usb_mount_sources){mounts_file, devices_folder, "/tmp/sda1"};
}

static void make_tree(void) {
  snprintf(mounts_file, sizeof mounts_file, "%s/mounts", root);
  snprintf(devices_folder, sizeof devices_folder, "%s/sys", root);
  const char *const folders[] = {"sys", "mnt", "tmp", "outside", "mnt/usb1", "mnt/usb2",
    "mnt/usb3", "mnt/usb7", "mnt/usb8", "mnt/usb9", "tmp/sdd1", "mnt/usb1/Games", "mnt/usb7/Games",
    "mnt/usb8/Games", "mnt/usb9/Games", "tmp/sdd1/Games"};
  for (size_t i = 0; i < sizeof folders / sizeof folders[0]; i++) make_folder(folders[i]);
  const char *const devices[] = {"sda1", "sda2", "sdb1", "sdc", "sdd1", "sdaa1"};
  for (size_t i = 0; i < sizeof devices / sizeof devices[0]; i++) plug_in(devices[i]);
  char target[PATH_TEXT];
  char link[PATH_TEXT];
  snprintf(target, sizeof target, "%s/outside", root);
  snprintf(link, sizeof link, "%s/mnt/usb2/Games", root);
  if (symlink(target, link)) expect(0, "make a link");
}

static void test_sticks(void) {
  const struct usb_mount_sources sources = test_sources();
  struct usb_mount found[8];
  expect(usb_mounts_read(&sources, found, 8) == 4, "each stick once, never the box disk");
  expect(!strcmp(found[0].device, "sdb1") && strstr(found[0].path, "/mnt/usb1"),
    "the vendor mount folder counts");
  expect(!strcmp(found[1].device, "sdc"), "a stick with no partition table counts");
  expect(!strcmp(found[2].device, "sdd1"), "a stick under /tmp counts");
  expect(!strcmp(found[3].device, "sdaa1"), "sdaa is not a part of sda");
  expect(usb_mounts_read(&sources, found, 1) == 1, "the limit holds");
}

static void test_folders(void) {
  const struct usb_mount_sources sources = test_sources();
  char folders[4][USB_MOUNT_PATH_LIMIT];
  expect(usb_mounts_folders(&sources, "Games", folders, 4) == 2 &&
    strstr(folders[0], "/mnt/usb1/Games") && strstr(folders[1], "/tmp/sdd1/Games"),
    "a real Games folder counts and a link to a folder does not");
}

static void test_pulled_out(void) {
  const struct usb_mount_sources sources = test_sources();
  pull_out("sdb1");
  char folders[4][USB_MOUNT_PATH_LIMIT];
  expect(usb_mounts_folders(&sources, "Games", folders, 4) == 1 &&
    strstr(folders[0], "/tmp/sdd1/Games"), "a stick that is out goes, even if it stays mounted");
}

static void test_whole_box_disk(void) {
  const struct usb_mount_sources sources = test_sources();
  char stick[PATH_TEXT * 2];
  snprintf(stick, sizeof stick, "/dev/sda %s/mnt/usb9 xfs rw 0 0\n/dev/sdc %s/mnt/usb2 vfat rw 0 0\n",
    root, root);
  write_mounts("/dev/sda", stick);
  pull_out("sda1");
  pull_out("sda2");
  plug_in("sda");
  struct usb_mount found[4];
  expect(usb_mounts_read(&sources, found, 4) == 1 && !strcmp(found[0].device, "sdc"),
    "a box disk with no partition table is never a stick");
  char devices[8][USB_MOUNT_DEVICE_LIMIT];
  const int count = usb_mounts_unmounted(&sources, devices, 8);
  int box_disk_listed = 0;
  for (int i = 0; i < count; i++) box_disk_listed |= !strcmp(devices[i], "sda");
  expect(count > 0 && !box_disk_listed, "a box disk with no partition table is not offered as a stick");
}

static void test_no_data_disk(void) {
  FILE *file = fopen(mounts_file, "w");
  fprintf(file, "/dev/sdd1 %s/tmp/sdd1 vfat rw 0 0\n", root);
  fclose(file);
  const struct usb_mount_sources sources = test_sources();
  struct usb_mount found[4];
  expect(usb_mounts_read(&sources, found, 4) == 0, "no list until the box disk is known");
  const struct usb_mount_sources missing = {"/nowhere/mounts", devices_folder, "/tmp/sda1"};
  expect(usb_mounts_read(&missing, found, 4) == 0, "no mounts file means no sticks");
}

int main(void) {
  if (!mkdtemp(root)) return 1;
  make_tree();
  write_stick_mounts();
  test_sticks();
  test_folders();
  test_pulled_out();
  test_whole_box_disk();
  test_no_data_disk();
  char command[PATH_TEXT];
  snprintf(command, sizeof command, "rm -rf %s", root);
  if (system(command)) expect(0, "clean up");
  if (failures) return 1;
  printf("usb mounts tests passed\n");
  return 0;
}
