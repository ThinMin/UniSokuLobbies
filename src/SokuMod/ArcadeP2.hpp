#pragma once

#include <SokuLib.hpp>
#include <cmath>
#include "ArcadeCombat.hpp"
#include "ArcadeTrace.hpp"

// Single owner on the scene thread. Map addresses are identity tokens only.
// Compute after the battle update. Publish at most one input per fresh tick
// through the game's existing SetInputs callback, after native input handling.
class ArcadeP2 {
public:
	struct Report {
		unsigned samples = 0, playable = 0, bound = 0, applied = 0;
		unsigned replaced = 0, suspended = 0, risingInputs = 0;
		unsigned attackFrames = 0, guardFrames = 0;
		unsigned states = 0;
		unsigned fighter = 255, opponent = 255, p1Loss = 0, p2Loss = 0;
		bool mixedMatchups = false;
		unsigned bestCombo = 0, specials = 0, spells = 0;
		unsigned hurtStarts = 0, afterAttack = 0, afterDash = 0, afterBlock = 0;
	};

private:
	Report _report{};
	ArcadeTrace _trace;

	void resetControls()
	{
		_left = _right = nullptr;
		_keys = _delivered = {};
		_lastFrame = 0;
		_round = _p1HP = _p2HP = _previous = -1;
		_pending = false;
		_combat = {};
	}
	const SokuLib::KeymapManager *_right = nullptr;
	const SokuLib::KeymapManager *_left = nullptr;
	SokuLib::KeyInput _keys{}, _delivered{};
	unsigned _lastFrame = 0;
	int _round = -1;
	bool _pending = false;
	ArcadeCombat _combat{};
	int _p1HP = -1, _p2HP = -1, _previous = -1;

	void observe(const SokuLib::CharacterManager &p1, const SokuLib::CharacterManager &p2)
	{
		const int hp1 = p1.objectBase.hp > 0 ? p1.objectBase.hp : 0;
		const int hp2 = p2.objectBase.hp > 0 ? p2.objectBase.hp : 0;
		if (_p1HP > hp1) _report.p1Loss += static_cast<unsigned>(_p1HP - hp1);
		if (_p2HP > hp2) _report.p2Loss += static_cast<unsigned>(_p2HP - hp2);
		_p1HP = hp1;
		_p2HP = hp2;
		// Totals survive round changes and character reselects until lobby return.
		if (_report.bound > 1 && (_report.opponent != p1.characterIndex || _report.fighter != p2.characterIndex))
			_report.mixedMatchups = true;
		_report.opponent = p1.characterIndex;
		_report.fighter = p2.characterIndex;
		if (p2.combo.nbHits > _report.bestCombo) _report.bestCombo = p2.combo.nbHits;
		const int action = p2.objectBase.action;
		// Count observed entries into hitstun, grouping consecutive hurt
		// animations. Exclude the first sample after a gap or suspension.
		if (_previous >= 0 && action >= 50 && action < 90 && (_previous < 50 || _previous >= 90)) {
			++_report.hurtStarts;
			if (_previous >= 300 && _previous < 690) ++_report.afterAttack;
			if ((_previous >= 200 && _previous <= 204) || _previous == 206 || _previous == 207)
				++_report.afterDash;
			if (_previous >= 150 && _previous <= 166) ++_report.afterBlock;
		}
		if (_previous != action) {
			if (action >= 500 && action < 600) ++_report.specials;
			if (action >= 600 && action < 620) ++_report.spells;
		}
		_previous = action;
	}

public:
	const ArcadeTrace &trace() const { return _trace; }
	void clear()
	{
		resetControls();
		_report = {};
		_trace.clear();
	}

	void leaveBattle()
	{
		_trace.leave();
		suspend();
	}

	void suspend()
	{
		// Keep only diagnostic totals. No held keys, tap queues, or map
		// identities survive a pause, a scene change, or a new round.
		if (_pending) ++_report.suspended;
		_trace.gap("suspend");
		resetControls();
	}

	const Report &report() const { return _report; }

	void sample(const SokuLib::BattleManager &battle, unsigned frame, bool enabled, bool lunatic, bool playLeft = false)
	{
		++_report.samples;
		const auto state = static_cast<unsigned char>(battle.matchState);
		if (state < 32) _report.states |= 1u << state;
		if (enabled && state >= 5 && state <= 7) _trace.terminal(battle, playLeft);
		if (!enabled || state != 2) {
			_trace.gap(enabled ? "phase" : "disabled");
			suspend();
			return;
		}
		++_report.playable;
		// The local cabinet always drives the right seat. The offline runner
		// also calls a second, independent instance from the left seat.
		const auto &p1 = playLeft ? battle.rightCharacterManager : battle.leftCharacterManager;
		const auto &p2 = playLeft ? battle.leftCharacterManager : battle.rightCharacterManager;
		const auto *left = p1.keyManager ? p1.keyManager->keymapManager : nullptr;
		const auto *right = p2.keyManager ? p2.keyManager->keymapManager : nullptr;
		const auto &a = p1.objectBase;
		const auto &b = p2.objectBase;
		if (a.hp <= 0 || b.hp <= 0) {
			if (_right && _round == battle.currentRound) {
				observe(p1, p2);
				if (frame == _lastFrame + 1 && !_pending)
					_trace.observe(battle, _report.samples, playLeft);
			}
			_trace.gap("ko");
			suspend();
			return;
		}
		if (!left || !right || left == right ||
		    left->pause || right->pause || left->select || right->select ||
		    left->readInKeys || right->readInKeys ||
		    !std::isfinite(a.position.x) || !std::isfinite(a.position.y) ||
		    !std::isfinite(b.position.x) || !std::isfinite(b.position.y)) {
			suspend();
			return;
		}
		if (_left != left || _right != right || _round != battle.currentRound || frame < _lastFrame ||
		    (_right && _report.fighter != p2.characterIndex))
			suspend();
		if (_right && frame == _lastFrame) return;
		// A missed poll or discontinuous frame breaks the command sequence.
		if (_pending) {
			_trace.gap("replaced");
			++_report.replaced;
			// A skipped command was never delivered. Use the counters from
			// the last actual P2 poll instead of extending that phantom input.
			_keys = _delivered;
		}
		if (_pending || (_right && frame - _lastFrame > 1))
			_combat.interrupt();
		if (_right && frame - _lastFrame > 1) {
			_trace.gap("missing-tick");
			_previous = -1;
		}
		_left = left;
		_right = right;
		_round = battle.currentRound;
		_lastFrame = frame;
		++_report.bound;
		if (b.action >= 300 && b.action < 700) ++_report.attackFrames;
		if (b.action >= 150 && b.action <= 166) ++_report.guardFrames;
		observe(p1, p2);
		_trace.observe(battle, _report.samples, playLeft);
		_combat.decide(p1, p2, _keys, lunatic);
		_trace.plan(_combat);
		_pending = true;
	}

	bool apply(SokuLib::KeymapManager &map, bool enabled)
	{
		if (!enabled) { suspend(); return false; }
		if (!_pending || (&map != _right && &map != _left)) return false;
		// Native processing may have just detected P1's pause on this poll.
		if (map.readInKeys || map.pause || map.select) { suspend(); return false; }
		if (&map != _right) return false;
		// Only the eight gameplay counters. Preserve native pause, select,
		// bindings and replay/network data. Never write through a cached pointer.
		map.input = _keys;
		_delivered = _keys;
		_trace.delivered(_keys);
		if (_combat.risingButton()) ++_report.risingInputs;
		_pending = false;
		++_report.applied;
		return true;
	}
};
