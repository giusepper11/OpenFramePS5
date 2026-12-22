#ifndef PRESENT_BRIDGE_H
#define PRESENT_BRIDGE_H
#include "lab.h"
enum { BR_STRIDE=10*1024*1024, BR_BYTES=LAB_W*LAB_H*4, BR_COUNT=LAB_PAIRS+1 };
enum { LOCAL, SHARED_COPY, STREAM_COPY, IMPORTED };
int bridge_connect(void);
#ifdef LAB_VISUAL33
#include "visual33.h"
int visual33_score(visual33_stats *s,unsigned id,const uint32_t *out,unsigned sig);
#endif
#ifdef LAB_REPLAY32
int replay_load(unsigned clip);
unsigned replay_grid(unsigned id);
#endif
#ifdef LAB_DISPLAY25
int bridge_extent(unsigned width,unsigned height);
int viewer_extent(unsigned width,unsigned height);
#endif
#ifdef LAB_CAPTURE23
void bridge_application(unsigned lab);
unsigned bridge_grid(unsigned id);
unsigned bridge_captured(void);
unsigned bridge_ticks(void);
uint64_t bridge_span(void);
#endif
int bridge_receive(unsigned id,void *target);
int bridge_finish(void);
void bridge_close(void);
void *bridge_pages(void);
int bridge_mode(void);
#ifdef LAB_X2_28
int gpu_correction(unsigned mode);
#endif
#ifdef LAB_REFERENCE27
#include "fraction.h"
int fraction_begin(unsigned factor,unsigned step);
void viewer_tick27(unsigned tick);
int fraction_score(fraction_stats *q,unsigned id,unsigned part,const uint32_t *out,unsigned sig);
#endif
#ifdef LAB_QUALITY15
#include "quality.h"
void hangar_tick(unsigned tick);
void quality_begin(unsigned stride);
int quality_score(lab_quality *q,unsigned id,const uint32_t *out,unsigned signature);
#endif
#ifdef LAB_FLOW14
int ngp_flow(unsigned flow);
#ifdef LAB_MULTI26
int ngp_multiplier(unsigned factor);
#endif
#endif
#ifdef LAB_LATENCY10
void viewer_lighting(unsigned profile);
#endif
#ifdef LAB_BENCH9
int bridge_phase(unsigned pairs,unsigned repeat_every);
#ifdef LAB_LOAD49
int bridge_target49(unsigned target_us);
unsigned bridge_load49_rounds(void);
#endif
uint64_t viewer_bytes(int peak);
uint64_t graph_bytes(void);
uint64_t probe_bytes(void);
#endif
unsigned bridge_signature(const uint32_t *pixels);
#endif
