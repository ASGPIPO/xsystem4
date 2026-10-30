/* Execute real VM initialization with target-global indices unlike heap slots. */
#define VM_PRIVATE
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system4/ain.h"
#include "system4/instructions.h"
#include "system4/string.h"
#include "vm.h"
#include "vm/page.h"
#include "vm/heap.h"
static void actual_refs(const char *path)
{
 int error;struct ain *p=ain_open(path,&error);assert(p);int count=0;
 for(int i=0;i<p->nr_initvals;i++){
  struct ain_initval *v=&p->global_initvals[i];int t=p->globals[v->global_index].type.data;
  switch(t){case AIN_REF_STRING:case AIN_REF_STRUCT:case AIN_REF_ARRAY_TYPE:case AIN_REF_ARRAY:case AIN_REF_DELEGATE:case AIN_REF_INT:case AIN_REF_FLOAT:case AIN_REF_BOOL:case AIN_REF_LONG_INT:case AIN_REF_FUNC_TYPE:if(v->int_value!=-1)count++;default:break;}
 }
 printf("REAL_AIN %s nonnull_global_ref_initializers=%d total_initvals=%d\n",path,count,p->nr_initvals);ain_free(p);
}
int main(int argc,char **argv)
{
 setbuf(stdout,NULL);if(argc>1){actual_refs(argv[1]);return 0;}
 struct ain *p=ain_new(6,0);p->alloc=-1;p->main=0;p->nr_functions=1;p->functions=calloc(1,sizeof(*p->functions));
 p->functions[0].name=strdup("main");p->functions[0].return_type.data=AIN_INT;
 p->code_size=8;p->code=calloc(8,1);p->code[0]=PUSH;p->code[6]=RETURN;
 p->nr_globals=8;p->globals=calloc(8,sizeof(*p->globals));
 for(int i=0;i<8;i++){p->globals[i].name=strdup("fixture");p->globals[i].type.data=AIN_INT;}
 p->globals[0].type.data=AIN_REF_STRING;p->globals[1].type.data=AIN_REF_INT;p->globals[2].type.data=AIN_VOID;
 p->globals[3].type.data=AIN_STRING;p->globals[6].type.data=AIN_STRING;
 p->nr_initvals=5;p->global_initvals=calloc(5,sizeof(*p->global_initvals));
 p->global_initvals[0]=(struct ain_initval){.global_index=0,.data_type=AIN_INT,.int_value=6};
 p->global_initvals[1]=(struct ain_initval){.global_index=1,.data_type=AIN_INT,.int_value=7};
 p->global_initvals[2]=(struct ain_initval){.global_index=3,.data_type=AIN_STRING,.string_value=strdup("other")};
 p->global_initvals[3]=(struct ain_initval){.global_index=6,.data_type=AIN_STRING,.string_value=strdup("initialized")};
 p->global_initvals[4]=(struct ain_initval){.global_index=7,.data_type=AIN_INT,.int_value=45};
 assert(vm_execute_ain(p)==0);
 int ref=heap[0].page->values[0].i,data=heap[0].page->values[6].i;
 printf("string_ref_slot=%d target_slot=%d scalar_ref=(%d,%d)\n",ref,data,heap[0].page->values[1].i,heap[0].page->values[2].i);
 assert(ref==data);assert(heap[ref].ref==2);assert(!strcmp(heap_get_string(ref)->text,"initialized"));
 assert(heap[0].page->values[1].i==0 && heap[0].page->values[2].i==7);
 heap[0].page->values[heap[0].page->values[2].i].i=46;assert(heap[0].page->values[7].i==46);
 puts("PASS real VM string ref target and scalar page/index pair with forward initialization");return 0;
}
