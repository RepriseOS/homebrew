#include "eapp.h"
#include "platform.h"
#include "osos-2.0.5.h"
#include <pcsl_file.h>
#include <limits.h>
#include <stdlib.h>
#ifdef PHONE_TIMING
#include <stdio.h>
#endif
#include <string.h>

struct handle {
    char path[256];
    struct eapp_file *reader;
    unsigned char *data;
    long pos, size;
    int dirty, archive;
};
#include "archive_index.h"

enum { PAGE_COUNT = 8 };
static struct eapp_file *archive;
/* EMOD can be loaded at any word-aligned address. */
static unsigned char page_storage[PAGE_COUNT * PAGE_BYTES + 31];
static unsigned char *page_data(unsigned slot)
{
    uintptr_t base = ((uintptr_t)page_storage + 31u) & ~(uintptr_t)31u;
    return (unsigned char *)base + slot * PAGE_BYTES;
}
#ifdef PHONE_TIMING
static int reported_archive_retry;
#endif
static unsigned page_tags[PAGE_COUNT]; /* page number + 1, zero for an empty slot */

void ipod_close_archive(void)
{
    if (archive) eapp_file_close(archive);
    archive = NULL;
    memset(page_tags, 0, sizeof page_tags);
}

static int open_archive(void)
{
    if (!archive) archive = eapp_file_open("game.jar");
    if (archive && eapp_file_size(archive) == ARCHIVE_BYTES) return 0;
    ipod_close_archive();
    return -1;
}

static uint32_t page_checksum(const unsigned char *data, unsigned size)
{
    /* A 4096-byte Adler-32 block fits in two 32-bit accumulators. */
    uint32_t a = 1, b = 0;
    for (unsigned i = 0; i < size; ++i) {
        a += data[i];
        b += a;
    }
    return ((b % 65521u) << 16) | (a % 65521u);
}

static int load_page(unsigned page, unsigned slot, unsigned size)
{
    page_tags[slot] = 0;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        if (open_archive() || eapp_file_seek(archive, page * PAGE_BYTES)) {
            ipod_close_archive();
            continue;
        }
        unsigned done = 0;
        while (done < size) {
            unsigned chunk = size - done;
            if (attempt && chunk > 512) chunk = 512;
            int n = eapp_file_read(archive, page_data(slot) + done, chunk);
            if (n <= 0 || (unsigned)n > chunk) break;
#ifdef PHONE_TIMING
            if ((unsigned)n < chunk && !reported_archive_retry) {
                fprintf(stderr, "game.jar short read at %u: %d of %u bytes\n", page * PAGE_BYTES + done, n, chunk);
                reported_archive_retry = 1;
            }
#endif
            done += (unsigned)n;
        }
        if (done == size && page_checksum(page_data(slot), size) == archive_checks[page]) {
            page_tags[slot] = page + 1;
            return 0;
        }
#ifdef PHONE_TIMING
        if (!reported_archive_retry) {
            fprintf(stderr, "game.jar retry at %u: %u of %u bytes\n", page * PAGE_BYTES, done, size);
            reported_archive_retry = 1;
        }
#endif
        ipod_close_archive();
    }
#ifdef PHONE_TIMING
    fprintf(stderr, "game.jar failed read or checksum at offset %u\n", page * PAGE_BYTES);
#endif
    return -1;
}

static int read_archive(struct handle *h, unsigned char *buf, long n)
{
    if (h->pos >= h->size) return 0;
    if (n > h->size - h->pos) n = h->size - h->pos;
    int copied = 0;
    while (copied < n) {
        unsigned page = (unsigned)h->pos / PAGE_BYTES;
        unsigned offset = page * PAGE_BYTES;
        unsigned i = page % PAGE_COUNT;
        unsigned length = ARCHIVE_BYTES - offset;
        if (length > PAGE_BYTES) length = PAGE_BYTES;
        if (page_tags[i] != page + 1 && load_page(page, i, length))
            return copied ? copied : -1;
        unsigned within = (unsigned)h->pos - offset;
        unsigned bytes = length - within;
        if (bytes > (unsigned)(n - copied)) bytes = n - copied;
        memcpy(buf + copied, page_data(i) + within, bytes);
        h->pos += bytes;
        copied += bytes;
    }
    return copied;
}

static int path_for(const pcsl_string *name, char dest[256])
{
    const jbyte *raw = pcsl_string_get_utf8_data(name);
    if (!raw) return -1;
    const char *path = (const char *)raw;
    while (!strncmp(path, "./", 2)) path += 2;
    int bad = !*path || *path == '/' || strlen(path) >= 256 || strstr(path, "..") || strchr(path, ':');
    if (!bad) strcpy(dest, path);
    pcsl_string_release_utf8_data(raw, name);
    return bad ? -1 : 0;
}
static const char *data_name(const char *p)
{
    if (strncmp(p, "appdb/", 6) || !p[6] || strchr(p+6,'/')) return NULL;
    return p+6;
}
int pcsl_file_init(void) { return 0; }
int pcsl_file_finalize(void) { return 0; }
int pcsl_file_open(const pcsl_string *name, int flags, void **out)
{
    struct handle *h = calloc(1,sizeof *h);
    *out = NULL;
    if (!h || path_for(name,h->path)) goto fail;
    const char *saved = data_name(h->path);
    int write = flags & (PCSL_FILE_O_RDWR|PCSL_FILE_O_WRONLY);
    if (write && !saved) goto fail;
    if (!write && !strcmp(h->path, "game.jar")) {
        if (open_archive()) goto fail;
        h->archive = 1;
        h->size = eapp_file_size(archive);
        *out = h;
        return 0;
    }
    if (saved) h->reader = eapp_data_open(saved,EAPP_FILE_READ);
    if (!h->reader) h->reader = eapp_file_open(h->path);
    if (!h->reader && !(write && (flags & PCSL_FILE_O_CREAT))) goto fail;
    if (h->reader) h->size = eapp_file_size(h->reader);
    if (write) {
        if (flags & PCSL_FILE_O_TRUNC) h->size = 0;
        if (h->size) {
            h->data = malloc(h->size);
            if (!h->data || eapp_file_read(h->reader,h->data,h->size) != h->size) goto fail;
        }
        h->dirty = !h->reader || (flags & PCSL_FILE_O_TRUNC);
        if (flags & PCSL_FILE_O_APPEND) h->pos = h->size;
        if (h->reader) eapp_file_close(h->reader);
        h->reader = NULL;
    }
    *out = h;
    return 0;
fail:
    if (h) {
        if (h->reader) eapp_file_close(h->reader);
        free(h->data);
        free(h);
    }
    return -1;
}
int pcsl_file_commitwrite(void *file)
{
    struct handle *h = file;
    if (!h->dirty) return 0;
    if (eapp_data_write(data_name(h->path), h->size ? h->data : (void *)"", h->size) < 0) return -1;
    h->dirty = 0;
    return 0;
}
int pcsl_file_close(void *file)
{
    struct handle *h = file;
    int ret = pcsl_file_commitwrite(h);
    if (h->reader) eapp_file_close(h->reader);
    free(h->data); free(h);
    return ret;
}
int pcsl_file_read(void *file, unsigned char *buf, long n)
{
    struct handle *h = file;
    if (n < 0) return -1;
    if (h->archive) return read_archive(h, buf, n);
    if (h->reader) return eapp_file_read(h->reader,buf,n);
    if (h->pos >= h->size) return 0;
    if (n > h->size-h->pos) n = h->size-h->pos;
    memcpy(buf,h->data+h->pos,n);
    h->pos += n;
    return n;
}
int pcsl_file_truncate(void *file, long size)
{
    struct handle *h = file;
    if (h->archive || h->reader || size < 0) return -1;
    if (size > h->size) {
        unsigned char *data = realloc(h->data,size);
        if (!data) return -1;
        memset(data+h->size,0,size-h->size);
        h->data = data;
    }
    h->size = size; h->dirty = 1;
    return 0;
}
int pcsl_file_write(void *file, unsigned char *buf, long n)
{
    struct handle *h = file;
    if (h->archive || h->reader || n < 0 || n > LONG_MAX-h->pos) return -1;
    if (h->pos+n > h->size && pcsl_file_truncate(h,h->pos+n)) return -1;
    if (n) memcpy(h->data+h->pos,buf,n);
    h->pos += n; h->dirty = 1;
    return n;
}
long pcsl_file_seek(void *file, long off, long origin)
{
    struct handle *h = file;
    long pos = h->reader ? (long)eapp_file_position(h->reader) : h->pos;
    long long newpos = (long long)off + (origin==PCSL_FILE_SEEK_CUR ? pos : origin==PCSL_FILE_SEEK_END ? h->size : 0);
    if (newpos < 0 || newpos > LONG_MAX || origin<0 || origin>2) return -1;
    if (h->reader && newpos != pos && eapp_file_seek(h->reader,newpos)) return -1;
    return h->pos = newpos;
}
long pcsl_file_sizeofopenfile(void *file) { return ((struct handle*)file)->size; }
long pcsl_file_sizeof(const pcsl_string *name) {
    void *h;
    if (pcsl_file_open(name,0,&h)) return -1;
    long size = pcsl_file_sizeofopenfile(h); pcsl_file_close(h); return size;
}
int pcsl_file_exist(const pcsl_string *name) { return pcsl_file_sizeof(name) >= 0; }
int pcsl_file_unlink(const pcsl_string *name) {
    char p[256];
    if (path_for(name,p) || !data_name(p)) return -1;
    return eapp_data_delete(data_name(p));
}
int pcsl_file_rename(const pcsl_string *old, const pcsl_string *newname) {
    char p[256]; void *file;
    if (path_for(newname,p) || !data_name(p) || pcsl_file_open(old,PCSL_FILE_O_RDWR,&file)) return -1;
    struct handle *h = file;
    strcpy(h->path,p); h->dirty = 1;
    if (pcsl_file_close(h)) return -1;
    return pcsl_file_unlink(old);
}
jchar pcsl_file_getfileseparator(void) { return '/'; }
jchar pcsl_file_getpathseparator(void) { return ':'; }
struct listing {
    struct eapp_directory *package;
    int user_handle;
    unsigned remaining;
    char folder[256], prefix[256];
};

void *pcsl_file_openfilelist(const pcsl_string *pattern)
{
    struct listing *l = calloc(1, sizeof *l);
    if (!l || path_for(pattern, l->folder)) { free(l); return NULL; }
    char *slash = strrchr(l->folder, '/');
    if (slash) { strcpy(l->prefix, slash + 1); *slash = 0; }
    else { strcpy(l->prefix, l->folder); l->folder[0] = 0; }
    l->package = eapp_directory_open(l->folder, 0);
    l->user_handle = -1;
    if (!strcmp(l->folder, "appdb")) {
        struct GameFileRequest *req = eapp_request_new(GameFileRequest_ListDirectory);
        int status = eapp_request_finish(req, GameDirectory_QueueList(GameDirectory_UserData, "", 0, req),
                                         EAPP_REQUEST_SIZE | EAPP_REQUEST_HANDLE);
        if (status == FileStatus_Ok || status == FileStatus_ListTruncated) {
            l->user_handle = (int)req->handle;
            l->remaining = req->size;
        } else if (req->handle != EAPP_REQUEST_PENDING) {
            GameDirectory_ReleaseList((int)req->handle);
        }
    }
    if (!l->package && l->user_handle < 0) { free(l); return NULL; }
    return l;
}

int pcsl_file_getnextentry(void *file, const pcsl_string *pattern, pcsl_string *result)
{
    (void)pattern;
    struct listing *l = file;
    if (!l) return -1;
    struct eapp_directory_entry entry;
    for (;;) {
        if (l->remaining) {
            --l->remaining;
            int status = GameDirectory_ReadEntry(l->user_handle, entry.name, sizeof entry.name,
                                                 &entry.is_directory);
            if (status == GameDirectoryStatus_Last) l->remaining = 0;
            else if (status != GameDirectoryStatus_More) return -1;
        } else {
            if (!l->package || eapp_directory_read(l->package, &entry) <= 0) return -1;
            if (entry.is_directory || strncmp(entry.name, l->prefix, strlen(l->prefix))) continue;
            if (l->user_handle >= 0) {
                struct eapp_file *override = eapp_data_open(entry.name, EAPP_FILE_READ);
                if (override) { eapp_file_close(override); continue; }
            }
        }
        if (entry.is_directory || entry.name[0] == '.' || strncmp(entry.name, l->prefix, strlen(l->prefix))) continue;
        char path[512];
        size_t length = strlen(l->folder), bytes = strlen(entry.name);
        if (length + 1 + bytes >= sizeof path) return -1;
        memcpy(path, l->folder, length);
        if (length) path[length++] = '/';
        memcpy(path + length, entry.name, bytes + 1);
        return pcsl_string_convert_from_utf8((const jbyte *)path, length + bytes, result) == PCSL_STRING_OK ? 0 : -1;
    }
}

int pcsl_file_closefilelist(void *file)
{
    struct listing *l = file;
    if (!l) return -1;
    if (l->user_handle >= 0) GameDirectory_ReleaseList(l->user_handle);
    if (l->package) eapp_directory_close(l->package);
    free(l);
    return 0;
}
long pcsl_file_getfreespace(void) { return 1024*1024; }
long pcsl_file_getusedspace(const pcsl_string *dir) {
    long used=0; pcsl_string name;
    void *list=pcsl_file_openfilelist(dir);
    while (list && !pcsl_file_getnextentry(list,dir,&name)) {
        long size=pcsl_file_sizeof(&name);
        if (size>0 && used<=LONG_MAX-size) used+=size;
        pcsl_string_free(&name);
    }
    if (list) pcsl_file_closefilelist(list);
    return used;
}
