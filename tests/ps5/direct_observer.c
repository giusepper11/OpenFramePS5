/* External homebrew observer. Query only the calling context. */
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

static int valid_range(int64_t pool, size_t alignment, int64_t start, size_t bytes)
{
    return pool > 0 && start >= 0 && start <= pool &&
           bytes <= (size_t)(pool - start) && (!alignment || !(start % alignment));
}

#ifdef TEST_OBSERVER
#include <assert.h>
int main(void)
{
    assert(valid_range(65536, 0, 0, 65536));
    assert(valid_range(65536, 16384, 16384, 0));
    assert(!valid_range(65536, 65536, 16384, 1));
    assert(!valid_range(65536, 0, -1, 1));
    assert(!valid_range(65536, 0, 1, SIZE_MAX));
    assert(!valid_range(0, 0, 0, 0));
    return 0;
}
#else
extern int64_t sceKernelGetDirectMemorySize(void);
extern int32_t sceKernelAvailableDirectMemorySize(int64_t, int64_t, size_t, int64_t *, size_t *);
extern int32_t sceKernelAvailableFlexibleMemorySize(size_t *);

int main(void)
{
    char path[96];
    snprintf(path, sizeof path, "/data/OpenFrame-budget-%lld.tsv", (long long)time(NULL));
    int fd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0) return 1;
    FILE *out = fdopen(fd, "w");
    if (!out) { close(fd); return 2; }
    fprintf(out, "seq\tepoch\tpool\tflex_rc\tflex_bytes\talign\trc\tstatus\tblock_bytes\n");
    static const size_t aligns[] = {0, 16384, 65536};
    for (unsigned n = 0; n < 5400; ++n) {
        long long now = (long long)time(NULL);
        int64_t pool = sceKernelGetDirectMemorySize();
        size_t flex = SIZE_MAX;
        int32_t frc = sceKernelAvailableFlexibleMemorySize(&flex);
        for (unsigned i = 0; i < 3; ++i) {
            size_t bytes = SIZE_MAX;
            int64_t start = -1;
            fprintf(out, "%u\t%lld\t%lld\t%d\t%lld\t%zu\t", n, now, (long long)pool,
                    (int)frc, frc || flex > INT64_MAX ? -1LL : (long long)flex, aligns[i]);
            if (pool <= 0) {
                fprintf(out, "NA\tno-pool\t-1\n");
                continue;
            }
            int32_t rc = sceKernelAvailableDirectMemorySize(0, pool, aligns[i], &start, &bytes);
            int ok = !rc && valid_range(pool, aligns[i], start, bytes);
            fprintf(out, "%d\t%s\t%lld\n", (int)rc, rc ? "error" : ok ? "ok" : "invalid",
                    ok ? (long long)bytes : -1LL);
        }
        if (fflush(out) || ferror(out)) break;
        sleep(1);
    }
    return fclose(out) != 0;
}
#endif
