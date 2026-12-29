#include "ArcadeCombat.hpp"
#include <cstdio>
#include <array>
#include <cassert>
#include <cstring>
using namespace SokuLib;
struct Run {
 int moveCount=0, rises=0;
 std::array<KeyInput,180> inputs{};
};
Run run(int p1, int p2, int side, bool close) {
 CharacterManager human{}, ai{};
#ifdef TEST_TEMPEST
 ai.effectiveWeather=WEATHER_TEMPEST;
#endif
 ai.characterIndex=p2; human.characterIndex=p1;
 human.currentSpirit=ai.currentSpirit=1000;
 ai.objectBase.position={580,0};
 human.objectBase.position={580+side*150.f,0};
 ArcadeCombat control;
 KeyInput keys{};
 for(int i=0;i<18;++i) control.decide(human,ai,keys,true);
 Run r;
 int prev=5, last=5;
 for(int i=0;i<180;++i){
   human.objectBase.position={580+side*(close && i<=10 ? (150.f-4.f*i) : (close?110.f:150.f)),120};
   control.decide(human,ai,keys,true);
   r.inputs[i]=keys;
   int x=(keys.horizontalAxis>0)-(keys.horizontalAxis<0);
   int y=(keys.verticalAxis>0)-(keys.verticalAxis<0);
   int digit=5+x*side-3*y;
   if(prev==6 && last==2 && digit==3 && (keys.b==1||keys.c==1)){ if (p2==1 || p2==2) assert(keys.b==1 && !keys.c); ++r.moveCount; }
   if(control.risingButton()) ++r.rises;
   prev=last; last=digit;
 }
 return r;
}
int main() {
 int comparisons=0;
 for (int id=0;id<20;id++){
  auto a=run(14,id,-1,false),b=run(14,id,-1,true);
  for(int side:{-1,1}) for(bool close:{false,true}){
   auto r=run(14,id,side,close);
   for (int human=0;human<20;human++) {
    auto test=run(human,id,side,close);
    assert(!std::memcmp(&r.inputs,&test.inputs,sizeof(r.inputs)));
    if (id==2 || id==1 || id==17) assert(test.moveCount==(close?1:0) && test.rises==test.moveCount);
    ++comparisons;
   }
  }
  if (id==1 || id==2 || id==17) printf("%s hover 623B/C=%d flagged=%d, closing 623B/C=%d flagged=%d\n",ArcadeCombat::name(id),a.moveCount,a.rises,b.moveCount,b.rises);
 }
 printf("P1 identity comparisons passed %d\n", comparisons);
}
