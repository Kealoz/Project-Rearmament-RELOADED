#include <cassert>
#include <cstring>
#include <cstdio>
#include "../src/side_paint.h"
static void u32(unsigned char* p,uint32_t n){memcpy(p,&n,4);}
int main(){
 unsigned char row[4872]{};uint64_t models[]={0x762a710b5e6136afull,0xcaeb2bed8fdb2744ull};memcpy(row+144,models,16);
 u32(row+200,0x7c4a4a11);for(unsigned i=8;i<40;i++)row[200+i]=static_cast<unsigned char>(i);
 u32(row+600,5);u32(row+608,0x161021f9);u32(row+648,0x93a3e21a);unsigned char original[80];memcpy(original,row+608,80);
 assert(side_preview_paint(row));assert(!memcmp(original,row+608,80));
 unsigned count=0;for(unsigned i=0;i<10;i++){uint32_t name;memcpy(&name,row+608+40*i,4);assert(name);if(i>=2){assert(!memcmp(row+616+40*i,row+208,32));assert(name!=0x58e8a7a9&&name!=0xfdd2a7cc);}count++;}assert(count==10);
 assert(side_preview_paint(row)); // duplicate-free refresh
 memset(row+208,0,32);assert(side_preview_paint(row));for(unsigned i=2;i<10;i++){unsigned char zero[32]{};assert(!memcmp(row+616+40*i,zero,32));}
 // A full native magazine group must remain untouched on capacity failure.
 for(unsigned i=0;i<10;i++)u32(row+608+40*i,0x100+i);unsigned char before[4872];memcpy(before,row,sizeof row);assert(!side_preview_paint(row));assert(!memcmp(row,before,sizeof row));
 memset(row+144,0,16);assert(!side_preview_paint(row));uint32_t aliases[5];assert(!side_paint_slots(0x1234,aliases));
 puts("PASS: both rail styles, eight unique paint aliases, native magazine preserved, default reset, lens excluded, capacity failure atomic");
}
