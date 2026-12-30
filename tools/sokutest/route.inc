// Replay through the same extracted SetInputs hook as 3J.1. The fixture
// controls when a menu state changes. It is not a simulation of th123.
void routeTests()
{
	using namespace std::filesystem;
	Match m;
	Select s{};
	m.p1.characterIndex=14; m.p2.characterIndex=1;
	m.p1.objectBase.position.x=500;
	s.leftKeys=&m.lk;
	s.rightKeys=&m.rk;
	gameParams.leftPlayerInfo.character=14;
	gameParams.rightPlayerInfo.character=1;
	gameParams.leftPlayerInfo.deck=gameParams.rightPlayerInfo.deck=0;
	gameParams.stageId=5;
	gameParams.randomSeed=98;
	activeMenu=nullptr; menu=nullptr; foreground=10; wasBlocking=false;
	menuManager.clear(); physical={};
	auto mode=[](Scene id){
		sceneId=newSceneId=id;
		mainMode=BATTLE_MODE_VSPLAYER;
		subMode=BATTLE_SUBMODE_PLAYING2;
	};
	auto reset=[&](){
		s.leftCursor.cursorPos=7;
		s.rightCursor.cursorPos=3;
		s.leftSelectionStage=s.rightSelectionStage=0;
		s.selectedStage=5;
		m.p1.score=m.p2.score=0;
		m.battle.matchState=2; m.battle.currentRound=0; m.frame=0;
		m.left.input=m.right.input=physical={};
	};
	path activeDir;
	auto start=[&](const std::string &id,const char *kind,const std::string &recipe="", const char *title="R 1 1 1 1 1",const char *levels="LH"){
		mode(SCENE_TITLE);reset();
		path d=path("Duels")/id;create_directories(d);
		activeDir=d;
		std::ofstream(d/"request.txt")<<"SOKU-DUEL-3J2-"<<kind<<" "<<levels<<"\n";
		if (!recipe.empty()) {
			std::ofstream(d/"route.txt")<<recipe;
			if (title) std::ofstream(d/"title.txt")<<title<<"\n";
		}
		offlineSession=OfflineSession::open(L".",id.c_str());
		return d;
	};
	auto poll=[&](){
		KeymapManagerSetInputs(&m.left);
		KeymapManagerSetInputs(&m.right);
	};
	auto complete=[&](bool batch,bool reusable=true){
		auto &run=*offlineSession;
		run.selected();run.afterSelect(SCENE_LOADING);
		assert(run.route().phase==OfflineRoute::Loading);
		mode(SCENE_BATTLE);
		for(int i=0;i<80;++i){
			if(i==40) {
				m.battle.matchState=3; m.p1.score=1;
				sampleDuel(m.battle,++m.frame);
				m.battle.currentRound=1;m.battle.matchState=2;
			}
			sampleDuel(m.battle,++m.frame);
			poll();run.scene(false);
		}
		// At 1-0 the duel is still active. At 2-0 the files must exist
		// when the hook consumes the close request, before any victory menu.
		assert(!run.duel().done() && !run.closeRequested() && !exists(activeDir/"result.json"));
		m.battle.matchState=5;m.p1.score=2;
		sampleDuel(m.battle,++m.frame);run.scene(false);
		assert(run.duel().clean() && (run.route().usable()==reusable) && run.duel().stats().paired==80);
		for (auto name : {"left.txt","right.txt","result.json"})
			assert(file_size(activeDir/name)>0);
		assert(run.closeRequested()==batch && !run.closeRequested());
	};
	start("3200000000000000","AUTO","14 1 0 0 5 1 129");
	assert(!offlineSession);
	auto obs=start("3200000000000001","OBS");
	assert(offlineSession);
	auto enter=[&](const KeyInput *ref=&inputMgrs.input){
		assert(offlineSession);
		auto &route=offlineSession->route();
		const int previous=changes;
		auto frame=[&](int next,int pos,int state){
			route.title(next,pos,state,ref,true,true);
			offlineSession->scene(false);
			assert(!route.failure && changes==previous);
		};
		mainMode=BATTLE_MODE_STORY;
		int pos=0;
		// Actual crash preconditions. Staying at (0,0) must never set
		// battle mode or synthesize a scene, even well past tick 30.
		for (int i=0;i<150;++i) {
			KeymapManagerSetInputs(&inputMgrs);
			route.beforeTitle(pos,0,ref,true);
			assert(OfflineRoute::neutral(inputMgrs.input));
			frame(SCENE_TITLE,0,0);
			assert(route.phase==OfflineRoute::Title && mainMode==BATTLE_MODE_STORY);
		}
		for (int i=0;i<300 && route.titleSteps<4;++i) {
			if (!route.replayTitle && i%20==4) {
				if (pos==3) physical.a=1;
				else physical.verticalAxis=1;
			}
			KeymapManagerSetInputs(&inputMgrs);
			route.beforeTitle(pos,1,ref,true);
			if (!route.replayTitle) {
				assert(inputMgrs.input.a==physical.a && inputMgrs.input.verticalAxis==physical.verticalAxis);
			}
			physical={};
			if (inputMgrs.input.verticalAxis) {
				assert(inputMgrs.input.verticalAxis==1 && pos<3);
				++pos;
			}
			if (inputMgrs.input.a) assert(pos==3);
			frame(SCENE_TITLE,pos,inputMgrs.input.a?2:1);
		}
		assert(route.titleSteps==4 && pos==3);
		mainMode=BATTLE_MODE_VSPLAYER;
		KeymapManagerSetInputs(&inputMgrs);
		frame(SCENE_SELECT,3,2);
		if (route.automatic()) assert(route.phase==OfflineRoute::Enter && !route.sent);
		mode(SCENE_SELECT);
	};
	auto &record=offlineSession->route();
	enter();
	auto observe=[&](int axis=0,int confirm=0){
		physical.horizontalAxis=axis;
		physical.a=confirm==1;
		KeymapManagerSetInputs(&m.left);
		physical={};
		physical.a=confirm==2;
		KeymapManagerSetInputs(&m.right);
		physical={};
		sampleSelection(s);
	};
	observe();
	observe(1);++s.leftCursor.cursorPos;
	observe(2);observe();
	observe(0,1);s.leftSelectionStage=3;observe();
	observe(0,2);s.rightSelectionStage=3;observe();
	observe(0,1);
	assert(record.count==4 && record.steps[2].seat==2 && record.sent==0);
	complete(false);
	assert(exists(obs/"result.json") && exists(obs/"selection.json"));
	// The result menu can take focus after publication. No post-match
	// interruption may change the counters used by the rematch observer.
	offlineSession->interrupt();
	offlineSession->interrupt();
	assert(offlineSession->duel().clean() && !offlineSession->duel().stats().blocked);
	reset();
	auto manual=[&](int left,int right){
		physical.horizontalAxis=left;KeymapManagerSetInputs(&m.left);
		physical.horizontalAxis=right;KeymapManagerSetInputs(&m.right);
		assert(m.left.input.horizontalAxis==left && m.right.input.horizontalAxis==right);
		m.p1.objectBase.position.x+=left; m.p2.objectBase.position.x+=right;
		sampleDuel(m.battle,++m.frame);offlineSession->scene(false);physical={};
	};
	for(int i=0;i<20;++i) manual(0,0);
	for(int i=0;i<8;++i) manual(1,1);
	for(int i=0;i<8;++i) manual(1,0);
	auto releaseText=[&](){
		std::ifstream f(obs/"release.json");
		return std::string(std::istreambuf_iterator<char>(f),{});
	};
	assert(releaseText().find("\"verified\":false")!=std::string::npos);
	assert(releaseText().find("waiting-for-P2")!=std::string::npos);
	for(int i=0;i<8;++i) manual(0,-1);
	assert(releaseText().find("\"verified\":true")!=std::string::npos);
	assert(offlineSession->duel().stats().paired==80);

	const std::string taps="1 4\n7 3 0 0 0 0 5 0 1 2\n8 3 0 0 0 0 5 0 1 5\n"
		"8 3 3 0 0 0 5 0 2 5\n8 3 3 3 0 0 5 0 1 5\n";
	const std::string recipe="14 1 0 0 5 "+taps;
	for (int bad=0;bad<7;++bad) {
		const char *scripts[]={nullptr,"M","R 1 1 2 1 1","R 1 1 1 1 1 extra","R 1 1 1 1","R 1 1 1 1 0","R 1 1 1 1 7"};
		start("320000000000008"+std::to_string(bad),"BATCH",recipe,scripts[bad]);
		assert(!offlineSession);
	}
	// A second polled map cannot acquire title input by poll order.
	start("3200000000000055","AUTO",recipe);
	for(int tick=0;tick<125;++tick) {
		KeymapManagerSetInputs(&inputMgrs);
		assert(OfflineRoute::neutral(inputMgrs.input));
		auto &r=offlineSession->route();
		KeymapManagerSetInputs(&m.left);
		if (m.left.input.verticalAxis) {
			assert(tick>=120 && m.left.input.verticalAxis==1);
			r.title(SCENE_TITLE,1,1,&m.left.input,true,true);
			break;
		}
		r.title(SCENE_TITLE,0,1,&m.left.input,true,true);
	}
	assert(offlineSession->route().titleSteps==1);
	for (int bad=0;bad<6;++bad) {
		start("320000000000006"+std::to_string(bad),"AUTO",recipe);
		auto &r=offlineSession->route();
		for (int tick=0;tick<120;++tick) {
			KeymapManagerSetInputs(&inputMgrs);
			r.title(SCENE_TITLE,0,1,&inputMgrs.input,true,true);
		}
		if (bad==0) foreground=0;
		if (bad==1) physical.a=1;
		if (bad==2) mainMode=BATTLE_MODE_VSCLIENT;
		if (bad==3) inputMgrs.readInKeys=true;
		if (bad==4) r.title(SCENE_TITLE,0,1,&m.left.input,true,true);
		if (bad==5) r.title(SCENE_SELECT,3,2,&inputMgrs.input,true,true);
		KeymapManagerSetInputs(&inputMgrs);
		assert(r.failure && !r.titleSteps && !r.sent && !inputMgrs.input.verticalAxis);
		foreground=10;physical={};inputMgrs.readInKeys=false;
	}
	for(int bad=0;bad<4;++bad) {
		start("320000000000007"+std::to_string(bad),"AUTO",recipe,"M");
		auto &r=offlineSession->route();
		if (bad==0) mainMode=BATTLE_MODE_VSCOM;
		if (bad==1) subMode=BATTLE_SUBMODE_PLAYING1;
		r.title(SCENE_SELECT,bad==2?1:3,2,&inputMgrs.input,true,bad!=3);
		assert(r.failure && !r.sent);
	}
	auto navigate=[&](){
		unsigned steps=0;
		for(int i=0;i<200 && steps<4;++i){
			poll();sampleSelection(s);
			if (m.left.input.horizontalAxis) { assert(steps==0); ++s.leftCursor.cursorPos; ++steps; }
			if (m.left.input.a) { assert(steps==1 || steps==3);s.leftSelectionStage=3;++steps; }
			if (m.right.input.a) { assert(steps==2);s.rightSelectionStage=3;++steps; }
			offlineSession->afterSelect(SCENE_SELECT);
		}
		assert(steps==4 && offlineSession->route().sent==4);
	};
	auto learned=start("3200000000000054","AUTO",recipe,"M");
	enter();navigate();complete(false);
	assert(exists(learned/"progress.json"));
	// Simulate distinct ways a title handler can reference a native poll.
	// Include an indirect menu reference and a missing one. These are
	// hypotheses for the zero-bound pilot, not a dump of the live layout.
	KeyInput copy{};
	const KeyInput *refs[]={reinterpret_cast<KeyInput*>(&inputMgrs),
		reinterpret_cast<KeyInput*>(&inputMgrs.input.verticalAxis),&copy,nullptr};
	for (int i=0;i<4;++i) {
		const int owner=i<2?i+2:4;
		start("320000000000009"+std::to_string(i*2),"AUTO",recipe,"M");
		enter(refs[i]);navigate();complete(false);
		assert(offlineSession->route().titleSource==owner);
		std::string plan="R 1 1 1 1 "+std::to_string(owner);
		start("320000000000009"+std::to_string(i*2+1),"AUTO",recipe,plan.c_str());
		enter(refs[i]);navigate();complete(false);
		assert(OfflineRoute::neutral(copy));
	}
	for (int bad=0;bad<6;++bad) {
		start("32000000000000a"+std::to_string(bad),"AUTO",recipe,"R 1 1 1 1 4");
		auto &r=offlineSession->route();
		for (int tick=0;tick<122;++tick) {
			KeymapManagerSetInputs(&inputMgrs);
			r.beforeTitle(0,1,nullptr,true);
			assert(OfflineRoute::neutral(inputMgrs.input));
			r.title(SCENE_TITLE,0,1,nullptr,true,true);
		}
		KeymapManagerSetInputs(&inputMgrs);
		if (bad==0) KeymapManagerSetInputs(&m.left);
		if (bad==1) inputMgrs.input.b=1;
		if (bad==2) inputMgrs.pause=1;
		r.beforeTitle(bad==3?1:0,1,bad==4?&copy:nullptr,bad!=5);
		assert(r.failure && !r.titleSteps && !r.sent && !inputMgrs.input.verticalAxis);
		inputMgrs.pause=0;inputMgrs.input={};
	}
	// A single unrelated poll cannot stand in for the SDK menu cluster.
	start("32000000000000b0","AUTO",recipe,"M");
	for (int i=0;i<520;++i) {
		physical.verticalAxis=i==400;
		KeymapManagerSetInputs(&m.other);
		offlineSession->route().title(SCENE_TITLE,i>=400,1,nullptr,true,true);
	}
	assert(!offlineSession->route().titleSteps && !offlineSession->route().titleBound);
	physical={};
	foreground=0; KeymapManagerSetInputs(&m.other); foreground=10;
	assert(offlineSession->route().failure);
	// Model 641 single unmatched polls with an independently populated
	// SDK menu buffer. These diagnostics cannot authorize replay.
	for (int i=0;i<4;++i) {
		const int owner=i<2?5:6;
		const auto *ref=i<2?refs[1]:&copy;
		const std::string plan="R 1 1 1 1 "+std::to_string(owner);
		start("32000000000000c"+std::to_string(i),"AUTO",recipe,i%2?plan.c_str():"M");
		if (i%2) { assert(!offlineSession); continue; }
		auto &r=offlineSession->route();
		int pos=0,state=1;
		for (int t=1;t<=641;++t) {
			KeymapManagerSetInputs(&m.other);
			inputMgrs.input={};
			if (t>=200 && t<=350 && t%50==0) {
				if (t==350) inputMgrs.input.a=1;
				else inputMgrs.input.verticalAxis=1;
			}
			r.beforeTitle(pos,state,ref,true);
			if (inputMgrs.input.verticalAxis) { assert(pos<3); ++pos; }
			if (inputMgrs.input.a) { assert(pos==3); state=2; }
			assert(OfflineRoute::neutral(m.other.input) && OfflineRoute::neutral(copy));
			if (t==200) assert(inputMgrs.input.verticalAxis==1);
			r.title(t==641?SCENE_SELECT:SCENE_TITLE,pos,state,ref,true,true);
			assert(!r.failure);
		}
		assert(r.titleSource==owner && r.titleSteps==4 && r.phase==OfflineRoute::Enter);
		mode(SCENE_SELECT);navigate();complete(false);
	}
	// Even a perfect cursor path and a stable indirect reference do
	// not establish the SDK buffer when only the polled map has keys.
	start("32000000000000c4","AUTO",recipe,"M");
	for (int t=1;t<=641;++t) {
		auto &r=offlineSession->route();
		physical={};
		if (t==350) physical.a=1;
		else if (t>=200 && t<=300 && t%50==0) physical.verticalAxis=1;
		KeymapManagerSetInputs(&m.other);
		r.beforeTitle(r.titlePosition,r.titleState,&copy,true);
		r.title(t==641?SCENE_SELECT:SCENE_TITLE,(t>=200)+(t>=250)+(t>=300),1+(t>=350),&copy,true,true);
		assert(!r.failure && !r.titleSteps && OfflineRoute::neutral(inputMgrs.input));
	}
	physical={};
	mode(SCENE_SELECT);navigate();complete(false);
	// Recreate the five edges from the 104-poll title. The old trace
	// reported a nonzero aggregate flag, but did not identify the field.
	// Try each flag separately and also an already open menu.
	// Repeat the paired replay with a deliberately different expected stage.
	for (int scenario=0;scenario<9;++scenario) {
		const bool mismatch=scenario==8;
		const int i=mismatch?5:scenario;
		const bool wake=i<6,replay=i%2;
		const int flags=wake ? 1<<(i/2) : 0;
		const auto *ref=refs[1];
		m.other.isPlayer=-1;
		const auto plan="P "+std::to_string(wake)+" 3 "+std::to_string(flags)+" 255";
		const auto dir=start(mismatch?"3200000000000403":"32000000000000e"+std::to_string(i),
			"AUTO",mismatch?"14 1 0 0 0 "+taps:recipe,replay?plan.c_str():"M");
		auto &r=offlineSession->route();
		inputMgrs.pause=flags&1; inputMgrs.select=flags&2; inputMgrs.readInKeys=flags&4;
		int pos=0,state=wake?0:2;
		for (int t=1;t<300 && r.phase==OfflineRoute::Title;++t) {
			physical={};
			if (!replay) {
				physical.a=(wake && t==47) || t==104;
				physical.verticalAxis=t==72 || t==80 || t==89;
			}
			KeymapManagerSetInputs(&m.other);
			// Model controller aggregation. A menu-only press has no
			// source controller and must never reach the native confirm.
			inputMgrs.input=m.other.input;
			offlineSession->beforeTitle(pos,state,ref,true);
			assert(!r.failure && m.other.input.a==inputMgrs.input.a &&
			       m.other.input.verticalAxis==inputMgrs.input.verticalAxis);
			if (!replay) assert(m.other.input.a==physical.a && m.other.input.verticalAxis==physical.verticalAxis);
			if (replay && pos==3 && inputMgrs.input.a) {
				std::ifstream checkpoint(dir/"progress.json");
				std::string text(std::istreambuf_iterator<char>(checkpoint),{});
				assert(text.find("\"before_native_key\":5")!=std::string::npos);
				assert(text.find(wake?"\"title_steps\":4":"\"title_steps\":3")!=std::string::npos);
			}
			int next=SCENE_TITLE;
			if (inputMgrs.input.a) {
				if (!state) { assert(wake && !pos && t==47); state=2; }
				else { assert(pos==3); next=SCENE_SELECT; }
			} else if (inputMgrs.input.verticalAxis) {
				assert(state==2 && pos<3);
				++pos;
			}
			r.title(next,pos,state,ref,true,true);
			offlineSession->scene(false);
			assert(!r.failure);
		}
		assert(r.titleSource==OfflineRoute::PairedTitle && r.phase==OfflineRoute::Enter);
		assert(r.titleSteps==4u+wake && r.titleGoal==r.titleSteps && r.titleBound+1==r.titlePolls);
		if (!replay) assert(r.titlePolls==104);
		inputMgrs.pause=inputMgrs.select=0; inputMgrs.readInKeys=false;
		inputMgrs.input=physical={};
		mode(SCENE_SELECT);navigate();
		if (!mismatch) { complete(false); continue; }
		// The original taps still reach stage 5. No later sample or poll
		// may arm either seat after the selection check rejects this run.
		offlineSession->selected();offlineSession->afterSelect(SCENE_LOADING);
		assert(r.failure && std::string(r.failure)=="selection-mismatch");
		mode(SCENE_BATTLE);
		sampleDuel(m.battle,++m.frame);poll();offlineSession->scene(false);
		assert(offlineSession->duel().state()==OfflineDuel::State::Waiting && !offlineSession->duel().stats().paired);
		assert(!exists(dir/"started.txt") && !exists(dir/"result.json") && exists(dir/"error.txt"));
	}
	m.other.isPlayer=0;
	const char *invalidPlans[]={"W 1 3 4","P 2 1 1 0","P 1 0 0 0","P 1 4 0 0","P 1 1 -1 0",
		"P 1 1 8 0","P 1 1 1 1 x","P 1 3 4","P 1 3 4 -1","P 1 3 4 256"};
	for (int i=0;i<10;++i) {
		start("32000000000000f"+std::to_string(i),"BATCH",recipe,invalidPlans[i]);
		assert(!offlineSession);
	}
	// An unchanged secondary flag cannot override a live controller
	// veto, an owner change, a second poll, lost focus or native mismatch.
	for (int bad=0;bad<21;++bad) {
		start("32000000000002"+std::to_string(10+bad),"AUTO",recipe,"P 1 3 2 0");
		auto &r=offlineSession->route();
		inputMgrs.select=2;
		for (int t=1;t<=46;++t) {
			KeymapManagerSetInputs(&m.other);
			r.beforeTitle(0,0,refs[1],true);
			assert(!r.failure && OfflineRoute::neutral(inputMgrs.input));
			r.title(SCENE_TITLE,0,0,refs[1],true,true);
		}
		if (bad==0) m.other.pause=1;
		if (bad==1) m.other.select=1;
		if (bad==2) m.other.readInKeys=true;
		if (bad==3) inputMgrs.select=0;
		if (bad==4) inputMgrs.select=3;
		if (bad==5) inputMgrs.readInKeys=true;
		if (bad==6) foreground=0;
		if (bad==7) mainMode=BATTLE_MODE_VSCLIENT;
		if (bad==8) subMode=BATTLE_SUBMODE_REPLAY;
		if (bad==9) inputMgrs.input.b=1;
		if (bad==10) physical.a=1;
		if (bad==17) m.other.isPlayer=1;
		KeymapManagerSetInputs(bad==11?&m.left:&m.other);
		if (bad==12) KeymapManagerSetInputs(&m.left);
		if (bad==17) assert(!m.other.input.a);
		if (bad!=16 && bad!=9 && bad!=10) inputMgrs.input=m.other.input;
		if (bad==18) inputMgrs.pause=1;
		if (bad==19) inputMgrs.input.b=1;
		const auto *ref=bad==13?&inputMgrs.input:refs[1];
		offlineSession->beforeTitle(bad==20?1:0,0,ref,bad!=14);
		assert(inputMgrs.input.a==(bad==15) && !inputMgrs.input.verticalAxis);
		if (bad==16) assert(m.other.input.a && r.failure && !r.deliveredTitleKey() &&
		                   std::string(r.failure)=="title-controller-not-delivered");
		if (bad==19) assert(inputMgrs.input.b==1);
		r.title(SCENE_TITLE,0,0,ref,true,true);
		assert(r.failure && !r.titleSteps && !r.sent);
		m.other.isPlayer=0; inputMgrs.pause=0;
		m.other.pause=m.other.select=0; m.other.readInKeys=false;
		inputMgrs.select=0; inputMgrs.readInKeys=false;
		foreground=10; inputMgrs.input=physical={};
	}
	// The recorded secondary flag pattern is a replay precondition.
	start("3200000000000126","AUTO",recipe,"P 1 3 2 0");
	for (int i=0;i<2;++i) {
		auto &r=offlineSession->route();
		KeymapManagerSetInputs(&m.other);
		r.beforeTitle(0,0,refs[1],true);
		r.title(SCENE_TITLE,0,0,refs[1],true,true);
	}
	assert(offlineSession->route().failure && OfflineRoute::neutral(inputMgrs.input));
	// A confirmation that stays on the title cannot start the duel.
	start("3200000000000127","AUTO",recipe,"P 1 3 0 0");
	for (int t=0;t<200 && !offlineSession->route().failure;++t) {
		auto &r=offlineSession->route();
		const int pos=t?r.titlePosition:0,state=t?r.titleState:0;
		KeymapManagerSetInputs(&m.other);
		inputMgrs.input=m.other.input;
		r.beforeTitle(pos,state,refs[1],true);
		const int after=pos+inputMgrs.input.verticalAxis;
		const int status=inputMgrs.input.a?2:state;
		r.title(SCENE_TITLE,after,status,refs[1],true,true);
		inputMgrs.input={};
	}
	assert(offlineSession->route().failure && offlineSession->route().titleSteps==4 &&
	       !offlineSession->route().sent && OfflineRoute::neutral(inputMgrs.input));
	// Reproduce the Wine checkpoint. A dropped fifth edge must stop
	// on position 3, with no synthetic SDK confirm or selection input.
	start("3200000000000128","AUTO",recipe,"P 1 3 4 0");
	inputMgrs.readInKeys=true;
	for (int t=1;t<=123;++t) {
		auto &r=offlineSession->route();
		const int pos=t==1?0:r.titlePosition, state=t==1?0:r.titleState;
		KeymapManagerSetInputs(&m.other);
		inputMgrs.input=m.other.input;
		if (t==123) {
			assert(m.other.input.a==1 && r.titleSteps==4 && pos==3 && state==2);
			inputMgrs.input={};
		}
		offlineSession->beforeTitle(pos,state,refs[1],true);
		if (t==123) {
			assert(r.failure && !inputMgrs.input.a && !r.sent && !r.deliveredTitleKey());
			break;
		}
		r.title(SCENE_TITLE,pos+inputMgrs.input.verticalAxis,inputMgrs.input.a?2:state,refs[1],true,true);
		assert(!r.failure);
	}
	inputMgrs.readInKeys=false;
	std::cout<<"Passed 3J.2h native title, manual handoff, invalid modes and title input ownership.\n";
	for(bool batch : {false,true}) {
		auto dir=start(batch?"3200000000000003":"3200000000000002",batch?"BATCH":"AUTO",recipe);
		enter();navigate();complete(batch);
		assert(exists(dir/"selection.json") && exists(dir/"result.json"));
	}
	// Fresh controllers for swaps and mirrors, with independently chosen
	// synthetic target IDs. No assumption about actual cursor mapping.
	for (int i=0;i<2;++i) {
		m.p1.characterIndex=gameParams.leftPlayerInfo.character=i?14:1;
		m.p2.characterIndex=gameParams.rightPlayerInfo.character=14;
		const std::string route=std::string(i?"14 14":"1 14")+recipe.substr(4);
		for (bool batch : {false,true}) {
			const auto id=batch ? (i?"3200000000000007":"3200000000000006") :
			                      (i?"3200000000000307":"3200000000000306");
			start(id,batch?"BATCH":"AUTO",route,"R 1 1 1 1 1",i?"LH":"HL");
			assert(!offlineSession->duel().stats().paired);
			enter();navigate();complete(batch);
		}
	}
	m.p1.characterIndex=gameParams.leftPlayerInfo.character=14;
	m.p2.characterIndex=gameParams.rightPlayerInfo.character=1;
	start("3200000000000008","BATCH",recipe);
	enter();navigate();
	offlineSession->selected();offlineSession->afterSelect(SCENE_LOADING);
	mode(SCENE_BATTLE);sampleDuel(m.battle,++m.frame);foreground=0;poll();
	foreground=10;poll();offlineSession->scene(false);
	assert(offlineSession->route().failure && !offlineSession->duel().stats().paired);
	assert(offlineSession->duel().done() && !offlineSession->closeRequested());
	// Lose focus after both seats have played. Either the simulation sample
	// or the next controller poll can observe the loss first. A menu can
	// also interrupt polling without a change of foreground window.
	for (int test=0;test<3;++test) {
		auto dir=start("320000000000040"+std::to_string(test),"AUTO",recipe);
		enter();navigate();
		auto &run=*offlineSession;
		run.selected();run.afterSelect(SCENE_LOADING);
		mode(SCENE_BATTLE);
		for (int i=0;i<8;++i) {
			sampleDuel(m.battle,++m.frame);poll();run.scene(false);
		}
		assert(run.duel().stats().paired==8 && !run.route().failure);
		if (test==2) menuManager={&m.menu};
		else foreground=0;
		if (test==0) sampleDuel(m.battle,++m.frame);
		poll();run.scene(false);
		foreground=10;menuManager.clear();
		assert(run.route().failure && std::string(run.route().failure)==
		       (test==0?"lost-battle-focus":"battle-interrupted"));
		assert(run.duel().state()==OfflineDuel::State::Aborted && !run.closeRequested());
		assert(exists(dir/"error.txt") && exists(dir/"result.json"));
		// Restoring the window must not resume either bot.
		sampleDuel(m.battle,++m.frame);poll();run.scene(false);
		assert(run.duel().stats().paired==8 && run.duel().stats().blocked==1);
		assert(OfflineRoute::neutral(m.left.input) && OfflineRoute::neutral(m.right.input));
	}
	std::cout<<"Passed 3J.2 active battle focus loss, menu interruption and no restart after refocus.\n";
	auto bad=start("3200000000000004","AUTO",recipe);
	enter();navigate();gameParams.stageId=1;
	offlineSession->selected();offlineSession->afterSelect(SCENE_LOADING);
	assert(offlineSession->route().failure && exists(bad/"error.txt"));
	assert(!exists(bad/"result.json"));gameParams.stageId=5;
	start("3200000000000005","AUTO",recipe);
	enter();navigate();offlineSession->selected();offlineSession->afterSelect(SCENE_LOADING);
	mode(SCENE_BATTLE);m.p1.characterIndex=1;
	sampleDuel(m.battle,++m.frame);poll();offlineSession->scene(false);
	assert(offlineSession->route().failure && !offlineSession->duel().stats().paired);
	m.p1.characterIndex=14;
	for(int test=0;test<7;++test) {
		start("320000000000001"+std::to_string(test),"AUTO",recipe);
		enter();auto &route=offlineSession->route();
		for(int i=0;i<60;++i) { poll();sampleSelection(s); }
		if (test==0) foreground=0;
		if (test==1) mainMode=BATTLE_MODE_VSCLIENT;
		if (test==2) subMode=BATTLE_SUBMODE_REPLAY;
		if (test==3) m.left.pause=1;
		if (test==4) activeMenu=&m.menu;
		if (test==5) m.left.readInKeys=true;
		if (test==6) menuManager={&m.menu};
		poll();
		assert(route.failure && !route.sent && !m.left.input.horizontalAxis);
		foreground=10;activeMenu=nullptr;m.left.pause=0;m.left.readInKeys=false;menuManager.clear();
	}
	start("3200000000000020","AUTO",recipe);
	enter();s.leftCursor.cursorPos=13;
	for(int i=0;i<250;++i){sampleSelection(s);poll();}
	assert(offlineSession->route().failure && !offlineSession->route().sent);
	// Regression from the reported trace. Only the left map is visible
	// at the nine observed poses. Tap timing is synthetic.
	start("3200000000000030","OBS");
	mode(SCENE_SELECT);
	s.rightKeys=nullptr;
	s.leftCursor.cursorPos=9;
	s.rightCursor.cursorPos=10;
	s.selectedStage=0;
	const unsigned movedAt[]={40,58,76,94,113,131,158,177};
	for (unsigned t=1;t<=181;++t) {
		bool push=false;
		for (auto tick:movedAt) if (t+1==tick) push=true;
		observe(push?1:0);
		if (push) ++s.leftCursor.cursorPos;
	}
	auto &partial=offlineSession->route();
	assert(!partial.failure && partial.ticks==181 && partial.nChanges==9);
	assert(partial.count==8 && partial.changes[8].tick==177 && partial.changes[8].at.v[0]==17);
	for (unsigned i=0;i<partial.nChanges;++i) assert(partial.changes[i].flags==1);
	observe(0,2); // unmatched P2 must not be recorded as P1
	assert(partial.count==8 && !partial.sent);
	complete(false,false);

	// No poll, no maps, and ambiguous input must never block observation,
	// fabricate a tap or produce a reusable route.
	start("3200000000000031","OBS");
	mode(SCENE_SELECT);
	for(int i=0;i<200;++i) sampleSelection(s);
	s.rightKeys=&m.lk;observe(1);
	s.leftCursor.keys=&m.right.input;observe(1);
	s.leftCursor.keys=nullptr;
	assert(!offlineSession->route().failure && !offlineSession->route().count);
	complete(false,false);

	// The SDK's cursor and deck fields can identify the right native
	// poll without relying on Select::rightKeys, even in reverse order.
	start("3200000000000032","OBS");
	mode(SCENE_SELECT);
	s.rightKeys=nullptr;
	s.rightCursor.keys=&m.right.input;
	s.rightSelect.keys=&m.right.input;
	observe(1);++s.leftCursor.cursorPos;observe();
	observe(0,1);s.leftSelectionStage=3;observe();
	physical.a=1;
	KeymapManagerSetInputs(&m.right);
	physical={};KeymapManagerSetInputs(&m.left);sampleSelection(s);
	s.rightSelectionStage=3;observe();
	observe(0,1);
	assert(offlineSession->route().count==4 && offlineSession->route().steps[2].seat==2);
	complete(false);
	start("3200000000000033","AUTO",recipe);
	enter();navigate();complete(false);

	// A missing poll after a recorded tap marks a partial route. A late
	// initial pair with no menu activity can still be used.
	s.rightCursor.keys=s.rightSelect.keys=nullptr;
	start("3200000000000034","OBS");
	mode(SCENE_SELECT);
	for(int i=0;i<240;++i) observe();
	s.rightKeys=&m.rk;observe(0,1);observe();observe(0,2);
	assert(!offlineSession->route().issue);
	sampleSelection(s);
	assert(!offlineSession->route().failure && offlineSession->route().issue);
	complete(false,false);
	start("3200000000000035","AUTO",recipe);
	enter();s.rightKeys=nullptr;
	for(int i=0;i<181;++i) { poll();sampleSelection(s); }
	assert(offlineSession->route().failure && !offlineSession->route().sent);
	start("3200000000000036","AUTO",recipe);
	enter();s.rightKeys=&m.lk;
	for(int i=0;i<181;++i) { poll();sampleSelection(s); }
	assert(offlineSession->route().failure && !offlineSession->route().sent);
	std::cout<<"Passed 3J.2a left-only 181-tick trace, partial and late inputs, cursor/deck fallback and replay refusal.\n";
	// Model the observed 216/185/417 callback split. Synthetic key edges
	// precede the recorded cursor transitions. No archived steps are repaired.
	const unsigned leftTicks[]={43,60,67,76,84,92,100,107,126,147,168,215};
	const unsigned rightTicks[]={262,285,296,307,323,344,354,371,400};
	const int rightKeys[]={2,1,1,1,1,2,2,1,5};
	const unsigned stageTicks[]={528,562,598,607,617,626,654,663,672,688,700,710,730,746,756};
	auto oneMap=[&](int channel) {
		auto *keys=&m.other.input;
		s.leftCursor.keys=s.leftSelect.keys=channel!=5?keys:nullptr;
		s.rightCursor.keys=s.rightSelect.keys=channel!=3?keys:nullptr;
		// Direct SDK slot aliases the polled KeyInput in this layout.
		s.leftKeys=channel!=5?reinterpret_cast<KeyManager*>(keys):nullptr;
		s.rightKeys=channel!=3?reinterpret_cast<KeyManager*>(keys):nullptr;
	};
	auto initial=[&](){
		s.leftCursor.cursorPos=9; s.rightCursor.cursorPos=10;
		s.selectedStage=s.selectedMusic=0;
	};
	auto advance=[&](int channel,int key) {
		if (!key) return;
		if (channel==3) {
			if (key==2) ++s.leftCursor.cursorPos;
			else { assert(key==5); s.leftSelectionStage=s.leftSelectionStage?3:1; }
		} else if (channel==4) {
			if (key==5) s.rightSelectionStage=1;
			else s.rightCursor.cursorPos+=key==2?1:-1;
		} else if (s.rightSelectionStage==1) {
			assert(key==5);s.rightSelectionStage=3;
		} else if (key==3) {
			s.selectedStage=s.selectedMusic=s.selectedStage?s.selectedStage-1:20;
		} else assert(key==5 && s.selectedStage==6);
	};
	auto singlePoll=[&](int channel,int key) {
		oneMap(channel);
		physical={};
		if (key==1 || key==2) physical.horizontalAxis=key==1?-1:1;
		if (key==3) physical.verticalAxis=-1;
		if (key==5) physical.a=1;
		KeymapManagerSetInputs(&m.other);
		physical={};
		sampleSelection(s);
		const auto &input=m.other.input;
		return input.a?5:input.verticalAxis?3:input.horizontalAxis>0?2:input.horizontalAxis<0?1:0;
	};
	start("3200000000000040","OBS");enter();initial();
	for (unsigned t=1;t<=818;++t) {
		const int channel=t<=216?3:t<=401?4:5;
		int key=0;
		for (unsigned i=0;i<12;++i) if (t==leftTicks[i]) key=i<10?2:5;
		for (unsigned i=0;i<9;++i) if (t==rightTicks[i]) key=rightKeys[i];
		for (auto tick:stageTicks) if (t==tick) key=3;
		if (t==426 || t==790) key=5;
		assert(singlePoll(channel,key)==key);
		advance(channel,key);
	}
	auto &captured=offlineSession->route();
	assert(captured.count==38 && !captured.issue && !captured.sent);
	assert(s.leftCursor.cursorPos==19 && s.rightCursor.cursorPos==8 && s.selectedStage==6);
	std::string routeText="14 1 0 0 5 1 38\n";
	for (unsigned i=0;i<captured.count;++i) {
		const auto &step=captured.steps[i];
		for (int value:step.when.v) routeText+=std::to_string(value)+" ";
		routeText+=std::to_string(step.seat)+" "+std::to_string(step.key)+"\n";
	}
	complete(false);
	start("3200000000000041","AUTO",routeText);
	enter();initial();
	unsigned pulses=0;
	for (unsigned tick=0;tick<1000 && pulses<38;++tick) {
		const int channel=s.leftSelectionStage!=3?3:s.rightSelectionStage==0?4:5;
		const int key=singlePoll(channel,0);
		if (key) { advance(channel,key);++pulses; }
		assert(!offlineSession->route().failure);
	}
	assert(pulses==38 && s.leftCursor.cursorPos==19 && s.rightCursor.cursorPos==8 && s.selectedStage==6);
	complete(false);
	// A different mapping may have exactly the same cursor pose. No
	// single-map pulse can go to a pair of independent controller maps.
	start("3200000000000042","AUTO",routeText);
	enter();s=Select{};initial();
	s.leftKeys=&m.lk;s.rightKeys=&m.rk;
	for (int t=0;t<250;++t) { poll();sampleSelection(s); }
	assert(offlineSession->route().failure && !offlineSession->route().sent);
	std::cout<<"Passed 3J.2b result-menu interrupts, single-map handoff and input ownership checks.\n";
	offlineSession.reset();
	std::cout<<"Passed 3J.2 observation, menu feedback, mismatches, control release and batch boundary.\n";
}
