#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/brushcutter.c"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"failed %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int calls;
static uint64_t original(void* a,uint32_t e,uint32_t b,uint32_t m,float sp,uint64_t s6,uint64_t s7){(void)a;(void)e;(void)b;(void)m;(void)sp;(void)s6;(void)s7;++calls;return 987;}
int main(void){
 next_ability=original;brushcutter_entity=123;
 HfWeaponEvent event={0};event.avatar=44;event.entity=55;event.resource=123;held_changed(NULL,&event,NULL);
 CHECK(attack_ability(NULL,44,1,1,1.f,5,6)==987 && calls==1 && pending_sound==44);
 pending_sound=0;attack_ability(NULL,66,1,1,1.f,0,0);CHECK(!pending_sound);
 attack_ability(NULL,44,3000,1,1.f,0,0);CHECK(!pending_sound);
 event.resource=321;held_changed(NULL,&event,NULL);attack_ability(NULL,44,1,1,1.f,0,0);CHECK(!pending_sound);
 event.resource=123;held_changed(NULL,&event,NULL);attack_ability(NULL,55,6,1,1.f,0,0);CHECK(pending_sound==55);
 puts("PASS: chainsaw sound queues only for local held Brushcutter attacks; native return/call preserved; other weapons and sound abilities never queue.");
}

int rc_set_penetration_trait(const HfApi* a,uint64_t e,uint32_t item,uint32_t trait){(void)a;assert(e==brushcutter_entity&&item==brushcutter_item&&trait==658390125u);return 1;}
