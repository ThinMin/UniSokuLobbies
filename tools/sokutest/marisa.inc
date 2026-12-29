// Mirror observations from the 3G.2 visits. Only controller output and
// synthetic event associations are asserted, never a simulated damage value.
static void launch3(int side) {
 for(int state:{302,322,323,304}) for(int height:{0,12}) {
  Match m;m.p1.characterIndex=14;start(m,1,side,123);
  auto &b=m.p2.objectBase;
  FrameData data{};data.frameFlags.cancellable=true;b.frameData=&data;
  b.position.y=height;b.frameCount=state==322?14:0;
  contact(m,state,state==322?88:74);
  const auto &k=m.right.input;
  if(state==304 && !height)assert(k.c==1&&k.horizontalAxis*side>0);
  else for(int i=0;i<12;++i){noOffense(k);if(i>1)b.hitstop=0;m.tick();}
  finishVisit(m);auto s=events();assert(!has(s,"combo/236C"));
  assert(has(s,"combo/6C")==(state==304 && !height));
 }
 for(int state:{302,322}){
  Match m;start(m,1,side,94);
  Card c{203,3}; Card *cards[]={&c,&c,&c};m.p2.hand={cards,3,0,3};m.p2.cardCount=3;
  contact(m,state,74);assert(m.right.input.spellcard==1);
  m.p2.objectBase.action=Action(603);m.tick();finishVisit(m);
  assert(has(events(),"spell buttons 1 | spell candidates 1"));
 }
}
static void rise3(int side){
 for(int mode=0;mode<15;++mode){
  Match m;m.p1.characterIndex=14;start(m,1,side,240);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  a.action=Action(mode==1?78:mode==2?97:mode==3?180:mode==4?197:214);
  if(mode==5)m.p2.skillMap[1].notUsed=true;
  if(mode==6)m.p2.currentSpirit=399;
  if(mode==7||mode==14)b.action=Action(204);
  for(int i=0;i<7;++i){
   a.position.x=580+side*(mode==8?80-8*i:mode==9?120+4*i:240-10*i);
   a.position.y=mode==10?95+5*i:128;
   if(mode==11){a.position.x=580+side*235;b.position.x=580+side*(10*i);}
   if(mode==12&&i>=4)a.position.x=580+side*248;
   if(mode==13&&i>=4)a.action=Action(306);
   if(mode==14&&i>=4)m.p2.skillMap[1].notUsed=true;
   m.tick();
   if(m.right.input.b)assert((mode==0||mode==7)&&i==5);
  }
  auto attempts=m.menu._arcadeP2.report().risingInputs;
  assert(attempts==unsigned(mode==0||mode==7));
  if(mode==0||mode==7){
   for(int i=0;i<12;++i){b.action=Action(520);b.frameCount=i;m.tick();}
   b.frameCount=0;b.hitBoxCount=1;a.action=Action(77);a.hp-=1100;a.hitstop=b.hitstop=7;m.tick();
   b.frameCount=10;b.hitBoxCount=0;m.tick();b.frameCount=0;m.tick();
   b.action=Action(50);b.hp-=125;m.tick();
   finishVisit(m);auto s=events();
   assert(has(s,"PHASE")&&has(lineOf(s,"P1_HURT"),"#1 anti-air/623B"));
   assert(has(lineOf(s,"HURT"),"#1 anti-air/623B")&&has(s,"hurt during attack 1"));
   assert(has(s,"hit evidence 1")&&has(s,"hs=7/7"));
   if(const char *d=std::getenv("TEST_OUT"))
    std::ofstream(std::string(d)+"/synthetic-marisa.txt",std::ios::binary)<<s;
  }
 }
}
static void shots3(int side) {
 for(int state:{200,201,204}){
  Match m;start(m,1,side,433);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  b.action=Action(state);a.action=Action(400);
  for(int i=0;i<39;++i){a.frameCount=i;m.tick();noOffense(m.right.input);}
  a.action=ACTION_IDLE;
  for(int i=0;i<16;++i){m.tick();noOffense(m.right.input);}
  b.action=ACTION_IDLE;
  ObjectManager o{};o.hitBoxCount=1;o.position.x=590;
  ShotNode h{},node{&h,&h,&o};h.next=&node;m.p1.objects.list={&h,1};
  for(int i=0;i<10;++i){m.tick();noOffense(m.right.input);}
  m.p1.objects.list={};
  bool shot=false;
  for(int i=0;i<20;i++){m.tick();if(m.right.input.c){assert(m.right.input.horizontalAxis*side>0);shot=true;break;}}
  assert(shot);b.action=Action(411);m.tick();finishVisit(m);
  assert(has(events(),"6C starts 1 | dash shots 0"));
 }
}
static void round3(int side) {
 for(int fighter:{1,2,17})for(bool hard:{false,true}){
  Match m;m.p2.characterIndex=fighter;m.p1.characterIndex=14;
  m.p1.objectBase.position.x=580+side*105;
  m.enter(!hard);
  for(int r=0;r<2;r++) {
   m.battle.currentRound=r;
   for(int i=0;i<18;++i){
    auto &a=m.p1.objectBase;a.action=Action(i>=3?300:0);a.frameCount=i>=3?i-3:i;
    m.tick();auto &k=m.right.input;noOffense(k);assert(!k.d);
    assert((k.horizontalAxis*side<0)==(!hard && fighter!=17 && i>=3));
   }
  }
 }
 for(int human:{14,1}){
  Match m;m.p1.characterIndex=human;start(m,2,side,188);
  m.p1.objectBase.action=Action(604);m.p2.objectBase.action=Action(4);
  for(int i=0;i<89;++i){
   m.p1.objectBase.frameCount=i;m.p1.timeStop=i>=6&&i<46;
   m.tick();if(i==52)assert((m.right.input.horizontalAxis*side<0)==(human==14));
  }
  m.p1.objectBase.action=ACTION_IDLE;m.tick();assert(m.right.input.horizontalAxis*side>0);
 }
}
static void crush3(int side) {
 for(int mode=0;mode<7;mode++){
  Match m;m.p1.characterIndex=14;start(m,2,side,136);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  a.action=Action(406);a.position.y=80;b.action=Action(151);b.frameCount=1;
  m.p2.currentSpirit=130;
  ObjectManager o{};o.hitBoxCount=1;o.position.x=588;
  ShotNode h{},node{&h,&h,&o};h.next=&node;
  for(int i=0;i<=6;i++){
   a.frameCount=i;
   if(i==6){
    if(mode!=1)b.action=Action(5);
    if(mode==2)a.action=Action(300);
    if(mode==3)m.p1.objects.list={&h,1};
    if(mode==4)b.hitstop=4;
    if(mode==5)a.frameCount=10;
    if(mode==6)m.p2.effectiveWeather=WEATHER_TYPHOON;
   }
   m.tick();assert(bool(m.right.input.d)==(i==6&&mode==0));
  }
  if(mode==0){
   a.action=ACTION_IDLE;a.position.y=0;b.action=Action(208);b.position.y=142;
   for(int i=0;i<24;++i){m.tick();noOffense(m.right.input);}
   b.position.y=85;m.tick();assert(m.right.input.a==1);
   finishVisit(m);auto s=events();
   assert(has(s,"ESCAPE_CHECK")&&has(s,"locked p1=")&&has(s,"clear p1=")&&has(s,"escape starts 1"));
  }
 }
 {
  Match m;start(m,2,side,74);auto &a=m.p1.objectBase;a.action=Action(199);
  for(int i=15;i<20;i++){a.frameCount=i;m.tick();noOffense(m.right.input);}
  a.frameCount=20;m.tick();assert(m.right.input.a==1);
 }
 for(int mode=0;mode<5;++mode){
  Match m;start(m,2,side,mode==2?140:302);
  Card c{200,2};Card *deck[]={&c,&c,&c,&c,&c};m.p2.hand={deck,5,0,5};m.p2.cardCount=mode==1?4:5;
  auto &a=m.p1.objectBase;a.action=Action(mode==3?197:97);a.frameCount=mode==4?7:1;
  m.tick();assert(bool(m.right.input.spellcard)==(mode==0));
 }
}
static void telemetry3(int side){
 Match m;
 auto &deck=gameParams.rightPlayerInfo.effectiveDeck;
 deck.count=20;for(int i=0;i<20;i++)deck.ids[i]=201-(i%2);
 gameParams.leftPlayerInfo.effectiveDeck.count=19;
 start(m,1,side,301);
 m.p1.objectBase.position.y=210;m.tick();assert(m.right.input.d);
 m.p2.objectBase.action=Action(209);m.tick();
 finishVisit(m);auto s=events();
 assert(has(s,"Decks 1 | P1 unknown | P2 200,200,200,200,200,200,200,200,200,200,201,201"));
 assert(deck.ids[0]==201);deck.count=gameParams.leftPlayerInfo.effectiveDeck.count=0;
 assert(has(s,"movement jumps 1 | movement starts 1")&&has(s,"MOVE_JUMP")&&has(s,"jump inputs 0"));
}
static void checks3(){
 for(int side:{-1,1}){launch3(side);rise3(side);shots3(side);round3(side);crush3(side);telemetry3(side);}
 std::cout<<"3G.3 both sides passed routes, spell, trajectory, 520 phases, shots, openings, crush gaps, decks, movement and wakeup.\n";
}
