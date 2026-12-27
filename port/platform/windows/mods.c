// Mods on the PC, as in the Android app (app/.../Mods.java and Vcdiff.java): a mod is an .xdelta patch (VCDIFF,
// RFC 3284, as xdelta3 makes it: the default code table, sections compressed with LZMA or not) applied to the
// player's ROM once, kept as mods/<name>.nds. The game is started on the original ROM with the mod's files merged in
// (mod2.nds): the files the mod changes are appended and their FAT entries point there, the mod's new files (CTGP
// Nitro's courses) follow with a table of their paths that port/platform/card.c reads.
#include "pc.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <windows.h>

#include "xz.h"

// ---------------------------------------------------------------------------------------------------- VCDIFF
static uint8_t s_type[2][256], s_size[2][256], s_mode[2][256];

static void code_set(int code, int t1, int s1, int m1, int t2, int s2, int m2) {
    s_type[0][code] = (uint8_t) t1, s_size[0][code] = (uint8_t) s1, s_mode[0][code] = (uint8_t) m1;
    s_type[1][code] = (uint8_t) t2, s_size[1][code] = (uint8_t) s2, s_mode[1][code] = (uint8_t) m2;
}

static void code_table(void) {
    static int done;
    if (done) return;
    done = 1;
    int i = 0;
    code_set(i++, 3, 0, 0, 0, 0, 0);
    for (int sz = 0; sz < 18; sz++) code_set(i++, 1, sz, 0, 0, 0, 0);
    for (int m = 0; m < 9; m++) {
        code_set(i++, 2, 0, m, 0, 0, 0);
        for (int sz = 4; sz <= 18; sz++) code_set(i++, 2, sz, m, 0, 0, 0);
    }
    for (int m = 0; m < 6; m++)
        for (int asz = 1; asz <= 4; asz++)
            for (int csz = 4; csz <= 6; csz++) code_set(i++, 1, asz, 0, 2, csz, m);
    for (int m = 6; m < 9; m++)
        for (int asz = 1; asz <= 4; asz++) code_set(i++, 1, asz, 0, 2, 4, m);
    for (int m = 0; m < 9; m++) code_set(i++, 2, 4, m, 1, 1, 0);
}

typedef struct {
    FILE *f;
    int eof;
} In;

static int in_byte(In *in) {
    int c = fgetc(in->f);
    if (c == EOF) in->eof = 1;
    return c == EOF ? 0 : c;
}

static uint64_t in_varint(In *in) {
    uint64_t v = 0;
    for (int n = 0; n < 10; n++) {
        int c = in_byte(in);
        v = v << 7 | (uint64_t) (c & 0x7f);
        if (!(c & 0x80) || in->eof) break;
    }
    return v;
}

static uint64_t buf_varint(const uint8_t *b, size_t len, size_t *p) {
    uint64_t v = 0;
    while (*p < len) {
        int c = b[(*p)++];
        v = v << 7 | (uint64_t) (c & 0x7f);
        if (!(c & 0x80)) break;
    }
    return v;
}

// One section of a window: raw, or LZMA (xdelta3's secondary compression 2: its size, then an .xz stream).
static uint8_t *section(In *in, size_t len, int compressed, int secondary, size_t *out_len, const char **err) {
    uint8_t *raw = malloc(len ? len : 1);
    if (!raw || fread(raw, 1, len, in->f) != len) {
        free(raw);
        *err = "the patch is damaged";
        return NULL;
    }
    if (!compressed) {
        *out_len = len;
        return raw;
    }
    if (secondary != 2) {
        free(raw);
        *err = "this patch's compression is not supported (use LZMA or none)";
        return NULL;
    }
    size_t p = 0;
    size_t size = (size_t) buf_varint(raw, len, &p);
    uint8_t *out = malloc(size ? size : 1);
    struct xz_dec *dec = xz_dec_init(XZ_SINGLE, 0);
    struct xz_buf b = {raw + p, 0, len - p, out, 0, size};
    enum xz_ret r = dec && out ? xz_dec_run(dec, &b) : XZ_MEM_ERROR;
    if (dec) xz_dec_end(dec);
    free(raw);
    if (r != XZ_STREAM_END || b.out_pos != size) {
        free(out);
        *err = "the patch is damaged";
        return NULL;
    }
    *out_len = size;
    return out;
}

const char *pc_vcdiff_apply(const char *source_path, const char *patch_path, const char *out_path) {
    code_table();
    const char *err = NULL;
    FILE *src = _wfopen(pc_wide(source_path), L"rb"), *pf = _wfopen(pc_wide(patch_path), L"rb"),
         *out = _wfopen(pc_wide(out_path), L"w+b");
    uint8_t *t = NULL, *seg = NULL, *data = NULL, *inst = NULL, *addr = NULL;
    size_t tcap = 0;
    if (!src || !pf || !out) {
        err = !src ? "cannot read the ROM" : !pf ? "cannot read the patch" : "cannot write the mod";
        goto done;
    }
    In in = {pf, 0};
    int m0 = in_byte(&in), m1 = in_byte(&in), m2 = in_byte(&in);
    in_byte(&in);
    if (m0 != 0xd6 || m1 != 0xc3 || m2 != 0xc4) {
        err = "not an xdelta patch";
        goto done;
    }
    int hdr = in_byte(&in), secondary = 0;
    if (hdr & 1) secondary = in_byte(&in);
    if (hdr & 2) {
        err = "patches with their own code table are not supported";
        goto done;
    }
    if (hdr & 4) {
        uint64_t n = in_varint(&in);
        fseek(pf, (long) n, SEEK_CUR);
    }
    for (;;) {
        int wi = fgetc(pf);
        if (wi == EOF) break;
        uint64_t ssz = 0, spos = 0;
        if (wi & 3) {
            ssz = in_varint(&in);
            spos = in_varint(&in);
        }
        in_varint(&in); // the delta encoding's length
        size_t tlen = (size_t) in_varint(&in);
        int di = in_byte(&in);
        size_t dl = (size_t) in_varint(&in), il = (size_t) in_varint(&in), al = (size_t) in_varint(&in);
        if (wi & 4) fseek(pf, 4, SEEK_CUR); // Adler-32 of the window
        if (in.eof || ssz > (256u << 20) || tlen > (256u << 20)) {
            err = "the patch is damaged";
            goto done;
        }
        size_t dlen, ilen, alen;
        free(data), free(inst), free(addr);
        data = inst = addr = NULL;
        if (!(data = section(&in, dl, di & 1, secondary, &dlen, &err))) goto done;
        if (!(inst = section(&in, il, di & 2, secondary, &ilen, &err))) goto done;
        if (!(addr = section(&in, al, di & 4, secondary, &alen, &err))) goto done;
        // The source segment: from the ROM, or from what has been written (VCD_TARGET).
        free(seg);
        seg = malloc(ssz ? ssz : 1);
        if (ssz) {
            FILE *from = (wi & 1) ? src : out;
            long keep = ftell(out);
            fseek(from, (long) spos, SEEK_SET);
            if (fread(seg, 1, ssz, from) != ssz) {
                err = "the patch is not for this ROM";
                goto done;
            }
            fseek(out, keep, SEEK_SET);
        }
        if (tcap < tlen) {
            free(t);
            t = malloc(tcap = tlen);
        }
        size_t tp = 0, dp = 0, ip = 0, ap = 0;
        uint32_t recent[4] = {0}, same[768] = {0};
        int ni = 0;
        while (ip < ilen) {
            int code = inst[ip++];
            for (int half = 0; half < 2; half++) {
                int typ = s_type[half][code], mode = s_mode[half][code];
                size_t size = s_size[half][code];
                if (!typ) continue;
                if (!size) size = (size_t) buf_varint(inst, ilen, &ip);
                if (tp + size > tlen) {
                    err = "the patch is damaged";
                    goto done;
                }
                if (typ == 1) { // ADD
                    if (dp + size > dlen) {
                        err = "the patch is damaged";
                        goto done;
                    }
                    memcpy(t + tp, data + dp, size);
                    dp += size, tp += size;
                } else if (typ == 3) { // RUN
                    memset(t + tp, dp < dlen ? data[dp] : 0, size);
                    dp++, tp += size;
                } else { // COPY
                    uint32_t here = (uint32_t) (ssz + tp), a;
                    if (mode == 0) a = (uint32_t) buf_varint(addr, alen, &ap);
                    else if (mode == 1) a = here - (uint32_t) buf_varint(addr, alen, &ap);
                    else if (mode < 6) a = recent[mode - 2] + (uint32_t) buf_varint(addr, alen, &ap);
                    else a = same[(mode - 6) * 256 + (ap < alen ? addr[ap++] : 0)];
                    recent[ni] = a;
                    ni = (ni + 1) & 3;
                    same[a % 768] = a;
                    for (size_t k = 0; k < size; k++) {
                        size_t q = a + k;
                        t[tp++] = q < ssz ? seg[q] : t[q - ssz];
                    }
                }
            }
        }
        if (tp != tlen) {
            err = "the patch is damaged";
            goto done;
        }
        fwrite(t, 1, tlen, out);
    }
done:
    free(t), free(seg), free(data), free(inst), free(addr);
    if (src) fclose(src);
    if (pf) fclose(pf);
    if (out) fclose(out);
    if (err) _wremove(pc_wide(out_path));
    return err;
}

// ------------------------------------------------------------------------------------------------ the ROM's files
static uint32_t rd32(FILE *f, long at) {
    uint8_t b[4] = {0};
    fseek(f, at, SEEK_SET);
    if (fread(b, 1, 4, f) != 4) return 0;
    return (uint32_t) b[0] | (uint32_t) b[1] << 8 | (uint32_t) b[2] << 16 | (uint32_t) b[3] << 24;
}
static uint16_t rd16(FILE *f, long at) {
    uint8_t b[2] = {0};
    fseek(f, at, SEEK_SET);
    if (fread(b, 1, 2, f) != 2) return 0;
    return (uint16_t) (b[0] | b[1] << 8);
}

typedef struct {
    char path[256];
    int id;
} FsEntry;

typedef struct {
    FsEntry *e;
    int n, cap;
    uint32_t fat, fnt;
} Fs;

static void fs_walk(FILE *f, Fs *fs, int dir, const char *prefix, int depth) {
    if (depth > 32) return;
    long entry = (long) fs->fnt + (dir & 0xfff) * 8L;
    long p = (long) fs->fnt + (long) rd32(f, entry);
    int id = rd16(f, entry + 4);
    for (;;) {
        fseek(f, p, SEEK_SET);
        int len = fgetc(f);
        p++;
        if (len <= 0) break;
        char name[128];
        int n = len & 0x7f;
        if (fread(name, 1, (size_t) n, f) != (size_t) n) break;
        name[n] = 0;
        p += n;
        char full[256];
        snprintf(full, sizeof(full), "%s%s", prefix, name);
        if (len & 0x80) {
            int sub = rd16(f, p);
            p += 2;
            char pre[256];
            snprintf(pre, sizeof(pre), "%s/", full);
            fs_walk(f, fs, sub, pre, depth + 1);
        } else {
            if (fs->n == fs->cap) fs->e = realloc(fs->e, sizeof(FsEntry) * (size_t) (fs->cap = fs->cap * 2 + 256));
            snprintf(fs->e[fs->n].path, sizeof(fs->e[fs->n].path), "%s", full);
            fs->e[fs->n++].id = id++;
        }
    }
}

static void fs_read(FILE *f, Fs *fs) {
    memset(fs, 0, sizeof(*fs));
    fs->fnt = rd32(f, 0x40);
    fs->fat = rd32(f, 0x48);
    fs_walk(f, fs, 0xf000, "", 0);
}

static int fs_find(const Fs *fs, const char *path) {
    for (int i = 0; i < fs->n; i++)
        if (!strcmp(fs->e[i].path, path)) return fs->e[i].id;
    return -1;
}

static void fs_range(FILE *f, const Fs *fs, int id, uint32_t *start, uint32_t *end) {
    *start = rd32(f, (long) fs->fat + id * 8L);
    *end = rd32(f, (long) fs->fat + id * 8L + 4);
}

static int same_range(FILE *a, uint32_t pa, FILE *b, uint32_t pb, uint32_t len) {
    static uint8_t x[1 << 16], y[1 << 16];
    for (uint32_t done = 0; done < len; done += sizeof(x)) {
        uint32_t n = len - done < sizeof(x) ? len - done : (uint32_t) sizeof(x);
        fseek(a, (long) (pa + done), SEEK_SET);
        fseek(b, (long) (pb + done), SEEK_SET);
        if (fread(x, 1, n, a) != n || fread(y, 1, n, b) != n || memcmp(x, y, n)) return 0;
    }
    return 1;
}

static void put32(FILE *f, uint32_t v) {
    uint8_t b[4] = {(uint8_t) v, (uint8_t) (v >> 8), (uint8_t) (v >> 16), (uint8_t) (v >> 24)};
    fwrite(b, 1, 4, f);
}

static uint8_t *read_range(FILE *f, uint32_t start, uint32_t end) {
    if (end < start || end - start > (64u << 20)) return NULL;
    uint8_t *d = malloc(end - start + 1);
    fseek(f, (long) start, SEEK_SET);
    if (d && fread(d, 1, end - start, f) != end - start) {
        free(d);
        return NULL;
    }
    return d;
}

static int copy_file(const char *from, const char *to) {
    return CopyFileW(pc_wide(from), pc_wide(to), FALSE) ? 0 : -1;
}

// The merged ROM (see the top of this file); NULL when it could not be made.
static const char *merge(const char *base_path, const char *mod_path, const char *out_path) {
    char tmp[MAX_PATH * 3];
    snprintf(tmp, sizeof(tmp), "%s.tmp", out_path);
    if (copy_file(base_path, tmp)) return "cannot write the ROM";
    FILE *base = _wfopen(pc_wide(base_path), L"rb"), *mod = _wfopen(pc_wide(mod_path), L"rb"),
         *dst = _wfopen(pc_wide(tmp), L"r+b");
    const char *err = NULL;
    if (!base || !mod || !dst) {
        err = "cannot read the mod";
        goto done;
    }
    Fs b, m;
    fs_read(base, &b);
    fs_read(mod, &m);
    int code = rd32(base, 0x2c) != rd32(mod, 0x2c) || rd32(base, 0x54) != rd32(mod, 0x54) ||
               !same_range(base, rd32(base, 0x20), mod, rd32(mod, 0x20), rd32(base, 0x2c));
    int replaced = 0, same = 0, added = 0;
    fseek(dst, 0, SEEK_END);
    uint32_t end = (uint32_t) ftell(dst);
    for (int i = 0; i < b.n; i++) {
        int mid = fs_find(&m, b.e[i].path);
        if (mid < 0) continue;
        size_t pl = strlen(b.e[i].path);
        if (code && pl > 5 && !strcmp(b.e[i].path + pl - 5, ".sdat")) continue; // its sounds go with its code
        uint32_t bs, be, ms, me;
        fs_range(base, &b, b.e[i].id, &bs, &be);
        fs_range(mod, &m, mid, &ms, &me);
        if (be - bs == me - ms && same_range(base, bs, mod, ms, be - bs)) {
            same++;
            continue;
        }
        uint8_t *d = read_range(mod, ms, me);
        if (!d) continue;
        replaced++;
        end = (end + 0x1ff) & ~0x1ffu;
        fseek(dst, (long) end, SEEK_SET);
        fwrite(d, 1, me - ms, dst);
        free(d);
        fseek(dst, (long) b.fat + b.e[i].id * 8L, SEEK_SET);
        put32(dst, end);
        put32(dst, end + (me - ms));
        end += me - ms;
    }
    // The mod's new files: {u32 offset, u32 size, u8 length, path} each, then {"XFS1", table offset, count}.
    uint8_t *table = NULL;
    size_t tlen = 0;
    for (int i = 0; i < m.n; i++) {
        if (fs_find(&b, m.e[i].path) >= 0) continue;
        uint32_t ms, me;
        fs_range(mod, &m, m.e[i].id, &ms, &me);
        size_t nl = strlen(m.e[i].path);
        uint8_t *d = nl <= 255 ? read_range(mod, ms, me) : NULL;
        if (!d) continue;
        end = (end + 0x1ff) & ~0x1ffu;
        fseek(dst, (long) end, SEEK_SET);
        fwrite(d, 1, me - ms, dst);
        free(d);
        table = realloc(table, tlen + 9 + nl);
        uint8_t *t = table + tlen;
        uint32_t size = me - ms;
        for (int k = 0; k < 4; k++) t[k] = (uint8_t) (end >> (8 * k)), t[4 + k] = (uint8_t) (size >> (8 * k));
        t[8] = (uint8_t) nl;
        memcpy(t + 9, m.e[i].path, nl);
        tlen += 9 + nl;
        end += size;
        added++;
    }
    if (added) {
        end = (end + 3) & ~3u;
        fseek(dst, (long) end, SEEK_SET);
        fwrite(table, 1, tlen, dst);
        uint32_t at = end;
        end = (uint32_t) (end + tlen + 3) & ~3u;
        fseek(dst, (long) end, SEEK_SET);
        fwrite("XFS1", 1, 4, dst);
        put32(dst, at);
        put32(dst, (uint32_t) added);
        end += 12;
        fflush(dst);
        _chsize(_fileno(dst), (long) end);
    }
    free(table);
    free(b.e);
    free(m.e);
    port_log("mod: %d files replaced, %d unchanged, %d new%s", replaced, same, added,
             code ? ", code changed (its sounds and code not used)" : "");
done:
    if (base) fclose(base);
    if (mod) fclose(mod);
    if (dst) fclose(dst);
    if (!err) {
        _wremove(pc_wide(out_path));
        if (!MoveFileW(pc_wide(tmp), pc_wide(out_path))) err = "cannot store the ROM";
    }
    if (err) _wremove(pc_wide(tmp));
    return err;
}

// --------------------------------------------------------------------------------------------------- the mods
void pc_mod_path(const char *name, char *out, size_t size) { snprintf(out, size, "%s\\mods\\%s.nds", g_pc_dir, name); }

int pc_mod_list(char names[][PC_NAME], int max) {
    char pattern[MAX_PATH * 3];
    snprintf(pattern, sizeof(pattern), "%s\\mods\\*.nds", g_pc_dir);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pc_wide(pattern), &fd);
    int n = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        char name[PC_NAME * 3];
        WideCharToMultiByte(CP_UTF8, 0, fd.cFileName, -1, name, sizeof(name), NULL, NULL);
        size_t l = strlen(name);
        if (l > 4 && l - 4 < PC_NAME) {
            name[l - 4] = 0;
            snprintf(names[n++], PC_NAME, "%s", name);
        }
    } while (n < max && FindNextFileW(h, &fd));
    FindClose(h);
    return n;
}

// The mod's name from its file's name: without folders and extension, letters, digits, spaces and -_.() only.
void pc_mod_name_for(const char *file, char *out, size_t size) {
    const char *base = file;
    for (const char *p = file; *p; p++)
        if (*p == '\\' || *p == '/') base = p + 1;
    size_t n = 0;
    for (const char *p = base; *p && n + 1 < size && n < 48; p++) {
        if (!strcmp(p, ".xdelta") || !strcmp(p, ".vcdiff") || !strcmp(p, ".delta")) break;
        unsigned char c = (unsigned char) *p;
        out[n++] = (char) ((c >= 0x80 || strchr(" -_.()", c) || (c >= '0' && c <= '9') || ((c | 0x20) >= 'a' && (c | 0x20) <= 'z')) ? c : '_');
    }
    while (n && (out[n - 1] == ' ' || out[n - 1] == '.')) n--;
    out[n] = 0;
    if (!n) snprintf(out, size, "mod");
}

const char *pc_mod_add(const char *patch, const char *base_rom, const char *name) {
    char dir[MAX_PATH * 3], out[MAX_PATH * 3];
    snprintf(dir, sizeof(dir), "%s\\mods", g_pc_dir);
    CreateDirectoryW(pc_wide(dir), NULL);
    pc_mod_path(name, out, sizeof(out));
    const char *err = pc_vcdiff_apply(base_rom, patch, out);
    if (err) return err;
    FILE *f = _wfopen(pc_wide(out), L"rb");
    char code[4] = {0};
    if (f) {
        fseek(f, 0x0c, SEEK_SET);
        if (fread(code, 1, 4, f) != 4) code[0] = 0;
        fclose(f);
    }
    if (memcmp(code, "AMC", 3) != 0) {
        _wremove(pc_wide(out));
        return "the patched ROM is not Mario Kart DS";
    }
    return NULL;
}

void pc_mod_remove(const char *name) {
    char p[MAX_PATH * 3];
    pc_mod_path(name, p, sizeof(p));
    _wremove(pc_wide(p));
}

static uint64_t mtime(const char *path) {
    WIN32_FILE_ATTRIBUTE_DATA a;
    if (!GetFileAttributesExW(pc_wide(path), GetFileExInfoStandard, &a)) return 0;
    return (uint64_t) a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime;
}

const char *pc_mod_rom(const char *base_rom, const char *name, char *out, size_t size) {
    char mod[MAX_PATH * 3];
    pc_mod_path(name, mod, sizeof(mod));
    snprintf(out, size, "%s\\mod2.nds", g_pc_dir);
    uint64_t t = mtime(out);
    char stamp[MAX_PATH * 3 + 8], want[PC_NAME + 8] = {0};
    snprintf(stamp, sizeof(stamp), "%s.name", out);
    FILE *s = _wfopen(pc_wide(stamp), L"rb");
    if (s) {
        if (!fgets(want, sizeof(want), s)) want[0] = 0;
        fclose(s);
    }
    if (t && t >= mtime(mod) && t >= mtime(base_rom) && !strcmp(want, name)) return NULL;
    const char *err = merge(base_rom, mod, out);
    if (!err && (s = _wfopen(pc_wide(stamp), L"wb"))) {
        fputs(name, s);
        fclose(s);
    }
    return err;
}
