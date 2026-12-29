// Synthetic state, never an engine replay. The 103 block times and the
// alternating distances come from run eb5fb5f63013f186's physical right view.
void progressTests()
{
	using namespace std::filesystem;
	Match m;
	sceneId = newSceneId = SCENE_BATTLE;
	mainMode = BATTLE_MODE_VSPLAYER;
	menuManager.clear();
	auto &a = m.p1.objectBase;
	auto &b = m.p2.objectBase;
	m.p1.characterIndex=14;
	m.p2.characterIndex=1;
	auto contact = [&](bool active, bool swap=false) {
		a.action = active ? (swap ? static_cast<Action>(155) : ACTION_3A) : ACTION_IDLE;
		b.action = active ? (swap ? ACTION_2A : static_cast<Action>(152)) : ACTION_IDLE;
	};
	auto pair = [&](OfflineDuel &d) {
		d.sample(m.battle, ++m.frame, true, true);
		d.sample(m.battle, m.frame, true, true);
		if (!d.done()) assert(d.apply(m.left,true) && d.apply(m.right,true));
	};
	auto control=std::make_unique<OfflineDuel>(true,true);
	for (unsigned t=1; t<=36000; ++t) {
		const bool event = t>=7407 && (t-7407)%280==0;
		contact(event);
		b.position.x=a.position.x + (event ? ((t-7407)/280%2 ? 190.f : 188.f) : 141.f);
		pair(*control);
	}
	assert(!control->done());
	auto &r=control->progress().round(0);
	assert(r.best.attacker==1 && r.best.move==304 && r.best.block==152 && r.best.count==103);
	assert(r.best.first==7407 && r.best.last==35967 && r.best.period==280);
	assert(r.samples==36000 && r.guards[1]==103 && r.attacks[0]==103);
	pair(*control);
	assert(control->stats().liveTicks==36001 && control->stats().paired==36000);
	assert(std::string(control->reason())=="live-tick-limit" && !control->clean() && control->deliveryOk());
	assert(!control->apply(m.right,true) && !control->apply(m.left,true));

	// Different move, different seat, variable periods. Stop on a fresh
	// 6th or later contact, after 5400 quiet intervals, without arming keys.
	const char *id="0000000000000002";
	const path dir=path("Duels")/id;
	create_directories(dir);
	std::ofstream(dir/"request.txt")<<"SOKU-DUEL-3J1A-STOP LL\n";
	auto run=OfflineSession::open(L".",id);
	assert(run && run->duel().stopOnStall());
	auto &early=run->duel();
	for (unsigned t=1; t<=5401; ++t) {
		contact((t%450==1 && t>1) || t%450==222,true);
		run->sample(m.battle,++m.frame,true,true);
		if (t<=5400) {
			assert(!early.done());
			assert(early.apply(m.right,true) && early.apply(m.left,true));
		}
		run->scene(false);
	}
	assert(early.progress().warning()==1801 && early.progress().trigger().attacker==2);
	assert(early.progress().trigger().move==303 && early.progress().quiet()==5400);
	assert(early.stats().paired==5400 && !early.clean() && early.deliveryOk());
	assert(early.state()==OfflineDuel::State::Aborted && std::string(early.reason())=="repeated-guard-stall");
	assert(!early.apply(m.left,true) && !early.apply(m.right,true));
	assert(exists(dir/"result.json") && exists(dir/"warning.txt"));

	// Quiet neutral and a held block are not repeated guard entries.
	auto good=std::make_unique<OfflineDuel>(true,true,true);
	for (unsigned t=1; t<=6500; ++t) {
		contact(t>6000);
		pair(*good);
	}
	assert(!good->done() && good->progress().round(0).guards[1]==1);
	// Damage (even one point) in an otherwise repetitive sequence
	// resets the detector. Real score changes reset it as well.
	for (unsigned t=1; t<=8100; ++t) {
		if (t%750==1) (t%1500==1 ? a : b).hp--;
		contact(t%42==0);
		pair(*good);
	}
	assert(!good->done() && !good->progress().trigger().count);
	m.p2.score=1; pair(*good); assert(good->progress().quiet()==0);
	++m.battle.currentRound; pair(*good); assert(good->progress().quiet()==0);
	contact(false);
	m.p2.score=2; m.battle.matchState=5;
	good->sample(m.battle,++m.frame,true,true);
	assert(good->clean() && good->stats().score[1]==2);

	m.p2.score=0; m.battle.matchState=2; m.battle.currentRound=0;
	auto broken=std::make_unique<OfflineDuel>(true,true,true);
	auto &d=*broken;
	for (int i=0;i<10;++i) pair(d);
	d.sample(m.battle,++m.frame,true,false); pair(d); assert(d.progress().quiet()==0);
	pair(d); ++m.frame; pair(d); assert(d.progress().quiet()==0 && d.stats().gaps==1);
	pair(d); d.sample(m.battle,++m.frame,true,true); assert(d.apply(m.left,true));
	pair(d); assert(d.progress().quiet()==0 && d.stats().partial==1);
	pair(d); d.interrupt(); pair(d); assert(d.progress().quiet()==0);
	m.battle.matchState=3; d.sample(m.battle,++m.frame,true,true);
	m.battle.matchState=2; pair(d); assert(d.progress().quiet()==0);
	// An invalid map on the very tick that would meet both thresholds
	// must stay an input failure, not turn into a cleanly paired stall.
	for (unsigned t=1; t<=5400; ++t) {
		contact(t%300==1);
		pair(d);
	}
	m.rk.keymapManager=&m.left;
	contact(true);
	d.sample(m.battle,++m.frame,true,true);
	assert(!d.done() && !d.progress().trigger().count && d.stats().invalidMaps==1);
	m.rk.keymapManager=&m.right;
	assert(!d.deliveryOk());
	std::cout<<"Passed 3J.1a guard cadence, hard limit, swapped early stop, progress and interruption tests.\n";
}
