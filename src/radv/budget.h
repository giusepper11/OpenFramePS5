/* Query the calling application's own memory provider. No probe allocations. */
#ifndef OPENFRAME_RADV_BUDGET_H
#define OPENFRAME_RADV_BUDGET_H
#include <stdint.h>
#include <stddef.h>

static inline int radv_budget_fits(uint64_t limit,uint64_t live,uint64_t request)
{
    if (!limit) limit=UINT64_MAX;
    return live<=limit && request<=limit-live;
}

struct radv_budget_sample {
    int64_t pool;
    int32_t direct_rc, flexible_rc;
    int64_t largest, flexible; /* -1 is unavailable, zero is a measured value. */
    int queried;
};

static inline struct radv_budget_sample radv_budget_read(int64_t pool, size_t alignment,
    int32_t (*direct)(int64_t,int64_t,size_t,int64_t *,size_t *),
    int32_t (*flexible)(size_t *))
{
    struct radv_budget_sample s={.pool=pool,.largest=-1,.flexible=-1};
    size_t bytes=SIZE_MAX;
    s.flexible_rc=flexible(&bytes);
    if (!s.flexible_rc && bytes<=INT64_MAX) s.flexible=(int64_t)bytes;
    if (pool<=0) return s;
    s.queried=1;
    int64_t start=-1;
    bytes=SIZE_MAX;
    s.direct_rc=direct(0,pool,alignment,&start,&bytes);
    if (!s.direct_rc && start>=0 && start<=pool && bytes<=(size_t)(pool-start) &&
        (!alignment || !(start%alignment))) s.largest=(int64_t)bytes;
    return s;
}
#endif
