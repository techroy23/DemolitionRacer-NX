#ifndef DRACER_RACE_API_TRACE_H
#define DRACER_RACE_API_TRACE_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
/* Fixed API IDs and scopes. CPU wall spans only, no GPU queries or waits. */
#define RACE_API_LIST(X) \
 X(GetError) X(GetBooleanv) X(GetIntegerv) X(GetIntegeri_v) X(GetInteger64i_v) X(IsEnabled) \
 X(BindBufferRange) X(BindBufferBase) X(BindBuffer) X(UseProgram) X(BindVertexArray) \
 X(BindFramebuffer) X(BindRenderbuffer) X(BindTexture) X(Viewport) X(ColorMask) X(PixelStorei) \
 X(Enable) X(Disable) X(MemoryBarrier) X(TexImage2D) X(TexParameteri) X(FramebufferTexture2D) \
 X(CheckFramebufferStatus) X(Uniform4i) X(Uniform2i) X(Uniform3i) X(DrawArrays) X(ReadPixels)
#define API_ENUM(n) RACE_API_##n,
enum { RACE_API_LIST(API_ENUM) RACE_API_COUNT };
#undef API_ENUM
enum { RACE_API_CAPTURE, RACE_API_PREPARE, RACE_API_ALLOCATE, RACE_API_SETUP,
    RACE_API_DRAW, RACE_API_CHECK, RACE_API_RESTORE, RACE_API_STORE_DRAW,
    RACE_API_STORE_READ, RACE_API_STORE_ERROR, RACE_API_STORE_CAPTURE, RACE_API_STORE_PREPARE,
    RACE_API_STORE_RESTORE, RACE_API_SCOPES };
typedef struct {uint64_t count,ns,max_ns;} RaceApiStat;
typedef struct {
    uint64_t sequence,generation,store_delta,ns;
    unsigned scope,api,width,height;
    bool resized;
} RaceApiSlow;
typedef struct {
    bool enabled,resized;
    unsigned width,height,slow_count;
    uint64_t sequence,generation,store_previous,store_delta,overflow;
    RaceApiStat stats[RACE_API_SCOPES][RACE_API_COUNT];
    RaceApiSlow slow[32];
} RaceApiTrace;
static inline void race_api_record(RaceApiTrace *t,unsigned scope,unsigned api,uint64_t ns) {
    if(!t->enabled) return;
    RaceApiStat *s=&t->stats[scope][api];
    ++s->count; s->ns+=ns; if(ns>s->max_ns) s->max_ns=ns;
    if(ns<1000000u) return;
    if(t->slow_count==32) {++t->overflow;return;}
    t->slow[t->slow_count++]=(RaceApiSlow){t->sequence,t->generation,t->store_delta,ns,
        scope,api,t->width,t->height,t->resized};
}
#endif
