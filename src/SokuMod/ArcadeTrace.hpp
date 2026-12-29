#pragma once

#include "ArcadeCombat.hpp"

// 3F. Single scene-thread owner. All buffers are bounded and stored in the
// heap-allocated lobby menu. No string building, I/O or engine pointers here.
// A command, a delivered button and an observed animation are separate facts.
class ArcadeTrace {
	using Fighter = SokuLib::CharacterManager;
	using Cue = ArcadeCombat::Cue;
	static constexpr unsigned eventCap = 3072, matchCap = 32, skillCap = 64;
	// Trace-only snapshot. Do not expose deck order to the controller or
	// the export. Ignore unavailable or nonstandard deck sizes.
	struct Deck {
		unsigned short ids[20];
		bool known;
		template<class Cards> void capture(const Cards &cards)
		{
			if (cards.size() != 20) return;
			auto it = cards.begin();
			for (unsigned i = 0; i < 20; ++i, ++it) {
				const auto id = *it;
				unsigned j = i;
				while (j && id < ids[j-1]) {
					ids[j] = ids[j-1];
					--j;
				}
				ids[j] = id;
			}
			known = true;
		}
		template<class Stream> void write(Stream &out) const
		{
			if (!known) { out << "unknown"; return; }
			for (unsigned i = 0; i < 20; ++i)
				out << (i ? "," : "") << ids[i];
		}
	};
	struct Match {
		Deck left, right;
		unsigned id, p1, p2, stage, deck1, deck2, seed, s1, s2, lastRound;
		unsigned sent, anti, started, hurt, openings, damage, wrong, gaps;
		unsigned linksHit, linksGuard, unconfirmed, interrupted;
		unsigned highShots, lowTargets, flatShots, highStarts, flatStarts, dashStarts;
		unsigned visibleSpells, affordableSpells, castButtons, castStarts, juggles;
		unsigned dollReady, dollInputs, dollStarts, jumpInputs, jumpStarts, jumpWindows;
		unsigned squareReady, squareInputs, squareStarts, ricochetReady, ricochetInputs, ricochetStarts;
		unsigned crushes, escapeInputs, escapeStarts;
		unsigned movementInputs, movementStarts, attackHurts, noStarts;
		const char *result;
	};
	struct Skills {
		unsigned match, tick;
		unsigned char slot[32];
	};
	struct Frame {
		unsigned match, tick, round, a, b, af, bf, hp1, hp2, w1, w2;
		int dx, y1, y2;
		bool active, jumpWindow;
		int selected;
		unsigned cost, cards, spirit, previousDir;
		int cancel;
		unsigned short stop1, stop2;
	};
	struct Command {
		unsigned id, tick;
		const char *move, *purpose;
		bool anti;
		int card;
	};
	struct Event {
		Frame f;
		Command cmd;
		const char *kind, *detail;
		unsigned previous, previousFrame, activeSamples, lastActive, loss;
		int priorDx, priorY1, priorY2;
	};
	Match _matches[matchCap];
	Skills _skills[skillCap];
	Event _events[eventCap];
	unsigned _count = 0, _games = 0, _loads = 0, _serial = 0;
	bool _open = false, _valid = false, _queued = false;
	Frame _f{};
	Cue _cue{};
	Command _motion{}, _waiting{}, _action{}, _recent{};
	unsigned _ended = 0, _previousDir = 0, _movementAt = 0;
	bool _movementPending = false;
	const char *_check = nullptr, *_lastCheck = nullptr;
	unsigned _active = 0, _lastActive = 0;
	const char *_response = nullptr, *_lastResponse = nullptr, *_contact = nullptr;

	static bool hurt(unsigned a) { return a >= 50 && a < 90; }
	static bool guard(unsigned a) { return a >= 150 && a <= 166; }
	static bool attack(unsigned a) { return a >= 300 && a < 690; }
	static int coord(float v)
	{
		return v > -100000 && v < 100000 ? static_cast<int>(v) : 0;
	}
	static bool same(const char *a, const char *b)
	{
		if (!a || !b) return a == b;
		while (*a && *a == *b) { ++a; ++b; }
		return *a == *b;
	}
	Match &game() { return _matches[(_games - 1) % matchCap]; }

	void emit(const char *kind, const Command &cmd, const char *detail = "-", unsigned loss = 0,
	          const Frame *before = nullptr)
	{
		const auto &prev = before ? *before : _f;
		_events[_count++ % eventCap] = {_f, cmd, kind, detail, prev.b, prev.bf,
			_active, _lastActive, loss, prev.dx, prev.y1, prev.y2};
	}
	void forget()
	{
		_valid = _queued = false;
		_previousDir = 0;
		_movementPending = false;
		_check = _lastCheck = nullptr;
		_motion = _waiting = _action = _recent = {};
		_cue = {};
		_response = _lastResponse = _contact = nullptr;
		_active = _lastActive = 0;
	}
	void endAction(const char *reason)
	{
		if (_valid && attack(_f.b)) {
			emit("END", _action, _contact ? _contact : reason);
			_recent = _action;
			_ended = _f.tick;
			if (_action.id && !_contact && _active) ++game().unconfirmed;
		}
		_action = {};
		_contact = nullptr;
		_active = _lastActive = 0;
	}

	// A class match within 12 samples is a candidate link only. Keep the
	// native action ID even when no recent command explains it.
	static bool compatible(const char *move, unsigned b)
	{
		unsigned i = 0;
		while (move[i] >= '1' && move[i] <= '9') ++i;
		if (move[i] == 'D' && i == 1)
			return (move[0] == '8' && (b == 208 || b == 211)) ||
			       (move[0] == '9' && (b == 209 || b == 212));
		if (move[i] == 'S') return b >= 600 && b < 690;
		if (i > 1) return b >= 500 && b < 600;
		if (move[i] == 'A') return b >= 300 && b < 400;
		if (move[i] == 'B') return b >= 400 && b < 410;
		if (move[i] == 'C') return b >= 410 && b < 500;
		return false;
	}
	void loadout(const Fighter &p1, const Fighter &p2)
	{
		Skills next{_games, _f.tick, {}};
		const auto *old = _loads ? &_skills[(_loads - 1) % skillCap] : nullptr;
		bool changed = !old || old->match != _games;
		for (unsigned i = 0; i < 32; ++i) {
			const auto &slot = (i < 16 ? p1 : p2).skillMap[i % 16];
			next.slot[i] = slot.notUsed ? 255 : slot.level;
			if (!changed && old->slot[i] != next.slot[i]) changed = true;
		}
		if (changed) _skills[_loads++ % skillCap] = next;
	}

public:
	bool truncated() const { return _count > eventCap || _games > matchCap || _loads > skillCap; }
	void clear()
	{
		forget();
		_count = _games = _loads = _serial = 0;
		_open = false;
	}

	// Called before a discontinuity. Do not infer contact across missing ticks.
	void gap(const char *why)
	{
		if (!_valid) return;
		if (_motion.id) ++game().interrupted;
		if (_queued && _motion.id) emit("NOT_DELIVERED", _motion, why);
		else if (_motion.id) emit("INTERRUPTED", _motion, why);
		if (_waiting.id) emit("UNRESOLVED", _waiting, why);
		endAction("unknown");
		emit("GAP", {}, why);
		++game().gaps;
		forget();
	}
	void leave(const char *why = "scene-exit")
	{
		gap(why);
		_open = false;
	}
	void terminal(const SokuLib::BattleManager &battle, bool playLeft = false)
	{
		// Same end-state convention as CBattleManager_OnProcess, with an
		// extra score check. Never turn a quit or a round KO into a win.
		if (!_open || battle.matchState <= 4 || battle.matchState > 7) return;
		const auto &left = playLeft ? battle.rightCharacterManager : battle.leftCharacterManager;
		const auto &right = playLeft ? battle.leftCharacterManager : battle.rightCharacterManager;
		auto &m = game();
		const unsigned a = left.score, b = right.score;
		if (left.characterIndex != m.p1 || right.characterIndex != m.p2 ||
		    !((a == 2 && b < 2) || (b == 2 && a < 2))) return;
		m.s1 = a;
		m.s2 = b;
		m.result = a == 2 ? "P1" : "P2";
		leave("match-end");
	}

	void observe(const SokuLib::BattleManager &battle, unsigned tick, bool playLeft = false)
	{
		const auto &p1 = playLeft ? battle.rightCharacterManager : battle.leftCharacterManager;
		const auto &p2 = playLeft ? battle.leftCharacterManager : battle.rightCharacterManager;
		const auto &a = p1.objectBase;
		const auto &b = p2.objectBase;
		const unsigned round = static_cast<unsigned char>(battle.currentRound);
		if (_open && (game().p1 != p1.characterIndex || game().p2 != p2.characterIndex ||
		    round < game().lastRound || (p1.score == 0 && p2.score == 0 && (game().s1 || game().s2))))
			leave("restart");
		if (!_open) {
			++_games;
			_open = true;
			auto &m = game();
			m = {};
			m.id = _games;
			m.result = "incomplete";
			m.p1 = p1.characterIndex;
			m.p2 = p2.characterIndex;
			const auto &params = SokuLib::gameParams;
			m.stage = params.stageId;
			const auto &enemy = playLeft ? params.rightPlayerInfo : params.leftPlayerInfo;
			const auto &self = playLeft ? params.leftPlayerInfo : params.rightPlayerInfo;
			m.deck1 = enemy.deck;
			m.deck2 = self.deck;
			m.seed = params.randomSeed;
			m.left.capture(enemy.effectiveDeck);
			m.right.capture(self.effectiveDeck);
		}
		auto &m = game();
		m.lastRound = round;
		if (static_cast<unsigned>(p1.score) <= 2) m.s1 = p1.score;
		if (static_cast<unsigned>(p2.score) <= 2) m.s2 = p2.score;
		const Frame prev = _f;
		unsigned cost = 0;
		const int selected = (m.p2 == 1 || m.p2 == 2) ? ArcadeCombat::selectedCard(p2,cost) : -1;
		if (selected >= 200 && selected < 232) {
			const unsigned flag = 1u << (selected - 200);
			m.visibleSpells |= flag;
			if (cost <= p2.cardCount) m.affordableSpells |= flag;
		}
		if (cost <= p2.cardCount && a.hp > 0 && b.hp > 0) {
			if (selected == 200) ++m.dollReady;
			if (selected == 201) ++m.squareReady;
			if (selected == 208) ++m.ricochetReady;
		}
		const bool jumpWindow = m.p2 == 2 && b.action == 402 && b.frameData &&
			b.frameData->frameFlags.highJumpCancellable && !b.hitstop;
		const Frame now{_games, tick, round, static_cast<unsigned>(a.action), static_cast<unsigned>(b.action),
			a.frameCount, b.frameCount, static_cast<unsigned>(a.hp > 0 ? a.hp : 0),
			static_cast<unsigned>(b.hp > 0 ? b.hp : 0), static_cast<unsigned>(p1.effectiveWeather),
			static_cast<unsigned>(p2.effectiveWeather), coord(a.position.x - b.position.x),
			coord(a.position.y), coord(b.position.y), b.hitBoxCount != 0, jumpWindow, selected, cost, p2.cardCount,
			p2.currentSpirit, _previousDir, b.frameData ? int(b.frameData->frameFlags.cancellable) : -1,
			static_cast<unsigned short>(a.hitstop), static_cast<unsigned short>(b.hitstop)};
		// Marisa's 520 resets at the first active frame, then again
		// during recovery. Preserve the command only within known phases.
		const bool multiPhase = (m.p2 == 2 && (now.b == 304 || now.b == 500 || now.b == 502)) ||
			(m.p2 == 1 && (now.b == 302 || now.b == 520));
		const bool phase = _valid && multiPhase && prev.b == now.b && now.bf < prev.bf && _action.id &&
			!(_waiting.id && tick - _waiting.tick <= 12 && compatible(_waiting.move, now.b));
		const bool change = !_valid || prev.b != now.b || (now.bf < prev.bf && !phase);
		const bool damageStart = _valid && !hurt(prev.b) && hurt(now.b);
		const bool hitStart = _valid && !hurt(prev.a) && hurt(now.a);
		const bool blockStart = _valid && !guard(prev.a) && guard(now.a);
		const unsigned lost = _valid && now.hp2 < prev.hp2 ? prev.hp2 - now.hp2 : 0;
		if (damageStart) {
			// Preserve the outgoing move even when the new animation is hitstun.
			_f = now;
			++m.hurt;
			if (attack(prev.b)) ++m.attackHurts;
			if (_action.id || attack(prev.b))
				emit("HURT", _action, _contact ? _contact : (_active ? "no-contact-seen" : "unknown"), lost, &prev);
			else if (_recent.id && tick - _ended <= 30)
				emit("HURT", _recent, "recent-only", lost, &prev);
			else
				emit("HURT", {}, "unknown", lost, &prev);
			_f = prev;
		}
		if (change) endAction(damageStart ? "interrupted" : (_active ? "no-contact-seen" : "unknown"));
		_f = now;
		if (phase) emit("PHASE", _action);
		if (jumpWindow && (!_valid || !prev.jumpWindow || change)) {
			++m.jumpWindows;
			emit("HJC_OPEN", _action);
		}
		loadout(p1, p2);
		if (!_valid || prev.round != now.round) emit("RESUME", {});
		if (!_valid || now.w1 != prev.w1 || now.w2 != prev.w2) emit("WEATHER", {});
		if (_waiting.id && tick - _waiting.tick > 12) {
			++m.noStarts;
			emit("NO_START", _waiting, "timeout");
			_waiting = {};
		}
		if (change && (attack(now.b) || guard(now.b) || hurt(now.b))) _recent = {};
		// A high jump is a movement action. Never attach its ID to a
		// later attack or flag a matched jump as an attack timeout.
		if (change && _waiting.id && now.b >= 208 && now.b <= 212 &&
		    compatible(_waiting.move, now.b)) {
			++m.started;
			++m.jumpStarts;
			_movementPending = false;
			if (same(_waiting.purpose, "escape")) ++m.escapeStarts;
			emit("JUMP_START", _waiting, "candidate");
			_waiting = {};
		}
		// A movement RESPONSE jump has no command ID. Track its observed
		// start separately from explicit combo and escape 8D/9D buttons.
		if (_movementPending) {
			if (tick - _movementAt > 12 || damageStart || guard(now.b) || attack(now.b))
				_movementPending = false;
			else if (change && (now.b == 209 || now.b == 212)) {
				++m.movementStarts;
				emit("MOVE_JUMP", {}, "candidate");
				_movementPending = false;
			}
		}
		if (change && attack(now.b)) {
			if (_waiting.id && compatible(_waiting.move, now.b) &&
			    (!same(_waiting.purpose, "setup") || int(now.b) == 400 + _waiting.card)) {
				_action = _waiting;
				_waiting = {};
				++m.started;
				if (same(_action.move, "5S")) {
					++m.castStarts;
					if (_action.card == 200 && now.b == 600) ++m.dollStarts;
					if (_action.card == 201 && now.b == 601) ++m.squareStarts;
					if (_action.card == 208 && now.b == 608) ++m.ricochetStarts;
				}
				if ((m.p2 == 1 || m.p2 == 2) && same(_action.purpose, "shot")) {
					if (now.b == 401) ++m.highStarts;
					if (now.b == 411) ++m.flatStarts;
					if (now.b == 408 || now.b == 418) ++m.dashStarts;
				}
			}
			emit("ACTION", _action, _action.id ? "candidate" : "unlinked");
		}
		if (attack(now.b) && now.active) {
			if (!_active) emit("ACTIVE", _action);
			++_active;
			_lastActive = tick;
		}
		if (attack(now.a) && (!_valid || now.a != prev.a || now.af < prev.af))
			emit("P1_ACTION", {});
		if (_valid && now.hp1 < prev.hp1) {
			m.damage += prev.hp1 - now.hp1;
			// A juggle may take HP without a new hitstun transition.
			// This is a timing association only, including lingering shots.
			if ((m.p2 == 1 || m.p2 == 2) && !hitStart && !blockStart)
				emit("P1_DAMAGE", _action, "hp-change", prev.hp1 - now.hp1);
		}
		if (hitStart || blockStart) {
			if (hitStart) ++m.openings;
			// A projectile may have connected independently. Keep ambiguous
			// contacts separate from matching active frames and mutual hitstop.
			const bool linked = !change && attack(now.b) && _active && tick - _lastActive <= 1 &&
				a.hitstop && b.hitstop;
			if (linked) {
				_contact = hitStart ? "hit-evidence" : "block-evidence";
				if (_action.id) {
					if (hitStart) ++m.linksHit;
					else ++m.linksGuard;
				}
			}
			emit(hitStart ? "P1_HURT" : "P1_GUARD", linked ? _action : Command{},
				linked ? _contact : "unknown", prev.hp1 > now.hp1 ? prev.hp1 - now.hp1 : 0);
		}
		if (_valid && (now.b == 143 || now.b == 145) && prev.b != 143 && prev.b != 145) {
			++m.crushes;
			emit("GUARD_CRUSH", {}, "p2", 0, &prev);
		}
		if (change && guard(now.b)) {
			if (now.b >= 159) ++m.wrong;
			emit("P2_GUARD", {}, now.b >= 159 ? "wrong-block" : "guard");
		}
		if (change && now.b >= 200 && now.b <= 207) emit("P2_DASH", {});
		if (lost && !damageStart) emit("P2_DAMAGE", _action, "hp-change", lost);
		_valid = true;
	}

	void plan(const ArcadeCombat &combat)
	{
		_cue = combat.cue();
		_response = combat.response();
		_check = combat.escapeCheck();
		_queued = true;
		if (_motion.id && (!_cue.move || _cue.first)) {
			++game().interrupted;
			emit("INTERRUPTED", _motion, "cancel");
			_motion = {};
		}
		if (_cue.first) {
			_motion = {++_serial, _f.tick, _cue.move, _cue.purpose, same(_cue.purpose, "anti-air"), _f.selected};
			emit("INTENT", _motion);
		}
	}

	void delivered(const SokuLib::KeyInput &keys)
	{
		if (!_queued) return;
		// Store only the bot's last delivered world-space direction.
		const int x = (keys.horizontalAxis > 0) - (keys.horizontalAxis < 0);
		const int y = (keys.verticalAxis > 0) - (keys.verticalAxis < 0);
		_previousDir = 5 + x - 3 * y;
		_queued = false;
		if (_check && !same(_lastCheck, _check)) emit("ESCAPE_CHECK", {}, _check);
		_lastCheck = _check;
		if (same(_response, "jump") && keys.d && keys.verticalAxis < 0) {
			++game().movementInputs;
			_movementPending = true;
			_movementAt = _f.tick;
		}
		if (_response && !same(_lastResponse, _response)) emit("RESPONSE", {}, _response);
		_lastResponse = _response;
		if (!_cue.last || !_motion.id) return;
		_movementPending = false;
		if (_waiting.id) emit("UNRESOLVED", _waiting, "superseded");
		_motion.tick = _f.tick;
		emit("INPUT", _motion);
		++game().sent;
		if (_motion.anti) ++game().anti;
		if (same(_motion.move, "5S")) {
			++game().castButtons;
			if (_motion.card == 200) ++game().dollInputs;
			if (_motion.card == 201) ++game().squareInputs;
			if (_motion.card == 208) ++game().ricochetInputs;
		}
		if (same(_motion.purpose, "escape")) ++game().escapeInputs;
		if (same(_motion.move, "8D") || same(_motion.move, "9D")) ++game().jumpInputs;
		if (same(_motion.move, "623B") && same(_motion.purpose, "combo")) ++game().juggles;
		if ((game().p2 == 1 || game().p2 == 2) && same(_motion.purpose, "shot")) {
			if (same(_motion.move, "6B")) {
				++game().highShots;
				if (_f.y1 <= 1) ++game().lowTargets;
			}
			if (same(_motion.move, "6C")) ++game().flatShots;
		}
		_waiting = _motion;
		_motion = {};
	}

	template<class Stream>
	void write(Stream &out) const
	{
		out << "Trace 3F | matches " << _games << " | events " << _count
		    << " | omitted matches " << (_games > matchCap ? _games - matchCap : 0)
		    << " | omitted events " << (_count > eventCap ? _count - eventCap : 0)
		    << " | omitted loadouts " << (_loads > skillCap ? _loads - skillCap : 0) << " | build 3G.3\n";
		for (unsigned i = _games > matchCap ? _games - matchCap : 0; i < _games; ++i) {
			const auto &m = _matches[i % matchCap];
			out << "Match " << m.id << " | P1 " << ArcadeCombat::name(m.p1) << " (" << m.p1
			    << ") | P2 " << ArcadeCombat::name(m.p2) << " (" << m.p2 << ") | result " << m.result
			    << " | score " << m.s1 << '-' << m.s2 << " | stage " << m.stage
			    << " | decks " << m.deck1 << '/' << m.deck2 << " | seed " << m.seed << '\n';
			out << "Decks " << m.id << " | P1 ";
			m.left.write(out);
			out << " | P2 ";
			m.right.write(out);
			out << '\n';
			out << "Counts " << m.id << " | move buttons " << m.sent << " | anti-air buttons " << m.anti
			    << " | candidate starts " << m.started << " | interrupted " << m.interrupted
			    << " | hit evidence " << m.linksHit << " | block evidence " << m.linksGuard
			    << " | active without evidence " << m.unconfirmed << " | P2 hurt " << m.hurt << " | wrong blocks " << m.wrong
			    << " | P1 hurt " << m.openings << " | P1 HP drops " << m.damage << " | gaps " << m.gaps;
			if (m.p2 == 1 || m.p2 == 2) {
				out << " | 6B requests " << m.highShots << " | vs ground " << m.lowTargets
				    << " | 6C requests " << m.flatShots << " | 6B starts " << m.highStarts
				    << " | 6C starts " << m.flatStarts << " | dash shots " << m.dashStarts
				    << " | combo 623B " << m.juggles << " | spell buttons " << m.castButtons
				    << " | spell candidates " << m.castStarts << " | selected spells";
				if (!m.visibleSpells) out << " none";
				for (unsigned j = 0; j < 32; ++j)
					if (m.visibleSpells & (1u << j)) out << ' ' << (200 + j);
				out << " | affordable spells";
				if (!m.affordableSpells) out << " none";
				for (unsigned j = 0; j < 32; ++j)
					if (m.affordableSpells & (1u << j)) out << ' ' << (200 + j);
			}
			if (m.p2 == 2) {
				out << " | 200 ready samples " << m.dollReady << " | 200 inputs " << m.dollInputs
				    << " | 200 starts " << m.dollStarts << " | 2B jump windows " << m.jumpWindows
				    << " | 201 ready samples " << m.squareReady << " | 201 inputs " << m.squareInputs
				    << " | 201 starts " << m.squareStarts << " | 208 ready samples " << m.ricochetReady
				    << " | 208 inputs " << m.ricochetInputs << " | 208 starts " << m.ricochetStarts
				    << " | escape inputs " << m.escapeInputs << " | escape starts " << m.escapeStarts;
			}
			out << " | jump inputs " << m.jumpInputs << " | jump starts " << m.jumpStarts << " | guard crushes " << m.crushes
			    << " | movement jumps " << m.movementInputs << " | movement starts " << m.movementStarts
			    << " | hurt during attack " << m.attackHurts << " | timeouts " << m.noStarts;
			out << '\n';
		}
		for (unsigned i = _loads > skillCap ? _loads - skillCap : 0; i < _loads; ++i) {
			const auto &l = _skills[i % skillCap];
			out << "Skills " << l.match << " t=" << l.tick;
			for (unsigned j = 0; j < 32; ++j) {
				if (j % 16 == 0) out << (j ? " P2" : " P1");
				if (l.slot[j] != 255) out << ' ' << j % 16 << '=' << unsigned(l.slot[j]);
			}
			out << '\n';
		}
		out << "Tick = visit sample. Actions are native IDs. dx = P1.x - P2.x. Heights, weather and HP are P1/P2.\n"
		       "decks = selected slots. spirit = P2 raw units. prevDir = prior delivered P2 direction (world numpad, 0 unknown).\n"
		       "Decks = sorted starting card IDs when available. hs = hitstop P1/P2.\n"
		       "Interrupted = motion stopped before final input. Jump inputs = combo or escape. Movement jumps = separate RESPONSE jump.\n"
		       "An INPUT is the final button. ACTION links are candidates. END without contact does not establish a whiff.\n"
		       "Recent-only = last candidate ended up to 30 samples ago. prev = previous P2 action@frame.\n";
		for (unsigned i = _count > eventCap ? _count - eventCap : 0; i < _count; ++i) {
			const auto &e = _events[i % eventCap];
			const auto &f = e.f;
			out << e.kind << " m=" << f.match << " r=" << f.round << " t=" << f.tick;
			if (e.cmd.id) out << " #" << e.cmd.id << ' ' << e.cmd.purpose << '/' << e.cmd.move
			                 << " age=" << f.tick - e.cmd.tick;
			if (e.detail[0] != '-') out << ' ' << e.detail;
			out << " p1=" << f.a << '@' << f.af << " p2=" << f.b << '@' << f.bf;
			if (e.previous != f.b)
				out << " prev=" << e.previous << '@' << e.previousFrame << " priorDx=" << e.priorDx
				    << " priorY=" << e.priorY1 << '/' << e.priorY2;
			out << " dx=" << f.dx << " y=" << f.y1 << '/' << f.y2
			    << " hp=" << f.hp1 << '/' << f.hp2 << " w=" << f.w1 << '/' << f.w2;
			out << " spirit=" << f.spirit << " prevDir=" << f.previousDir;
			if (f.stop1 || f.stop2 || e.cmd.id) out << " hs=" << f.stop1 << '/' << f.stop2;
			if (f.b >= 300 && f.b < 600 && f.cancel >= 0) out << " cancel=" << f.cancel;
			if (f.selected >= 0) out << " card=" << f.selected << " cost=" << f.cost << " hand=" << f.cards;
			if (e.activeSamples) out << " active=" << e.activeSamples << " sinceActive=" << f.tick - e.lastActive;
			if (e.loss) out << " loss=" << e.loss;
			out << '\n';
		}
	}
};
