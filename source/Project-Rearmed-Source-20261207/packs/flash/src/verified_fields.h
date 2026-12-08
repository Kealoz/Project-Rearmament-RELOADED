#pragma once
#include <string.h>
#include "hellforge_mod.h"
typedef void (*RcExpectedValue)(HfRef,const HfSet*,unsigned char[8]);
/* Per-call snapshots only. No component address survives a verification pass
 * or entity-data reload. Consecutive fields share one lookup/read. */
static int rc_verify_fields(const HfApi* hf,HfRef target,const HfSet* sets,size_t count,RcExpectedValue adjust){
    if(!count)return 1;
    if(!hf||!sets||!hf->read)return 0;
    unsigned char snapshot[8192];
    for(size_t first=0;first<count;){
        const char* component=sets[first].field.component;if(!component)return 0;
        size_t end=first;uint32_t lo=8192,hi=0,bytes=0;uintptr_t row=0;
        while(end<count&&sets[end].field.component&&!strcmp(component,sets[end].field.component)){
            const HfField* f=&sets[end].field;
            if(!f->size||f->size>8||(uint32_t)f->offset+f->size>sizeof snapshot)return 0;
            if(f->offset<lo)lo=f->offset;
            if((uint32_t)f->offset+f->size>hi)hi=f->offset+f->size;
            end++;
        }
        if(!strcmp(component,"DamageInfo")){if(!hf->damage_row)return 0;row=hf->damage_row((uint32_t)target);bytes=sizeof(HfDamageInfo);}
        else if(!strcmp(component,"ProjectileSettings")){if(!hf->projectile_row)return 0;row=hf->projectile_row((uint32_t)target);bytes=sizeof(HfProjectileSettings);}
        else if(!strcmp(component,"ExplosionSettings")){if(!hf->explosion_row)return 0;row=hf->explosion_row((uint32_t)target);bytes=sizeof(HfExplosionSettings);}
        else {if(!hf->component_record)return 0;row=hf->component_record(component,target,&bytes);}
        if(!row||!bytes||hi>bytes||hf->read(row+lo,snapshot,hi-lo))return 0;
        for(size_t i=first;i<end;i++){
            const HfSet* s=&sets[i];unsigned char expected[8]={0};size_t value_bytes=0;
            switch(s->value.type){
                case HF_TYPE_U8:{uint8_t v=(uint8_t)s->value.number;memcpy(expected,&v,1);value_bytes=1;break;}
                case HF_TYPE_U16:{uint16_t v=(uint16_t)s->value.number;memcpy(expected,&v,2);value_bytes=2;break;}
                case HF_TYPE_U32:{uint32_t v=(uint32_t)s->value.number;memcpy(expected,&v,4);value_bytes=4;break;}
                case HF_TYPE_I32:{int32_t v=(int32_t)s->value.number;memcpy(expected,&v,4);value_bytes=4;break;}
                case HF_TYPE_F32:{float v=(float)s->value.number;memcpy(expected,&v,4);value_bytes=4;break;}
                case HF_TYPE_U64:memcpy(expected,&s->value.u64,8);value_bytes=8;break;
                default:return 0;
            }
            if(value_bytes!=s->field.size||s->field.type!=s->value.type)return 0;
            if(adjust)adjust(target,s,expected);
            if(memcmp(snapshot+s->field.offset-lo,expected,s->field.size))return 0;
        }
        first=end;
    }
    return 1;
}
