/* Verify production DD1 save/load with original-engine padding and NULL arrays. */
#define VM_PRIVATE
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "vm/heap.h"
#ifndef DUNGEON_SOURCE
#define DUNGEON_SOURCE "../src/dungeon/dungeon.c"
#endif
#include DUNGEON_SOURCE
static int reveals;
void __wrap_dungeon_map_reveal(struct dungeon_context *ctx,int x,int y,int z,bool from_walk_data)
{
 assert(ctx && x>=0 && y==0 && z==0 && from_walk_data);reveals++;
}
static void drop(struct page *p){delete_page_vars(p);free_page(p);}
int main(int argc,char **argv)
{
 setbuf(stdout,NULL);heap_init();struct dungeon_context ctx={0};ctx.dgn=dgn_new(2,1,1);
 struct page *p=NULL;bool padded=argc>1 && !strcmp(argv[1],"padding");
 if(padded){
  union vm_value dim={.i=17};p=alloc_array(1,&dim,AIN_ARRAY_INT,0,false);
  int vals[]={0,1,11,2,1,1,1,0};for(int i=0;i<8;i++)p->values[i].i=vals[i];
 }
 ctx.dgn->cells[0].walked=1;ctx.dgn->cells[1].walked=3;assert(dd1_save_walk_data(&ctx,23,&p));
 assert(p->values[0].i==0 && p->values[1].i==(padded?2:1));
 int offset=padded?8:2;assert(p->nr_vars==offset+6);assert(p->values[offset].i==23);
 assert(p->values[offset+1].i==2 && p->values[offset+2].i==1 && p->values[offset+3].i==1);
 assert(p->values[offset+4].i==1 && p->values[offset+5].i==3);
 if(padded){assert(p->values[2].i==11 && p->values[6].i==1);}
 ctx.dgn->cells[0].walked=ctx.dgn->cells[1].walked=0;
 assert(dd1_load_walk_data(&ctx,23,&p));assert(reveals==2);
 assert(ctx.dgn->cells[0].walked==1 && ctx.dgn->cells[1].walked==3);
 assert(dd1_save_walk_data(&ctx,23,&p));assert(p->values[1].i==(padded?2:1));
 drop(p);dgn_free(ctx.dgn);printf("PASS DD1 %s exact header/maps/cells, load and replacement save\n",padded?"original padding append":"NULL first save");return 0;
}
