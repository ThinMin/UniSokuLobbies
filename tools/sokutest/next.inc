// Extracted prior/action/button positions. Interpolate only the missing middle digit.
static void sampledJuggles(int side){
 struct Span {int id,from,start,button,top,last,damage;};
 const Span opportunities[]={
 #include "positions.inc"
 };
 for(auto r:opportunities){
  Match m; m.p1.characterIndex=14;start(m,2,side,110);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  b.position.y=44;b.hitBoxCount=1;b.frameCount=4;
  contact(m,304,71);b.hitBoxCount=0;a.hitstop=b.hitstop=0;
  b.position.y=0;a.position.y=r.top+5;a.position.x=580+side*r.from;a.action=Action(77);m.tick();
  b.action=ACTION_IDLE;
  for(int i=0;i<=2;i++){
   b.frameCount=i;a.position.y=r.top+(r.last-r.top)*i/2;
   a.position.x=580+side*(r.start+(r.button-r.start)*i/2);
   m.tick();
  }
  assert((m.right.input.b==1)==bool(r.damage));
  finishVisit(m);
  auto s=events();assert(has(s," | build "));
  assert(has(s,"combo 623B 1")==bool(r.damage));
 }
}
static void testSetup(int side){
 for(int n=0;n<14;++n){
  Match m; m.p1.characterIndex=14;start(m,2,side,n==4?250:520);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  Card doll{200,2};Card *base[]={&doll,&doll};
  m.p2.hand={base,2,0,2};m.p2.cardCount=2;
  FrameData data{};b.frameData=&data;data.frameFlags.cancellable=true;
  b.action=Action(411);b.frameCount=28;
  a.action=Action(71);a.hitstop=6;
  ObjectManager o{};o.position.x=590;o.hitBoxCount=1;
  ShotNode h{},node{&h,&h,&o};h.next=&node;
  if(n==1)data.frameFlags.cancellable=false;
  if(n==2)m.p2.cardCount=1;
  if(n==3)m.p2.effectiveWeather=WEATHER_MOUNTAIN_VAPOR;
  if(n==5)a.action=Action(150);
  if(n==6)m.p2.effectiveWeather=WEATHER_TYPHOON;
  if(n==7)b.position.y=25;
  if(n==8)m.p1.objects.list={&h,1};
  if(n==9){b.action=ACTION_IDLE;a.action=Action(97);a.frameCount=5;}
  if(n==10){b.action=ACTION_IDLE;a.action=Action(97);a.frameCount=16;}
  if(n==11){b.action=ACTION_IDLE;a.frameCount=10;a.hitstop=0;}
  if(n==12){m.p2.cardCount=1;m.p2.effectiveWeather=WEATHER_CLOUDY;}
  m.tick();bool fire=n==0||n==9||n==11||n==12||n==13;
  assert(bool(m.right.input.spellcard)==fire);
  if(fire){
   b.action=Action(n==13?605:600);
   for(int i=0;i<15;++i){b.frameCount=i;m.tick();assert(!m.right.input.spellcard);}
  }
  finishVisit(m);auto ev=events();
  assert(has(ev,"setup/5S")==fire);
  assert(has(ev,"200 starts 1")==bool(fire&&n!=13));
  if(n==13)assert(has(lineOf(ev,"NO_START"),"setup/5S"));
  if(n==2||n==3)assert(has(ev,"200 ready samples 0"));
 }
}
static void jumpProof(int side){
 for(int n=0;n<7;++n){
  Match m; m.p1.characterIndex=14;start(m,2,side,n==1?115:70);
  auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
  FrameData data{};b.frameData=&data;
  a.position.y=79;a.action=Action(70);b.action=Action(402);
  auto &k=m.right.input;
  for(int i=12;i<=34;i++){
   b.frameCount=i;
   data.frameFlags.highJumpCancellable=i>=23&&n!=2;
   if(n==3)b.hitstop=2;
   if(n==4)a.action=Action(150);
   if(n==5)m.p2.combo.limit=100;
   m.tick();
   if(i<23)assert(!k.d);
   if(k.d){
    assert(i==23 && (n<2||n==6) && k.verticalAxis<0);
    assert((n==1)==bool(k.horizontalAxis));
    if(n!=6){b.action=Action(n==0?208:209);b.frameCount=0;m.tick();break;}
   }
  }
  for(int i=0;i<4;++i)m.tick();
  finishVisit(m);auto h=events();
  assert(has(h,"jump inputs 1")==bool(n<2||n==6));
  assert(has(h,"JUMP_START")==bool(n<2));
  assert(has(h,"NO_START")==bool(n==6));
  assert(has(h,"HJC_OPEN")==bool(n!=2&&n!=3));
 }
}
static void tenshiThreats(int side){
 for(unsigned p=0;p<20;++p){
  for(int action:{320,505,565}){
   Match m;m.p1.characterIndex=14;start(m,p,side,100);
   auto &a=m.p1.objectBase;auto &b=m.p2.objectBase;
   a.action=Action(action);
   const int end=action==505?31:action==565?24:15;
   for(int i=0;i<=end;i++){
    b.action=Action(action==320&&i<5?151:0);
    a.hitBoxCount=(action==565&&(i==13||i==23))||(action==320&&i>=12);
    a.frameCount=i;
    int d=action==505?381+9*i:action==565?227:131;
    a.position.x=580+side*d;
    m.tick();auto &k=m.right.input;
    noOffense(k);assert(k.horizontalAxis*side<0);
    if(action!=565)assert(k.verticalAxis>0);
   }
   a.action=ACTION_IDLE;a.hitBoxCount=0;a.position.x=580+side*70;
   bool recovered=false;for(int i=0;i<15;i++){m.tick();recovered|=m.right.input.a>0;}
   assert(recovered);
  }
 }
 for(int id:{0,1,2,14}){
  Match m;m.p1.characterIndex=id;start(m,2,side,130);
  m.p1.objectBase.action=Action(320);m.tick();assert((m.right.input.verticalAxis>0)==(id==14));
 }
}
static void pressure(int side){
 for(int n:{89,97,98,199}){
  Match m;m.p1.characterIndex=14;start(m,2,side,125);
  auto &a=m.p1.objectBase;a.action=Action(n);
  for(int i=0;i<15;i++){a.frameCount=i;m.tick();noOffense(m.right.input);}
  a.action=Action(199);a.frameCount=16;m.tick();assert(m.right.input.a==1);
 }
 for(int n:{10,214,215}){
  Match m;start(m,2,side,121);
  m.p1.objectBase.action=Action(n);m.tick();
  assert(m.right.input.a==1&&!m.right.input.horizontalAxis&&m.right.input.verticalAxis>0);
 }
 for(int n:{0,1,2,3}){
  Match m;start(m,2,side,119);
  m.p1.objectBase.position.y=n==0?61:n==1?160:0;
  contact(m,n==3?321:301,n<2?74:51);
  const auto &k=m.right.input;
  if(n==0)assert(k.b==1&&k.verticalAxis>0);
  if(n==1)noOffense(k);
  if(n==2)assert(k.a==1&&k.horizontalAxis*side>0);
  if(n==3)assert(k.a==1&&!k.horizontalAxis&&!k.c);
 }
}
static void nextTests(){
 for(int s:{-1,1}){sampledJuggles(s);testSetup(s);jumpProof(s);tenshiThreats(s);pressure(s);}
 std::cout<<"3G.1 five launch traces, card 200, jump windows, Tenshi guard across 20 defenders, wakeup and landing checks passed.\n";
}
