#include "internal.h"
#include "uadestate.h"
#include "uadecontrol.h"
#include "uadeconf.h"
#include "songdb.h"
#include "ossupport.h"
#include "uadeconstants.h"
#include "uade_scope.h"
#include <wchar.h>
#define BLOCK_FRAMES ((UADE_MAX_MESSAGE_SIZE-8)/4)
#define MAX_MODULE (64u*1024u*1024u)
float ue_float_audio_block[UADE_SCOPE_MAX_FRAMES * 2];
int16_t ue_voice_scope_block[UADE_SCOPE_MAX_FRAMES * 4];
struct UADE_Engine {
 int16_t scopes[UADE_SCOPE_MAX_FRAMES * 4];
 struct uade_state s; uint32_t rate; int loaded,ended,failed,worker;
 float float_block[BLOCK_FRAMES*2];
 int16_t block[BLOCK_FRAMES*2]; size_t pos,avail; uint64_t total;
 char path[PATH_MAX],player[PATH_MAX],error[256]; UADE_Info info;
};
static int err(UADE_Engine *e,int r,const char *s){if(e)strlcpy(e->error,s,sizeof e->error);return r;}
static void fatal_session(UADE_Engine *e){e->failed=1;e->ended=1;ue_fail_session();}
static int send_cmd(struct uade_ipc *ipc,enum uade_msgtype type){return uade_send_short_message(type,ipc);}
static int reboot(UADE_Engine *e){struct uade_ipc *i=&e->s.ipc;if(!e->loaded)return 0;if(send_cmd(i,UADE_COMMAND_REBOOT)||send_cmd(i,UADE_COMMAND_TOKEN)||uade_receive_short_message(UADE_COMMAND_TOKEN,i)){fatal_session(e);return err(e,UADE_ERROR_EMULATOR,"Core reboot failed");}e->loaded=0;e->pos=e->avail=0;uade_unalloc_song(&e->s);return 0;}
static void copy_msg(char *out,const struct uade_msg *m){size_t n=m->size<255?m->size:255;memcpy(out,m->data,n);out[n]=0;}
static uint32_t msg_u32(const unsigned char *p){return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];}
static int fetch(UADE_Engine *e){union {uint64_t align;uint8_t bytes[UADE_MAX_MESSAGE_SIZE];} storage;struct uade_msg *m=(struct uade_msg*)storage.bytes;struct uade_ipc *i=&e->s.ipc;int count=0,got_data=0,tail=-1,ending=0,bad=0,init_failed=0;size_t k;int req;
 e->pos=e->avail=0;if(e->ended)return 0;
 req=uade_read_request(i);if(req!=BLOCK_FRAMES*4||send_cmd(i,UADE_COMMAND_TOKEN))goto failure;
 for(;;){if(++count>4096||uade_receive_message(m,sizeof storage.bytes,i)<=0)goto failure;
  if(m->msgtype==UADE_COMMAND_TOKEN)break;
  switch(m->msgtype){
   case UADE_REPLY_DATA: if(got_data||m->size!=(unsigned)req)goto failure;got_data=1;for(k=0;k<m->size/2;k++)e->block[k]=(int16_t)(((uint16_t)m->data[2*k]<<8)|m->data[2*k+1]);break;
   case UADE_REPLY_SONG_END: if(m->size<9)goto failure;tail=(int)msg_u32(m->data);bad=msg_u32(m->data+4)!=0;ending=1;break;
   case UADE_REPLY_SUBSONG_INFO: if(m->size!=12)goto failure;e->info.min_subsong=(int32_t)msg_u32(m->data);e->info.max_subsong=(int32_t)msg_u32(m->data+4);e->info.current_subsong=(int32_t)msg_u32(m->data+8);if(e->info.min_subsong<0||e->info.max_subsong>255||e->info.current_subsong<e->info.min_subsong||e->info.current_subsong>e->info.max_subsong){e->info.min_subsong=e->info.max_subsong=e->info.current_subsong=-1;}break;
   case UADE_REPLY_PLAYERNAME: copy_msg(e->info.player,m);break;
   case UADE_REPLY_MODULENAME: copy_msg(e->info.module,m);break;
   case UADE_REPLY_FORMATNAME: copy_msg(e->info.format,m);break;
   case UADE_REPLY_MSG: {
    /* This HST replayer can continue generating Paula noise even when
       InitPlayer failed. Reject its explicit failure, not quiet music. */
    static const char failure[]="InitPlayer function returned fail";
    if(!strcmp(e->player,"/uade/players/Jochen_Hippel_ST") &&
       m->size>=sizeof failure-1 && !memcmp(m->data,failure,sizeof failure-1) &&
       (m->size==sizeof failure-1 || m->data[sizeof failure-1]==0)) init_failed=1;
    break;
   }
   default: goto failure;
  }
 }
 if(!got_data)goto failure;
 if(init_failed){e->ended=1;return err(e,UADE_ERROR_INVALID_DATA,"Hippel ST player initialization failed");}
 if(bad){e->ended=1;return err(e,UADE_ERROR_INVALID_DATA,"Amiga player rejected or failed to replay module");}
 memcpy(e->scopes, ue_voice_scope_block, sizeof e->scopes);
 memcpy(e->float_block, ue_float_audio_block, sizeof e->float_block);
 e->avail=BLOCK_FRAMES;if(ending){if(tail<0||tail>req||(tail%4))goto failure;e->avail=(size_t)tail/4;e->ended=1;}
 uade_effect_run(&e->s.effects,e->block,(int)e->avail);e->total+=e->avail;
 if(e->s.config.use_timeouts && e->s.config.subsong_timeout>0 && e->total>=(uint64_t)e->rate*e->s.config.subsong_timeout)e->ended=1;
 return (int)e->avail;
 failure: fatal_session(e);return err(e,UADE_ERROR_EMULATOR,"Core transport failed or timed out");
}
static void free_config(struct uade_config *c){free(c->resampler);free(c->song_title);c->resampler=c->song_title=c->normalise_parameter=NULL;}
static int start_song(UADE_Engine *e,int subsong){int rc;char *module=e->path;
 free_config(&e->s.config);
 if(!uade_load_config(&e->s.config,"/uade/uade.conf"))return err(e,UADE_ERROR,"Embedded configuration missing");
 e->s.config.frequency=e->rate;e->s.ep=NULL;
 if(!uade_is_our_file(e->path,0,&e->s))return err(e,UADE_ERROR_FORMAT,"Unsupported module format");
 if(!strcmp(e->s.ep->playername,"custom")){strlcpy(e->player,e->path,sizeof e->player);module="";}else snprintf(e->player,sizeof e->player,"/uade/players/%s",e->s.ep->playername);
 if(!uade_alloc_song(&e->s,e->path))return err(e,UADE_ERROR_MEMORY,"Song allocation failed");
 uade_set_ep_attributes(&e->s);e->s.config.frequency=e->rate;uade_set_effects(&e->s);uade_effect_reset_internals();
 memset(&e->info,0,sizeof e->info);e->info.min_subsong=e->info.max_subsong=e->info.current_subsong=-1;strlcpy(e->info.player,e->s.ep->playername,sizeof e->info.player);
 if(!strcmp(e->s.ep->playername,"Jochen_Hippel_ST")) e->info.hippel_st_replayer=2;
 rc=uade_song_initialization("/uade/score",e->player,module,&e->s);
 if(rc){uade_unalloc_song(&e->s);if(rc==UADECORE_CANT_PLAY)return err(e,UADE_ERROR_FORMAT,"Core could not load player/module");fatal_session(e);return err(e,UADE_ERROR_EMULATOR,"Core initialization failed");}
 e->loaded=1;e->ended=0;e->pos=e->avail=0;e->total=0;
 if(subsong>=0 && uade_send_u32(UADE_COMMAND_SET_SUBSONG,(uint32_t)subsong,&e->s.ipc)){fatal_session(e);return err(e,UADE_ERROR_EMULATOR,"Subsong request failed");}
 rc=fetch(e);if(rc<0)return rc;return UADE_OK;
}
static int init_cb(void *p){UADE_Engine *e=p;uade_spawn(&e->s,"embedded","/uade/uaerc");return 0;}
UADE_Engine *UADE_Create(uint32_t rate){UADE_Engine *e;if(rate<8000||rate>384000||!ue_claim())return NULL;e=calloc(1,sizeof *e);if(!e){ue_release();return NULL;}e->rate=rate;if(ue_start_worker()||ue_front_run(init_cb,e)){ue_close_worker();free(e);ue_release();return NULL;}e->worker=1;return e;}
/* The immutable player map is freed at destruction; all fields are owned by eagleplayer.c. */
static void free_store(struct eagleplayerstore *p){size_t i,j;if(!p)return;for(i=0;i<p->nplayers;i++){struct eagleplayer *ep=&p->players[i];struct uade_attribute *a=ep->attributelist;while(a){struct uade_attribute *next=a->next;free(a->s);free(a);a=next;}for(j=0;j<ep->nextensions;j++)free(ep->extensions[j]);free(ep->extensions);free(ep->playername);}free(p->map);free(p->players);free(p);}
void UADE_Destroy(UADE_Engine *e){if(!e)return;ue_close_worker();if(!ue_poisoned())ue_clear_files();uade_unalloc_song(&e->s);free_config(&e->s.config);free_store(e->s.playerstore);free(e);ue_release();}
static int stop_cb(void *p){UADE_Engine *e=p;int rc=reboot(e);if(!rc){ue_clear_files();e->path[0]=0;e->ended=1;}return rc;}
static int guarded(UADE_Engine *e,int(*fn)(void*),void *p){int r;if(!e||e->failed||ue_worker_failed()||ue_poisoned())return err(e,UADE_ERROR_EMULATOR,"Engine unavailable; destroy context");e->error[0]=0;r=ue_front_run(fn,p);if(ue_worker_failed()){fatal_session(e);if(r>=0)r=UADE_ERROR_EMULATOR;}if(r<0&&!e->error[0])err(e,r,"UADE operation failed");return r;}
int UADE_Stop(UADE_Engine *e){return guarded(e,stop_cb,e);}
static int valid_name(const char *name){return name&&*name&&strlen(name)<900&&!strchr(name,'/')&&!strchr(name,'\\')&&!strchr(name,':')&&strcmp(name,".")&&strcmp(name,"..");}
int UADE_AddMemoryFile(UADE_Engine *e,const char *name,const void *data,size_t size){char path[PATH_MAX];if(!e||!valid_name(name)||!data||!size||size>MAX_MODULE)return UADE_ERROR_INVALID_DATA;if(e->loaded||e->failed)return err(e,UADE_ERROR_BUSY,"Stop current song before registering companions");snprintf(path,sizeof path,"/modules/%s",name);return ue_add_file(path,data,size,1)?UADE_ERROR_MEMORY:0;}
struct load_args{UADE_Engine *e;const void *data;size_t size;const char *name;int copy;};
static int load_cb(void *p){struct load_args *a=p;UADE_Engine *e=a->e;int rc;if(e->loaded){rc=reboot(e);if(rc)return rc;ue_clear_files();}snprintf(e->path,sizeof e->path,"/modules/%s",a->name);if(ue_add_file(e->path,a->data,a->size,a->copy))return err(e,UADE_ERROR_MEMORY,"Module memory registration failed");rc=start_song(e,-1);if(rc<0&&!e->failed){if(e->loaded)reboot(e);if(!e->failed){ue_clear_files();e->path[0]=0;}}return rc;}
int UADE_LoadMemoryEx(UADE_Engine *e,const void *data,size_t size,const char *name,UADE_MemoryMode mode){struct load_args a={e,data,size,name,mode==UADE_MEMORY_COPY};if(!e||!data||!size||size>MAX_MODULE||!valid_name(name)||(mode!=UADE_MEMORY_COPY&&mode!=UADE_MEMORY_REFERENCE))return err(e,UADE_ERROR_INVALID_DATA,"Invalid module buffer or filename");return guarded(e,load_cb,&a);}
int UADE_LoadMemory(UADE_Engine *e,const void *data,size_t size,const char *name){return UADE_LoadMemoryEx(e,data,size,name,UADE_MEMORY_COPY);}
int UADE_LoadFile(UADE_Engine *e,const wchar_t *filename){unsigned char *data=NULL;size_t size;char name[1024];const wchar_t *base,*p;int rc;if(!e||!filename||!*filename)return UADE_ERROR_INVALID_DATA;base=filename;for(p=filename;*p;p++)if(*p==L'/'||*p==L'\\')base=p+1;
#ifdef _WIN32
 if(!WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,base,-1,name,sizeof name,NULL,NULL))return err(e,UADE_ERROR_INVALID_DATA,"Invalid filename");
#else
 {size_t n=wcstombs(name,base,sizeof name);if(n==(size_t)-1||n>=sizeof name)return err(e,UADE_ERROR_INVALID_DATA,"Invalid filename");name[n]=0;}
#endif
 if(ue_read_disk(filename,&data,&size))return err(e,UADE_ERROR_INVALID_DATA,"Cannot read module file");rc=UADE_LoadMemory(e,data,size,name);free(data);return rc;}
struct render_args{UADE_Engine *e;int16_t *pcm;uint32_t frames;int16_t *scopes;float *native;};
static int render_cb(void *p){struct render_args *a=p;UADE_Engine *e=a->e;uint32_t done=0;if(!e->loaded)return err(e,UADE_ERROR,"No module loaded");while(done<a->frames){size_t n;if(e->pos==e->avail){int r=fetch(e);if(r<0)return r;if(!r)break;}n=e->avail-e->pos;if(n>a->frames-done)n=a->frames-done;if(a->pcm)memcpy(a->pcm+2*done,e->block+2*e->pos,n*2*sizeof *a->pcm);
 if(a->native)memcpy(a->native+2*done,e->float_block+2*e->pos,n*2*sizeof *a->native);
 if(a->scopes)memcpy(a->scopes+4*done,e->scopes+4*e->pos,n*8);
 done+=(uint32_t)n;e->pos+=n;}return (int)done;}
int UADE_Render(UADE_Engine *e,int16_t *pcm,uint32_t frames){struct render_args a={e,pcm,frames,NULL,NULL};if(!e||!pcm||!frames||frames>1048576)return UADE_ERROR_INVALID_DATA;return guarded(e,render_cb,&a);}
int UADE_RenderWithScopes(UADE_Engine *e, int16_t *pcm, int16_t *scopes, uint32_t frames)
{struct render_args a={e,pcm,frames,scopes,NULL};
 if(!e||!pcm||!scopes||!frames||frames>1048576)return UADE_ERROR_INVALID_DATA;
 return guarded(e,render_cb,&a);}

int UADE_RenderFloat(UADE_Engine *e,float *pcm,uint32_t frames)
{struct render_args a={e,NULL,frames,NULL,pcm};
 if(!e||!pcm||!frames||frames>1048576)return UADE_ERROR_INVALID_DATA;
 return guarded(e,render_cb,&a);}
int UADE_RenderFloatWithScopes(UADE_Engine *e,float *pcm,int16_t *scopes,uint32_t frames)
{struct render_args a={e,NULL,frames,scopes,pcm};
 if(!e||!pcm||!scopes||!frames||frames>1048576)return UADE_ERROR_INVALID_DATA;
 return guarded(e,render_cb,&a);}

struct sub_args{UADE_Engine *e;int sub;};
static int sub_cb(void *p){struct sub_args *a=p;UADE_Engine *e=a->e;int rc;if(!e->loaded)return UADE_ERROR;rc=reboot(e);if(rc)return rc;return start_song(e,a->sub);}
int UADE_Reset(UADE_Engine *e){struct sub_args a={e,-1};return guarded(e,sub_cb,&a);}
int UADE_SetSubsong(UADE_Engine *e,int sub){struct sub_args a={e,sub};if(!e||sub<0||sub>255||e->info.min_subsong<0||sub<e->info.min_subsong||sub>e->info.max_subsong)return UADE_ERROR_INVALID_DATA;return guarded(e,sub_cb,&a);}
int UADE_IsFinished(UADE_Engine *e){return !e||e->failed||!e->loaded||(e->ended&&e->pos==e->avail);}
int UADE_GetSubsongCount(UADE_Engine *e){return e&&e->loaded&&e->info.min_subsong>=0?e->info.max_subsong-e->info.min_subsong+1:0;}
int UADE_GetSubsong(UADE_Engine *e){return e&&e->loaded?e->info.current_subsong:-1;}
int UADE_GetInfo(UADE_Engine *e,UADE_Info *info){if(!e||!info||!e->loaded)return UADE_ERROR;*info=e->info;return 0;}
const char *UADE_GetLastError(UADE_Engine *e){return e?e->error:"Invalid engine";}
