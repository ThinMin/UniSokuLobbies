#define SHARED
#include "CpuArcade.hpp"
#include "ArcadeP2.hpp"
#include "OfflineSession.hpp"
#include <atomic>
#include <cassert>
#include <cstring>
#include <string>
#include <iostream>
#include <limits>
#include <mutex>

using namespace SokuLib;
int foreground = 10;
int GetForegroundWindow() { return foreground; }
int sound = 0;
void playSound(int v) { sound = v; }
struct Player { int dir = 0, battleStatus = 0; struct { int x=1196, y=1920; } pos; };
namespace Lobbies { struct PacketPosition { int id, x, y, dir, status; }; }
struct Connection {
	std::mutex meMutex;
	int sent=0;
	bool online=true;
	bool isConnected() {return online;}
	bool isInit() {return online;}
	void send(const Lobbies::PacketPosition *p, unsigned bytes) {
		assert(p->status==0 && bytes==sizeof(*p)); ++sent;
	}
};
struct InLobbyMenu {
	CpuArcade _cpuArcade;
	ArcadeP2 _arcadeP2;
	std::atomic_bool _disconnected{false};
	bool _cpuReturning=false, _lobbyExitRequested=false, typing=false, ready=true;
	std::chrono::steady_clock::time_point _nextArcadeActionAt{};
	std::string _music="room", message;
	struct { bool running=false; bool isActive() const {return running;} } _relayBridge;
	Connection connection;
	Connection *_connection=&connection;
	bool _canUseCpuArcade() { return ready && !_disconnected && !_relayBridge.running && !typing; }
	bool isInputing() {return typing;}
	std::mutex keyTimersMutex;
	bool keysPressed[256]{};
	bool isEmotePickerOpen() { return false; }
	void setMappedEscapeDown(bool) {}
	void onInputFocusLost() {}
	void _addMessageToList(unsigned, unsigned, std::string text) {message+=text+"\n";}
	bool _allowArcadeP2();
	void sampleArcadeP2(const BattleManager &, unsigned);
	void applyArcadeP2(KeymapManager &, bool);
	int dispatchCpuArcade(int);
	void resumeCpuArcade();
	bool confirmCabinet(Player *me);
};
static InLobbyMenu *activeMenu=nullptr;
static bool wasBlocking=false;
enum { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_PRIOR, VK_NEXT };
KeyInput physical{};
static int nativeCalls=0;
static void nativePoll(KeymapManager *map) { ++nativeCalls; map->input=physical; }
#include <filesystem>
#include <fstream>
#include <array>
#include <algorithm>
#include <iterator>
static wchar_t profileFolderPath[]=L".";
static unsigned GetCurrentProcessId(){return 721;}
static void *menu=nullptr;
#include "methods.inc"

struct Match {
	InLobbyMenu menu;
	Player me;
	KeymapManager left{}, right{}, other{};
	KeyManager lk{&left}, rk{&right};
	CharacterManager p1{},p2{};
	BattleManager battle{p1,p2};
	unsigned frame=0;
	Match() {
		p1.keyManager=&lk; p2.keyManager=&rk;
		p1.objectBase.position.x=280; p2.objectBase.position.x=580;
		right.bindingA=45; right.outKeys.A=true;
		sceneId=newSceneId=SCENE_TITLE;
		mainMode=BATTLE_MODE_VSCOM; subMode=BATTLE_SUBMODE_PLAYING1;
		menuManager={&menu};
	}
	void enter(bool lunatic=true) {
		inputMgrs.input={}; inputMgrs.input.c=1;
		inputMgrs.input.d=lunatic?3:0;
		assert(menu.confirmCabinet(&me));
		assert(menu.connection.sent==1 && sound==0x28);
		assert(menu.dispatchCpuArcade(SCENE_TITLE)==SCENE_SELECT);
		assert(menu._cpuArcade.localP2() && menu._cpuArcade.lunatic()==lunatic);
		inputMgrs.input={};
		assert(mainMode==BATTLE_MODE_VSPLAYER && subMode==BATTLE_SUBMODE_PLAYING2);
		sceneId=newSceneId=SCENE_SELECT;
		tick(false);
		sceneId=newSceneId=SCENE_LOADING;
		tick(false);
		sceneId=newSceneId=SCENE_BATTLE;
	}
	void tick(bool controlled=true) {
		menu.sampleArcadeP2(battle, ++frame);
		apply(controlled);
	}
	void apply(bool controlled) {
		const KeyInput original{6,-5,4,3,2,1,7,8};
		left.input=right.input=other.input=original;
		const auto before=menu._arcadeP2.report().applied;
		menu.applyArcadeP2(left,false);
		menu.applyArcadeP2(other,false);
		menu.applyArcadeP2(right,false);
		assert(!std::memcmp(&left.input,&original,sizeof(original)));
		assert(!std::memcmp(&other.input,&original,sizeof(original)));
		assert(menu._arcadeP2.report().applied==before+(controlled?1:0));
		if (!controlled) assert(!std::memcmp(&right.input,&original,sizeof(original)));
		else {
			const auto &k = right.input;
			assert((!!k.a + !!k.b + !!k.c + !!k.d + !!k.changeCard + !!k.spellcard) <= 1);
			assert(right.input.a >= 0 && right.input.b >= 0 && right.input.c >= 0);
			assert(right.input.spellcard >= 0 && right.input.changeCard >= 0 && right.input.d >= 0);
		}
		assert(right.bindingA==45 && right.outKeys.A);
	}
	void warm() {for (int i=0;i<18;++i) tick();}
};

void entry()
{
	Match m;
	inputMgrs.input={}; inputMgrs.input.c=1;
	m.menu.ready=false;
	assert(!m.menu.confirmCabinet(&m.me));
	assert(!m.menu._cpuArcade.busy() && !m.menu.connection.sent);
	m.menu.ready=true; inputMgrs.input.a=1;
	assert(m.menu.confirmCabinet(&m.me));
	assert(m.menu.dispatchCpuArcade(SCENE_TITLE)==SCENE_SELECT);
	assert(mainMode==BATTLE_MODE_VSCOM && !m.menu._cpuArcade.localP2());
	sceneId=newSceneId=SCENE_BATTLE; m.tick(false);
	sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
	assert(m.menu.message.empty());
	Match aborted;
	inputMgrs.input={}; inputMgrs.input.c=1;
	assert(aborted.menu.confirmCabinet(&aborted.me));
	aborted.menu._disconnected=true;
	assert(aborted.menu.dispatchCpuArcade(SCENE_TITLE)==SCENE_TITLE);
	assert(!aborted.menu._cpuArcade.busy());
	Match manual;
	sceneId=newSceneId=SCENE_BATTLE; mainMode=BATTLE_MODE_VSPLAYER; subMode=BATTLE_SUBMODE_PLAYING2;
	manual.tick(false);
}

void controls()
{
	Match m; m.enter(); m.warm(); m.tick();
	assert(m.right.input.horizontalAxis==-1);
	m.tick(); assert(m.right.input.horizontalAxis==-2);
	m.menu.sampleArcadeP2(m.battle,m.frame); m.apply(false);
	m.p1.objectBase.position.x=880; m.tick(); assert(m.right.input.horizontalAxis==1);
	m.p1.objectBase.position.x=670; m.tick(); assert(m.right.input.a==1);
	m.tick(); assert(m.right.input.a==0 && m.right.input.horizontalAxis==-1);
	m.p1.objectBase.action=ACTION_2A; m.tick();
	assert(m.right.input.horizontalAxis==-2 && m.right.input.verticalAxis==1);
	m.p1.objectBase.position.x=500; m.tick();
	assert(m.right.input.horizontalAxis==1 && m.right.input.verticalAxis==2);
	m.p1.objectBase.action=ACTION_5A; m.tick();
	assert(m.right.input.horizontalAxis>0 && m.right.input.verticalAxis==0);
	m.p1.objectBase.action=ACTION_IDLE; m.p1.objectBase.position.x=100;
	for(int i=0;i<4;++i) m.tick();
	m.tick(); assert(m.right.input.b==1);
	m.tick(); assert(m.right.input.horizontalAxis==-2 && !m.right.input.b);
	m.p2.objectBase.action=ACTION_5A; m.p2.objectBase.hitstop=m.p1.objectBase.hitstop=2;
	m.tick(); assert(m.right.input.a==1);
	m.p2.objectBase.action=ACTION_IDLE; m.p2.objectBase.hitstop=m.p1.objectBase.hitstop=0;
	m.p1.objectBase.position.x=300;
	m.battle.currentRound++; m.tick(); assert(!m.right.input.horizontalAxis);
	m.warm(); assert(m.right.input.horizontalAxis==-1);
	m.frame=1; m.tick(); assert(!m.right.input.horizontalAxis);
	sceneId=newSceneId=SCENE_TITLE; m.menu.resumeCpuArcade();
	assert(m.menu._cpuReturning && !m.menu._cpuArcade.localP2());
	assert(m.menu.message.find("Combat | P2 Reimu")!=std::string::npos);
	assert(mainMode==BATTLE_MODE_VSCOM && subMode==BATTLE_SUBMODE_PLAYING1);
	assert(!m.menu._arcadeP2.report().samples);
}

void guardChecks()
{
	Match m; m.enter(); m.warm(); m.tick();
	for (auto mode : {BATTLE_MODE_STORY,BATTLE_MODE_ARCADE,BATTLE_MODE_VSCOM,BATTLE_MODE_VSCLIENT,
		BATTLE_MODE_VSSERVER,BATTLE_MODE_VSWATCH,BATTLE_MODE_TIME_TRIAL,BATTLE_MODE_PRACTICE}) {
		mainMode=mode; m.tick(false);
	}
	mainMode=BATTLE_MODE_VSPLAYER;
	subMode=BATTLE_SUBMODE_REPLAY; m.tick(false);
	subMode=BATTLE_SUBMODE_PLAYING1; m.tick(false);
	subMode=BATTLE_SUBMODE_PLAYING2;
	for (auto next:{SCENE_LOADING,SCENE_SELECT,SCENE_TITLE,SCENE_BATTLECL,SCENE_BATTLESV,SCENE_BATTLEWATCH}) {
		newSceneId=next; m.tick(false);
		sceneId=next; m.tick(false); sceneId=SCENE_BATTLE;
	}
	newSceneId=SCENE_BATTLE;
	for (int state: {0,1,3,4,5,6,7,127,-1}) { m.battle.matchState=static_cast<char>(state); m.tick(false); }
	m.battle.matchState=2;
	m.p1.objectBase.hp=0; m.tick(false); m.p1.objectBase.hp=10000;
	m.p2.objectBase.hp=0; m.tick(false); m.p2.objectBase.hp=10000;
	m.p1.keyManager=nullptr; m.tick(false); m.p1.keyManager=&m.lk;
	m.rk.keymapManager=nullptr; m.tick(false);
	m.rk.keymapManager=&m.left; m.tick(false); m.rk.keymapManager=&m.right;
	m.left.pause=1; m.tick(false); m.left.pause=0;
	m.right.select=1; m.tick(false); m.right.select=0;
	m.right.readInKeys=true; m.tick(false); m.right.readInKeys=false;
	m.p1.objectBase.position.x=std::numeric_limits<float>::quiet_NaN(); m.tick(false);
	m.p1.objectBase.position.x=100;
	m.menu._relayBridge.running=true; m.tick(false); m.menu._relayBridge.running=false;
	m.menu.typing=true; m.tick(false); m.menu.typing=false;
	menuManager.push_back(&m.me); m.tick(false); menuManager.clear(); m.tick();
	foreground=0; m.tick(false); foreground=window;
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	m.menu.applyArcadeP2(m.right,true); m.apply(false);
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	m.right.pause=1; m.apply(false); m.right.pause=0;
	m.menu.sampleArcadeP2(m.battle,++m.frame); m.menu._disconnected=true; m.apply(false);
	m.tick(false);
}
void callbackChecks()
{
	Match m;
	m.enter(); m.warm();
	activeMenu=&m.menu;
	const auto before=m.menu._arcadeP2.report().applied;
	physical={0,0,1,0,0,0,0,0};
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	KeymapManagerSetInputs(&m.left);
	assert(m.left.input.a==1 && !m.left.input.horizontalAxis);
	KeymapManagerSetInputs(&m.right);
	assert(m.right.input.horizontalAxis==-1 && !m.right.input.a && nativeCalls==2);
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	m.left.pause=1;
	KeymapManagerSetInputs(&m.left);
	KeymapManagerSetInputs(&m.right);
	assert(m.right.input.a==1 && !m.right.input.horizontalAxis);
	m.left.pause=0;
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	m.menu.typing=true;
	KeymapManagerSetInputs(&m.right);
	assert(wasBlocking && !m.right.input.a && !m.right.input.horizontalAxis);
	m.menu.typing=false;
	KeymapManagerSetInputs(&m.right);
	assert(wasBlocking && !m.right.input.a);
	physical={};
	KeymapManagerSetInputs(&m.right);
	assert(!wasBlocking);
	m.menu.sampleArcadeP2(m.battle,++m.frame);
	subMode=BATTLE_SUBMODE_REPLAY; physical.b=1;
	KeymapManagerSetInputs(&m.right);
	assert(m.right.input.b==1 && m.menu._arcadeP2.report().applied==before+1);
	activeMenu=nullptr;
	KeymapManagerSetInputs(&m.left);
	assert(m.left.input.b==1);
}

#include "combat.inc"
#include "defense.inc"
#include "intercepts.inc"
#include "levels.inc"

#include "export.inc"
#include "trace.inc"
#include "pilot.inc"
#include "next.inc"
#include "sakuya2.inc"
#include "marisa.inc"
#include "duel.inc"
#include "progress.inc"
#include "route.inc"
int main()
{
	testExport(); testEvents(); pilotTests(); nextTests(); newChecks(); checks3();
	entry(); controls(); guardChecks(); callbackChecks(); combatTests(); defensiveResponses(); hurtTransitions(); intercepts(); delivery(); levels();
	duelTests(); progressTests(); routeTests();
	std::cout<<"Passed native/AI dispatch, P2 ownership, combat, pause, disconnection, mode and round checks.\n";
}
