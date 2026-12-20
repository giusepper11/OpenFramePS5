/* Installed C99 consumer. No GPU, viewer headers or private compile flags. */
#include <openframe/compact.h>
#include <assert.h>
#include <stddef.h>

int main(void)
{
    static const float expected[4][2] = {
        {-.25f, -.25f}, {.25f, .25f}, {.25f, -.25f}, {-.25f, .25f}
    };
    const char *error = NULL;
    of_compact *context = of_compact_create(NULL, &error);
    assert(!context);
    assert(of_compact_peak(context) == 0);
    of_compact_destroy(context);
    assert(OF_COMPACT_LIMIT == 268435456ull);
    for (unsigned i = 0; i < 8; ++i) {
        float jitter[2] = {0};
        of_compact_jitter(i, jitter);
        assert(jitter[0] == expected[i % 4][0]);
        assert(jitter[1] == expected[i % 4][1]);
    }
    return 0;
}
