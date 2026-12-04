#include "saves.h"
#include "eapp.h"
#include "osos-2.0.5.h"
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Model failure after the SDK deletes the destination but before it renames
 * the temp file, and a successful transfer delivering damaged data. */
static struct file {
    const char *name;
    uint8_t bytes[1024];
    int size;
} files[] = {{"records.0", {0}, -1}, {"records.1", {0}, -1},
             {"records.bin", {0}, -1}, {"records.bin.tmp", {0}, -1},
             {"records.0.tmp", {0}, -1}, {"records.1.tmp", {0}, -1}};
enum fault { OK, FAIL_TRANSFER, FAIL_RENAME, DAMAGE_WRITE };
static enum fault fault;
static jmp_buf failed;
static const char *expected_error;

static struct file *lookup(const char *name)
{
    for (unsigned i = 0; i < sizeof files / sizeof files[0]; i++)
        if (!strcmp(files[i].name, name)) return &files[i];
    abort();
}

void *eapp_alloc(size_t n) { return malloc(n); }
void eapp_free(void *p) { free(p); }
uint32_t eapp_file_error(void) { return FileStatus_NotFound; }

int eapp_data_read(const char *name, void *p, size_t capacity)
{
    struct file *f = lookup(name);
    if (f->size < 0) return -1;
    size_t n = (size_t)f->size;
    memcpy(p, f->bytes, n < capacity ? n : capacity);
    return f->size;
}

int eapp_data_write(const char *name, const void *p, size_t n)
{
    struct file *f = lookup(name);
    if (fault == FAIL_TRANSFER) return -1;
    if (fault == FAIL_RENAME) {
        char name_tmp[32];
        snprintf(name_tmp, sizeof name_tmp, "%s.tmp", name);
        struct file *tmp = lookup(name_tmp);
        assert(n <= sizeof tmp->bytes);
        memcpy(tmp->bytes, p, n);
        tmp->size = (int)n;
        f->size = -1;
        return -1;
    }
    assert(n <= sizeof f->bytes);
    memcpy(f->bytes, p, n);
    f->size = (int)n;
    if (fault == DAMAGE_WRITE) f->bytes[n-1] ^= 1;
    return 0;
}

void pal_fatal(const char *message)
{
    assert(expected_error && !strcmp(message, expected_error));
    longjmp(failed, 1);
}

static void expect_load(const uint8_t *want, size_t n)
{
    uint8_t *got;
    assert(saves_load(&got) == n);
    if (want) assert(got && !memcmp(got, want, n));
    else assert(!got);
    free(got);
}

static void expect_write_failure(enum fault cause, const uint8_t *rms, size_t n)
{
    fault = cause;
    expected_error = "Game save failed";
    if (setjmp(failed) == 0) {
        saves_write(rms, n);
        abort();
    }
    fault = OK;
}

int main(void)
{
    /* A one-record RMS store, large enough to exercise the second read. */
    uint8_t rms[7+27+8+512] = {0, 1, 'x', 0, 0, 2, 35, 'N','J','R','S',1};
    rms[7+22] = 2;  /* next ID */
    rms[7+26] = 1;  /* count */
    rms[7+30] = 1;  /* record ID */
    rms[7+33] = 2;  /* record size, big-endian 512 */
    const size_t last = sizeof rms - 1;

    expect_load(NULL, 0);
    assert(!eapp_data_write("records.bin.tmp", rms, sizeof rms));
    assert(!eapp_data_write("records.bin", rms, sizeof rms - 1));
    expect_load(rms, sizeof rms);
    saves_write(rms, sizeof rms);
    rms[last] = 1;
    saves_write(rms, sizeof rms);
    expect_load(rms, sizeof rms);

    rms[last] = 2;
    expect_write_failure(FAIL_TRANSFER, rms, sizeof rms);
    rms[last] = 1;
    expect_load(rms, sizeof rms);

    rms[last] = 2;
    expect_write_failure(FAIL_RENAME, rms, sizeof rms);
    expect_load(rms, sizeof rms); /* complete new snapshot in records.0.tmp */
    rms[last] = 3;
    expect_write_failure(FAIL_TRANSFER, rms, sizeof rms);
    rms[last] = 2;
    expect_load(rms, sizeof rms);

    lookup("records.0.tmp")->size--;
    rms[last] = 1;
    expect_load(rms, sizeof rms);
    rms[last] = 2;
    expect_write_failure(DAMAGE_WRITE, rms, sizeof rms);
    rms[last] = 1;
    expect_load(rms, sizeof rms);
    rms[last] = 2;
    saves_write(rms, sizeof rms);
    expect_load(rms, sizeof rms);
    files[0].bytes[4] ^= 8; /* damaged generation */
    rms[last] = 1;
    expect_load(rms, sizeof rms);
    files[1].size--;
    rms[last] = 0;
    expect_load(rms, sizeof rms); /* still has the legacy temp file */
    files[3].size = -1;
    expected_error = "No valid save copy found";
    if (setjmp(failed) == 0) {
        uint8_t *unused;
        saves_load(&unused);
        abort();
    }
    puts("Save migration, interrupted writes, and corruption recovery passed");
    return 0;
}
