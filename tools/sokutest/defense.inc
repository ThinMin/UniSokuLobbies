// Review the exact choices made under the situations introduced in 3D.1.
static void defensiveResponses()
{
	for (int side: {-1,1}) {
		Match shot; start(shot,17,side,190);
		shot.p1.objectBase.action=ACTION_5B;
		shot.tick();
		assert(shot.right.input.horizontalAxis==-side && !shot.right.input.d);
		Match farShot; start(farShot,17,side,330);
		farShot.p1.objectBase.action=ACTION_5B;
		farShot.tick(); assert(farShot.right.input.d==1);
		farShot.p1.objectBase.action=ACTION_IDLE;
		farShot.p1.objectBase.position.x=580+side*185;
		farShot.tick(); assert(farShot.right.input.horizontalAxis==-side && !farShot.right.input.d);

		Match dash; start(dash,17,side,365);
		dash.tick(); assert(dash.right.input.d==1);
		dash.p1.objectBase.position.x=580+side*250; dash.tick();
		dash.p1.objectBase.position.x=580+side*235;
		dash.p1.objectBase.action=ACTION_5A; dash.tick();
		assert(dash.right.input.horizontalAxis==-side && !dash.right.input.d);
		Match slow; start(slow,17,side,255);
		slow.p1.objectBase.action=static_cast<Action>(302);
		slow.p1.objectBase.frameCount=20;
		slow.tick(); assert(slow.right.input.horizontalAxis==-side && !slow.right.input.d);
		Match cancel; start(cancel,17,side,266);
		cancel.tick(); assert(cancel.right.input.verticalAxis==1);
		cancel.p1.objectBase.action=static_cast<Action>(302);
		for (int i=0;i<4;++i) {
			cancel.tick(); assert(!cancel.right.input.b && cancel.right.input.horizontalAxis*side<0);
		}
		Match jump; start(jump,17,side,110);
		jump.p1.objectBase.position.y=111; jump.tick();
		jump.p1.objectBase.position.y=99; jump.tick();
		jump.p1.objectBase.position.y=87; jump.tick();
		assert(jump.right.input.horizontalAxis*side<0 && !jump.right.input.verticalAxis && !jump.right.input.b);

		Match whiff; start(whiff,17,side);
		auto &a=whiff.p1.objectBase; auto &b=whiff.p2.objectBase;
		const auto &k=whiff.right.input;
		b.action=ACTION_5A; b.frameCount=13; whiff.tick();
		assert(k.horizontalAxis==-side && !k.a);
		a.action=ACTION_2A; whiff.tick();
		assert(k.horizontalAxis*side<0 && k.verticalAxis==1 && !k.a);
		a.action=ACTION_IDLE; b.action=ACTION_IDLE;
		for (int i=0;i<4;++i) { whiff.tick(); assert(k.horizontalAxis*side<0 && !k.a); }
		a.action=ACTION_5A; a.hitBoxCount=1; whiff.tick();
		assert(k.horizontalAxis*side<0 && !k.verticalAxis && !k.a);
		a.action=ACTION_IDLE; a.hitBoxCount=0;
		for (int i=0;i<4;++i) whiff.tick();
		whiff.tick(); assert(k.a==1);
		Match miss; start(miss,17,side);
		miss.p2.objectBase.action=ACTION_5A; miss.tick();
		miss.p2.objectBase.action=ACTION_IDLE;
		for (int i=0;i<7;++i) {miss.tick(); assert(!miss.right.input.a && miss.right.input.horizontalAxis*side<0);}
		miss.tick(); assert(miss.right.input.a==1);
		Match wake; start(wake,17,side);
		for (int id: {50,97,98,197}) { wake.p2.objectBase.action=static_cast<Action>(id); wake.tick(); }
		wake.p2.objectBase.action=ACTION_IDLE;
		for (int i=0;i<9;++i) { wake.tick(); assert(!wake.right.input.a && wake.right.input.horizontalAxis*side<0); }
		wake.tick(); assert(wake.right.input.a==1);
		Match contactBlock; start(contactBlock,17,side);
		contact(contactBlock,300,150); assert(contactBlock.right.input.a==1);
		contact(contactBlock,320,150); assert(!contactBlock.right.input.a && contactBlock.right.input.horizontalAxis*side<0);
	}
}
static void hurtTransitions()
{
	Match m; start(m);
	for (int id: {300,50,51,72,200,50,150,62,0,50,51,0,300}) {
		m.p2.objectBase.action=static_cast<Action>(id); m.tick();
	}
	++m.frame;
	m.p2.objectBase.action=static_cast<Action>(51); m.tick();
	m.left.pause=1; m.tick(false); m.left.pause=0; m.tick();
	m.battle.currentRound++; m.tick();
	auto report=m.menu._arcadeP2.report();
	assert(report.hurtStarts==4 && report.afterAttack==1 && report.afterDash==1 && report.afterBlock==1);
	sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
	assert(m.menu.message.find("Defense | hurt starts 4 | from attack 1 | from dash 1 | from block 1")!=std::string::npos);
}
