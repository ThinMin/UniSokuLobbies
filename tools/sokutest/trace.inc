// Two artificial state streams. Both attacks are recorded. Vary only
// which one precedes an observed transition to hurt.
std::string probe(bool afterAir)
{
 Match m;
 m.enter();
 m.p1.characterIndex=14;
 m.p2.characterIndex=2;
 auto &a=m.p1.objectBase;
 auto &b=m.p2.objectBase;
 for(bool air : {true,false}){
    if(!air){
       m.menu._arcadeP2.suspend();
       ++m.battle.currentRound;
    }
    b.action=ACTION_IDLE;
    b.hp=10000;
    a.position.x=air?430:510;
    a.position.y=0;
    m.warm();
    if(air) {
       incoming(m,-1);assert(m.right.input.horizontalAxis==-1&&m.right.input.verticalAxis==0);
       m.tick();assert(m.right.input.horizontalAxis==0&&m.right.input.verticalAxis==1);
       m.tick();assert(m.right.input.horizontalAxis==-1&&m.right.input.verticalAxis>0&&m.right.input.b==1);
       b.action=static_cast<Action>(500);
    } else {
       m.tick();assert(m.right.input.a==1);
       b.action=ACTION_5A;
    }
    for(int i=0;i<14;++i){b.frameCount=i;b.hitBoxCount=(i==6);m.tick();}
    if(air==afterAir) {
      b.action=static_cast<Action>(50); b.hp=9500;
      std::cout<<"Synthetic hurt after "<<(air?"623B command + special action":"ground 5A")<<"\n";
    }else b.action=ACTION_IDLE;
    m.tick();
 }
 m.p1.score=2;m.p2.score=1;
 m.battle.matchState=5; m.tick(false);
 finishVisit(m);
 return latestReport();
}
static std::string events(){
 std::ifstream in("LocalAI-events.txt",std::ios::binary);assert(in);
 return {std::istreambuf_iterator<char>(in),{}};
}
static bool has(const std::string &s,const std::string &part){return s.find(part)!=std::string::npos;}
static std::string lineOf(const std::string &s,const std::string &prefix){
 auto n=s.find("\n"+prefix+" ");assert(n!=std::string::npos);++n;
 return s.substr(n,s.find('\n',n)-n);
}
static void mixedTests(){
 Match m; m.p1.characterIndex=14;start(m,2);
 m.p2.skillMap[3].level=2;m.tick();
 m.p1.score=0;m.p2.score=2;m.battle.matchState=6;m.tick(false);m.tick(false);
 m.menu._arcadeP2.leaveBattle();
 m.battle.matchState=2;m.p2.characterIndex=17;m.p2.score=0;m.tick();
 m.menu._arcadeP2.leaveBattle();
 m.tick();m.p1.score=1;m.battle.matchState=5;m.tick(false);
 finishVisit(m);
 auto h=events();
 assert(has(h,"Trace 3F | matches 3"));
 assert(has(h,"Match 1 | P1 Tenshi (14) | P2 Sakuya (2) | result P2 | score 0-2"));
 assert(has(h,"Match 2 | P1 Tenshi (14) | P2 Meiling (17) | result incomplete"));
 assert(has(h,"Match 3 | P1 Tenshi (14) | P2 Meiling (17) | result incomplete"));
 assert(has(h,"3=2"));
 assert(has(h,"mixed matchups"));
}
static void landingTest(){
 Match m; m.p1.characterIndex=14;start(m,2,-1,150);
 auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
 incoming(m,-1);m.tick();m.tick();assert(m.right.input.b==1);
 b.action=static_cast<Action>(500);b.position.y=50;b.hitBoxCount=1;m.tick();
 b.hitBoxCount=0;b.frameCount=9;m.tick();
 b.position.y=0;b.action=static_cast<Action>(10);b.frameCount=1;m.tick();
 b.action=static_cast<Action>(50);b.hp-=120;a.action=ACTION_5B;m.tick();finishVisit(m);
 auto h=lineOf(events(),"HURT");
 assert(has(h,"anti-air/623B")&&has(h,"recent-only")&&has(h,"prev=10@1")&&has(h,"p1=400@"));
}
static void transitionTests(){
 for(int type=0;type<6;type++){
  Match m; m.p1.characterIndex=14;start(m,2,-1,150);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  a.position.y=135;
  for (int d:{140,136,132}) {a.position.x=580-d;m.tick();}
  a.position.x=580-128;
  if(type==0) {m.tick();m.left.pause=1;m.tick(false);m.left.pause=0;}
  if(type==1) {m.tick();m.tick();m.menu.sampleArcadeP2(m.battle,++m.frame);m.tick();}
  if(type==2) {m.tick();m.tick();m.tick();++m.frame;m.tick();}
  if(type==3) {m.tick();m.tick();m.tick();for(int i=0;i<15;++i)m.tick();}
  if(type==4) {m.tick();a.position.x=730;m.tick();}
  if(type==5) {m.tick();m.tick();m.menu.sampleArcadeP2(m.battle,++m.frame);m.menu._arcadeP2.suspend();}
  b.action=static_cast<Action>(500);m.tick();b.action=static_cast<Action>(50);m.tick();finishVisit(m);
  auto h=events();
  assert(!has(lineOf(h,"HURT"),"anti-air/623B"));
  if(type==0||type==4)assert(has(h,"INTERRUPTED"));
  if(type==1||type==5)assert(has(h,"NOT_DELIVERED")&&!has(h,"\nINPUT "));
  if(type==2)assert(has(h,"missing-tick"));
  if(type==3)assert(has(h,"NO_START"));
 }
 for(int type=0;type<3;type++){
  Match m; m.p1.characterIndex=14;start(m,2);m.tick();
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  b.action=ACTION_5A;b.hitBoxCount=1;m.tick();
  a.action=static_cast<Action>(type==0?50:150); a.hitstop=b.hitstop=type==2?0:4;m.tick();
  b.action=static_cast<Action>(159);m.tick();
  finishVisit(m);auto h=events();
  assert(has(h,"wrong-block"));
  if(type==0)assert(has(lineOf(h,"P1_HURT"),"hit-evidence"));
  else assert(has(lineOf(h,"P1_GUARD"),type==1?"block-evidence":"unknown"));
 }
 {
  Match m;m.p1.characterIndex=2;start(m,14);
  contact(m,320);m.p2.objectBase.action=static_cast<Action>(402);m.p2.objectBase.frameCount=7;
  m.tick();m.tick();m.tick();finishVisit(m);
  assert(has(events(),"combo/623B")&&has(events(),"anti-air buttons 0"));
 }
}
static void storageTests(){
 namespace fs=std::filesystem;
 {const auto was=events();entry();assert(events()==was);
  Match cancel; cancel.enter();finishVisit(cancel);assert(events()==was);}
 {const auto was=events();fs::create_directory("LocalAI-events.721.tmp");
  Match err;err.enter();err.tick();finishVisit(err);
  assert(events()==was&&has(err.menu.message,"Could not save LocalAI-events.txt"));
  fs::remove("LocalAI-events.721.tmp");}
 {Match overflow;overflow.enter();
  for(int i=0;i<40;++i){
   for(int j=0;j<120;++j){
    overflow.p2.objectBase.action=j%2?ACTION_5A:ACTION_IDLE;
    overflow.p1.skillMap[0].level=j%5;
    overflow.tick();
   }
   overflow.menu._arcadeP2.leaveBattle();
  }
  finishVisit(overflow);auto e=events();
  assert(has(e,"omitted matches 8")&&!has(e,"omitted events 0")&&!has(e,"omitted loadouts 0"));
  assert(has(e,"Match 40 ")&&!has(e,"Match 1 "));
  assert(e.size()<600000);
  std::cout<<"Overflow test bytes "<<e.size()<<", controller size "<<sizeof(ArcadeP2)<<"\n";
 }
}
static void testEvents(){
 gameParams.stageId=8;gameParams.randomSeed=1234;
 gameParams.leftPlayerInfo.deck=1;gameParams.rightPlayerInfo.deck=2;
 const auto x=probe(true),air=events(),y=probe(false),ground=events();
 assert(x==y&&air!=ground);
 assert(air.find(x+"Trace 3F")==0);
 assert(has(air,"result P1 | score 2-1 | stage 8 | decks 1/2 | seed 1234"));
 assert(has(lineOf(air,"HURT"),"anti-air/623B"));
 assert(has(lineOf(ground,"HURT"),"poke/5A"));
 assert(has(lineOf(air,"HURT"),"prev=500@13"));
 assert(has(lineOf(ground,"HURT"),"prev=300@13"));
 assert(has(air,"anti-air buttons 1")&&has(air,"rising inputs 1"));
 std::cout<<lineOf(air,"HURT")<<"\n"<<lineOf(ground,"HURT")<<"\n";
 if(auto d=std::getenv("TEST_OUT")){
   std::ofstream(std::string(d)+"/synthetic-air.txt",std::ios::binary)<<air;
   std::ofstream(std::string(d)+"/synthetic-ground.txt",std::ios::binary)<<ground;
 }
 mixedTests();landingTest();transitionTests();storageTests();
 std::cout<<"Passed trace attribution, lifecycle, bounded storage and export-failure checks.\n";
}
