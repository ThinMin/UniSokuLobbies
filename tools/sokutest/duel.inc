// Exercise both seats through the real input hook extracted by suite.py.
void duelTests()
{
	using namespace std::filesystem;
	const char *id = "0123456789abcdef";
	const path dir = path("Duels") / id;
	create_directories(dir);
	assert(!OfflineSession::open(L".", "../bad"));
	assert(!OfflineSession::open(L".", id));
	std::ofstream(dir/"request.txt") << "SOKU-DUEL-3J1 XX\n";
	assert(!OfflineSession::open(L".", id));
	std::ofstream(dir/"request.txt") << "SOKU-DUEL-3J1 LL\n";
	offlineSession = OfflineSession::open(L".", id);
	assert(offlineSession && !OfflineSession::open(L".", id));
	auto &duel = offlineSession->duel();
	Match m;
	m.p1.characterIndex=14;
	m.p2.characterIndex=1;
	m.p1.objectBase.position.x=500;
	gameParams.stageId=4;
	gameParams.randomSeed=98;
	gameParams.leftPlayerInfo.deck=1;
	gameParams.rightPlayerInfo.deck=3;
	activeMenu=nullptr;
	menu=nullptr;
	foreground=10;
	wasBlocking=false;
	physical={};
	physical.a=37;
	auto native=[&](KeymapManager &map) {
		KeymapManagerSetInputs(&map);
		assert(map.input.a==37);
	};
	auto sample=[&](){ sampleDuel(m.battle, ++m.frame); };
	sample();
	sceneId=newSceneId=SCENE_BATTLE;
	menuManager.clear();
	for (auto mode : {BATTLE_MODE_VSCOM, BATTLE_MODE_VSCLIENT, BATTLE_MODE_VSSERVER,
	                  BATTLE_MODE_VSWATCH, BATTLE_MODE_PRACTICE}) {
		mainMode=mode;
		sample(); native(m.left); native(m.right);
	}
	mainMode=BATTLE_MODE_VSPLAYER;
	subMode=BATTLE_SUBMODE_REPLAY;
	sample(); native(m.left); native(m.right);
	subMode=BATTLE_SUBMODE_PLAYING1;
	gameParams.leftPlayerInfo.character=14;
	gameParams.rightPlayerInfo.character=1;
	gameParams.randomSeed=97;
	offlineSession->selected();
	gameParams.randomSeed=98;
	menu=&m.menu; sample(); menu=nullptr;
	activeMenu=&m.menu; sample(); activeMenu=nullptr;
	m.battle.matchState=1; sample(); native(m.left); native(m.right);
	assert(duel.state()==OfflineDuel::State::Waiting);
	m.battle.matchState=2;
	for (unsigned i=1; i<=80; ++i) {
		if (i==41) {
			m.battle.matchState=3; m.p2.score=1; sample();
			native(m.left); native(m.right);
			assert(!duel.done());
			++m.battle.currentRound;
			m.battle.matchState=2;
		}
		if (i==23) m.p1.objectBase.hp-=120;
		if (i==72) m.p2.objectBase.hp-=80;
		sample();
		sampleDuel(m.battle,m.frame);
		native(m.other);
		KeymapManagerSetInputs(i%2 ? &m.left : &m.right);
		KeymapManagerSetInputs(i%2 ? &m.right : &m.left);
		assert(m.left.input.a!=37 && m.right.input.a!=37);
		assert(duel.stats().paired==i);
		assert(m.right.bindingA==45 && m.right.outKeys.A);
		if (i==19) assert(m.left.input.a && m.right.input.a);
		offlineSession->scene(false);
		assert(!exists(dir/"result.json"));
	}
	assert(duel.left().bot.report().fighter==14 && duel.right().bot.report().fighter==1);
	assert(duel.left().bot.report().p2Loss==120 && duel.right().bot.report().p2Loss==80);
	m.p2.score=2; m.battle.matchState=5;
	sample();
	offlineSession->scene(false);
	assert(duel.clean() && duel.stats().rounds==2 && exists(dir/"result.json"));
	m.battle.matchState=2; m.p2.score=0; m.battle.currentRound=0;
	sample(); native(m.left); native(m.right);
	assert(duel.stats().paired==80);
	offlineSession.reset();

	// Interruptions, partial delivery, invalid maps and a mode change.
	const char *next="0000000000000001";
	const auto bad=path("Duels")/next;
	create_directories(bad);
	std::ofstream(bad/"request.txt")<<"SOKU-DUEL-3J1 HL\n";
	offlineSession=OfflineSession::open(L".",next);
	auto &d=offlineSession->duel();
	assert(!d.left().lunatic && d.right().lunatic);
	subMode=BATTLE_SUBMODE_PLAYING2;
	sample(); foreground=0; native(m.left); native(m.right); foreground=10;
	sample(); m.left.pause=1; native(m.left); native(m.right); m.left.pause=0;
	sample(); menuManager={&m.menu}; native(m.right); native(m.left); menuManager.clear();
	m.rk.keymapManager=&m.left; sample(); native(m.left); native(m.right); m.rk.keymapManager=&m.right;
	m.right.readInKeys=true; sample(); native(m.right); m.right.readInKeys=false;
	assert(d.stats().invalidMaps==2 && d.stats().partial==3 && d.stats().paired==0);
	sample(); KeymapManagerSetInputs(&m.left); native(m.left);
	sample(); assert(d.right().bot.report().replaced==1);
	mainMode=BATTLE_MODE_VSCLIENT;
	native(m.left); native(m.right); sample();
	assert(!d.clean() && d.state()==OfflineDuel::State::Aborted);
	offlineSession->scene(true);
	assert(exists(bad/"result.json"));
	offlineSession.reset();
	mainMode=BATTLE_MODE_VSPLAYER;
	auto quit=std::make_unique<OfflineDuel>(true,false);
	quit->sample(m.battle,++m.frame,true,true);
	quit->exitBattle();
	assert(quit->state()==OfflineDuel::State::Aborted && !quit->apply(m.left,true));
	auto mirrored=std::make_unique<OfflineDuel>(true,true);
	auto both=[&]() {
		mirrored->sample(m.battle,++m.frame,true,true);
		assert(mirrored->apply(m.left,true) && mirrored->apply(m.right,true));
	};
	for(int i=0;i<18;++i) both();
	m.p2.objectBase.action=ACTION_2A;
	both();
	assert(m.left.input.horizontalAxis<0 && m.left.input.verticalAxis>0);
	m.p1.objectBase.position.x=660;
	both();
	assert(m.left.input.horizontalAxis>0 && m.left.input.verticalAxis>0);
	m.p2.objectBase.action=ACTION_IDLE;
	m.p1.score=2; m.battle.matchState=6;
	mirrored->sample(m.battle,++m.frame,true,true);
	assert(mirrored->state()==OfflineDuel::State::Finished && mirrored->stats().score[0]==2);
	auto missing=std::make_unique<OfflineDuel>(true,true);
	m.p1.score=0; m.battle.matchState=2;
	for (int i=0;i<241;++i) missing->sample(m.battle,++m.frame,true,true);
	assert(!missing->clean() && std::string(missing->reason())=="no-paired-inputs");
	std::cout<<"Passed 3J.1 two-seat ownership, score, lifecycle and interruption checks.\n";
}
