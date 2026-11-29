#include "internal.h"
#include "vfs.h"
#include "ossupport.h"
#include "unixatomic.h"
#include "sysconfig.h"
#include "sysdeps.h"
#include "options.h"
#include "readcpu.h"
#include "uae.h"
#include "songdb.h"
#ifdef _MSC_VER
#define TLS __declspec(thread)
#else
#define TLS _Thread_local
#endif
static TLS jmp_buf *guard;
static TLS int fatal_code;
extern int ue_cancelled(void);
extern void ue_memory_cleanup(void);
void uade_fatal(int code,const char *where){(void)where;fatal_code=code;if(guard)longjmp(*guard,1); /* all legacy execution must occur inside a guard */ ue_poison();}
void uade_checkpoint(void){if(ue_cancelled())uade_fatal(0,"cancelled");}
static int front_guard(int (*fn)(void *),void *arg){jmp_buf j;int rc;guard=&j;if(setjmp(j)==0)rc=fn(arg);else{ue_fail_session();rc=UADE_ERROR_EMULATOR;}guard=NULL;uv_clear_open_files();return rc;}
#ifdef _MSC_VER
int ue_front_run(int (*fn)(void *),void *arg){__try{return front_guard(fn,arg);}__except(EXCEPTION_EXECUTE_HANDLER){guard=NULL;ue_poison();ue_fail_session();return UADE_ERROR_EMULATOR;}}
#else
int ue_front_run(int (*fn)(void *),void *arg){return front_guard(fn,arg);}
#endif
int ue_core_run(void){jmp_buf j;int rc;char *args[]={"uadecore","-i","command","-o","response",NULL};guard=&j;fatal_code=0;if(setjmp(j)==0)rc=uade_main(5,args);else rc=fatal_code;guard=NULL;uv_clear_open_files();return rc;}
void ue_core_cleanup(void){ue_memory_cleanup();free(table68k);table68k=NULL;discard_prefs(&currprefs);changed_prefs.unknown_lines=NULL;}
char *uade_strsep(char **s,const char *delim){char *p,*end;if(!s||!*s)return NULL;p=*s;end=p+strcspn(p,delim);if(*end){*end=0;*s=end+1;}else *s=NULL;return p;}
size_t strlcpy(char *d,const char *s,size_t n){size_t k=strlen(s);if(n){size_t c=k<n?k:n-1;memcpy(d,s,c);d[c]=0;}return k;}
size_t strlcat(char *d,const char *s,size_t n){size_t k=0;while(k<n&&d[k])k++;return k+strlcpy(d+k,s,n-k);}
char *uade_dirname(char *d,char *s,size_t n){const char *p=strrchr(s,'/');size_t k=p?(size_t)(p-s):0;if(k>=n||!k)return NULL;memcpy(d,s,k);d[k]=0;return d;}
void uade_portable_initializations(void){}
/* No native filesystem fallback. Amiga ENV: and S: map to embedded resources. */
UadeVFile *uade_open_amiga_file(char *name,const char *playerdir){char path[PATH_MAX];const char *p;UadeVFile *f;(void)playerdir;if(!name||strstr(name,".."))return NULL;if(!strncasecmp(name,"ENV:",4))snprintf(path,sizeof path,"/uade/players/ENV/%s",name+4);else if(!strncasecmp(name,"S:",2))snprintf(path,sizeof path,"/uade/players/S/%s",name+2);else if(name[0]=='/')return uv_open(name,"rb");else if(strchr(name,':'))return NULL;else{snprintf(path,sizeof path,"/modules/%s",name);f=uv_open(path,"rb");if(f)return f;snprintf(path,sizeof path,"/uade/players/%s",name);}for(p=path;*p;p++)if(*p=='\\')*((char*)p)='/';return uv_open(path,"rb");}
size_t atomic_fread(void *p,size_t s,size_t n,UadeVFile *f){return uv_read(p,s,n,f);}
void *atomic_read_file(size_t *n,const char *path){return uv_read_file(path,n);}
/* Optional writable user databases are intentionally not part of embedded engine. */
int uade_read_song_conf(const char *f){(void)f;return 0;}
void uade_lookup_volume_normalisation(struct uade_state *s){(void)s;}
int uade_alloc_song(struct uade_state *s,const char *filename){struct uade_song *song=calloc(1,sizeof *song);if(!song)return 0;strlcpy(song->module_filename,filename,sizeof song->module_filename);song->min_subsong=song->max_subsong=song->cur_subsong=-1;song->playtime=-1;s->song=song;return 1;}
void uade_unalloc_song(struct uade_state *s){if(s->song){free(s->song->buf);free(s->song);s->song=NULL;}}
