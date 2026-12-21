#ifndef OPENFRAME_SURFACE43_H
#define OPENFRAME_SURFACE43_H
#include <stddef.h>
#include <stdint.h>

/* One producer, one consumer. BGRA8 sRGB, tightly packed, top row first.
 * No Vulkan or SDK types are required by the publisher. */
enum { OF43_WIDTH=1920, OF43_HEIGHT=1080, OF43_BYTES=OF43_WIDTH*OF43_HEIGHT*4 };
enum { OF43_OK=1, OF43_WAIT=0, OF43_INVALID=-1, OF43_IO=-2 };
typedef struct {
    void *page;
    uint64_t session,sequence;
    unsigned writer,leased;
    char name[64];
} of43_stream;

/* Zero-initialize both endpoints. Use a fresh nonzero session for each
 * publication. A positive return indicates success. Never block a draw
 * waiting for a free slot. Drain the last lease before normal shutdown. */
int of43_create(of43_stream *,int app,uint64_t session,int synthetic);
int of43_open(of43_stream *,int app,int synthetic);
int of43_begin(of43_stream *,uint64_t sequence,uint32_t **pixels);
int of43_commit(of43_stream *);
int of43_take(of43_stream *,const uint32_t **pixels);
int of43_retire(of43_stream *);
int of43_idle(const of43_stream *);
int of43_close(of43_stream *);
#endif
