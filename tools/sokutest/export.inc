static std::string latestReport() {
	std::ifstream in("LocalAI-latest.txt", std::ios::binary);
	assert(in);
	return {std::istreambuf_iterator<char>(in),{}};
}
static void finishVisit(Match &m) {
	sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
	assert(m.menu._cpuReturning && !m.menu._cpuArcade.localP2());
}
static void testExport() {
	namespace fs = std::filesystem;
	const fs::path latest = "LocalAI-latest.txt";
	const fs::path tmp = "LocalAI-latest.721.tmp";
	assert(!fs::exists(latest));
	Match first; first.enter();
	first.p1.characterIndex=14;
	first.p2.characterIndex=2;
	first.warm();
	first.p2.objectBase.hp-=100;
	first.tick();
	first.menu.resumeCpuArcade();
	assert(!fs::exists(latest) && !fs::exists(tmp));
	first.battle.currentRound++; first.tick(); first.p2.objectBase.hp-=120; first.tick();
	finishVisit(first);
	auto original=latestReport();
	assert(first.menu.message==original && std::count(original.begin(),original.end(),'\n')==4);
	assert(original.find("Local AI | samples ")==0 && original.back()=='\n' && original.find('\r')==std::string::npos);
	assert(original.find("\nCombat | P2 Sakuya | P1 HP lost 0 | P2 HP lost 220")!=std::string::npos);
	assert(original.find("\nDefense | hurt starts ")!=std::string::npos);
	assert(original.find("\nAI 3E | Lunatic")!=std::string::npos && original.find(" | P1 Tenshi\n")!=std::string::npos);
	assert(!fs::exists(tmp));
	entry(); assert(latestReport()==original);
	Match cancel; cancel.enter(); finishVisit(cancel); assert(latestReport()==original);
	Match empty; empty.enter(); empty.left.pause=1; empty.tick(false); finishVisit(empty); assert(latestReport()==original);
	Match notwritable; notwritable.enter(); notwritable.tick(); fs::create_directory(tmp);
	finishVisit(notwritable); assert(latestReport()==original); fs::remove(tmp);
	assert(notwritable.menu.message.find("Could not save")!=std::string::npos && notwritable.menu.message.find("AI 3E | Lunatic")!=std::string::npos);
	Match mixed; mixed.enter(); mixed.p1.characterIndex=14; mixed.p2.characterIndex=2; mixed.tick();
	mixed.menu._arcadeP2.suspend(); mixed.p1.characterIndex=0; mixed.tick(); finishVisit(mixed);
	assert(latestReport()==mixed.menu.message && latestReport().find("P1 Reimu | mixed matchups")!=std::string::npos);
	Match other; other.enter(); other.tick(); other.menu._arcadeP2.suspend(); other.p2.characterIndex=17; other.tick(); finishVisit(other);
	assert(latestReport().find("P2 Meiling")!=std::string::npos && latestReport().find("mixed matchups")!=std::string::npos);
	Match hard; hard.enter(false); hard.tick(); finishVisit(hard);
	assert(latestReport()==hard.menu.message && latestReport().find("AI 3E | Hard")!=std::string::npos);
	assert(latestReport().size()<other.menu.message.size() && latestReport().find("mixed matchups")==std::string::npos);
	Match lost; lost.enter(); lost.tick(); lost.menu._disconnected=true; finishVisit(lost);
	assert(lost.menu.message.empty() && latestReport().find("AI 3E | Lunatic")!=std::string::npos);
	fs::remove(latest); fs::create_directory(latest);
	Match bad; bad.enter(); bad.tick(); finishVisit(bad);
	assert(!fs::exists(tmp) && fs::is_directory(latest) && bad.menu.message.find("Could not save")!=std::string::npos);
	fs::remove(latest);
	std::cout<<"Passed 4-line export, multi-round, mixed matchups, overwrite, rollback, disconnect, Easy, cancel and unbound tests.\n";
}
