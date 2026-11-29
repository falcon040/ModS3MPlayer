#include "vfs.h"
#include "internal.h"
#include "uade_resources.h"
#include "resource_lzma.h"
struct UadeVFile {
 const unsigned char *data;
 unsigned char *owned; /* Only an independently unpacked resource, never a module reference. */
 size_t size,pos; int eof; struct UadeVFile *next;
};
/* Open-file lists are per thread, to permit cleanup after a controlled longjmp. */
#ifdef _MSC_VER
#define TLS __declspec(thread)
#else
#define TLS _Thread_local
#endif
static TLS UadeVFile *opened;
static const UadeResource *find_resource(const char *name) {
 const UadeResource *r;
 if(!name)return NULL;
 for(r=uade_resources;r->name;r++)if(!strcasecmp(name,r->name))return r;
 return NULL;
}
static int resource_data(const UadeResource *r,const unsigned char **data,unsigned char **owned){
 const unsigned char *src; unsigned char *p;
 *data=NULL;*owned=NULL;
 if(r->offset>uade_resource_archive_size||r->packed_size>uade_resource_archive_size-r->offset)return 0;
 src=uade_resource_archive+r->offset;
 if(r->method==0){if(r->size!=r->packed_size)return 0;*data=src;}
 else if(r->method==1){
  p=malloc(r->size?r->size:1);if(!p)return 0;
  if(!uade_lzma_decode(src,r->packed_size,p,r->size)){free(p);return 0;}
  *data=p;*owned=p;
 }else return 0;
 if(uade_resource_crc32(*data,r->size)!=r->crc32){free(*owned);*owned=NULL;*data=NULL;return 0;}
 return 1;
}
UadeVFile *uv_open(const char *path,const char *mode) {
 const UadeResource *r; UadeVFile *f;
 if(!path||!mode||mode[0]!='r')return NULL;
 f=calloc(1,sizeof *f);if(!f)return NULL;
 r=find_resource(path);
 if(r){if(!resource_data(r,&f->data,&f->owned)){free(f);return NULL;}f->size=r->size;}
 else {f->data=ue_find_file(path,&f->size);if(!f->data){free(f);return NULL;}}
 f->next=opened;opened=f;return f;
}
/* Whole-file consumers own the result. Transfer an already decompressed buffer
 * rather than making a second copy. For stored resources and module references,
 * allocate a copy as required by the legacy atomic_read_file contract. */
void *uv_read_file(const char *path,size_t *size){
 UadeVFile *f;void *p;
 if(!size)return NULL;*size=0;
 f=uv_open(path,"rb");if(!f)return NULL;
 if(f->owned){p=f->owned;f->owned=NULL;}
 else {p=malloc(f->size?f->size:1);if(p&&f->size)memcpy(p,f->data,f->size);}
 if(p)*size=f->size;
 uv_close(f);return p;
}
size_t uv_read(void *p,size_t size,size_t n,UadeVFile *f){size_t avail,count;if(!f||!size||!n)return 0;avail=(f->size-f->pos)/size;count=n<avail?n:avail;if(count<n)f->eof=1;memcpy(p,f->data+f->pos,count*size);f->pos+=count*size;return count;}
int uv_seek(UadeVFile *f,long off,int origin){int64_t base,target;if(!f)return -1;base=origin==SEEK_SET?0:origin==SEEK_CUR?(int64_t)f->pos:origin==SEEK_END?(int64_t)f->size:-1;if(base<0)return -1;target=base+off;if(target<0||(uint64_t)target>f->size)return -1;f->pos=(size_t)target;f->eof=0;return 0;}
long uv_tell(UadeVFile *f){return f&&f->pos<=LONG_MAX?(long)f->pos:-1;}
size_t uv_size(UadeVFile *f){return f->size;}
int uv_close(UadeVFile *f){UadeVFile **p=&opened;while(*p&&*p!=f)p=&(*p)->next;if(!*p)return -1;*p=f->next;free(f->owned);free(f);return 0;}
void uv_clear_open_files(void){while(opened)uv_close(opened);}
char *uv_gets(char *p,int n,UadeVFile *f){int i=0;unsigned char c;if(n<2||!f)return NULL;while(i<n-1&&uv_read(&c,1,1,f)==1){if(c=='\r')continue;p[i++]=(char)c;if(c=='\n')break;}p[i]=0;return i?p:NULL;}
int uv_eof(UadeVFile *f){return f->eof;}
int uv_error(UadeVFile *f){return !f;}
