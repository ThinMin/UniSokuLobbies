#include "CpuArcade.hpp"
#include <cassert>
#include <iostream>
using namespace SokuLib;
int main()
{
	for (unsigned x = 0; x < 2800; ++x)
		assert(CpuArcade::inRange(0, 0, x, 1920) == (x >= 1168 && x <= 1224));
	assert(!CpuArcade::inRange(1, 0, 1196, 1920));
	assert(!CpuArcade::inRange(0, 1, 1196, 1920));
	assert(!CpuArcade::inRange(0, 0, 1196, 1736));
	assert(!CpuArcade::inRange(0, 0, UINT32_MAX, 1920));

	CpuArcade c;
	assert(!c.request(false));
	assert(c.dispatch(SCENE_TITLE, true) == SCENE_TITLE);
	assert(c.request(true) && !c.request(true));
	assert(c.dispatch(SCENE_TITLE, false) == SCENE_TITLE); // lost connection
	assert(!c.busy());
	assert(c.request(true));
	assert(c.dispatch(SCENE_SELECTSV, true) == SCENE_SELECTSV);
	assert(c.request(true));
	newSceneId = SCENE_SELECTSV;
	assert(c.dispatch(SCENE_TITLE, true) == SCENE_TITLE);
	assert(!c.busy() && changes == 0);
	newSceneId = SCENE_TITLE;
	for (int i = 0; i < 500; ++i) {
		assert(c.request(true));
		assert(c.dispatch(SCENE_TITLE, true) == SCENE_SELECT);
		assert(c.away() && !c.pending() && !c.request(true));
		assert(mainMode == BATTLE_MODE_VSCOM && subMode == BATTLE_SUBMODE_PLAYING2);
		newSceneId = SCENE_SELECT;
		assert(!c.resume());
		sceneId = SCENE_SELECT;
		assert(!c.resume());
		if (i % 2) {
			for (auto next : {SCENE_LOADING, SCENE_BATTLE, SCENE_SELECT, SCENE_LOADING, SCENE_BATTLE}) {
				newSceneId = sceneId = next;
				assert(!c.resume() && !c.request(true));
			}
		}
		newSceneId = SCENE_TITLE;
		assert(!c.resume());
		sceneId = SCENE_TITLE;
		assert(c.resume() && !c.resume() && !c.busy());
		assert(mainMode == BATTLE_MODE_VSPLAYER && subMode == BATTLE_SUBMODE_PLAYING1);
	}
	assert(changes == 1000);
	std::cout << "Passed cabinet bounds, interrupted launches and 500 simulated scene round trips.\n";
}
