/* Compare actual Parts glyph textures with an unclipped GPU rendering. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system4/string.h"
#include "system4/utfsjis.h"
#include "parts.h"
#include "xsystem4.h"
#include "../src/parts/parts_internal.h"

int main(int argc, char **argv)
{
 assert(argc==2);
 config.game_name="Glyph bounds regression";
 config.game_dir=".";
 config.view_width=128;config.view_height=128;config.text_x_scale=1.f;
 config.font_paths[0]=argv[1];config.font_paths[1]=argv[1];
 sjis_set_encoding(SJIS_ENCODING_CP936);
 assert(PE_Init());
 const char *samples[]={" ","\xa1\xa1","O","K","W","g","j","0","9","\xd6\xd0","\xce\xc4","\xb2\xe2","\xca\xd4","\xa3\xb1","\xa3\xac","\xa1\xad"};
 const int weights[]={FW_NORMAL,FW_BOLD,FW_HEAVY};
 const float edges[]={0.f,.1f,.5f,2.f};
 const float scales[]={.9375f,1.f,1.25f};
 int cases=0,failed=0;
 for(int w=0;w<3;w++)for(int e=0;e<4;e++)for(int sc=0;sc<3;sc++)for(unsigned i=0;i<sizeof(samples)/sizeof(*samples);i++){
  config.text_x_scale=scales[sc];
  struct parts *p=parts_get(100);
  struct parts_text *t=parts_get_text(p,0);
  t->ts.size=24;t->ts.weight=weights[w];text_style_set_edge_width(&t->ts,edges[e]);
  struct string *str=cstr_to_string(samples[i]);parts_text_append(p,t,str);free_string(str);
  assert(t->nr_lines==1 && t->lines[0].nr_chars==1);
  assert(t->lines[0].height==(int)text_style_height(&t->ts));
  struct parts_text_char *ch=&t->lines[0].chars[0];
  Texture reference={0};gfx_init_texture_rgba(&reference,128,96,(SDL_Color){0,0,0,0});
  gfx_render_textf(&reference,32,32,(char*)samples[i],&t->ts,false);
  unsigned char *expected=gfx_get_pixels(&reference),*actual=gfx_get_pixels(&ch->t);
  int lost=0;
  for(int y=0;y<96;y++)for(int x=0;x<128;x++){
   int ax=x-32-ch->off.x,ay=y-32-ch->off.y;
   unsigned char got=ax>=0 && ay>=0 && ax<ch->t.w && ay<ch->t.h ? actual[(ay*ch->t.w+ax)*4+3] : 0;
   if(got!=expected[(y*128+x)*4+3])lost++;
  }
  if(lost){failed++;printf("FAIL case%u weight%d edge%.1f scale%.4f pixels%d offset%d,%d canvas%d,%d\n",i,weights[w],edges[e],scales[sc],lost,ch->off.x,ch->off.y,ch->t.w,ch->t.h);}
  cases++;free(expected);free(actual);gfx_delete_texture(&reference);PE_ReleaseParts(100);
 }
 printf("GPU cases=%d failures=%d font=%s\n",cases,failed,argv[1]);
 return failed!=0;
}
