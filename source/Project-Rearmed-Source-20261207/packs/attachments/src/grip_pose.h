#pragma once
/* Build25480438: CWC+4856 chooses the character hand shape; +4852=2
 * makes native8230C9..8231CD take IK_left from the underbarrel child.
 * Keep that child/model and target unchanged. Replace only known alternate
 * hand-shape variants in SDK-owned deltas; native and foreign rows untouched.
 * Original selectors were captured from the running native and cloned rows.
 */
typedef uintptr_t (*RcGripMember)(const uint64_t*,uint64_t,unsigned,unsigned,unsigned);
static int rc_grip_pose(const HfApi* hf,const uint64_t t[10],unsigned slot,
 uint64_t key,uint64_t base_key,uint64_t model,RcGripMember find){
 uint32_t original=0,wanted=0;
 if(slot!=3)return 1;
 switch(model){
 case 0x1ccc1838cf7137c4ull:original=0x8b6a1c60u;wanted=0xf37e786du;break; /* AngledGrip */
 case 0xce5a33e0063824f1ull:original=0x33963a49u;wanted=0xe4899bbbu;break; /* VerticalGrip */
 case 0x177863efec0c9807ull:original=0xc6e64aa7u;wanted=0xe4899bbbu;break;
 default:return 1;
 }
 if(!hf||!find||!key||key==base_key||base_key!=model)return 0;
 uintptr_t own=find(t,key,271,4856,4),native=find(t,base_key,271,4856,4);
 uintptr_t own_kind=find(t,key,271,4852,4),native_kind=find(t,base_key,271,4852,4);
 uintptr_t own_model=find(t,key,271,192,8),native_model=find(t,base_key,271,192,8);
 uint32_t before=0,source=0,kind=0,source_kind=0,check=0;uint64_t current_model=0,source_model=0;
 if(!own||!native||own==native||!own_kind||!native_kind||own_kind==native_kind||!own_model||!native_model||own_model==native_model||
  hf->read(own,&before,4)||hf->read(native,&source,4)||source!=original||
  hf->read(own_kind,&kind,4)||hf->read(native_kind,&source_kind,4)||kind!=2||source_kind!=2||
  hf->read(own_model,&current_model,8)||hf->read(native_model,&source_model,8)||current_model!=model||source_model!=model||
  (before!=original&&before!=wanted))return 0;
 if(before==wanted)return 1;
 if(hf->write(own,&wanted,4)||hf->read(own,&check,4)||check!=wanted){hf->write(own,&before,4);return 0;}
 return 1;
}
