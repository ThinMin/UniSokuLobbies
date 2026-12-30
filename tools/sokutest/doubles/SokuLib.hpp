#pragma once
// Tests only. Never put this directory on the client's include path.
#include <vector>
#include <cstdint>
#ifdef WITH_SOKULIB_INPUT
#include <InputManager.hpp>
#include <Action.hpp>
#endif
namespace SokuLib {
enum BattleMode : unsigned char { BATTLE_MODE_STORY, BATTLE_MODE_ARCADE, BATTLE_MODE_VSCOM, BATTLE_MODE_VSPLAYER,
	BATTLE_MODE_VSCLIENT, BATTLE_MODE_VSSERVER, BATTLE_MODE_VSWATCH, BATTLE_MODE_TIME_TRIAL, BATTLE_MODE_PRACTICE };
enum BattleSubMode : unsigned char { BATTLE_SUBMODE_PLAYING1, BATTLE_SUBMODE_PLAYING2, BATTLE_SUBMODE_REPLAY };
enum Scene { SCENE_TITLE = 2, SCENE_SELECT, SCENE_BATTLE = 5, SCENE_LOADING, SCENE_SELECTSV = 8,
	SCENE_BATTLESV = 13, SCENE_BATTLECL, SCENE_BATTLEWATCH };
inline Scene sceneId = SCENE_TITLE, newSceneId = SCENE_TITLE;
inline BattleMode mainMode = BATTLE_MODE_VSPLAYER;
inline BattleSubMode subMode = BATTLE_SUBMODE_PLAYING1;
inline int menuMode = 0, changes = 0, music = 0;
inline std::vector<void *> menuManager;
inline void setBattleMode(BattleMode mode, BattleSubMode sub)
{
	++changes;
	mainMode = mode;
	subMode = sub;
}
inline void playBGM(const char *) { ++music; }
#ifndef WITH_SOKULIB_INPUT
struct KeyInput { int horizontalAxis, verticalAxis, a, b, c, d, changeCard, spellcard; };
struct KeymapManager {
	char isPlayer;
	int bindingA;
	KeyInput input;
	int pause, select;
	struct { bool A; } inKeys, outKeys;
	bool readInKeys;
};
struct KeyManager { KeymapManager *keymapManager; };
enum Action : unsigned short { ACTION_IDLE, ACTION_5A = 300, ACTION_2A = 303, ACTION_3A,
	ACTION_f2A = 311, ACTION_5AA = 320, ACTION_5AAA, ACTION_5B = 400 };
#endif
struct Select {
	KeyManager *leftKeys=nullptr,*rightKeys=nullptr;
	struct Cursor { KeyInput *keys=nullptr; int cursorPos=0; } leftCursor,rightCursor;
	struct Choice { KeyInput *keys=nullptr; int deck=0; } leftSelect,rightSelect;
	char leftSelectionStage=0,rightSelectionStage=0;
	unsigned selectedStage=0,selectedMusic=0;
};
inline KeymapManager gameInputs{};
inline KeymapManager &inputMgrs = gameInputs;
enum Weather { WEATHER_CLOUDY=2, WEATHER_MOUNTAIN_VAPOR=11, WEATHER_TEMPEST=10, WEATHER_TYPHOON=13, WEATHER_CLEAR=21 };
struct Card { unsigned short id, cost; };
struct HandContainer {
	Card **handCardBase=nullptr;
	int handCardMax=0, selectedCard=0;
	unsigned size=0;
};
struct FrameData {
	struct {bool highJumpCancellable=false,cancellable=false;} frameFlags;
	struct { bool lowHit=false, midHit=false, grazable=false; } attackFlags;
};
struct ObjectManager {
	FrameData *frameData=nullptr;
	unsigned frameCount=0;
	unsigned char hitBoxCount=0;
	struct { int left,top,right,bottom; } hitBoxes[5]{};
	struct { float x, y; } position{}, speed{};
	Action action = ACTION_IDLE;
	short hp = 10000;
	unsigned short hitstop = 0;
};
struct Skill {unsigned char level : 7; bool notUsed : 1;};
struct TestDeck {unsigned count=0;unsigned short ids[20]{};unsigned size() const {return count;}const unsigned short *begin() const {return ids;}};
struct TestPlayer {unsigned char character=0,deck=0;TestDeck effectiveDeck{};};
struct Params {unsigned char stageId=0; TestPlayer leftPlayerInfo{},rightPlayerInfo{};unsigned randomSeed=0;};
inline Params gameParams{};
struct ShotNode { ShotNode *next=nullptr,*prev=nullptr; ObjectManager *val=nullptr; };
struct CharacterManager {
	struct { struct { ShotNode *head=nullptr; unsigned size=0; } list; } objects;
	char score=0;
	Skill skillMap[16]{};
	unsigned char characterIndex=0, cardCount=0;
	Weather effectiveWeather=WEATHER_CLEAR;
	struct { unsigned short nbHits=0, limit=0; } combo;
	HandContainer hand;
	ObjectManager objectBase;
	unsigned short currentSpirit = 1000, timeStop = 0;
	KeyManager *keyManager = nullptr;
};
struct BattleManager {
	CharacterManager &leftCharacterManager, &rightCharacterManager;
	char matchState = 2, currentRound = 0;
};
inline int window = 10;
}
