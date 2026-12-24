/* Installs "/data/homebrew/Output mod" into RPCS3. Backs up anything it replaces, undoes on failure. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef __PROSPERO__
typedef struct { char pad[45]; char msg[3075]; } note_t;
int sceKernelSendNotificationRequest(int, note_t *, size_t, int);
#endif
#define KEY "PPU-a676783dac99edeaf06ec28d06868d3cb84cffb9:"
static char from_[4][1200], to_[4][1200], bak_[4][1200];
static int had_[4], done_[4], n_;

static void say(const char *fmt, ...) {
  char m[1500]; va_list a; va_start(a, fmt); vsnprintf(m, sizeof m, fmt, a); va_end(a); puts(m);
#ifdef __PROSPERO__
  note_t n; memset(&n, 0, sizeof n); snprintf(n.msg, sizeof n.msg, "MMR: %s", m);
  sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
#endif
}
static void die(const char *why, const char *what) {
  for (int i = n_ - 1; i >= 0; i--) {   /* undo */
    if (done_[i]) rename(to_[i], from_[i]);
    if (had_[i]) rename(bak_[i], to_[i]);
  }
  say("NOT INSTALLED: %s %s", why, what); exit(1);
}
static int exists(const char *p) { struct stat s; return !stat(p, &s); }
static void mkparents(const char *path) {
  char p[1200]; snprintf(p, sizeof p, "%s", path);
  for (char *s = p + 1; *s; s++) if (*s == '/') { *s = 0; if (mkdir(p, 0777) && errno != EEXIST) die("mkdir failed", p); *s = '/'; }
}
static char *slurp(const char *p) {
  FILE *f = fopen(p, "rb"); if (!f) die("Cannot read", p);
  char *b = calloc(1, 4 << 20); if (!b) die("Out of memory", "");
  size_t n = fread(b, 1, (4 << 20) - 1, f); b[n] = 0; fclose(f);
  if (n == (4 << 20) - 1) die("Config too large", p);
  return b;
}
/* same rules as merge_config() in install_mmr.py */
static void merge(const char *cfg, const char *frag, const char *out) {
  char *old = exists(cfg) ? slurp(cfg) : calloc(1, 1), *nw = slurp(frag);
  if (strncmp(nw, KEY, strlen(KEY))) die("Unexpected config fragment", frag);
  char *start = NULL, *end = NULL;
  for (char *l = old; l && *l; l = strchr(l, '\n'), l = l ? l + 1 : NULL) {
    size_t len = strcspn(l, "\r\n");
    if (!strncmp(l, KEY, strlen(KEY))) { if (start) die("Duplicate patch blocks in", cfg); start = l; continue; }
    if (!start || end) continue;
    if (((l[0] >= 'A' && l[0] <= 'Z') || (l[0] >= 'a' && l[0] <= 'z')) && len && memchr(l, ':', len)) { end = l; continue; }
    if (len > 4 && !strncmp(l, "    ", 4) && l[4] != ' ' && l[len-1] == ':') {
      const char *t = l + 4; if (*t == '"' || *t == '\'') t++;
      if (strncmp(t, "NCAA Basketball 10", 18)) die("Another game shares this patch block; merge by hand:", cfg);
    }
  }
  if (!end) end = old + strlen(old);
  FILE *f = fopen(out, "wb"); if (!f) die("Cannot write", out);
  size_t head = start ? (size_t)(start - old) : strlen(old), fl = strlen(nw);
  fwrite(old, 1, head, f);
  if (!start && head && old[head-1] != '\n') fputc('\n', f);
  fwrite(nw, 1, fl, f);
  if (fl && nw[fl-1] != '\n') fputc('\n', f);
  if (start) fputs(end, f);
  if (ferror(f) || fclose(f)) die("Write failed", out);
}
static void add(const char *a, const char *b, const char *backup, const char *name) {
  snprintf(from_[n_], 1200, "%s", a); snprintf(to_[n_], 1200, "%s", b);
  snprintf(bak_[n_], 1200, "%s/%s", backup, name); n_++;
}

int main(int argc, char **argv) {
  const char *out = argc > 2 ? argv[1] : "/data/homebrew/Output mod";
  const char *emu = argc > 2 ? argv[2] : "/data/homebrew/PPSA99303/rpcs3";
  char p[1200], a[1200], b[1200], backup[1200], user[16] = "00000001";

  snprintf(p, sizeof p, "%s/mmr_log.txt", out);
  if (!strstr(slurp(p), "DONE.")) die("Build is not finished:", p);
  snprintf(p, sizeof p, "%s/dev_hdd0/home", emu);
  DIR *d = opendir(p); if (!d) die("RPCS3 not found (run the game once first):", p);
  snprintf(a, sizeof a, "%s/%s", p, user);
  if (!exists(a)) {
    struct dirent *e; int found = 0;
    while ((e = readdir(d))) if (strlen(e->d_name) == 8 && strspn(e->d_name, "0123456789") == 8) { strcpy(user, e->d_name); found++; }
    if (found != 1) die("Could not pick the RPCS3 user in", p);
  }
  closedir(d);

  snprintf(backup, sizeof backup, "%s/MMR_Backups/%ld", emu, (long)time(NULL));
  snprintf(p, sizeof p, "%s/x", backup); mkparents(p);

  snprintf(a, sizeof a, "%s/dev_hdd0/game/BLUS30444", out);
  snprintf(b, sizeof b, "%s/dev_hdd0/game/BLUS30444", emu); add(a, b, backup, "GameData");
  snprintf(a, sizeof a, "%s/dev_hdd0/home/00000001/savedata/BLUS304440200", out);
  snprintf(b, sizeof b, "%s/dev_hdd0/home/%s/savedata/BLUS304440200", emu, user); add(a, b, backup, "Roster");
  snprintf(a, sizeof a, "%s/patches/BLUS30444_patch.yml", out);
  snprintf(b, sizeof b, "%s/patches/BLUS30444_patch.yml", emu); add(a, b, backup, "Patch");
  snprintf(a, sizeof a, "%s/config/patch_config.merged.yml", out);
  snprintf(b, sizeof b, "%s/config/patch_config.yml", emu); add(a, b, backup, "Config");
  snprintf(p, sizeof p, "%s/config/patch_config.BLUS30444.fragment.yml", out);
  merge(b, p, a);

  for (int i = 0; i < n_; i++) if (!exists(from_[i])) die("Missing (already moved?):", from_[i]);
  for (int i = 0; i < n_; i++) {
    mkparents(to_[i]);
    if (exists(to_[i])) { if (rename(to_[i], bak_[i])) die("Backup failed:", to_[i]); had_[i] = 1; }
    if (rename(from_[i], to_[i])) die("Move failed:", from_[i]);
    done_[i] = 1;
  }
  say("INSTALLED. Backups in %s", backup);
  return 0;
}
