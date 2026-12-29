// Both sides, repeated jumps, extra-long flight and aborted commands.
static void incoming(Match &m, int side)
{
	m.p1.objectBase.position.y=135;
	for (int distance: {140,136,132,128}) {
		m.p1.objectBase.position.x=580+side*distance;
		m.tick();
	}
}
static void land(Match &m, int side)
{
	m.p1.objectBase.position.x=580+side*310;
	m.p1.objectBase.position.y=0;
	for (int i=0;i<4;++i) m.tick();
}
static void intercepts()
{
	for (int side: {-1, 1}) {
		Match m; start(m,17,side,155);
		auto &a=m.p1.objectBase;
		const auto &k=m.right.input;
		const auto &r=m.menu._arcadeP2.report();
		a.position.y=130;
		for (int i=0;i<360;++i) { m.tick(); assert(!k.b && !k.c && !k.d); }
		assert(!r.risingInputs);
		incoming(m,side); m.tick(); m.tick();
		assert(r.risingInputs==1 && k.b==1);
		land(m,side); incoming(m,side); m.tick(); m.tick();
		assert(r.risingInputs==1); // second jump before cooldown
		for (int i=0;i<125;++i) m.tick();
		incoming(m,side); m.tick(); m.tick();
		assert(r.risingInputs==2);
		for (int i=0;i<40;++i) { incoming(m,side); m.tick(); m.tick(); }
		assert(r.risingInputs==2); // same flight despite elapsed cooldown
		land(m,side); incoming(m,side); m.tick(); m.tick();
		assert(r.risingInputs==3);
		for (int i=0;i<9;++i) {
			Match stop; start(stop,17,side,140);
			incoming(stop,side);
			assert(stop.right.input.horizontalAxis*side>0);
			auto &foe=stop.p1.objectBase;
			switch(i) {
			case 0: foe.position.x+=side*9; break;
			case 1: foe.position.x=580-side*100; break;
			case 2: foe.position.y=0; break;
			case 3: foe.action=ACTION_5A; break;
			case 4: stop.p2.currentSpirit=300; break;
			case 5: ++stop.frame; break;
			case 6: stop.menu.sampleArcadeP2(stop.battle,++stop.frame); break;
			case 7: stop.left.pause=1; stop.tick(false); stop.left.pause=0; break;
			case 8: stop.p2.objectBase.position.y=20; break;
			}
			stop.tick(); stop.tick(); assert(!stop.menu._arcadeP2.report().risingInputs);
			assert(!stop.right.input.b && !stop.right.input.c);
		}
		Match low; start(low,17,side,155);
		low.p2.currentSpirit=300; incoming(low,side); low.tick(); low.tick();
		assert(!low.menu._arcadeP2.report().risingInputs && !low.right.input.b);
		Match other; start(other,0,side,110);
		other.p1.objectBase.position.y=110; other.tick();
		assert(other.right.input.b && !other.menu._arcadeP2.report().risingInputs);
	}
	std::cout<<"Passed Meiling approach, hover, interrupted 623, repeated jump and cooldown checks.\n";
}
static void delivery()
{
	Match m; m.enter();
	for (int i=1;i<=6000;++i) {
		m.menu.sampleArcadeP2(m.battle,++m.frame);
		if (i%6) m.apply(true);
	}
	auto &ai=m.menu._arcadeP2;
	const auto &r=ai.report();
	assert(r.bound==6000 && r.applied==5000 && r.replaced==999 && !r.suspended);
	ai.suspend(); ai.suspend();
	assert(r.replaced==999 && r.suspended==1);
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	m.menu.sampleArcadeP2(m.battle,m.frame);
	assert(r.bound==6001 && r.replaced==999);
	m.menu.applyArcadeP2(m.left,true);
	assert(r.suspended==2);
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
	assert(m.menu.message.find("AI 3E | Lunatic | rising inputs 0 | replaced 999 | suspended 2 | pending 1")!=std::string::npos);
	Match held; start(held,17,-1,300); held.tick();
	held.menu.sampleArcadeP2(held.battle,++held.frame);
	held.tick(); assert(held.right.input.horizontalAxis==-2);
	std::cout<<"Passed synthetic 6000 samples / 5000 deliveries and held-key accounting.\n";
}
