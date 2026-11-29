#include "Segment.h"
#include <cassert>
int main() {
 VirtualStrip strip(2, ColorOrder::RGBCCT); Segment s(&strip, 0, 1);
 s.setPrimaryColor(1,2,3,60,180); s.getConfig().primaryKelvin=4000;
 s.setPrimaryRGB(10,20,30); assert(s.getConfig().ww()==60 && s.getConfig().cw()==180 && s.getConfig().primaryKelvin==4000);
 s.setPrimaryWhiteLevel(0); s.setPrimaryWhiteLevel(240);
 assert(s.getConfig().ww()==60 && s.getConfig().cw()==180 && s.getConfig().primaryKelvin==4000);
 s.setPrimaryWhiteChannels(200,200); s.setPrimaryWhiteLevel(400);
 assert(s.getConfig().ww()==200 && s.getConfig().cw()==200 && !s.getConfig().primaryKelvin);
 s.setPrimaryRGB(0,0,0,true); assert(!s.getConfig().ww() && !s.getConfig().cw() && !s.getConfig().primaryKelvin);
 s.setPrimaryColor(1,2,3,0,0); assert(!s.getConfig().cw());
}
