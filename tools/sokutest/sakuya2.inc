static void defense2(int side){
 for(int rep=0;rep<10;rep++){
  Match m;m.p1.characterIndex=14;start(m,2,side,84+rep*5);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;auto &k=m.right.input;
  b.action=Action(304);a.action=Action(602);
  for(int i=0;i<56;++i){
   a.frameCount=i;
   if(i>=6)b.action=Action(5);
   m.p1.timeStop=(i>=7 && i<46)?3:0;
   if(i>=52)a.position.y=105;
   m.tick();assert(k.horizontalAxis*side<0&&!k.verticalAxis&&!k.d);noOffense(k);
  }
  a.action=ACTION_IDLE;a.position.y=0;
  bool resumed=false;for(int i=0;i<15;i++){m.tick();resumed|=k.a!=0;}
  assert(resumed);
 }
 for(int mode:{0,1}){
  Match m;m.p1.characterIndex=14;start(m,2,side,95);
  FrameData data{};auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;auto &k=m.right.input;
  a.frameData=&data;a.action=Action(mode==0?408:565);
  for(int i=0;i<46;i++){
   a.frameCount=i%15;data.attackFlags.lowHit=i%5<3;
   a.hitBoxCount=i%15==11;
   if(i==11)b.action=Action(160);
   b.frameCount=i%15;
   m.tick();assert(k.horizontalAxis*side<0 && bool(k.verticalAxis)==(mode==0));noOffense(k);
  }
  b.action=ACTION_IDLE;data.attackFlags.lowHit=false;
  for(int id:{304,320,321,320,304}){
   a.action=Action(id);a.frameCount=0;m.tick();
   assert(k.horizontalAxis*side<0&&bool(k.verticalAxis)==(id==320));
  }
 }
 {
  Match m;m.p1.characterIndex=14;start(m,2,side,92);
  auto &a=m.p1.objectBase;auto &k=m.right.input;
  a.action=Action(308);
  for(int y:{157,132,108,86,64,42,22,0,0}){
   a.position.y=y;m.tick();assert(k.horizontalAxis*side<0&&bool(k.verticalAxis)==(y<=30));
  }
  a.action=Action(304);m.tick();assert(!k.verticalAxis);
 }
}
static void escape2(int side){
 for(int mode=0;mode<12;++mode){
  Match m;m.p1.characterIndex=14;start(m,2,side,94);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;auto &k=m.right.input;
  a.action=Action(402);a.frameCount=33;b.action=Action(151);b.frameCount=0;m.tick();
  m.p2.currentSpirit=mode==1?401:290;
  b.action=mode==2?Action(155):Action(5);
  a.action=Action(mode==3?321:mode==4?304:mode==5?408:mode==6?402:406);
  a.frameCount=0;a.position.y=(a.action==406)?84:0;
  if(mode==7)m.p2.effectiveWeather=WEATHER_TYPHOON;
  if(mode==8)++m.frame;
  if(mode==9)a.position.x=580+side*65;
  if(mode==10)b.hitstop=1;
  ObjectManager obj{};obj.hitBoxCount=1;obj.position.x=585;
  ShotNode h{},node{&h,&h,&obj};h.next=&node;
  if(mode==11)m.p1.objects.list={&h,1};
  m.tick();
  bool launch=mode==0||mode==6;
  assert(bool(k.d)==launch);
  if(launch){
   assert(k.verticalAxis<0 && !k.horizontalAxis);
   b.action=Action(208);m.tick();b.action=Action(151);m.tick();
   b.action=Action(143);m.tick();m.tick();m.tick();
   finishVisit(m);auto log=events();
   assert(has(log,"escape inputs 1 | escape starts 1"));
   assert(has(log,"guard crushes 1") && has(log,"GUARD_CRUSH"));
   assert(has(log,"spirit=290 prevDir=8") && has(log,"JUMP_START"));
  }
 }
}
static void wake2(int side){
 for(int id:{197,198}){
  Match m;m.p1.characterIndex=14;start(m,2,side,94);
  auto &a=m.p1.objectBase;auto &k=m.right.input;
  a.action=Action(97);m.tick();
  for(int i=0;i<32;i++){
   a.action=Action(id);a.frameCount=i;a.position.y=i>9&&i<25?12:0;
   a.position.x=580+side*(94-7*i);m.tick();noOffense(k);
  }
  assert(k.horizontalAxis*side<0);
  a.action=ACTION_IDLE;m.tick();assert(k.a==1);
 }
 {
  Match m;m.p1.characterIndex=14;start(m,2,side,94);
  auto &a=m.p1.objectBase;auto &k=m.right.input;a.action=Action(199);
  for(int i=0;i<15;i++){a.frameCount=i;m.tick();noOffense(k);}
  a.frameCount=15;m.tick();
  assert(k.a==1&&k.verticalAxis>0&&k.horizontalAxis*side>0);
 }
 {
  Match m;m.p1.characterIndex=14;start(m,2,side,120);
  m.p2.objectBase.action=Action(201);m.p2.objectBase.position.y=8;
  m.p1.objectBase.action=Action(214);m.p1.objectBase.position.y=89;
  m.tick();noOffense(m.right.input);
 }
}
static void cards2(int side){
 for(int card:{201,208})for(int n=0;n<7;n++){
  Match m;m.p1.characterIndex=14;start(m,2,side,card==201?116:122);
  Card spell{(unsigned short)card,3};Card *base[]={&spell,&spell,&spell};
  m.p2.hand={base,3,0,3};m.p2.cardCount=n==1?2:3;
  if(n==2)m.p2.effectiveWeather=WEATHER_MOUNTAIN_VAPOR;
  if(n==3)m.p2.effectiveWeather=WEATHER_TYPHOON;
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;auto &k=m.right.input;
  b.frameCount=16;contact(m,322,74);noOffense(k);
  a.hitstop=b.hitstop=0;
  for(int i=0;i<28;i++){
   b.frameCount=17+i;a.position.x=580+side*(card==201?956:502);
   m.tick();noOffense(k);
  }
  b.action=ACTION_IDLE;
  a.action=n==4?ACTION_IDLE:Action(card==201?74:76);a.frameCount=card==201?2:6;
  a.position.x=580+side*(card==201?986:499);a.position.y=card==201?26:151;
  if(n==5)a.position.x=580+side*120;
  m.tick();assert(bool(k.spellcard)==(n==0||n==6));
  b.action=Action(card+400+(n==6));m.tick();
  finishVisit(m);auto e=events();assert(!has(e,"combo/236B"));
  assert(has(e,"200 inputs 0 | 200 starts 0"));
  assert(has(e,std::to_string(card)+" starts 1")==(n==0));
 }
}
static void newChecks(){
 for(int side:{-1,1}){defense2(side);escape2(side);wake2(side);cards2(side);}
 std::cout<<"3G.2 passed both sides: 602, 408, 308, 565, escape, rolls, wakeup, backdash, 322, 201/208 and trace checks.\n";
}
