// 3G checks run through the real cabinet, publication and export path.
static void noOffense(const KeyInput &k){
 assert(!k.a && !k.b && !k.c && !k.spellcard && !k.changeCard);
}
static void neutralG(int side){
 for(int d:{70,220,460}){
  for(int action:{199,200,204}){
   Match m;start(m,2,side,d);
   auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
   auto &k=m.right.input;
   b.action=Action(action);
   for(int i=0;i<100;i++){
    b.frameCount=i;a.position.y=(i/20%2)*100;
    m.tick();
    if(action==199)noOffense(k);
    assert(!k.b&&!k.c);
   }
  }
 }
 {
  Match m;start(m,2,side,450);
  auto &b=m.p2.objectBase;auto &k=m.right.input;
  m.tick();assert(k.c==1 && k.horizontalAxis==side);
  b.action=Action(411);
  for(int i=0;i<55;i++){b.frameCount=i;m.tick();noOffense(k);}
  b.action=ACTION_IDLE;
  for(int i=0;i<63;i++){m.tick();noOffense(k);}
  finishVisit(m);
  assert(has(events(),"6B requests 0 | vs ground 0 | 6C requests 1 | 6B starts 0 | 6C starts 1 | dash shots 0"));
 }
 for(int y:{70,140,250}){
  Match m;start(m,2,side,500);m.p1.objectBase.position.y=y;
  for(int i=0;i<180;i++){m.tick();assert(!m.right.input.b&&!m.right.input.c);}
 }
 {
  Match m;start(m,2,side,400);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;auto &k=m.right.input;
  a.action=Action(401);m.tick();assert(k.d==1 && k.horizontalAxis==side);
  b.action=Action(200);
  for(int i=1;i<60;i++){a.frameCount=i;b.frameCount=i;m.tick();noOffense(k);}
  a.action=b.action=ACTION_IDLE;
  for(int i=0;i<8;i++){m.tick();noOffense(k);}
 }
 for(int d:{75,420}){
  Match m;start(m,2,side,d);
  ObjectManager o{};o.position.x=580+side*240;o.position.y=30;o.speed.x=side*12;o.hitBoxCount=1;
  ShotNode h{},n{&h,&h,&o};h.next=&n;h.prev=&n;
  m.p1.objects.list={&h,1};
  for(int i=0;i<80;i++){m.tick();noOffense(m.right.input);assert(m.right.input.horizontalAxis*side<0);}
  o.hitBoxCount=0;
  for(int i=0;i<12;i++){m.tick();noOffense(m.right.input);}
  bool resume=false;
  for(int i=0;i<5;i++){m.tick();resume|=m.right.input.a||m.right.input.c;}
  assert(resume);
 }
 for(int mode:{0,1,2,3,4,5}){
  Match m;start(m,2,side,500);
  ObjectManager o{};o.position.x=580+side*500;o.position.y=30;o.hitBoxCount=1;
  ShotNode h{},n{&h,&h,&o};h.next=&n;h.prev=&n;
  m.p1.objects.list={&h,1};
  if(mode==1)m.p1.objects.list.size=97;
  if(mode==2)m.p1.objects.list.head=nullptr;
  if(mode==3)n.val=nullptr;
  if(mode==4)o.hitBoxes[0].left=-410;
  if(mode==5)o.hitBoxCount=6;
  m.tick();assert(bool(m.right.input.c)==(mode==0||mode==3));
 }
 {
  Match m;start(m,2,side,440);m.p2.objectBase.position.y=120;
  m.tick();assert(m.right.input.b==1 && !m.right.input.horizontalAxis);
 }
}
static void interceptG(int side){
 for(int mode=0;mode<10;++mode){
  Match m;start(m,2,side,150);auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  auto &report=m.menu._arcadeP2.report();
  a.position.y=130;
  for(int i=0;i<180;i++){m.tick();noOffense(m.right.input);}
  if(mode==8)m.p2.skillMap[0].notUsed=true;
  incoming(m,side);
  ObjectManager o{};o.position.x=590;o.position.y=30;o.hitBoxCount=1;
  ShotNode h{},n{&h,&h,&o};h.next=&n;h.prev=&n;
  switch(mode){
   case 1:a.position.x+=side*8;break;
   case 2:a.position.x=580-side*110;break;
   case 3:a.position.y=250;break;
   case 4:b.action=Action(199);break;
   case 5:m.p1.objects.list={&h,1};break;
   case 6:m.p2.currentSpirit=340;break;
   case 7:++m.frame;break;
   case 9:a.position.y=0;break;
  }
  m.tick();m.tick();
  assert(report.risingInputs==unsigned(mode==0));
  if(!mode){
   for(int i=0;i<40;i++){incoming(m,side);m.tick();m.tick();}
   assert(report.risingInputs==1);
  }
 }
}
static void launchG(int side){
 for(int mode=0;mode<9;++mode){
  Match m;start(m,2,side,110);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;auto &k=m.right.input;
  b.position.y=44;b.hitBoxCount=1;b.frameCount=4;
  contact(m,304,mode==1 ? 150:71);noOffense(k);
  b.hitBoxCount=0;a.hitstop=b.hitstop=0;
  a.position.y=204;
  for(int i=0;i<22;i++){if(mode==2)a.position.x=580+side*(120+4*i);b.frameCount=i%11;m.tick();noOffense(k);}
  a.action=Action(77);b.position.y=0;b.action=ACTION_IDLE;
  a.position.x=580+side*(mode==2?204:24);
  if(mode==3)m.p2.skillMap[0].notUsed=true;
  if(mode==4)m.p2.combo.limit=100;
  if(mode==5)m.p2.currentSpirit=200;
  m.tick();
  if(mode==3){assert(k.b==1&&k.verticalAxis>0&&!k.horizontalAxis);continue;}
  if(mode==2)a.position.x=580+side*198;
  if(mode==6)a.action=ACTION_IDLE;
  if(mode==7)a.position.x=580-side*70;
  if(mode==8)b.action=Action(199);
  m.tick();m.tick();
  assert((k.b==1)==(mode==0||mode==2));assert(!k.c);
  if(mode==0||mode==2) {
   b.action=Action(500);b.frameCount=6;m.tick();b.frameCount=0;a.hp-=100;m.tick();
   b.action=Action(50);m.tick();
   finishVisit(m);auto h=events();assert(!has(h,"combo/6C"));
   assert(has(h,"combo 623B 1"));assert(has(lineOf(h,"PHASE"),"combo/623B"));assert(has(lineOf(h,"P1_DAMAGE"),"combo/623B"));
   assert(has(lineOf(h,"HURT"),"combo/623B"));
   assert(has(h,"anti-air buttons 0"));
  }
 }
}
static void cardsG(int side){
 for(int mode=0;mode<8;mode++){
  Match m;start(m,2,side,80);
  Card spell{205,4};Card *base[]={&spell,&spell,&spell,&spell};
  m.p2.hand={base,4,0,4};m.p2.cardCount=4;
  if(mode==1||mode==2)m.p2.cardCount=3;
  if(mode==2)m.p2.effectiveWeather=WEATHER_CLOUDY;
  if(mode==3)m.p2.effectiveWeather=WEATHER_MOUNTAIN_VAPOR;
  if(mode==4)m.p2.effectiveWeather=WEATHER_TYPHOON;
  if(mode==5)spell.id=201;
  if(mode==6)m.p2.objectBase.position.y=35;
  contact(m,302,mode==7?150:50);
  bool cast=mode==0||mode==2;
  assert(bool(m.right.input.spellcard)==cast);
  if(cast){m.p2.objectBase.action=Action(605);m.tick();}
  finishVisit(m);auto h=events();
  if(cast){assert(has(h,"spell buttons 1 | spell candidates 1 | selected spells 205 | affordable spells 205"));
    assert(has(lineOf(h,"INPUT"),mode==2?"card=205 cost=3 hand=3":"card=205 cost=4 hand=4"));}
  if(mode==1)assert(has(h,"selected spells 205 | affordable spells none"));
  if(mode==3)assert(!has(h,"card=")&&has(h,"selected spells none"));
 }
 for(int mode=0;mode<6;++mode) {
  Match m;m.p1.characterIndex=mode==1?1:14;start(m,2,side,140);
  Card spell{207,2};Card *base[]={&spell,&spell};
  m.p2.hand={base,2,0,2};m.p2.cardCount=2;
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  a.action=Action(304);a.frameCount=14;a.hitBoxCount=mode==2?0:1;
  if(mode==3)b.action=Action(150);
  m.tick();a.hitBoxCount=0;b.action=ACTION_IDLE;
  if(mode==4)m.p2.cardCount=1;
  if(mode==5)a.frameCount=22;
  bool cast=false;for(int i=0;i<10;i++){++a.frameCount;m.tick();cast|=bool(m.right.input.spellcard);}
  assert(cast==(mode==0));
 }
}
static void pilotTests(){
 for(int id=0;id<20;++id)for(int side:{-1,1})for(int dist:{70,500}){Match m;start(m,id,side,dist);m.p2.objectBase.action=Action(199);for(int i=0;i<55;i++){m.tick();noOffense(m.right.input);}}
 for(int side:{-1,1}){
  neutralG(side);interceptG(side);launchG(side);cardsG(side);
  for(int id:{0,2,17}){
   Match m; m.p1.characterIndex=14;start(m,id,side,135);
   auto &a=m.p1.objectBase;a.action=Action(304);
   for(int i=0;i<=14;i++){
    a.frameCount=i;a.hitBoxCount=i==14;m.tick();
    assert(m.right.input.horizontalAxis*side<0);
    #ifdef SHARED
    assert(!m.right.input.verticalAxis);
    #else
    assert(bool(m.right.input.verticalAxis)==(id!=2));
    #endif
   }
  }
 }
 std::cout<<"3G two-sided projectile, guard, tech, dash, 623B, juggle, spell and trace checks passed.\n";
}
