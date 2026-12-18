#pragma once

#include <SokuLib.hpp>
#include <cstdint>

// Local only. Never put this cabinet into the server-indexed arcade vector.
// All state changes happen on the game's menu/scene thread.
class CpuArcade {
public:
	enum class Opponent { Easy, Hard, Lunatic };

private:
	enum class Phase { Lobby, Requested, Away };
	Phase _phase = Phase::Lobby;
	Opponent _opponent = Opponent::Easy;
	SokuLib::BattleMode _previousMode{};
	SokuLib::BattleSubMode _previousSubMode{};

public:
	// Mansion Hall floor 1, between the left lift and the central door.
	static constexpr int x = 1196;
	static constexpr int y = 1920;
	static constexpr int reach = 28;

	static bool inRange(unsigned background, unsigned platform, uint32_t px, uint32_t py)
	{
		return background == 0 && platform == 0 && py == y &&
			px >= x - reach && px <= x + reach;
	}

	bool busy() const { return _phase != Phase::Lobby; }
	bool pending() const { return _phase == Phase::Requested; }
	bool away() const { return _phase == Phase::Away; }

	bool localP2() const { return away() && _opponent != Opponent::Easy; }
	bool lunatic() const { return away() && _opponent == Opponent::Lunatic; }
	bool inLocalBattle() const
	{
		return localP2() && SokuLib::sceneId == SokuLib::SCENE_BATTLE &&
			SokuLib::newSceneId == SokuLib::SCENE_BATTLE &&
			SokuLib::mainMode == SokuLib::BATTLE_MODE_VSPLAYER &&
			SokuLib::subMode == SokuLib::BATTLE_SUBMODE_PLAYING2;
	}

	bool request(bool ready, Opponent opponent = Opponent::Easy)
	{
		if (busy() || !ready)
			return false;
		_opponent = opponent;
		_phase = Phase::Requested;
		return true;
	}

	// Run only after the original Title::onProcess has unwound the menu
	// callback. Title returns the scene ID to the game's normal scene loader.
	int dispatch(int original, bool ready)
	{
		if (!pending())
			return original;
		_phase = Phase::Lobby;
		if (!ready || original != SokuLib::SCENE_TITLE ||
			SokuLib::sceneId != SokuLib::SCENE_TITLE ||
			SokuLib::newSceneId != SokuLib::SCENE_TITLE)
			return original;

		_previousMode = SokuLib::mainMode;
		_previousSubMode = SokuLib::subMode;
		_phase = Phase::Away;
		SokuLib::setBattleMode(localP2() ? SokuLib::BATTLE_MODE_VSPLAYER : SokuLib::BATTLE_MODE_VSCOM,
			SokuLib::BATTLE_SUBMODE_PLAYING2);
		return SokuLib::SCENE_SELECT;
	}

	// Native select, loading, battle, retries and reselect all run normally.
	// Only the first stable title tick after that round trip resumes the room.
	bool resume()
	{
		if (!away() || SokuLib::sceneId != SokuLib::SCENE_TITLE ||
			SokuLib::newSceneId != SokuLib::SCENE_TITLE)
			return false;
		_phase = Phase::Lobby;
		_opponent = Opponent::Easy;
		SokuLib::setBattleMode(_previousMode, _previousSubMode);
		return true;
	}
};
