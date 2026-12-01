#ifndef UADE_ENGINE_H
#define UADE_ENGINE_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct UADE_Engine UADE_Engine;
typedef enum { UADE_OK=0, UADE_ERROR=-1, UADE_ERROR_FORMAT=-2, UADE_ERROR_MEMORY=-3, UADE_ERROR_EMULATOR=-4, UADE_ERROR_TIMEOUT=-5, UADE_ERROR_INVALID_DATA=-6, UADE_ERROR_BUSY=-7 } UADE_Result;
typedef enum { UADE_MEMORY_COPY=0, UADE_MEMORY_REFERENCE=1 } UADE_MemoryMode;
typedef struct { int min_subsong, max_subsong, current_subsong; char player[256], module[256], format[256]; int hippel_st_replayer; /* 0=other, 2=updated HST */ } UADE_Info;
/* One active engine per process. Serialize all calls; not a real-time callback API. */
UADE_Engine *UADE_Create(uint32_t sampleRate);
void UADE_Destroy(UADE_Engine *e);
int UADE_LoadFile(UADE_Engine *e, const wchar_t *filename);
int UADE_LoadMemory(UADE_Engine *e,const void *data,size_t size,const char *filename);
int UADE_LoadMemoryEx(UADE_Engine *e,const void *data,size_t size,const char *filename,UADE_MemoryMode mode);
/* Register companion files before Load. Copies data; cleared by Stop/next successful song transition. */
int UADE_AddMemoryFile(UADE_Engine *e,const char *filename,const void *data,size_t size);
int UADE_Render(UADE_Engine *e,int16_t *pcm,uint32_t frames);
/* PCM and four true Paula voice signals; scopes are [frame][4]. */
int UADE_RenderWithScopes(UADE_Engine *e,int16_t *pcm,int16_t *scopes,uint32_t frames);
/* Native stereo Float32 before PCM16 rounding/clipping or legacy frontend
 * effects. Values are normalized to PCM16 full-scale; headroom is retained.
 * Scopes, if requested, remain display-only signed PCM16 [frame][4]. */
int UADE_RenderFloat(UADE_Engine *e,float *pcm,uint32_t frames);
int UADE_RenderFloatWithScopes(UADE_Engine *e,float *pcm,int16_t *scopes,uint32_t frames);
int UADE_Stop(UADE_Engine *e);
int UADE_Reset(UADE_Engine *e);
int UADE_IsFinished(UADE_Engine *e);
int UADE_GetSubsongCount(UADE_Engine *e);
int UADE_GetSubsong(UADE_Engine *e);
int UADE_SetSubsong(UADE_Engine *e,int subsong);
int UADE_GetInfo(UADE_Engine *e,UADE_Info *info);
const char *UADE_GetLastError(UADE_Engine *e);
#ifdef __cplusplus
}
#endif
#endif
