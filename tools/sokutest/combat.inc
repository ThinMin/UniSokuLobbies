// Drive the real cabinet through synthetic positions and action transitions.
// These checks assert controller outputs. They cannot model the engine's hit detection.
static void start(Match &m, unsigned fighter=17, int side=-1, float distance=70)
{
	m.p2.characterIndex=fighter;
	m.p1.objectBase.position.x=m.p2.objectBase.position.x+side*distance;
	m.enter(); m.warm();
}
static void contact(Match &m, int attack, int reaction=50)
{
	auto &a=m.p1.objectBase; auto &b=m.p2.objectBase;
	a.action=static_cast<Action>(reaction); b.action=static_cast<Action>(attack);
	a.hitstop=b.hitstop=6;
	m.tick();
	assert(!m.right.input.a && !m.right.input.b && !m.right.input.c && !m.right.input.spellcard);
	a.hitstop=b.hitstop=2;
	m.tick();
}
static void routes()
{
	for (int side: {-1,1}) {
		Match m; start(m,17,side);
		auto &a=m.p1.objectBase; auto &b=m.p2.objectBase;
		auto &k=m.right.input;
		for (int id: {300,320}) {
			contact(m,id);
			assert(k.a==1 && !k.horizontalAxis && !k.verticalAxis);
			m.tick(); assert(k.a==0);
		}
		contact(m,321); assert(k.b==1 && k.verticalAxis>0);
		a.hitstop=b.hitstop=0;
		b.action=static_cast<Action>(402); b.frameCount=4; m.tick(); assert(!k.c);
		++b.frameCount; m.tick(); assert(k.c==1 && k.horizontalAxis==side);
		b.action=static_cast<Action>(411); b.frameCount=18; m.tick(); assert(!k.d);
		b.frameCount=25; m.tick();
		assert(k.d==1 && k.verticalAxis<0 && k.horizontalAxis==side);
		b.action=static_cast<Action>(209); b.frameCount=3; b.position.y=40; a.position.y=60;
		m.tick(); assert(k.a==1 && !k.horizontalAxis && !k.verticalAxis);
		contact(m,306,70); assert(k.a==1 && k.verticalAxis<0);

		Match corner; start(corner,17,side);
		corner.p2.objectBase.position.x=side>0 ? 1110 : 170;
		corner.p1.objectBase.position.x=corner.p2.objectBase.position.x+side*70;
		auto &v=corner.right.input;
		contact(corner,321); assert(v.a==1);
		contact(corner,322); assert(v.verticalAxis==1 && !v.b);
		corner.tick(); assert(!v.verticalAxis && !v.b);
		corner.tick(); assert(v.verticalAxis==1 && v.b==1);

		Match block; start(block,17,side);
		contact(block,321,150); assert(!block.right.input.a && block.right.input.horizontalAxis*side<0);
		contact(block,322,150); assert(!block.right.input.verticalAxis);
		Match whiff; start(whiff,17,side);
		whiff.p2.objectBase.action=static_cast<Action>(321);
		whiff.p2.objectBase.hitstop=2;
		whiff.tick(); assert(!whiff.right.input.b && !whiff.right.input.a);
		Match low; start(low,17,side); low.p2.currentSpirit=40;
		contact(low,321); assert(low.right.input.a==1 && !low.right.input.b);
		Match limit; start(limit,17,side); limit.p2.combo.limit=100;
		contact(limit,321); assert(!limit.right.input.a && !limit.right.input.b);

		for (int distance: {80,130}) {
			Match t; start(t,14,side,distance);
			const auto &w=t.right.input;
			contact(t,320);
			assert(w.b==1 && (distance<120 ? w.verticalAxis==1 : w.horizontalAxis==side));
			t.p2.objectBase.action=static_cast<Action>(distance<120?402:401);
			t.p2.objectBase.frameCount=7;
			t.tick(); assert(w.horizontalAxis*side>0 && !w.b);
			t.tick(); assert(w.verticalAxis==1 && !w.b && !w.horizontalAxis);
			t.tick(); assert(w.verticalAxis==2 && w.b==1 && w.horizontalAxis==side);
		}
	}
}
static void motions()
{
	for (int side: {-1,1}) {
		for (int distance: {90,160}) {
			Match m; start(m,17,side,distance);
			m.p1.objectBase.position.y=120;
			const auto &k=m.right.input;
			for (int extra: {12,8,4}) {
				m.p1.objectBase.position.x=580+side*(distance+extra);
				m.tick(); assert(!k.b && !k.c);
			}
			m.p1.objectBase.position.x=580+side*distance;
			m.tick(); assert(k.horizontalAxis==side && !k.verticalAxis);
			m.tick(); assert(k.verticalAxis==1 && !k.horizontalAxis);
			m.tick(); assert(k.verticalAxis==2 && k.horizontalAxis==side);
			assert(distance<130 ? k.b==1 : k.c==1);
			assert(m.menu._arcadeP2.report().risingInputs==1);
		}
		Match m; start(m,17,side,260);
		const auto &k=m.right.input;
		m.tick(); assert(k.verticalAxis==1 && !k.horizontalAxis);
		m.tick(); assert(k.verticalAxis==2 && k.horizontalAxis==-side);
		m.tick(); assert(!k.verticalAxis && k.horizontalAxis==-2*side && k.b==1);
	}
	for (int i=0;i<10;++i) {
		Match m; start(m,17,-1,260);
		const auto &k=m.right.input;
		m.tick(); assert(k.verticalAxis==1);
		switch (i) {
		case 0: m.p1.objectBase.position.x=840; break;
		case 1: m.left.pause=1; m.tick(false); m.left.pause=0; break;
		case 2: ++m.battle.currentRound; break;
		case 3: ++m.frame; break;
		case 4: m.menu.sampleArcadeP2(m.battle,++m.frame); break;
		case 5: m.p2.currentSpirit=0; break;
		case 6: m.p2.objectBase.action=static_cast<Action>(150); break;
		case 7: m.p1.objectBase.hp=0; m.tick(false); m.p1.objectBase.hp=10000; break;
		case 8: m.p1.timeStop=10; break;
		case 9: m.p2.objectBase.action=static_cast<Action>(50); break;
		}
		for (int n=0;n<4;++n) {m.tick(); assert(!k.b && !k.c);}
	}
}
static void defense()
{
	Match m; start(m);
	FrameData f{}; f.attackFlags.lowHit=true;
	auto &a=m.p1.objectBase;
	a.frameData=&f; a.action=ACTION_5A;
	auto &k=m.right.input;
	m.tick(); assert(k.horizontalAxis>0 && k.verticalAxis>0);
	f.attackFlags.lowHit=false; f.attackFlags.midHit=true; a.hitBoxCount=1;
	a.frameCount=5; m.p2.objectBase.action=static_cast<Action>(150);
	m.tick(); assert(k.horizontalAxis>0 && !k.verticalAxis);
	a.hitBoxCount=0; m.p2.objectBase.action=ACTION_IDLE;
	for (int i=0;i<6;++i) {++a.frameCount; m.tick(); assert(k.horizontalAxis>0 && !k.a);}
	++a.frameCount; m.tick(); assert(k.a==1 && !k.horizontalAxis);
	a.hitBoxCount=1; m.tick(); assert(k.horizontalAxis>0 && !k.a);
	Match typhoon; start(typhoon); typhoon.p2.effectiveWeather=WEATHER_TYPHOON;
	typhoon.p1.objectBase.action=ACTION_5A; typhoon.tick(); assert(typhoon.right.input.a==1);
	Match graze; start(graze,17,-1,300); graze.p1.objectBase.action=ACTION_5B;
	graze.tick(); assert(graze.right.input.horizontalAxis==-1 && graze.right.input.d==1);
	graze.p1.objectBase.action=ACTION_IDLE;
	for (int i=0;i<17;++i) graze.tick();
	assert(graze.right.input.d==18);
}
static void cardsAndReport()
{
	Card spell{201,3}; Card fan{13,1}; Card *base[]={&fan,&spell,nullptr};
	for (int i=0;i<10;++i) {
		Match m; start(m);
		m.p2.hand={base,3,4,3}; m.p2.cardCount=3;
		switch(i) {
		case 1: m.p2.cardCount=2; break;
		case 2: m.p2.hand.selectedCard=2; break;
		case 3: m.p2.hand.handCardMax=0; break;
		case 4: m.p2.hand.selectedCard=-1; break;
		case 5: m.p2.hand.handCardBase=nullptr; break;
		case 6: m.p2.effectiveWeather=WEATHER_MOUNTAIN_VAPOR; break;
		case 7: m.p2.cardCount=2; m.p2.effectiveWeather=WEATHER_CLOUDY; break;
		case 8: m.p2.hand.size=0; break;
		case 9: break;
		}
		contact(m,321,i==9 ? 150 : 50);
		assert(m.right.input.spellcard==int(i==0 || i==7));
	}
	Match defend; start(defend);
	defend.p2.hand={base,3,0,1}; defend.p2.cardCount=1;
	defend.p2.objectBase.action=static_cast<Action>(150);
	defend.tick(); assert(defend.right.input.spellcard==1);
	defend.tick(); assert(!defend.right.input.spellcard);

	Match m; start(m);
	m.p1.objectBase.hp=8500; m.p2.objectBase.hp=9800;
	m.p2.combo.nbHits=7; m.p2.objectBase.action=static_cast<Action>(501);
	m.tick(); m.tick(); m.p2.objectBase.action=static_cast<Action>(602); m.tick();
	m.p2.objectBase.action=static_cast<Action>(652); // secondary effect of the same spell
	m.p1.objectBase.hp=9000; m.p2.combo.nbHits=1; m.tick();
	m.p1.objectBase.hp=8400; m.tick();
	m.p2.objectBase.hp=0; m.tick(false); m.tick(false);
	++m.battle.currentRound; m.p2.objectBase.hp=m.p1.objectBase.hp=10000;
	m.p2.objectBase.action=ACTION_IDLE; m.tick();
	const auto &r=m.menu._arcadeP2.report();
	assert(r.p1Loss==2100 && r.p2Loss==10000 && r.bestCombo==7 && r.fighter==17);
	assert(r.specials==1 && r.spells==1);
	sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
	assert(m.menu.message.find("Local AI | samples ")==0);
	assert(m.menu.message.find("Combat | P2 Meiling | P1 HP lost 2100 | P2 HP lost 10000 | best combo 7 | skills 1 | spells 1\n")!=std::string::npos);
	assert(m.menu.message.find("Defense | hurt starts 0 | from attack 0 | from dash 0 | from block 0\n")!=std::string::npos);
}
static void combatTests()
{
	routes(); motions(); defense(); cardsAndReport();
	for (int id=0;id<=20;++id) {
		Match m; start(m,id);
		bool melee=false, shot=false, approach=false;
		assert((std::string(ArcadeCombat::name(id))=="Other")==(id==20));
		for (int i=0;i<5000;++i) {
			const int phase=i%150;
			const int side=(i/150)%2?1:-1;
			m.p1.objectBase.position.x=580+side*(phase<50?65:(phase<100?540:290));
			m.tick();
			const auto &k=m.right.input;
			if (phase<50 && k.a==1) melee=true;
			if (phase>=50 && phase<100 && (k.b==1 || k.c==1)) shot=true;
			if (phase>=100 && k.horizontalAxis*side>0) approach=true;
		}
		assert(melee && shot && approach);
	}
	std::cout<<"Passed routes, defense, interruption, cards, reports and 105000 synthetic roster ticks.\n";
}
