#pragma once

#include "ArcadeP2.hpp"
#include "OfflineProgress.hpp"

// 3J.1. One real, manually selected local VS Player match. This object owns
// two bounded event buffers and lives on the heap, never on the battle stack.
// No file I/O or allocation occurs when sampling or publishing an input.
class OfflineDuel {
public:
	enum class State { Waiting, Playing, Finished, Aborted };
	struct Side {
		ArcadeP2 bot;
		bool lunatic;
		unsigned activeInputs = 0;
		explicit Side(bool level) : lunatic(level) {}
	};
	struct Stats {
		unsigned fighter[2]{}, score[2]{}, stage = 0, seed = 0;
		unsigned paired = 0, partial = 0, blocked = 0, gaps = 0, invalidMaps = 0;
		unsigned firstFrame = 0, lastFrame = 0, liveTicks = 0;
		unsigned rounds = 0, states = 0;
	};
private:
	Side _left, _right;
	State _state = State::Waiting;
	Stats _stats{};
	OfflineProgress _progress;
	const bool _stopOnStall;
	const char *_reason = "waiting";
	unsigned _round = 0, _delivered = 0;
	bool _armedTick = false, _tracking = false;

	void closeTick()
	{
		if (_armedTick && _delivered != 3) {
			++_stats.partial;
			_progress.gap();
		}
		_armedTick = false;
		_delivered = 0;
	}

	void finish(State state, const char *reason)
	{
		closeTick();
		// The result menu can take focus after publication. Its interrupts
		// must never change the finished match's delivery counters.
		_tracking=false;
		_left.bot.leaveBattle();
		_right.bot.leaveBattle();
		_state = state;
		_reason = reason;
	}

public:
	OfflineDuel(bool leftLunatic, bool rightLunatic, bool stopOnStall = false)
		: _left(leftLunatic), _right(rightLunatic), _stopOnStall(stopOnStall) {}

	static bool local()
	{
		return SokuLib::sceneId == SokuLib::SCENE_BATTLE &&
			SokuLib::newSceneId == SokuLib::SCENE_BATTLE &&
			SokuLib::mainMode == SokuLib::BATTLE_MODE_VSPLAYER &&
			(SokuLib::subMode == SokuLib::BATTLE_SUBMODE_PLAYING1 ||
			 SokuLib::subMode == SokuLib::BATTLE_SUBMODE_PLAYING2);
	}

	State state() const { return _state; }
	bool done() const { return _state == State::Finished || _state == State::Aborted; }
	const char *reason() const { return _reason; }
	const OfflineProgress &progress() const { return _progress; }
	bool stopOnStall() const { return _stopOnStall; }
	const Stats &stats() const { return _stats; }
	const Side &left() const { return _left; }
	const Side &right() const { return _right; }

	void suspend()
	{
		if (_state != State::Playing) return;
		closeTick();
		_progress.gap();
		_tracking = false;
		_left.bot.suspend();
		_right.bot.suspend();
	}

	// A pause may stop simulation callbacks altogether. Count the first
	// interruption even if both seats already consumed their last tick.
	void interrupt()
	{
		if (done()) return;
		if (_tracking) ++_stats.blocked;
		suspend();
	}

	void exitBattle()
	{
		if (_state == State::Playing) finish(State::Aborted, "left-battle");
	}

	// The caller checks the scene, absence of a lobby, focus and pause menus.
	// Recheck the game mode here as well, including for direct test callers.
	void sample(const SokuLib::BattleManager &battle, unsigned frame, bool eligible, bool focused)
	{
		if (done()) return;
		if (!eligible || !local()) {
			if (_state == State::Playing) finish(State::Aborted, "mode-change");
			return;
		}
		const unsigned phase = static_cast<unsigned char>(battle.matchState);
		const unsigned round = static_cast<unsigned char>(battle.currentRound);
		const auto &a = battle.leftCharacterManager;
		const auto &b = battle.rightCharacterManager;
		if (_state == State::Waiting) {
			if (phase != 2) return;
			_state = State::Playing;
			_reason = "running";
			_stats.stage = SokuLib::gameParams.stageId;
			_stats.seed = SokuLib::gameParams.randomSeed;
			_stats.fighter[0] = a.characterIndex;
			_stats.fighter[1] = b.characterIndex;
			_stats.firstFrame = frame;
			_stats.rounds = 1;
			_round = round;
			if (a.characterIndex >= 20 || b.characterIndex >= 20 || a.score || b.score) {
				finish(State::Aborted, "unsupported-start");
				return;
			}
		}
		if (phase < 32) _stats.states |= 1u << phase;
		const unsigned l = static_cast<unsigned char>(a.score);
		const unsigned r = static_cast<unsigned char>(b.score);
		if (a.characterIndex != _stats.fighter[0] || b.characterIndex != _stats.fighter[1] ||
		    l < _stats.score[0] || r < _stats.score[1] || l > 2 || r > 2 || (l == 2 && r == 2)) {
			finish(State::Aborted, "identity-or-score-reset");
			return;
		}
		if (l != _stats.score[0] || r != _stats.score[1]) _progress.gap();
		_stats.score[0] = l;
		_stats.score[1] = r;
		if (phase >= 5 && phase <= 7 && (l == 2 || r == 2)) {
			// The terminal score can arrive while the result menu owns focus.
			// Neither call can issue an input in these phases.
			_left.bot.sample(battle,frame,true,_left.lunatic,true);
			_right.bot.sample(battle,frame,true,_right.lunatic);
			finish(State::Finished, "terminal-score");
			return;
		}
		if (phase != 2) {
			closeTick();
			_progress.gap();
			_tracking = false;
			_left.bot.sample(battle,frame,true,_left.lunatic,true);
			_right.bot.sample(battle,frame,true,_right.lunatic);
			return;
		}
		if (round != _round) {
			if (round < _round) {
				finish(State::Aborted, "round-reset");
				return;
			}
			suspend();
			++_stats.rounds;
			_round = round;
		}
		if (!focused) {
			++_stats.blocked;
			suspend();
			return;
		}
		if (_tracking && frame == _stats.lastFrame) return;
		if (_tracking && frame != _stats.lastFrame + 1) {
			++_stats.gaps;
			_progress.gap();
		}
		closeTick();
		_tracking = true;
		_stats.lastFrame = frame;
		if (_stats.liveTicks >= 240 && !_stats.paired) {
			finish(State::Aborted, "no-paired-inputs");
			return;
		}
		if (++_stats.liveTicks > 36000) {
			finish(State::Aborted, "live-tick-limit");
			return;
		}
		// This sample describes the effect of the last paired inputs.
		// Like the safety limit, an optional stop never arms a new pair.
		if (_progress.observe(battle,_stats.liveTicks,_stats.rounds) && _stopOnStall) {
			finish(State::Aborted, "repeated-guard-stall");
			return;
		}
		const unsigned oldLeft = _left.bot.report().bound;
		const unsigned oldRight = _right.bot.report().bound;
		// Both plans use the same post-update snapshot. No fighter or native
		// input is modified until that seat's own SetInputs callback.
		_left.bot.sample(battle,frame,true,_left.lunatic,true);
		_right.bot.sample(battle,frame,true,_right.lunatic);
		const bool lBound = _left.bot.report().bound != oldLeft;
		const bool rBound = _right.bot.report().bound != oldRight;
		if (lBound != rBound) {
			finish(State::Aborted, "unpaired-plans");
			return;
		}
		if (!lBound && a.objectBase.hp > 0 && b.objectBase.hp > 0) ++_stats.invalidMaps;
		if (!lBound) _progress.gap();
		_armedTick = lBound;
	}

	bool apply(SokuLib::KeymapManager &map, bool allowed)
	{
		if (_state != State::Playing) return false;
		if (!allowed || !local() || map.pause || map.select || map.readInKeys) {
			interrupt();
			return false;
		}
		if (!_armedTick) return false;
		unsigned side;
		if (_left.bot.apply(map,true)) side = 1;
		else if (_right.bot.apply(map,true)) side = 2;
		else return false;
		const auto &k = map.input;
		if (k.horizontalAxis || k.verticalAxis || k.a || k.b || k.c || k.d || k.changeCard || k.spellcard)
			++(side == 1 ? _left : _right).activeInputs;
		_delivered |= side;
		if (_delivered == 3) {
			++_stats.paired;
			closeTick();
		}
		return true;
	}

	bool deliveryOk() const
	{
		const auto &l = _left.bot.report();
		const auto &r = _right.bot.report();
		return _stats.paired &&
			_left.activeInputs && _right.activeInputs && !_stats.partial && !_stats.blocked &&
			!_stats.invalidMaps && !_stats.gaps && l.applied == _stats.paired && r.applied == _stats.paired &&
			l.bound == l.applied && r.bound == r.applied && !l.replaced && !r.replaced &&
			!l.suspended && !r.suspended;
	}

	bool clean() const { return _state == State::Finished && deliveryOk(); }
};
