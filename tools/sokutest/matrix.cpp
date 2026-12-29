#include "ArcadeP2.hpp"
#include <cstdio>
#include <cassert>
using namespace SokuLib;
// The driver emits one applied flag and eight 32-bit key counters per synthetic sample.
// Cases include missed polls, disabled frames, round changes and projectile threats.
static_assert(sizeof(bool)==1 && sizeof(KeyInput)==32);
int main(){
 for(int level=0;level<2;level++)
 for(unsigned left=0;left<20;left++)
 for(unsigned right=0;right<20;right++){
  ArcadeP2 ai;
  KeymapManager k1{},k2{};KeyManager lk{&k1},rk{&k2};
  CharacterManager p1{},p2{};p1.keyManager=&lk;p2.keyManager=&rk;
  p1.characterIndex=left;p2.characterIndex=right;
  BattleManager match{p1,p2};
  const int moves[]={320,505,565,408,197,303,198,401,5,50,0,6,214,602,98,199,304,308};
  const int bot[]={0,0,0,0,150,159,0,0,0,0,300,320,321,410,209,50,0,0,0,0,0,0,0,0,0,0,0};
  auto &a=p1.objectBase;auto &b=p2.objectBase;
  for(unsigned i=0;i<1500;++i){
   a.action=static_cast<Action>(moves[(i/29+left)%18]); b.action=static_cast<Action>(bot[(i/18)%27]);
   a.frameCount=i%29;b.frameCount=i%18;
   a.hitstop=b.hitstop=(i%7==0)?2:0;
   a.hitBoxCount=a.action>=300 && i%29==6;
   b.hitBoxCount=b.action>=300 && i%18==3;
   b.position.x=580;
   a.position.x=580+(i%257<129?1:-1)*(80.f+float(i*13%380));
   a.position.y=(i%149<75)?120.f:0.f;
   b.position.y=(i%293<24)?50.f:0.f;
   p2.currentSpirit=i%179<12?80:1000;
   p2.effectiveWeather=i%325<40?WEATHER_TYPHOON:WEATHER_CLEAR;
   if(i==702)++match.currentRound;
   const bool on=i%181!=16;
   ai.sample(match,i,on,level>0);
   bool controlled=false;
   if(i%197!=10)controlled=ai.apply(k2,on);
   if(std::fwrite(&controlled,sizeof controlled,1,stdout)!=1 ||
      std::fwrite(&k2.input,sizeof k2.input,1,stdout)!=1) return 1;
  }
 }
}
