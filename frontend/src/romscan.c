#include "romscan.h"
#include "systems.h"
#include "ports.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define SYS_MAX 128
#define KEY_MAX 32
#define TITLE_MAX 64
#define ROM_NAME_MAX 96
#define PATH_MAX_R 512

typedef struct {
    char name[ROM_NAME_MAX];
    char path[PATH_MAX_R];
    const char *core;   /* per-entry RetroArch core (Ports); NULL = the system's own */
    int script;         /* 1 = a card .sh from Roms/PORTS (always listed, the owner A 2026-11-16) */
} rom_t;

typedef struct {
    char key[KEY_MAX];
    char title[TITLE_MAX];
    int begin;
    int count;
} sys_t;

static sys_t g_sys[SYS_MAX];
static int g_nsys;
/* Grows as needed: the owner's card has well over 10,000 ROMs across 50+ folders, so a fixed
   cap silently dropped whole systems (scan order decided which). */
static rom_t *g_rom;
static int g_nrom;
static int g_cap;

/* Room for one more ROM at index i. Returns 0 on success, -1 if out of memory. */
void romscan_free(void) { free(g_rom); g_rom = NULL; g_cap = 0; g_nrom = 0; g_nsys = 0; }
int romscan_rom_capacity(void) { return g_cap; }

/* Make room for index i. Doubles until it fits: a cache load asks for all its ROMs at once
   (device crash 2026-11-16: one doubling gave 1024 entries for 4000+ cached ROMs). */
static int rom_reserve(int i) {
    if (i < 0) return -1;
    if (i < g_cap) return 0;
    int cap = g_cap ? g_cap : 1024;
    while (cap <= i) {
        if (cap > (1 << 24)) return -1;   /* 16M ROMs: something is wrong */
        cap *= 2;
    }
    rom_t *grown = realloc(g_rom, (size_t)cap * sizeof(rom_t));
    if (!grown) return -1;
    g_rom = grown;
    g_cap = cap;
    return 0;
}

static const struct { const char *key; const char *title; } titles[] = {
    { "GBA", "Game Boy Advance" }, { "GB", "Game Boy" }, { "GBC", "Game Boy Color" },
    { "NES", "NES" }, { "SNES", "Super Nintendo" }, { "MD", "Mega Drive" },
    { "PS1", "PlayStation" }, { "PCSX", "PlayStation" }, { "PSP", "PSP" },
    { "NDS", "Nintendo DS" }, { "FC", "Famicom" }, { "SFC", "Super Famicom" },
    { "SMS", "Master System" }, { "PCE", "PC Engine" }, { "WS", "WonderSwan" },
    { "NGP", "Neo Geo Pocket" }, { "GBA_DGE", "Game Boy Advance" },
    { "GBC_DGE", "Game Boy Color" }, { "MD_DGE", "Mega Drive" },
    { "GG", "Game Gear" }, { "PCECD", "PC Engine CD" }, { "NEOGEO", "Neo Geo" },
    { "FBNEO", "FinalBurn Neo" }, { "CPS1", "CPS-1" }, { "CPS2", "CPS-2" }, { "CPS3", "CPS-3" },
    { "MAME", "MAME (Arcade)" },
    { "A2600", "Atari 2600" }, { "A5200", "Atari 5200" }, { "A7800", "Atari 7800" },
    { "A800", "Atari 800" }, { "LYNX", "Atari Lynx" }, { "ATARIST", "Atari ST" },
    { "AMIGA", "Amiga" }, { "C64", "Commodore 64" }, { "VIC20", "Commodore VIC-20" },
    { "MSX", "MSX" }, { "DOS", "DOS" }, { "SCUMMVM", "ScummVM" }, { "EASYRPG", "EasyRPG" },
    { "ONS", "ONScripter" }, { "FDS", "Famicom Disk System" }, { "GW", "Game & Watch" },
    { "POKE", "Pokemon Mini" }, { "VB", "Virtual Boy" }, { "PICO", "PICO-8" },
    { "SEGA32X", "Sega 32X" }, { "MDCD", "Mega CD" }, { "SATURN", "Saturn" },
    { "N64", "Nintendo 64" }, { "DREAMCAST", "Dreamcast" }, { "NAOMI", "NAOMI" },
    { "ATOMISWAVE", "Atomiswave" }, { "NEOCD", "Neo Geo CD" }, { "PORTS", "Ports" },
};

/* Folder name on the card -> systems-table key, used only when the folder
   name itself is not already a key. Not verified against the owner's card listing. */
static const struct { const char *folder; const char *key; } aliases[] = {
    /* PS goes to RetroArch pcsx_rearmed: the standalone PCSX launch dropped
       straight back to the menu on the device (2026-11-11). NEOGEO is the
       arcade system with its own table entry, not Neo Geo Pocket. */
    { "PS", "PS1" }, { "PSX", "PS1" }, { "GENESIS", "MD" }, { "MEGADRIVE", "MD" },
    { "NGPC", "NGP" }, { "WSC", "WS" },
};

static void copy_trunc(char *dst, size_t n, const char *src) {
    size_t i = 0;
    if (n == 0) return;
    while (i + 1 < n && src[i]) { dst[i] = src[i]; i++; }
    dst[i] = '\0';
}

/* Returns 0 if a + "/" + b fits. No snprintf, so -Wformat-truncation stays quiet. */
static int join2(char *dst, size_t n, const char *a, const char *b) {
    size_t la = strlen(a), lb = strlen(b);
    if (la + 1 + lb + 1 > n) return -1;
    memcpy(dst, a, la);
    dst[la] = '/';
    memcpy(dst + la + 1, b, lb + 1);
    return 0;
}

static int icmp(const char *a, const char *b) {
    while (*a && *b) {
        int d = tolower((unsigned char)*a) - tolower((unsigned char)*b);
        if (d) return d;
        a++; b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static const char *title_for(const char *key) {
    const char *label = systems_label(key);   /* ReduxOS: systems.tsv names it */
    if (label) return label;
    for (size_t i = 0; i < sizeof titles / sizeof titles[0]; i++)
        if (strcmp(titles[i].key, key) == 0) return titles[i].title;
    return key;
}

static const char *key_for_folder(const char *folder) {
    if (systems_lookup(folder)) return folder;
    for (size_t i = 0; i < sizeof aliases / sizeof aliases[0]; i++)
        if (icmp(aliases[i].folder, folder) == 0 && systems_lookup(aliases[i].key))
            return aliases[i].key;
    return NULL;
}

static int skipped_ext(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name) return 0;
    static const char *skip[] = {
        "png", "jpg", "jpeg", "gif", "bmp", "txt", "nfo", "xml", "sav", "srm",
        "state", "rtc", "cfg", "ini", "dat", "cht", "ips", "bps", "db", "svg",
        "log", "sh", "json", "md", "sbi", "m3u8"
    };
    for (size_t i = 0; i < sizeof skip / sizeof skip[0]; i++)
        if (icmp(dot + 1, skip[i]) == 0) return 1;
    return 0;
}

/* ReduxOS: systems.tsv lists the extensions each system accepts, so only those are games (a Genesis
   .md is a game there, not a readme). Without a list (stock, desktop), the skip list above decides. */
static int ext_listed(const char *key, const char *name) {
    const char *exts = systems_exts(key);
    if (!exts || !exts[0]) return !skipped_ext(name);
    const char *dot = strrchr(name, '.');
    if (!dot || dot == name) return 0;
    size_t ln = strlen(dot + 1);
    for (const char *e = exts; *e; ) {
        size_t k = strcspn(e, ";");
        if (k == ln) {
            size_t i = 0;
            while (i < k && tolower((unsigned char)e[i]) == tolower((unsigned char)dot[1 + i])) i++;
            if (i == k) return 1;
        }
        e += k;
        if (*e == ';') e++;
    }
    return 0;
}

static void display_name(char *dst, size_t n, const char *file) {
    copy_trunc(dst, n, file);
    char *dot = strrchr(dst, '.');
    if (dot && dot != dst) *dot = '\0';
}

static int is_dir(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int cmp_rom(const void *a, const void *b) {
    return icmp(((const rom_t *)a)->name, ((const rom_t *)b)->name);
}

static int cmp_sys(const void *a, const void *b) {
    return icmp(((const sys_t *)a)->title, ((const sys_t *)b)->title);
}

/* Read one system directory. Returns how many ROMs were appended. */
static int scan_dir(const char *dirpath, int begin, const char *key) {
    DIR *d = opendir(dirpath);
    if (!d) return 0;
    int n = 0;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.') continue;
        if (!ext_listed(key, de->d_name)) continue;
        if (rom_reserve(begin + n) != 0) break;
        char path[PATH_MAX_R];
        if (join2(path, sizeof path, dirpath, de->d_name) != 0) continue;
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        rom_t *r = &g_rom[begin + n];
        display_name(r->name, sizeof r->name, de->d_name);
        copy_trunc(r->path, sizeof r->path, path);
        r->core = NULL;
        r->script = 0;
        n++;
    }
    closedir(d);
    if (n > 1) qsort(g_rom + begin, (size_t)n, sizeof(rom_t), cmp_rom);
    return n;
}

/* PORTS: rows from the known-ports table whose data file exists, plus every other top-level
   .sh in the folder (below; always, the owner A 2026-11-16). */
static int scan_ports(const char *dirpath, int begin) {
    int n = 0;
#ifndef REDUX_PLATFORM_MAINLINE   /* the known-ports table names stock data paths; ReduxOS runs .sh only */
    for (int i = 0; i < ports_count(); i++) {
        const port_t *p = ports_get(i);
        char path[PATH_MAX_R];
        struct stat st;
        if (join2(path, sizeof path, dirpath, p->data) != 0) continue;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (rom_reserve(begin + n) != 0) break;
        rom_t *r = &g_rom[begin + n];
        copy_trunc(r->name, sizeof r->name, p->name);
        copy_trunc(r->path, sizeof r->path, path);
        r->core = p->core;
        r->script = 0;
        n++;
    }
#endif
    /* Every other top-level .sh (third-party ports, PortMaster), always (the owner A, 2026-11-16). A
       script named like a known port is skipped: the table already starts that port. */
    {
        DIR *d = opendir(dirpath);
        struct dirent *de;
        while (d && (de = readdir(d)) != NULL) {
            const char *dot = strrchr(de->d_name, '.');
            if (de->d_name[0] == '.' || !dot || icmp(dot, ".sh") != 0) continue;
            char name[ROM_NAME_MAX], path[PATH_MAX_R];
            struct stat st;
            display_name(name, sizeof name, de->d_name);
            int known = 0;
#ifndef REDUX_PLATFORM_MAINLINE
            for (int i = 0; i < ports_count(); i++)
                if (icmp(ports_get(i)->name, name) == 0) known = 1;
#endif
            if (known) continue;
            if (join2(path, sizeof path, dirpath, de->d_name) != 0) continue;
            if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
            if (rom_reserve(begin + n) != 0) break;
            rom_t *r = &g_rom[begin + n];
            copy_trunc(r->name, sizeof r->name, name);
            copy_trunc(r->path, sizeof r->path, path);
            r->core = NULL;
            r->script = 1;
            n++;
        }
        if (d) closedir(d);
    }
    if (n > 1) qsort(g_rom + begin, (size_t)n, sizeof(rom_t), cmp_rom);
    return n;
}

/* One system folder found on one card. */
typedef struct {
    char key[KEY_MAX];
    char path[PATH_MAX_R];
} found_t;

#define FOUND_MAX (SYS_MAX * ROMSCAN_ROOTS_MAX)

void romscan_load_roots(const char *const *roots, int nroots) {
    g_nsys = 0;
    g_nrom = 0;
    static found_t found[FOUND_MAX];
    int nfound = 0;
    for (int r = 0; r < nroots && r < ROMSCAN_ROOTS_MAX; r++) {
        const char *root = roots[r];
        if (!root || !root[0]) continue;
        DIR *d = opendir(root);          /* read-only; never created here. Missing card: skipped */
        if (!d) continue;
        struct dirent *de;
        while ((de = readdir(d)) != NULL && nfound < FOUND_MAX) {
            if (de->d_name[0] == '.') continue;
            const char *key = key_for_folder(de->d_name);
            if (!key) continue;
            found_t *f = &found[nfound];
            if (join2(f->path, sizeof f->path, root, de->d_name) != 0) continue;
            if (!is_dir(f->path)) continue;
            copy_trunc(f->key, sizeof f->key, key);
            nfound++;
        }
        closedir(d);
    }
    /* One system per key: TF1 and TF2 folders (and alias folders such as PS and PSX)
       merge into one list, sorted by name. Each ROM keeps its own full path. */
    for (int i = 0; i < nfound && g_nsys < SYS_MAX; i++) {
        if (!found[i].key[0]) continue;
        int begin = g_nrom, n = 0;
        for (int j = i; j < nfound; j++) {
            if (strcmp(found[j].key, found[i].key) != 0) continue;
            n += strcmp(found[i].key, "PORTS") == 0 ? scan_ports(found[j].path, begin + n)
                                                     : scan_dir(found[j].path, begin + n, found[i].key);
            if (j != i) found[j].key[0] = '\0';
        }
        if (n > 1) qsort(g_rom + begin, (size_t)n, sizeof(rom_t), cmp_rom);
        if (n <= 0) { found[i].key[0] = '\0'; continue; }
        sys_t *sy = &g_sys[g_nsys++];
        copy_trunc(sy->key, sizeof sy->key, found[i].key);
        copy_trunc(sy->title, sizeof sy->title, title_for(found[i].key));
        sy->begin = begin;
        sy->count = n;
        g_nrom += n;
        found[i].key[0] = '\0';
    }
    if (g_nsys > 1) qsort(g_sys, (size_t)g_nsys, sizeof(sys_t), cmp_sys);
}

void romscan_load(const char *root) {
    romscan_load_roots(&root, 1);
}

/* ---- Scan cache (#185 finding 5) ----------------------------------------------------------
   Redux is a new process after every game or app, so it used to rescan both cards each time.
   The result is kept in RAM (/tmp, gone at reboot) with a signature: every root and every
   system folder in it, with its modification time. Adding, removing or renaming a ROM in a
   system folder, adding a folder, or swapping TF2 changes the signature and forces a scan.
   (Files added inside a PORTS subfolder alone don't change it; the next reboot rescans.) */
#define CACHE_MAGIC "RDXRS1\n"
#ifdef REDUX_PLATFORM_STOCK
static const char *g_cache = "/tmp/redux-romscan.cache";
#else
static const char *g_cache;   /* desktop: off unless a test sets it */
#endif
void romscan_set_cache_path(const char *path) { g_cache = path; }

/* Card picker (the owner, 2026-11-16: "Card selection is preferred like stock OS offers").
   g_card -1 = all roots merged (one card, REDUX_ROMS, desktop); 0 = TF1; 1 = TF2.
   Each card has its own cache file (<cache>.tf1 / .tf2). */
#ifdef REDUX_PLATFORM_STOCK
static const char *g_card_root[2] = { ROMSCAN_TF1, ROMSCAN_TF2 };
#else
static const char *g_card_root[2];   /* desktop: no cards unless a test sets them */
#endif
static int g_card = -1;
void romscan_set_card_roots(const char *tf1, const char *tf2) { g_card_root[0] = tf1; g_card_root[1] = tf2; }

static char g_cache_file[PATH_MAX_R];
static const char *cache_file(void) {
    if (!g_cache) return NULL;
    if (g_card < 0) return g_cache;
    snprintf(g_cache_file, sizeof g_cache_file, "%s.tf%d", g_cache, g_card + 1);
    return g_cache_file;
}

/* 1 if this root holds at least one system folder (a cheap readdir, no ROM scan). */
static int root_has_systems(const char *root) {
    if (!root || !root[0]) return 0;
    DIR *d = opendir(root);
    if (!d) return 0;
    struct dirent *de;
    int found = 0;
    while (!found && (de = readdir(d)) != NULL) {
        if (de->d_name[0] == '.' || !key_for_folder(de->d_name)) continue;
        char path[PATH_MAX_R];
        if (join2(path, sizeof path, root, de->d_name) == 0 && is_dir(path)) found = 1;
    }
    closedir(d);
    return found;
}

int romscan_card_count(void) {
    const char *env = getenv("REDUX_ROMS");
    if (env && env[0]) return 0;
    return root_has_systems(g_card_root[0]) + root_has_systems(g_card_root[1]);
}

int romscan_card(void) { return g_card; }

static int sig_add(char *sig, size_t n, size_t *len, const char *path) {
    struct stat st;
    if (stat(path, &st) != 0) return 0;
    int w = snprintf(sig + *len, n - *len, "%s:%ld.%ld;", path, (long)st.st_mtim.tv_sec,
                     (long)st.st_mtim.tv_nsec);
    if (w < 0 || (size_t)w >= n - *len) return -1;
    *len += (size_t)w;
    return 0;
}

/* Returns the signature length, or -1 if it didn't fit (then no cache is used). */
static long signature(const char *const *roots, int nroots, char *sig, size_t n) {
    size_t len = 0;
    sig[0] = '\0';
    for (int r = 0; r < nroots; r++) {
        if (!roots[r] || !roots[r][0]) continue;
        if (sig_add(sig, n, &len, roots[r]) != 0) return -1;
        DIR *d = opendir(roots[r]);
        if (!d) continue;
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (de->d_name[0] == '.' || !key_for_folder(de->d_name)) continue;
            char path[PATH_MAX_R];
            if (join2(path, sizeof path, roots[r], de->d_name) != 0) continue;
            if (sig_add(sig, n, &len, path) != 0) { closedir(d); return -1; }
        }
        closedir(d);
    }
    return (long)len;
}

static int port_index(const char *core) {
    for (int i = 0; core && i < ports_count(); i++)
        if (ports_get(i)->core == core) return i;
    return -1;
}

static void cache_write(const char *sig, long siglen) {
    const char *file = cache_file();
    if (!file || siglen < 0) return;
    char tmp[PATH_MAX_R];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", file) >= (int)sizeof tmp) return;
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    int ok = fputs(CACHE_MAGIC, f) >= 0
          && fwrite(&siglen, sizeof siglen, 1, f) == 1
          && fwrite(sig, 1, (size_t)siglen, f) == (size_t)siglen
          && fwrite(&g_nsys, sizeof g_nsys, 1, f) == 1
          && fwrite(g_sys, sizeof(sys_t), (size_t)g_nsys, f) == (size_t)g_nsys
          && fwrite(&g_nrom, sizeof g_nrom, 1, f) == 1;
    for (int i = 0; ok && i < g_nrom; i++) {
        int pi = port_index(g_rom[i].core);
        ok = fwrite(g_rom[i].name, sizeof g_rom[i].name, 1, f) == 1
          && fwrite(g_rom[i].path, sizeof g_rom[i].path, 1, f) == 1
          && fwrite(&pi, sizeof pi, 1, f) == 1
          && fwrite(&g_rom[i].script, sizeof g_rom[i].script, 1, f) == 1;
    }
    if (fclose(f) != 0) ok = 0;
    if (ok) rename(tmp, file); else remove(tmp);
}

/* Loads the cache if its signature matches the cards as they are now. 1 = loaded. */
static int cache_read(const char *sig, long siglen) {
    const char *file = cache_file();
    if (!file || siglen < 0) return 0;
    FILE *f = fopen(file, "rb");
    if (!f) return 0;
    char magic[sizeof CACHE_MAGIC];
    long len = -1;
    int ok = fread(magic, 1, sizeof CACHE_MAGIC - 1, f) == sizeof CACHE_MAGIC - 1
          && memcmp(magic, CACHE_MAGIC, sizeof CACHE_MAGIC - 1) == 0
          && fread(&len, sizeof len, 1, f) == 1 && len == siglen;
    char *old = ok ? malloc((size_t)len + 1) : NULL;
    ok = ok && old && fread(old, 1, (size_t)len, f) == (size_t)len && memcmp(old, sig, (size_t)len) == 0;
    free(old);
    int nsys = 0, nrom = 0;
    ok = ok && fread(&nsys, sizeof nsys, 1, f) == 1 && nsys >= 0 && nsys <= SYS_MAX
            && fread(g_sys, sizeof(sys_t), (size_t)nsys, f) == (size_t)nsys
            && fread(&nrom, sizeof nrom, 1, f) == 1 && nrom >= 0
            && (nrom == 0 || rom_reserve(nrom - 1) == 0);
    for (int i = 0; ok && i < nrom; i++) {
        int pi = -1;
        ok = fread(g_rom[i].name, sizeof g_rom[i].name, 1, f) == 1
          && fread(g_rom[i].path, sizeof g_rom[i].path, 1, f) == 1
          && fread(&pi, sizeof pi, 1, f) == 1
          && fread(&g_rom[i].script, sizeof g_rom[i].script, 1, f) == 1;
        g_rom[i].name[sizeof g_rom[i].name - 1] = '\0';
        g_rom[i].path[sizeof g_rom[i].path - 1] = '\0';
        g_rom[i].core = (ok && pi >= 0 && pi < ports_count()) ? ports_get(pi)->core : NULL;
    }
    for (int s = 0; ok && s < nsys; s++)
        ok = g_sys[s].begin >= 0 && g_sys[s].count >= 0 && g_sys[s].begin + g_sys[s].count <= nrom;
    fclose(f);
    if (!ok) { g_nsys = 0; g_nrom = 0; return 0; }
    g_nsys = nsys;
    g_nrom = nrom;
    return 1;
}

int romscan_load_roots_cached(const char *const *roots, int nroots, int scan_if_stale) {
    static char sig[65536];
    long len = signature(roots, nroots, sig, sizeof sig);
    if (cache_read(sig, len)) return 1;
    if (!scan_if_stale) return 0;
    romscan_load_roots(roots, nroots);
    cache_write(sig, len);
    return 0;
}

#if !defined(REDUX_PLATFORM_STOCK) && !defined(REDUX_PLATFORM_MAINLINE)
/* Zero-byte names, not games. Lives in /tmp so nothing ROM-like is committed.
   The five names are the F0 ROM mock-up, in alphabetical order. */
static void ensure_fixture(char *out, size_t n) {
    const char *root = "/tmp/redux-rom-fixture";
    copy_trunc(out, n, root);
    mkdir(root, 0755);
    char dir[PATH_MAX_R];
    if (join2(dir, sizeof dir, root, "GBA") != 0) return;
    mkdir(dir, 0755);
    static const char *names[] = {
        "Advance Wars.gba", "Fire Emblem.gba", "Golden Sun.gba",
        "Metroid Fusion.gba", "Pokemon Emerald.gba"
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        char path[PATH_MAX_R];
        if (join2(path, sizeof path, dir, names[i]) != 0) continue;
        FILE *f = fopen(path, "a");   /* create if missing; do not truncate a real file */
        if (f) fclose(f);
    }
}
#endif

int romscan_use_card(int card, int scan_if_stale) {
    if (card < 0 || card > 1 || !g_card_root[card]) return -1;
    g_card = card;
    const char *roots[1] = { g_card_root[card] };
    return romscan_load_roots_cached(roots, 1, scan_if_stale);
}

int romscan_init_cached(void) {
    const char *env = getenv("REDUX_ROMS");
    if (env && env[0]) return 0;   /* an override root: always scan */
#ifdef REDUX_PLATFORM_STOCK
    g_card = -1;
    static const char *const stock_roots[] = { ROMSCAN_TF1, ROMSCAN_TF2 };
    return romscan_load_roots_cached(stock_roots, 2, 0);
#else
    return 0;
#endif
}

void romscan_init(void) {
    g_card = -1;
    const char *env = getenv("REDUX_ROMS");
    if (env && env[0]) {
        /* One root, or several separated by ':' (TF1 first). */
        static char buf[PATH_MAX_R * ROMSCAN_ROOTS_MAX];
        const char *roots[ROMSCAN_ROOTS_MAX];
        int n = 0;
        copy_trunc(buf, sizeof buf, env);
        for (char *p = buf; p && *p && n < ROMSCAN_ROOTS_MAX; ) {
            roots[n++] = p;
            p = strchr(p, ':');
            if (p) *p++ = '\0';
        }
        romscan_load_roots(roots, n);
        return;
    }
#ifdef REDUX_PLATFORM_STOCK
    static const char *const stock_roots[] = { ROMSCAN_TF1, ROMSCAN_TF2 };
    romscan_load_roots_cached(stock_roots, 2, 1);   /* scans (cards changed) and saves the cache */
#elif defined(REDUX_PLATFORM_MAINLINE)
    /* ReduxOS: one games root, /roms (TF2 when present; docs/games-card.md in the ReduxOS repo). */
    static const char *const mainline_roots[] = { "/roms" };
    romscan_load_roots(mainline_roots, 1);
#else
    char root[PATH_MAX_R];
    ensure_fixture(root, sizeof root);
    romscan_load(root);
#endif
}

int romscan_systems(void) { return g_nsys; }
const char *romscan_key(int sys) {
    return (sys >= 0 && sys < g_nsys) ? g_sys[sys].key : "";
}
const char *romscan_title(int sys) {
    return (sys >= 0 && sys < g_nsys) ? g_sys[sys].title : "";
}
int romscan_index_of(const char *key) {
    for (int i = 0; i < g_nsys; i++)
        if (strcmp(g_sys[i].key, key) == 0) return i;
    return 0;
}
int romscan_roms(int sys) {
    return (sys >= 0 && sys < g_nsys) ? g_sys[sys].count : 0;
}
const char *romscan_rom_name(int sys, int rom) {
    if (sys < 0 || sys >= g_nsys || rom < 0 || rom >= g_sys[sys].count) return "";
    return g_rom[g_sys[sys].begin + rom].name;
}
const char *romscan_rom_path(int sys, int rom) {
    if (sys < 0 || sys >= g_nsys || rom < 0 || rom >= g_sys[sys].count) return "";
    return g_rom[g_sys[sys].begin + rom].path;
}
const char *romscan_rom_core(int sys, int rom) {
    if (sys < 0 || sys >= g_nsys || rom < 0 || rom >= g_sys[sys].count) return NULL;
    return g_rom[g_sys[sys].begin + rom].core;
}
int romscan_rom_is_script(int sys, int rom) {
    if (sys < 0 || sys >= g_nsys || rom < 0 || rom >= g_sys[sys].count) return 0;
    return g_rom[g_sys[sys].begin + rom].script;
}
