#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "sc68/file68.h"
#include "sc68/file68_opt.h"
static int phase;
int _dupenv_s(char **value, size_t *size, const char *name) {
  const char *s = 0;
  *value = 0; *size = 0;
  if (!strcmp(name,"HOMEDRIVE") && phase==0) s="C:";
  if (!strcmp(name,"HOMEPATH") && phase==0) s="\\Music";
  if (!strcmp(name,"HOME") && phase==1) s="/home/test";
  if (!strcmp(name,"SC68_USER_PATH") && phase==2) s="first";
  if (!strcmp(name,"SC68_USER_PATH") && phase==3) s="second";
  if (!strcmp(name,"SC68_USER_PATH") && phase==4) return 12;
  if (!strcmp(name,"SC68_USER_PATH") && phase==5) s="";
  if (s) { *size=strlen(s)+1; *value=malloc(*size); assert(*value); memcpy(*value,s,*size); }
  return 0;
}
int main(void) {
  char arg0[]="test"; char *argv[]={arg0,0};
  option68_t *opt;
  for (phase=0;phase<2;phase++) {
    assert(file68_init(1,argv)==1);
    opt=option68_get("user-path",opt68_ALWAYS); assert(opt);
    assert(!strcmp(opt->val.str,phase==0?"C:/Music/sc68":"/home/test/.sc68"));
    file68_shutdown();
  }
  phase=2; assert(file68_init(1,argv)==1);
  opt=option68_get("user-path",opt68_ALWAYS); assert(opt);
  assert(!strcmp(option68_getenv(opt,opt68_ALWAYS),"first"));
  phase=3; assert(!strcmp(option68_getenv(opt,opt68_ALWAYS),"second"));
  phase=4; assert(!option68_getenv(opt,opt68_ALWAYS)); assert(!strcmp(opt->val.str,"second"));
  phase=5; assert(!strcmp(option68_getenv(opt,opt68_ALWAYS),""));
  phase=6; assert(!option68_getenv(opt,opt68_ALWAYS));
  phase=3; assert(!strcmp(option68_getenv(opt,opt68_ALWAYS),"second"));
  file68_shutdown();
  puts("MSVC environment lookup mock: passed");
  return 0;
}
