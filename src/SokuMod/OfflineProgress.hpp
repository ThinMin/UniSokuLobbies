#pragma once
#include <SokuLib.hpp>
#include <cmath>

// Diagnostic observer for the two physical seats. The controllers never read
// this state. All tick numbers are one-based live sample numbers, not frames.
class OfflineProgress {
public:
	static constexpr unsigned warnAfter = 1800, stopAfter = 5400;
	struct Pattern {
		unsigned attacker = 0, move = 0, block = 0, distance = 0;
		unsigned first = 0, last = 0, count = 0, period = 0;
	};
	struct Round {
		unsigned samples = 0, longest = 0, firstWarning = 0, lastDamage = 0;
		unsigned attacks[2]{}, guards[2]{}, minDx = 0, maxDx = 0;
		Pattern best{};
	};
private:
	Round _rounds[3]{};
	// Remember separate interactions so interleaved attacks do not erase
	// a repeating pattern. A guard seen during hitstop counts only once.
	Pattern _patterns[16]{};
	Pattern _trigger{};
	unsigned _quiet = 0, _longestScore = 0, _scoreTicks = 0;
	unsigned _round = 0, _action[2]{}, _warning = 0;
	int _hp[2]{};
	bool _valid = false;

	static bool guard(unsigned a) { return a >= 150 && a <= 166; }
	static bool attack(unsigned a) { return a >= 300 && a < 690; }
	static unsigned diff(unsigned x, unsigned y) { return x < y ? y-x : x-y; }

	void contact(Round &r, unsigned t, unsigned attacker, unsigned move, unsigned block, unsigned dx)
	{
		auto *slot = &_patterns[0];
		for (auto &p : _patterns) {
			if (p.attacker == attacker && p.move == move && p.block == block && diff(p.distance,dx) <= 32) {
				slot = &p;
				break;
			}
			if (p.last < slot->last) slot = &p;
		}
		auto &p = *slot;
		const unsigned delta = t - p.last;
		if (p.attacker != attacker || p.move != move || p.block != block || diff(p.distance,dx) > 32 ||
		    delta > 900 || delta < 12) {
			p = {attacker,move,block,dx,t,t,1,0};
		} else {
			// Allow modest timing jitter. Restart a cadence with the most
			// recent pair if the old mean no longer describes the interval.
			if (p.period && diff(p.period,delta) > 3 + p.period/10) {
				p.first = p.last;
				p.count = 1;
			}
			p.last = t;
			p.period = (t - p.first) / p.count;
			++p.count;
		}
		if (p.count > r.best.count) r.best = p;
		// Require a fresh contact, never a burst followed by idle time.
		if (_quiet >= stopAfter && p.count >= 6 && !_trigger.count) _trigger = p;
	}
public:
	void gap()
	{
		_valid = false;
		_quiet = _scoreTicks = 0;
		for (auto &p : _patterns) p = {};
	}
	unsigned warning() const { return _warning; }
	unsigned quiet() const { return _quiet; }
	const Pattern &trigger() const { return _trigger; }
	const Round &round(unsigned i) const { return _rounds[i]; }

	// Called once per eligible sample, after the previous pair has had
	// its chance to poll. One uninterrupted interval needs two samples.
	bool observe(const SokuLib::BattleManager &battle, unsigned t, unsigned roundNumber)
	{
		const auto &a = battle.leftCharacterManager;
		const auto &b = battle.rightCharacterManager;
		const auto &x = a.objectBase;
		const auto &y = b.objectBase;
		// Do not end a test on a sample where a pause or a lost binding
		// should instead be handled by the existing input checks.
		const auto *left = a.keyManager ? a.keyManager->keymapManager : nullptr;
		const auto *right = b.keyManager ? b.keyManager->keymapManager : nullptr;
		const float dist = std::fabs(x.position.x-y.position.x);
		if (!roundNumber || roundNumber > 3 || x.hp <= 0 || y.hp <= 0 || !(dist < 100000) ||
		    !std::isfinite(x.position.y) || !std::isfinite(y.position.y) ||
		    !left || !right || left == right || left->pause || right->pause ||
		    left->select || right->select || left->readInKeys || right->readInKeys) {
			gap();
			return false;
		}
		if (_round != roundNumber) { gap(); _round = roundNumber; }
		auto &r = _rounds[_round-1];
		const unsigned dx = static_cast<unsigned>(dist);
		if (!r.samples || dx < r.minDx) r.minDx = dx;
		if (dx > r.maxDx) r.maxDx = dx;
		++r.samples;
		const bool damage = _valid && (x.hp < _hp[0] || y.hp < _hp[1]);
		if (damage) {
			r.lastDamage = t;
			_quiet = 0;
			for (auto &p : _patterns) p = {};
		} else if (_valid) ++_quiet;
		if (_valid && ++_scoreTicks > _longestScore) _longestScore = _scoreTicks;
		if (_quiet > r.longest) r.longest = _quiet;
		if (_quiet >= warnAfter && !r.firstWarning) {
			r.firstWarning = t;
			if (!_warning) _warning = t;
		}
		const unsigned now[2] = {static_cast<unsigned>(x.action), static_cast<unsigned>(y.action)};
		for (unsigned i=0; i<2; ++i) {
			if (attack(now[i]) && (!_valid || now[i] != _action[i])) ++r.attacks[i];
			if (_valid && guard(now[i]) && !guard(_action[i])) {
				++r.guards[i];
				if (!damage && attack(now[1-i])) contact(r,t,2-i,now[1-i],now[i],dx);
			}
			_action[i] = now[i];
		}
		_hp[0] = x.hp;
		_hp[1] = y.hp;
		_valid = true;
		return _trigger.count && _trigger.last == t;
	}

	template<class Stream>
	static void pattern(Stream &o, const Pattern &p)
	{
		if (!p.count) { o << "null"; return; }
		o << "{\"attacker\":" << p.attacker << ",\"action\":" << p.move << ",\"guard\":" << p.block
		  << ",\"anchor_dx\":" << p.distance << ",\"first\":" << p.first << ",\"last\":" << p.last
		  << ",\"contacts\":" << p.count << ",\"mean_period\":" << p.period << "}";
	}
	template<class Stream>
	void write(Stream &o, bool early) const
	{
		o << "{\"early_stop\":" << (early ? "true" : "false") << ",\"warning_tick\":" << _warning
		  << ",\"longest_unchanged_score\":" << _longestScore << ",\"stall_evidence\":";
		pattern(o,_trigger);
		o << ",\"rounds\":[";
		for (unsigned i=0; i<_round; ++i) {
			const auto &r = _rounds[i];
			o << (i ? "," : "") << "{\"samples\":" << r.samples << ",\"max_quiet\":" << r.longest
			  << ",\"warning_tick\":" << r.firstWarning << ",\"last_damage_tick\":" << r.lastDamage
			  << ",\"distance_bounds\":[" << r.minDx << ',' << r.maxDx << "],\"attack_entries\":["
			  << r.attacks[0] << ',' << r.attacks[1] << "],\"guard_entries\":[" << r.guards[0] << ',' << r.guards[1]
			  << "],\"most_repeated\":";
			pattern(o,r.best);
			o << "}";
		}
		o << "]}";
	}
};
