#include <cassert>
#include <cstdio>
#include "catalog.h"
int main(){catalog::Catalog c;std::string error;assert(catalog::Load(L"projects/rearmed-manufacturers/freelancer-standard-0116/build/editor-fixture",&c,&error));assert(c.objects.size()==13&&c.rows.size()==997);unsigned conq=0,chain=0;for(auto& o:c.objects){conq+=o->name=="HMG-31 Conqueror";chain+=o->name=="M-100S Chaingun";}assert(conq==1&&chain==1);for(auto& r:c.rows)assert(r.Live()&&!r.Stat()&&!r.shared);puts("PASS: native editor parser loads13 pages/997 private fields; Freelancer and Royal each appear once");}
