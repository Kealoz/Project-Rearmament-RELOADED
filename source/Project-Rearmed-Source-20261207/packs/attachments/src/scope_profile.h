/* Only the SDK-owned Advanced Sniper Optic delta is edited. Its native
 * 10x parent remains untouched. Offsets/layout verified in the live capture;
 * focal values come from NicerJD's supplied WeaponData, not a guessed camera.
 * Range labels/zeroing and actual magnification are changed together. */
static const struct ScopeVector {unsigned offset;float native[3],wanted[3];} scope_vectors[]={
 {116,{2,3,4},{2,4,6}},
 {316,{.8f,1,1.25f},{.6f,.7f,.9f}},
 {340,{50,100,200},{50,150,300}},
};
static int scope_profile(const uint64_t t[10],unsigned a){
 if(a!=30)return 1;
 const AttachmentDef* d=&attachment_defs[a];uintptr_t dst[N(scope_vectors)];
 float before[N(scope_vectors)][3],check[3];
 for(unsigned i=0;i<N(scope_vectors);i++){
  const struct ScopeVector* v=&scope_vectors[i];
  dst[i]=member(t,d->key,236,v->offset,12);uintptr_t base=member(t,d->base_key,236,v->offset,12);
  if(!dst[i]||!base||dst[i]==base||api->read(base,check,12)||memcmp(check,v->native,12)||api->read(dst[i],before[i],12))return 0;
  if(memcmp(before[i],v->native,12)&&memcmp(before[i],v->wanted,12))return 0;
 }
 for(unsigned i=0;i<N(scope_vectors);i++){
  if(!memcmp(before[i],scope_vectors[i].wanted,12))continue;
  if(api->write(dst[i],scope_vectors[i].wanted,12)||api->read(dst[i],check,12)||memcmp(check,scope_vectors[i].wanted,12)){
   for(unsigned j=0;j<=i;j++)api->write(dst[j],before[j],12);
   return 0;
  }
 }
 return 1;
}
