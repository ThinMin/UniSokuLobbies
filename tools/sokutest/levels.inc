void levels() {
	for (bool lunatic : {false, true}) for (int side : {-1, 1}) {
		Match m; m.p2.characterIndex=17;
		auto &a=m.p1.objectBase;
		auto &b=m.p2.objectBase;
		a.position.x=580+180*side;
		auto &k=m.right.input;
		m.enter(lunatic); m.warm();
		a.action=ACTION_2A;
		for (unsigned i=0;i<9;++i) {
			a.frameCount=i;
			m.tick();
			if (lunatic || i>=8) assert(k.horizontalAxis*side<0 && k.verticalAxis>0);
			else assert(k.horizontalAxis*side>0 && !k.verticalAxis);
		}
		assert(m.menu._cpuArcade.lunatic()==lunatic);
		m.left.pause=1; m.tick(false); m.left.pause=0;
		a.action=ACTION_IDLE; a.frameCount=0; a.position.x=580+70*side;
		m.warm();
		b.action=ACTION_5A; b.frameCount=13;
		m.tick();
		assert(lunatic ? k.horizontalAxis*side<0 : !k.horizontalAxis);
		b.action=ACTION_IDLE; b.frameCount=0;
		for(int i=0;i<5;++i) {
			m.tick();
			assert(lunatic ? k.horizontalAxis*side<0 : !k.horizontalAxis && !k.a);
		}
		m.battle.currentRound++; m.warm();
		assert(m.menu._cpuArcade.lunatic()==lunatic);
		a.action=ACTION_2A; b.action=static_cast<Action>(150); m.tick();
		assert(k.horizontalAxis*side<0 && k.verticalAxis>0);
		const auto r=m.menu._arcadeP2.report();
		assert(r.applied==r.bound && !r.suspended && !r.replaced);
		sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
		assert(!m.menu._cpuArcade.lunatic() && !m.menu._cpuArcade.localP2());
		assert(m.menu.message.find(lunatic?"AI 3E | Lunatic":"AI 3E | Hard")!=std::string::npos);
	}
	Match f; f.p2.characterIndex=17; f.p1.objectBase.position.x=400; f.enter(false); f.warm();
	f.p1.objectBase.action=ACTION_5A;
	for(int i=0;i<5;++i) f.tick();
	f.p1.objectBase.action=ACTION_IDLE;
	for(int i=0;i<12;++i) { f.tick(); assert(f.right.input.horizontalAxis<0); }
	Match c; inputMgrs.input={}; inputMgrs.input.d=1;
	assert(!c.menu.confirmCabinet(&c.me)); assert(!c.menu._cpuArcade.busy());
	inputMgrs.input.c=inputMgrs.input.a=1; assert(c.menu.confirmCabinet(&c.me));
	assert(c.menu.dispatchCpuArcade(SCENE_TITLE)==SCENE_SELECT);
	assert(mainMode==BATTLE_MODE_VSCOM && !c.menu._cpuArcade.lunatic() && !c.menu._cpuArcade.localP2());
	std::cout<<"Difficulty selection, guard timing, missed attacks, feints and reset passed.\n";
}
