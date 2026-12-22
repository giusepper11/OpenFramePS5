/* SPDX-License-Identifier: GPL-3.0-or-later */
struct memory { void *ptr; int64_t phys; size_t bytes; };
static size_t round_up(size_t n) { return (n+ALIGN-1u)&~(size_t)(ALIGN-1u); }

/* CPU cache writeback plus invalidation, before GPU use and after GPU writes. */
static void flush(const void *p, size_t n)
{
    uintptr_t first=(uintptr_t)p&~(uintptr_t)63, end=(uintptr_t)p+n;
    __asm__ volatile("mfence" ::: "memory");
    for (uintptr_t a=first;a<end;a+=64) __asm__ volatile("clflushopt %0" : "+m"(*(volatile char *)a));
    __asm__ volatile("mfence" ::: "memory");
}
static int alloc(struct memory *m,size_t bytes,int type,void *hint)
{
    m->bytes=round_up(bytes); m->phys=-1; m->ptr=hint;
    if (sceKernelAllocateDirectMemory(0,sceKernelGetDirectMemorySize(),m->bytes,ALIGN,type,&m->phys)) {
        m->ptr=NULL; return 0;
    }
    if (sceKernelMapDirectMemory(&m->ptr,m->bytes,0x33,0,m->phys,ALIGN)) {
        sceKernelReleaseDirectMemory(m->phys,m->bytes); m->phys=-1; m->ptr=NULL; return 0;
    }
    return 1;
}
static int release(struct memory *m)
{
    if (!m->ptr) return 1;
    if (sceKernelMunmap(m->ptr,m->bytes)) return 0;
    m->ptr=NULL;
    return m->phys<0 || !sceKernelReleaseDirectMemory(m->phys,m->bytes);
}
