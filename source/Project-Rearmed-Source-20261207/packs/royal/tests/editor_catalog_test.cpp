#include <cassert>
#include <cstdio>
#include "catalog.h"
int main(){
    catalog::Catalog c;std::string error;
    assert(catalog::Load(L"projects/rearmed-manufacturers/royal-standard-0219/build/editor-fixture",&c,&error));
    assert(c.objects.size()==6&&c.rows.size()==581);
    unsigned chain=0,arms=0,ammo=0;
    for(auto& o:c.objects){
        chain+=o->name=="M-100S Chaingun";
        for(auto& category:o->page){
            if(o->name=="EXO-49L Lamplighter"&&category.title.rfind("Weapon",0)==0)arms++;
            if((o->name=="AR-23L Liberator Legacy"||o->name=="LMG-48 Resolute")&&category.title=="Ammunition"){ammo++;assert(category.parts[0].rows.size()==5);}
        }
    }
    assert(chain==1&&arms==2&&ammo==2);
    for(const auto& r:c.rows){assert(r.Live()&&!r.Stat()&&!r.shared);assert(r.component.find("ExplosionSettings")==std::string::npos||r.ref==1307);}
    puts("PASS: native F8 reader loads six pages and 581 private fields; two arms, both direct magazine tabs and one Chaingun page");
}
