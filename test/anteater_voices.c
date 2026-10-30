/* Real Rance03 HLL voice ABI and legacy numeric log compatibility. */
#define VM_PRIVATE
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <ffi.h>
#include "vm/heap.h"
#ifndef ANTEATER_SOURCE
#define ANTEATER_SOURCE "../src/hll/AnteaterADVEngine.c"
#endif
#include ANTEATER_SOURCE
#include "../src/ffi.c"
static int libno;
static const char *expected_error;
_Noreturn void __wrap__vm_error(const char *fmt, ...)
{
 assert(expected_error && strstr(fmt,expected_error));
 puts("PASS expected production HLL bounds error");exit(79);
}
static void dispatch(const char *name)
{
 int no=ain_get_library_function(ain,libno,name);assert(no>=0);hll_call(libno,no);
}
static void add_name(const char *name)
{
 int slot=heap_alloc_string(cstr_to_string(name));stack_push(slot);dispatch("ADVLogList_AddVoice");assert(stack_ptr==0);
}
static void name_is(int page,int index,const char *expected)
{
 int slot=heap_alloc_string(cstr_to_string("old output to release"));stack_push(page);stack_push(index);stack_push(slot);
 dispatch("ADVLogList_GetADVLogVoice");assert(stack_ptr==0);
 struct string *out=heap_get_string(slot);assert(out && !strcmp(out->text,expected));assert(out->ref==2);heap_unref(slot);
}
static void drop(struct page *p) { delete_page_vars(p); free_page(p); }
static void old_numeric_history(void)
{
 struct iarray_writer w;iarray_init_writer(&w,"ADL");iarray_write(&w,0);iarray_write(&w,1);
 iarray_write(&w,1);struct string *text=cstr_to_string("kept historical text");iarray_write_string(&w,text);free_string(text);
 iarray_write(&w,2);iarray_write(&w,321);iarray_write(&w,654);iarray_write(&w,1);
 struct page *p=iarray_to_page(&w);iarray_free_writer(&w);
 assert(ADVLogList_Load(&p));drop(p);assert(ADVLogList_GetNumofADVLogVoice(0)==0);
 struct string *out=NULL;ADVLogList_GetADVLogText(0,0,&out);assert(!strcmp(out->text,"kept historical text"));free_string(out);
 p=NULL;assert(ADVLogList_Save(&p));ADVLogList_Clear();assert(ADVLogList_Load(&p));drop(p);
 add_name("new_named_voice.ogg");name_is(0,0,"new_named_voice.ogg");
 puts("PASS historical numeric ADL under named ABI preserves text, discards unrecoverable voice identifiers, roundtrips and accepts new names");
}
static void named(void)
{
 add_name("VOICE_first.ogg");add_name("VOICE_second.ogg");assert(ADVLogList_GetNumofADVLogVoice(0)==2);
 name_is(0,0,"VOICE_first.ogg");name_is(0,1,"VOICE_second.ogg");
 ADVLogList_SetEnable(false);add_name("ignored");assert(ADVLogList_GetNumofADVLogVoice(0)==2);ADVLogList_SetEnable(true);
 ADVLogList_AddNewPage();add_name("VOICE_third.ogg");
 for(int round=0;round<3;round++) {
  struct page *p=NULL;assert(ADVLogList_Save(&p));ADVLogList_Clear();assert(ADVLogList_Load(&p));drop(p);
  assert(ADVLogList_GetNumofADVLog()==2);assert(ADVLogList_GetNumofADVLogVoice(0)==2);
  name_is(0,0,"VOICE_first.ogg");name_is(0,1,"VOICE_second.ogg");name_is(1,0,"VOICE_third.ogg");
 }
 ADVLogList_Clear();assert(ADVLogList_GetNumofADVLogVoice(0)==0);
 puts("PASS real R03 string HLL dispatch, output ownership, disabled log, order, three save/load roundtrips and clear");
}
static void number_add(int n)
{
 stack_push(n);dispatch("ADVLogList_AddVoice");assert(stack_ptr==0);
}
static int number_get(int p,int n)
{
 stack_push(p);stack_push(n);dispatch("ADVLogList_GetADVLogVoice");assert(stack_ptr==1);return stack_pop().i;
}
static void numeric(void)
{
 number_add(321);number_add(654);assert(number_get(0,0)==321 && number_get(0,1)==654);assert(ADVLogList_GetADVLogVoiceLast(0)==654);
 for(int round=0;round<3;round++) {
  struct page *p=NULL;assert(ADVLogList_Save(&p));ADVLogList_Clear();assert(ADVLogList_Load(&p));drop(p);
  assert(number_get(0,0)==321 && number_get(0,1)==654);assert(ADVLogList_GetADVLogVoiceLast(0)==654);
 }
 ADVLogList_Clear();puts("PASS legacy numeric HLL dispatch, direct Crayfish/last access and three save/load roundtrips");
}
int main(int argc,char **argv)
{
 setbuf(stdout,NULL);heap_init();int error;ain=ain_open("/root/rance03/Rance03.ain",&error);assert(ain);
 libno=ain_get_library(ain,"AnteaterADVEngine");assert(libno>=0);
 struct ain_hll_function *a=get_fun(libno,"ADVLogList_AddVoice"),*g=get_fun(libno,"ADVLogList_GetADVLogVoice");
 assert(a && a->nr_arguments==1 && a->arguments[0].type.data==AIN_STRING);
 assert(g && g->nr_arguments==3 && g->arguments[2].type.data==AIN_REF_STRING);
 bool legacy=argc>1 && !strcmp(argv[1],"legacy");
 if(legacy){a->arguments[0].type.data=AIN_INT;g->nr_arguments=2;g->return_type.data=AIN_INT;}
 AnteaterADVEngine_PreLink();link_libraries();stack=calloc(32,sizeof(*stack));stack_ptr=0;ADVLogList_SetEnable(true);if(argc>1 && (!strcmp(argv[1],"badpage") || !strcmp(argv[1],"badindex"))) {
 add_name("bounded.ogg");expected_error=!strcmp(argv[1],"badpage")?"Invalid log number: %d":"Invalid voice number: %d";
 name_is(!strcmp(argv[1],"badpage")?99:0,99,"unreachable");assert(0);
 }
 if(legacy)numeric();else if(argc>1 && !strcmp(argv[1],"oldnumeric"))old_numeric_history();else named();
 ADVLogList_Clear();ain_free(ain);ain=NULL;free(stack);stack=NULL;return 0;
}
