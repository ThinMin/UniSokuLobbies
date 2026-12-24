#pragma once

#include <SokuLib.hpp>
#include <cmath>

// Stage 3G.3. This pass changes only Lunatic Marisa and Sakuya.
// No file loads, allocations, keyboard polling, scripting engine or worker thread.
// Routes were selected from the supplied Shinaus character scripts and shortened
// for this controller. Distances, resource thresholds and timing are tunable.
class ArcadeCombat {
public:
	// These strings are static command literals. The recorder never supplies inputs.
	struct Cue {
		const char *move = nullptr, *purpose = nullptr;
		bool first = false, last = false;
	};
	const Cue &cue() const { return _cue; }
	const char *response() const { return _response; }
	const char *escapeCheck() const { return _escapeCheck; }

private:
	Cue _cue{}, _route{};
	const char *_response = nullptr, *_escapeCheck = nullptr;

	using Fighter = SokuLib::CharacterManager;
	struct Style {
		const char *name;
		int reach, shootFrom, reload;
		const char *shot, *afterAA, *afterAAA, *afterLow, *afterFar, *air, *end, *anti;
	};
	// Numpad notation relative to P2. Each digit is one tick. The button
	// accompanies the final digit. 252 is down, neutral, down.
	inline static constexpr Style styles[] = {
		// fighter       poke shot gap   shot    AA     AAA    low    far    jA    special  anti-air
		{"Reimu",        128, 315, 38,  "6B", "5A", "5C", "3A", "5B", "8A", "236B", "2B"},
		{"Marisa",       125, 345, 42,  "6C", "5A", "5A", "6A", "6A", "6A", "236C", "623B"},
		{"Sakuya",       132, 295, 34,  "6B", "5A", "6C", "3A", "6A", "6A", "236B", "623B"},
		{"Alice",        178, 325, 41,  "6B", "5A", "5A", "3A", "6A", "6A", "236B", "2B"},
		{"Patchouli",    121, 236, 28,  "6C", "4B", "5C", "2B", "6C", "8A", "236C", "623B"},
		{"Youmu",        119, 440, 61,  "6B", "5A", "6A", "3A", "6A", "6A", "214C", "623B"},
		{"Remilia",      123, 355, 52,  "5C", "5A", "5A", "5A", "6A", "5A", "236B", "623B"},
		{"Yuyuko",       147, 274, 33,  "5C", "5A", "2A", "3A", "6C", "8A", "236B", "2C"},
		{"Yukari",       142, 288, 39,  "6C", "5A", "5A", "5B", "5C", "8A", "236B", "2C"},
		{"Suika",        139, 350, 46,  "5B", "5B", "5A", "3A", "6A", "6A", "236B", "2B"},
		{"Reisen",       128, 295, 36,  "6B", "5A", "6B", "2B", "6B", "5C", "236B", "2B"},
		{"Aya",          126, 378, 48,  "6B", "5A", "2B", "5A", "6A", "6A", "236B", "2B"},
		{"Komachi",      185, 338, 40,  "5B", "2B", "6A", "6A", "6A", "6A", "236B", "2C"},
		{"Iku",          184, 349, 42,  "6C", "6C", "5A", "3A", "6A", "2A", "236B", "2B"},
		{"Tenshi",       152, 321, 38,  "6B", "2B", "5A", "3A", "6B", "6A", "623B", "3A"},
		{"Sanae",        127, 280, 35,  "5C", "5A", "5A", "5A", "6A", "6A", "236B", "2B"},
		{"Cirno",        115, 320, 41,  "5C", "5A", "5C", "5A", "5C", "8A", "236B", "2C"},
		{"Meiling",      132, 455, 57,  "6C", "5A", "2B", "5A", "6C", "8A", "252B", "623B"},
		{"Utsuho",       151, 308, 39,  "6C", "5A", "5A", "5A", "6A", "6A", "236C", "2C"},
		{"Suwako",       126, 310, 45,  "5B", "5A", "5B", "5A", "6C", "6A", "236C", "2B"}
	};
	inline static constexpr Style generic =
		{"Other", 128, 340, 43, "5B", "5A", "5A", "3A", "6A", "6A", "6C", "2B"};
	static constexpr int marisa = 1, sakuya = 2, meiling = 17, tenshi = 14;
	static const Style &style(unsigned id) { return id < sizeof(styles)/sizeof(*styles) ? styles[id] : generic; }

	int _face = -1, _lastAction = -1, _previousAction = -1, _lastEnemy = -1;
	unsigned _lastEnemyFrame = 0, _warmup = 0, _shot = 0, _tap = 0, _skill = 0, _card = 0;
	unsigned _guard = 0, _graze = 0, _jump = 0, _dash = 0, _mix = 0;
	unsigned _cover = 0, _approachGap = 0;
	static constexpr unsigned hardReactionTicks = 8;
	unsigned _recognition = 0;
	float _lastRange = -1, _lastHeight = 0, _lastTargetX = 0;
	bool _landed = false;
	// Local Lunatic Sakuya. Counters advance on fresh simulation samples only.
	unsigned _knifeLock = 0, _shotCover = 0, _recentShotBlock = 0;
	float _launchRange = 0;
	bool _launchConfirmed = false, _juggle = false, _engaged = false;
	// Rising intercepts share the closing-sample and one-per-flight checks.
	unsigned _antiDelay = 0, _approachTicks = 0, _groundTicks = 0;
	bool _usedThisJump = false, _rising = false, _risingButton = false;
	bool _seenActive = false, _low = false, _followed = false, _grazed = false, _punish = false;
	const char *_motion = nullptr;

	static void tick(unsigned &n) { if (n) --n; }
	static bool hurt(int action) { return action >= 50 && action < 90; }
	static bool blocking(int action) { return action >= 150 && action <= 166; }

	static int count(int last, int sign)
	{
		if (!sign) return 0;
		if ((last > 0 && sign > 0) || (last < 0 && sign < 0))
			return last > -32000 && last < 32000 ? last + sign : last;
		return sign;
	}

	void press(SokuLib::KeyInput &keys, int digit = 5, char button = 0) const
	{
		const int x = ((digit - 1) % 3 - 1) * _face;
		const int y = 1 - (digit - 1) / 3;
		keys.horizontalAxis = count(keys.horizontalAxis, x);
		keys.verticalAxis = count(keys.verticalAxis, y);
		keys.a = count(keys.a, button == 'A');
		keys.b = count(keys.b, button == 'B');
		keys.c = count(keys.c, button == 'C');
		keys.d = count(keys.d, button == 'D');
		keys.changeCard = count(keys.changeCard, button == 'R');
		keys.spellcard = count(keys.spellcard, button == 'S');
	}

	void respond(SokuLib::KeyInput &keys, int digit, char button, const char *reason)
	{
		_response = reason;
		press(keys, digit, button);
	}

	void cancelMotion()
	{
		_motion = nullptr;
		_rising = _juggle = false;
	}

	void advance(SokuLib::KeyInput &keys)
	{
		_cue = _route;
		_route.first = false;
		const int digit = *_motion++ - '0';
		if (*_motion >= '1' && *_motion <= '9') {
			press(keys, digit);
			return;
		}
		const char button = *_motion;
		_cue.last = true;
		_risingButton = _rising;
		cancelMotion();
		press(keys, digit, button);
	}

	void play(SokuLib::KeyInput &keys, const char *move, const char *purpose = "poke", bool rising = false)
	{
		_route = {move, purpose, true, false};
		_motion = move;
		_rising = rising;
		if (move[1] >= '1' && move[1] <= '9') _skill = 35;
		_tap = 7;
		advance(keys);
	}

	// Scene thread only. Use active enemy objects, including lingering shots
	// after P1 returns to idle. This proximity test deliberately overestimates
	// travel in both directions. No allocation, retained pointers or vector().
	static bool projectileNear(const Fighter &p1, const Fighter &p2)
	{
		const auto &list = p1.objects.list;
		if (!list.size) return false;
		if (!list.head || list.size > 96) return true;
		const auto *node = list.head->next;
		const auto &target = p2.objectBase.position;
		for (unsigned i = 0; i < list.size; ++i, node = node->next) {
			if (!node || node == list.head) return true;
			const auto *o = node->val;
			if (!o || !o->hitBoxCount) continue;
			const float dx = std::fabs(o->position.x - target.x);
			const float dy = std::fabs(o->position.y - target.y - 60.f);
			// Use extents, never assume the boxes share the position origin.
			if (o->hitBoxCount > 5) return true;
			const float xPad = 155.f + 10.f * std::fabs(o->speed.x);
			const float yPad = 135.f + 10.f * std::fabs(o->speed.y);
			for (unsigned j = 0; j < o->hitBoxCount; ++j) {
				const auto &box = o->hitBoxes[j];
				const float width = std::fabs(float(box.left) - float(box.right));
				const float depth = std::fabs(float(box.top) - float(box.bottom));
				if (dx <= xPad + width && dy <= yPad + depth) return true;
			}
		}
		return false;
	}

public:
	// The native hand stores the selected card at the head of a ring.
	// Only inspect a nonempty, bounded hand, in a live battle.
	static int selectedCard(const Fighter &p, unsigned &cost)
	{
		cost = 0;
		const auto &hand = p.hand;
		if (!p.cardCount || p.cardCount > 5 || !hand.size || hand.size > 5 ||
		    !hand.handCardBase || hand.handCardMax <= 0 || hand.handCardMax > 256 ||
		    hand.selectedCard < 0 || p.effectiveWeather == SokuLib::WEATHER_MOUNTAIN_VAPOR)
			return -1;
		const auto *card = hand.handCardBase[hand.selectedCard % hand.handCardMax];
		if (!card || card->cost > 5) return -1;
		cost = card->cost > 1 && p.effectiveWeather == SokuLib::WEATHER_CLOUDY
			? card->cost - 1u : card->cost;
		return card->id;
	}

private:
	static int readyCard(const Fighter &p)
	{
		unsigned cost;
		const int id = selectedCard(p, cost);
		return cost <= p.cardCount ? id : -1;
	}

	static bool keepSpell(int id)
	{
		return id == 200 || id == 201 || id == 202 || id == 205 || id == 207 || id == 208;
	}

	const char *follow(const Fighter &human, const Fighter &bot, const Style &s, float range, bool pilot, bool isMarisa)
	{
		const auto &a = human.objectBase;
		const auto &b = bot.objectBase;
		const bool hit = hurt(a.action);
		const bool confirmed = hit || blocking(a.action) || (a.hitstop && a.hitstop == b.hitstop);
		const bool spirit = bot.currentSpirit >= 200;
		if (_followed || !confirmed || bot.combo.limit >= 100) return nullptr;
		const bool melee = b.action >= 300 && b.action < 400;
		if (melee && (!b.hitstop || b.hitstop > 3)) return nullptr;
		// On block, keep the short AA string. Never spend a blind special,
		// finish a long string, or chase a projectile against guard.
		if (blocking(a.action)) return b.action == 300 ? "5A" : nullptr;

		// A high far-A contact launched over the grounded 6A in the pilot.
		if (pilot && (b.action == 300 || b.action == 301) && a.position.y > 35)
			return hit && a.hitstop && bot.currentSpirit >= 400 && range <= 155 &&
				a.position.y <= 115 ? "2B" : nullptr;

		// Spend a ready spell only on an actual hit after a starter.
		if (pilot && melee && hit && !_card && b.position.y <= 1 && a.position.y <= 65 &&
		    a.hitstop == b.hitstop && range <= 165 && bot.effectiveWeather != SokuLib::WEATHER_TYPHOON &&
		    (b.action == 302 || b.action == 305 || b.action == 321 || b.action == 322)) {
			const int id = readyCard(bot);
			if ((id == 202 && range <= 95) || id == 205 || id == 207 || (id == 208 && b.action == 305)) {
				_card = 40;
				return "5S";
			}
		}
		if (!pilot && melee && hit && !_card && range < 185 && b.position.y <= 1 &&
		    (b.action == 321 || b.action == 322 || b.action == 304 || b.action == 302)) {
			const int id = readyCard(bot);
			if (id >= 200 && id < 300) { _card = 40; return "5S"; }
		}
		switch (static_cast<int>(b.action)) {
		case 300: return bot.characterIndex == tenshi && range > 104 ? "3A" : "5A";
		case 301: return spirit ? s.afterFar : "6A";
		case 303: return spirit ? s.afterLow : "3A";
		case 305: return spirit && !_skill ? s.end : "5A";
		case 306: return spirit ? s.air : "6A";
		case 307: case 308: case 309: return spirit ? "5C" : nullptr;
		case 320:
			if (bot.characterIndex == tenshi && range >= 120 && spirit) return "6B";
			return spirit ? s.afterAA : "5A";
		case 321:
			// Use the fourth A on grounded contact. The midscreen 6C left a gap.
			if (pilot) return hit && a.hitstop && a.position.y <= 35 ? "5A" : nullptr;
			if (bot.characterIndex == meiling) {
				// Use the launcher on hit at midscreen. Keep the fourth A
				// near a wall to set up the ground finisher.
				const bool wall = _face > 0 ? b.position.x >= 1040 : b.position.x <= 240;
				return hit && !wall && spirit ? "2B" : "5A";
			}
			return spirit ? s.afterAAA : "5A";
		case 322: case 323:
			// The fourth A already launches. Both 236B buttons during
			// 322 hitstop timed out. Reassess after returning to neutral.
			// Marisa's fourth A already smashes. Keep the spell check above
			// and let this finish instead of buffering 236C during hitstop.
			if (pilot || isMarisa) return nullptr;
			return spirit && !_skill && hit ? s.end : nullptr;
		case 302: case 304:
			// 302 resets its frame counter in mid-move. Even the two 302@0
			// contacts with y=0 and cancel=1 failed to start 6C. Only the
			// grounded 304 route produced a 6C start in these Marisa traces.
			if (isMarisa) return b.action == 304 && hit && a.hitstop && spirit &&
				b.position.y <= 1 && range <= 170 ? "6C" : nullptr;
			// Sakuya leaves the ground during 3A. Check the landing separately.
			if (pilot) {
				if (b.action == 304 || !hit || !a.hitstop || bot.currentSpirit < 400) return nullptr;
				return range <= 175 ? "2B" : "6C";
			}
			if (bot.characterIndex == tenshi) return spirit ? "6B" : nullptr;
			return spirit ? "6C" : nullptr;
		case 400: case 401: case 402: case 407:
			if (pilot && b.action == 402) {
				// Let the knife volley finish. The engine's movement-cancel
				// flag is distinct from its attack-cancel flag.
				if (hit && !_jump && !b.hitstop && b.frameData && b.frameData->frameFlags.highJumpCancellable &&
				    b.frameCount >= 23 && b.frameCount < 36 && range <= 180 &&
				    a.position.y >= 45 && a.position.y <= 205 && b.position.y <= 1) {
					_jump = 46;
					return range < 90 ? "8D" : "9D";
				}
				return nullptr;
			}
			if (!spirit || b.frameCount < 5 || b.frameCount > 17) return nullptr;
			if (bot.characterIndex == tenshi && !_skill && (b.action == 402 || b.action == 401))
				return "623B";
			if (bot.characterIndex == meiling && (_previousAction != 321 || !hit)) return nullptr;
			return "6C";
		case 410: case 411:
			if (pilot && (b.hitstop || !b.frameData || !b.frameData->frameFlags.highJumpCancellable))
				return nullptr;
			if (bot.characterIndex == meiling && b.action == 411 && b.frameCount < 25) return nullptr;
			if (hit && b.frameCount >= 18 && b.frameCount < 32 && range < 390 && !_jump) {
				_jump = 46;
				return "9D";
			}
			return nullptr;
		default: return nullptr;
		}
	}

public:
	static const char *name(unsigned id) { return style(id).name; }
	bool risingButton() const { return _risingButton; }
	void interrupt() {
		cancelMotion();
		_approachTicks = 0;
		_graze = _dash = 0;
		_lastRange = -1;
		_recentShotBlock = 0;
		_launchConfirmed = false;
	}
	void decide(const Fighter &p1, const Fighter &p2, SokuLib::KeyInput &keys, bool lunatic)
	{
		_cue = {};
		_response = _escapeCheck = nullptr;
		_risingButton = false;
		const auto &a = p1.objectBase;
		const auto &b = p2.objectBase;
		const Style &s = style(p2.characterIndex);
		const bool pilot = lunatic && p2.characterIndex == sakuya;
		const bool isMarisa = lunatic && p2.characterIndex == marisa;
		const bool tuned = pilot || isMarisa;
		const float dx = a.position.x - b.position.x;
		const float range = std::fabs(dx);
		const float height = a.position.y - b.position.y;
		const int side = dx > 0 ? 1 : (dx < 0 ? -1 : _face);
		if (side != _face) interrupt();
		_face = side;
		// Estimate approach from successive samples. Do not project a side
		// switch, a missed poll, or a sudden position correction.
		const float closing = _lastRange - range;
		const float lead = closing > 0 && closing <= 25 ? closing * 4 : 0;
		const bool descending = _lastRange >= 0 && height < _lastHeight - 1;
		// Sample movement before deciding. Cross-ups and missed samples
		// invalidate the estimate. A grounded P2 is needed for this route.
		const float deltaY = height - _lastHeight;
		const bool airMove = a.action < 50 || (a.action >= 200 && a.action <= 214);
		// The Marisa trace first shows 520 active 13 samples after B.
		// Require actual P1 travel, so walking toward a hover cannot arm
		// the motion. Reject a likely early crossover, not a late pass
		// through her vertical hitbox. These are estimates, not frame data.
		const float toward = (_lastTargetX - a.position.x) * side;
		const bool sweepLine = isMarisa && _lastRange >= 0 && airMove &&
			a.position.y > 1 && b.position.y <= 1 && (b.action < 6 || b.action == 204) &&
			height >= 64 && height <= 205 && deltaY >= -12 && deltaY <= 2 &&
			toward >= 1 && toward <= 22 && closing >= 1 && closing <= 24 &&
			range >= 65 && range <= 265 && range - toward * 8 >= -12 &&
			range - toward * 12 <= 163 && !p2.skillMap[1].notUsed;
		const bool intercept = b.position.y <= 1 && a.position.y > 1 && airMove &&
			range >= 42 && range <= 194 && height >= 80 && height <= 205 &&
			closing >= 1 && closing <= 18 && range - lead >= 35 &&
			deltaY >= -8 && deltaY <= 4;
		if (isMarisa ? sweepLine : intercept) {
			if (_approachTicks < 3) ++_approachTicks;
		} else _approachTicks = 0;
		if (a.position.y <= 1) {
			if (_groundTicks < 3) ++_groundTicks;
			if (_groundTicks == 3) _usedThisJump = false;
		} else _groundTicks = 0;
		tick(_antiDelay);
		// The direction sequence can outlive its target. Recheck at each digit.
		if (pilot && _juggle && (!hurt(a.action) || p2.combo.limit >= 100 ||
		    p2.skillMap[0].notUsed || p2.currentSpirit < 400 || b.action >= 6 || b.position.y > 1 ||
		    range > 205 || height < 42 || height > 235 || closing < -12 ||
		    (range > 165 && (closing < 0 || (_motion[1] == 'B' && _launchRange - range < 5)))))
			cancelMotion();
		if (isMarisa && _rising && !sweepLine) cancelMotion();
		if (pilot && _rising && (closing < 0 || height > 205 || range > 175 ||
		    b.action >= 6 || p2.skillMap[0].notUsed)) cancelMotion();
		if (_rising && (closing < -1 || closing > 25 || range < 32 || range > (isMarisa ? 265 : 210) ||
		    height < 58 || height > 225 || !airMove || b.position.y > 1 ||
		    b.action >= 300 || p2.currentSpirit < 400)) cancelMotion();
		_lastTargetX = a.position.x;
		_lastRange = range;
		_lastHeight = height;
		if (b.action != _lastAction) {
			// Cover the first actionable frames after wakeup or an unsafe
			// attack. A confirmed hit can still lead straight to a chase.
			if (((_lastAction >= 50 && _lastAction < 150) || _lastAction == 180 || _lastAction == 181 ||
			     (_lastAction >= 197 && _lastAction <= 199)) && b.action < 50)
				_cover = 9;
			if (_lastAction >= 300 && _lastAction < 690 && b.action < 300 && !_landed) {
				// Give Hard a short gap after a miss or a blocked move.
				// A threat it already recognized can still trigger a guard.
				_cover = lunatic ? 7 : 0;
				if (!lunatic) _tap = 6;
			}
			_landed = false;
			_previousAction = _lastAction;
			_lastAction = b.action;
			_followed = false;
		}
		if (b.action >= 300 && hurt(a.action)) _landed = true;
		if (a.action != _lastEnemy || a.frameCount < _lastEnemyFrame) {
			_seenActive = _grazed = _engaged = false;
			_lastEnemy = a.action;
			// Delay recognition of a new attack only. A different move
			// replaces it, so a fast feint cannot queue a stale guard.
			_recognition = !lunatic && a.action >= 300 && a.action < 690 ? hardReactionTicks : 0;
		}
		const bool recognized = !_recognition;
		tick(_recognition);
		_lastEnemyFrame = a.frameCount;
		const bool active = a.hitBoxCount != 0;
		if (active) _seenActive = true;
		if (blocking(b.action) || hurt(b.action)) _engaged = true;
		// On round entry and resume, leave offense disabled for 18 polls,
		// but let the existing guard rules respond to visible attacks.
		const bool opening = _warmup < 18;
		if (opening) {
			++_warmup;
			if (!tuned || a.action < 300 || a.action >= 690) return press(keys);
		}
		tick(_shot); tick(_skill); tick(_tap); tick(_card); tick(_jump); tick(_dash); tick(_approachGap);
		if (lunatic && b.action == 199) {
			interrupt();
			_knifeLock = 9;
			_tap = _guard = _cover = 0;
			_punish = false;
			return respond(keys,4,0,"neutral-tech");
		}
		// Tenshi's rising spell advances through the freeze. The generic
		// startup timer ran out before the observed hit at 602@52. Keep
		// holding back while the visible spell is in reach, even on a
		// phase reset. Do not speculate before the spell actually starts.
		const bool tenshiPilot = pilot && p1.characterIndex == tenshi;
		const bool risingSpell = tenshiPilot &&
			((a.action == 602 && range <= 285 + lead) ||
			 (a.action == 604 && a.frameCount <= 90 && range <= 380 + lead)) &&
			height > -160 && height <= 230 && p2.effectiveWeather != SokuLib::WEATHER_TYPHOON;
		if (risingSpell && !(b.action >= 50 && b.action < 150)) {
			cancelMotion();
			_launchConfirmed = _punish = _low = false;
			_guard = _tap = _cover = _dash = _graze = 0;
			return respond(keys,4,0,"spell-guard");
		}
		if ((b.action >= 50 && b.action < 150) || p1.timeStop) {
			_recentShotBlock = 0;
			_launchConfirmed = false;
			cancelMotion();
			_cover = _guard = _graze = _tap = _dash = 0;
			_punish = false;
			return press(keys);
		}

		const bool ground = b.position.y <= 1;
		if (tuned) {
			tick(_knifeLock);
			if (!ground || b.action >= 6) _knifeLock = isMarisa ? 6 : 9;
			tick(_shotCover);
		}
		if (pilot) {
			tick(_recentShotBlock);
			if ((b.action == 401 || b.action == 411) && _shot < 65) _shot = 65;
			if (!hurt(a.action) || (b.action != 304 && b.action >= 6 && b.action != 10))
				_launchConfirmed = false;
			else if (b.action == 304 && !ground && a.hitstop && b.hitstop && b.hitBoxCount)
				_launchConfirmed = true;
		}
		const bool spirit = p2.currentSpirit >= 200;
		const bool onGuard = blocking(b.action);
		const bool typhoon = p2.effectiveWeather == SokuLib::WEATHER_TYPHOON;
		if (onGuard) {
			cancelMotion();
			_graze = _dash = 0;
			_punish = true;
			if (!opening && !_card && ground && !typhoon && range < 155 && b.hitstop <= 2 &&
			    b.action <= 157 && readyCard(p2) == 13) {
				_card = 45;
				return respond(keys,5,'S',"defense-card");
			}
		}

		// Once in blockstun both levels may defend an ongoing string.
		const bool enemyAttack = (recognized || onGuard) && a.action >= 300 && a.action < 690;
		// 408 looks like a bullet by number but Tenshi's dash B is a
		// three-hit low melee. Never try to graze it.
		const bool sweep = tenshiPilot && a.action == 408;
		const bool dive = tenshiPilot && a.action == 308;
		const bool shot = enemyAttack && !sweep && a.action >= 400 &&
			(a.action < 500 || (a.frameData && a.frameData->attackFlags.grazable));
		const bool startup = !_seenActive && a.frameCount < (a.action >= 500 ? 36u : 23u);
		const bool nearHeight = height > -160 && height < 235;
		const float reach = a.action >= 500 ? 325.f : (a.action == 302 || a.action == 304 ? 274.f : 230.f);
		const bool closeThreat = enemyAttack && nearHeight && range < reach + lead && (active || startup);
		const bool shotWindup = shot && a.frameCount < 34 && nearHeight;
		const bool nearby = tuned && projectileNear(p1,p2);
		if (tuned && (nearby || (shot && (active || a.frameCount < (isMarisa ? 28u : 44u)) && nearHeight)))
			_shotCover = isMarisa ? 7 : 14;
		const bool jumpIn = ground && descending && height > 24 && height < 160 &&
			range < 142 + lead && !hurt(a.action);
		// These IDs are Tenshi-specific. The B quake reaches the entire
		// floor. The sword can connect again after its first swing misses.
		const bool tenshiAttack = lunatic && p1.characterIndex == tenshi && enemyAttack;
		const bool quake = tenshiAttack && a.action == 505 && ground && a.frameCount <= 31;
		const bool sword = tenshiAttack && a.action == 565 && nearHeight &&
			range <= 310 + lead && a.frameCount <= 24;
		// React to a new bullet only after blocking previous pressure.
		// Jump from an actionable grounded pose, never from blockstun,
		// against a melee stagger, or through an existing nearby hitbox.
		if (tenshiPilot && onGuard && b.frameCount == 0 && a.action >= 400 && a.action <= 406 && a.frameCount >= 6)
			_recentShotBlock = 96;
		// A fresh volley can begin while the prior block is still locked.
		// Re-evaluate the CURRENT shot for a short interval, never buffer
		// a jump across a melee stagger or through an existing projectile.
		const bool volley = tenshiPilot && (a.action == 402 || a.action == 406);
		if (!opening && volley && p2.currentSpirit <= 400 && a.frameCount <= (a.action == 406 ? 8u : 5u)) {
			if (onGuard && p2.currentSpirit <= 200 && a.frameCount <= 2 && !_recentShotBlock)
				_recentShotBlock = 10;
			if (typhoon || _jump) _escapeCheck = "weather-or-cooldown";
			else if (!_recentShotBlock) _escapeCheck = "no-recent-block";
			else if (!ground || (b.action != 0 && b.action != 4 && b.action != 5) || b.hitstop)
				_escapeCheck = "locked";
			else if (active || nearby) _escapeCheck = "hitbox";
			else if (range < 90 || range > 220 || height < -5 || height > 165)
				_escapeCheck = "spacing";
			else {
				_escapeCheck = "clear";
				cancelMotion();
				_recentShotBlock = _guard = _cover = _dash = _graze = 0;
				_launchConfirmed = _punish = false;
				_jump = 90;
				_grazed = true;
				return play(keys,"8D","escape");
			}
		}
		const bool phaseThreat = (sweep && range <= 245 + lead && nearHeight) ||
			(dive && range <= 145 + lead && height >= -35 && height <= 180);
		const bool dangerous = !typhoon && (phaseThreat || quake || sword || closeThreat || jumpIn ||
			(shotWindup && (range < 240 + lead || (!ground && range < 405))));
		// Evaluate defense even during our own attack recovery. Holding back
		// queues a legal guard as soon as the game permits it. It never
		// shortens the attack or forces a cancel.
		if (onGuard || dangerous) {
			cancelMotion();
			_graze = _dash = 0;
			_tap = _cover = 0;
			if (enemyAttack || jumpIn) {
				const bool low = a.frameData && a.frameData->attackFlags.lowHit;
				const bool mid = a.frameData && a.frameData->attackFlags.midHit;
				// Tenshi's 3A is an overhead. The old low fallback changed to
				// standing guard only on the active frame, after the wrong block.
				const bool overhead = tenshiAttack && a.action == 304;
				// The second A was first reporting low on the impact sample.
				const bool knownLow = tenshiAttack && (a.action == 320 || a.action == 505);
				// Classify the move, not the flags on each inactive frame.
				// 308 descends overhead and can hit low on landing. Re-evaluate
				// every action change so a real high/low cancel stays effective.
				if (sweep) _low = true;
				else if (dive) _low = range <= 130 && (a.position.y <= 1 ||
					(descending && a.position.y <= 30));
				else if (tenshiPilot && a.action == 565) _low = false;
				else _low = knownLow || (!overhead && a.position.y <= 1 &&
					(low || (!mid && (a.action == 303 || a.action == 304 || a.action == 311))));
			}
			_guard = (onGuard || a.action >= 500 || shotWindup) ? 6 : 4;
			_approachGap = 16;
			return respond(keys,_low && ground ? 1 : 4,0,_low && ground ? "guard-low" : "guard-high");
		}
		if (opening) return press(keys);
		if (typhoon || hurt(a.action)) _guard = _cover = 0;
		if (_guard) { --_guard; return press(keys,_low && ground ? 1 : 4); }
		// Preserve the original graze branch below. Clear any queued button
		// before advancing a motion or allowing a hit-confirm cancel.
		if (tuned && typhoon) _graze = 0;
		if (tuned && (_shotCover || _graze)) {
			cancelMotion();
			_launchConfirmed = false;
			_dash = 0;
			if (!ground || b.action >= 300 || typhoon) return respond(keys,4,0,"shot-cover");
		}
		// Track directional recovery through the side switch. Keep the
		// original 199 neutral-tech timing separate. Let defense take priority.
		if (tuned && (a.action == 197 || a.action == 198)) {
			cancelMotion();
			_launchConfirmed = _punish = false;
			_tap = _dash = _graze = 0;
			return respond(keys,ground && range > 105 ? 6 : 5,0,"track-roll");
		}
		if (tuned && b.action == 201) {
			cancelMotion();
			return press(keys,4);
		}
		if (!spirit) cancelMotion();
		// 200 (Killing Doll) has delayed coverage. Use the time bought
		// by a distant launch or knockdown, never a point-blank finisher.
		if (pilot && ground && !_card && !_motion && !_shotCover && !_graze && !typhoon &&
		    !b.hitstop && range >= 280 && closing >= -40 && closing <= 4) {
			const int id = readyCard(p2);
			const bool launched = a.action >= 70 && a.action <= 78 && a.frameCount <= 12;
			const bool down = a.action == 97 && a.frameCount <= 8;
			const bool cancelShot = b.action == 411 && !_followed && launched &&
				b.frameCount >= 22 && b.frameCount <= 44 && b.frameData && b.frameData->frameFlags.cancellable;
			const bool freePose = b.action <= 5;
			const bool fullHand = p2.cardCount == 5 && freePose && down && a.frameCount <= 4 &&
				a.position.y <= 25 && !_knifeLock && !_dash;
			const bool doll = id == 200 && closing >= -24 && (range >= 420 || fullHand) &&
				(cancelShot || (freePose && (down || (launched && range >= 500))));
			// Use the post-launch gap for Private Square. Ricochet gets
			// a narrower window after a wall launch from the fourth A.
			const bool square = id == 201 && freePose && range >= 500 && (down || launched);
			const bool ricochet = id == 208 && freePose && _previousAction == 322 &&
				launched && range >= 420 && range <= 650 && height <= 170;
			if (doll || square || ricochet) {
				_followed = cancelShot;
				_card = 100;
				_dash = 0;
				return play(keys,"5S","setup");
			}
		}
		if (pilot && _launchConfirmed && ground && b.action <= 5) {
			_launchConfirmed = false;
			// Spend once, only if the launch carried across landing on this side.
			if (p2.currentSpirit >= 400 && p2.combo.limit < 100 && hurt(a.action) &&
			    range <= 205 && height >= 50 && height <= 225 && !_motion) {
				// Allow a distant launch to turn back at the wall. The
				// final B requires measurable closing over the two inputs.
				const bool inReach = range <= 165 ? range - 4 * closing <= 165 : closing >= 0;
				if (!_skill && !p2.skillMap[0].notUsed && height >= 85 && closing >= -12 && inReach) {
					_launchRange = range;
					_juggle = true;
					return play(keys,"623B","combo");
				}
				if (range < 165) return play(keys,"2B","combo");
			}
		}
		if (b.action >= 300) {
			if (_motion) return advance(keys);
			if (const auto *next = follow(p1,p2,s,range,pilot,isMarisa)) {
				_followed = true;
				return play(keys,next,hurt(a.action) ? "combo" : "follow");
			}
			if (lunatic && !typhoon && !_landed && range < 210 && nearHeight &&
			    (blocking(a.action) || (!b.hitstop && b.frameCount >= 12 && !b.hitBoxCount)))
				return press(keys,4);
			return press(keys);
		}
		if (_cover) {
			--_cover;
			if (range < 265 + lead && nearHeight) {
				interrupt();
				_approachGap = 16;
				return press(keys,ground && a.position.y <= 1 ? 1 : 4);
			}
		}
		if (_motion) return advance(keys);

		// Only graze a distant shot. Stop well outside poke range and
		// contest the next gap on foot instead of dashing into a normal.
		if (!typhoon && shotWindup && range >= 270 && range < 760 && ground && !_grazed) {
			_graze = 18;
			_grazed = true;
		}
		if (_graze && ground && !typhoon && range > 198 + lead) {
			--_graze;
			if (tuned && _shotCover < 9) _shotCover = 9;
			_approachGap = 18;
			return respond(keys,6,'D',"graze");
		}
		if (_graze && !typhoon && ground && range <= 198 + lead) {
			interrupt();
			_guard = 4;
			_low = false;
			return press(keys,4);
		}
		_graze = 0;

		// Continue to defend after a graze expires. Do not trade a distant
		// shot for a dash attack while the opponent's volley is still live.
		if (tuned && _shotCover) {
			_dash = 0;
			_approachGap = 12;
			return respond(keys,4,0,"shot-cover");
		}
		if (!ground) {
			if (p2.characterIndex == meiling && b.action == 209 && _previousAction == 411 &&
			    !_followed && b.frameCount >= 3 && hurt(a.action) && range < 150 &&
			    height > -95 && height < 110) {
				_followed = true;
				return play(keys,"5A","combo");
			}
			// Preserve air-to-air j.2A. Avoid committing high over a grounded target.
			if (pilot && b.action == 208 && a.position.y <= 1 && height < -100 && range < 155)
				return respond(keys,4,0,"wait-descent");
			if (!_tap && range < 155 && height > -150 && height < 110)
				return play(keys,height < -60 ? "2A" : "5A","air");
			if (!_shot && spirit && range > 205 && height > -220 && height < 100 &&
			    (!pilot || (!_shotCover && !enemyAttack && !hurt(a.action) && p2.currentSpirit >= 400))) {
				_shot = s.reload;
				return play(keys, "5B","air-shot");
			}
			return press(keys,6);
		}

		// Narrow whiff punish. Require an observed active phase with no
		// contact, then the early recovery of Tenshi's 3A. No blind casts.
		if (pilot && !_card && !_tap && !typhoon && !_knifeLock && !b.hitstop && !a.hitstop &&
		    p1.characterIndex == tenshi && a.action == 304 && _seenActive && !active && !_engaged &&
		    a.frameCount >= 17 && a.frameCount <= 21 && height <= 45 && range <= 175) {
			const int id = readyCard(p2);
			if (id == 205 || id == 207) {
				_card = 40;
				return play(keys,"5S","punish");
			}
		}

		if (isMarisa && height > 52 && range < 266) {
			if (_approachTicks == 3 && !_usedThisJump && !_antiDelay && !_tap &&
			    !_skill && p2.currentSpirit >= 400 && !_dash && !b.hitstop) {
				_antiDelay = 90;
				_usedThisJump = true;
				return play(keys,"623B","anti-air",true);
			}
			if (range < 115 || (descending && range < 175)) return press(keys,4);
			return press(keys,range > 205 && height < 180 && !enemyAttack ? 6 : 5);
		}
		if ((p2.characterIndex == meiling || pilot) && height > 52 && range < 245) {
			// Only commit after three consecutive closing samples. Disengage
			// if they drift away. Never repeat on a prolonged jump or flight.
			if (_approachTicks == 3 && !_usedThisJump && !_antiDelay && !_tap &&
			    !_skill && p2.currentSpirit >= 400 && b.action < 6 &&
			    (!pilot || (range <= 165 && !_dash && !p2.skillMap[0].notUsed))) {
				_antiDelay = 120;
				_usedThisJump = true;
				return play(keys,!pilot && range >= 130 ? "623C" : "623B","anti-air",true);
			}
			// Hold position against a float, guard a close descent or
			// walk into range for the landing. Avoid automatic high jumps.
			if (range < 112 || (descending && range < 168)) return press(keys,4);
			if (range > 175 && !enemyAttack && height < 180) return press(keys,6);
			return press(keys);
		}
		if (height > 52 && height < 265 && range < 245) {
			if (!_tap && spirit && !_skill) {
				return play(keys,s.anti,"anti-air");
			}
			if (height > 135 && !_jump) { _jump = 42; return respond(keys,9,'D',"jump"); }
			return press(keys,4);
		}

		// Do not burn the next poke during knockdown. Preserve the
		// late neutral-tech pressure observed against Tenshi.
		if (tuned && range <= 145 && (a.action == 89 || a.action == 97 || a.action == 98 ||
		    (a.action == 199 && a.frameCount < (pilot && range < 76 ? 20u : 15u)))) {
			_dash = _tap = 0;
			_punish = false;
			return respond(keys,range > 99 ? 6 : 5,0,"wait-wakeup");
		}
		if (pilot && range <= 140 && height <= 52 && (a.action == 10 || a.action == 214 ||
		    a.action == 215 || (a.action >= 6 && a.action <= 9))) {
			_dash = 0;
			if (_tap || b.action >= 6 || height > 25) return press(keys,4);
			return play(keys,range <= 92 ? "5A" : "2A","landing-check");
		}

		// Challenge short recoveries instead of blocking to the very last
		// animation frame. Mix crouching and standing attacks against guard.
		if (range <= s.reach && height <= 52) {
			_dash = 0;
			if (_tap) return press(keys,typhoon || !lunatic ? 5 : 4);
			if (_punish || (enemyAttack && _seenActive && !active)) {
				_punish = false;
				return play(keys,range <= 92 ? "5A" : "2A","punish");
			}
			if (pilot && a.action == 199 && a.frameCount <= 18 && range >= 76)
				return play(keys,"3A","wakeup");
			if (a.action == 2 || (blocking(a.action) && _mix % 2 == 1)) {
				++_mix;
				return play(keys, "6A");
			}
			const unsigned turn = _mix++ % 5;
			if (turn == 1 || turn == 4) return play(keys,"2A");
			if (turn == 3 && range > 76) return play(keys,"3A");
			return play(keys,"5A");
		}
		_punish = false;
		if (_tap && _dash == 0) return press(keys,6);
		if (p2.characterIndex == meiling && !_skill && p2.currentSpirit >= 400 &&
		    !_approachGap && !enemyAttack && a.action <= 5 && lead <= 8 &&
		    height <= 40 && range >= 255 && range <= 283) {
			_approachGap = 45;
			return play(keys,"214B","approach");
		}
		if (pilot) {
			// Retire blind neutral 6B. Use a spaced forward shot against
			// low targets and close distance between volleys.
			const bool ready = !_shot && !_knifeLock && !_dash && !_shotCover &&
				b.action <= 5 && !b.hitstop && p2.currentSpirit >= 400 && !enemyAttack &&
				(a.action <= 10 || (a.action >= 200 && a.action <= 214));
			if (ready && range >= 365 && height <= 42 && lead < 24) {
				_shot = 92;
				return play(keys,"6C","shot");
			}
		} else if (isMarisa) {
			// A forward+C poll during dash becomes 418. Brake first and
			// require a stable, clear firing lane, including after a graze.
			const bool distant = range >= s.shootFrom && range - lead >= 320;
			if (distant && !_shot && p2.currentSpirit >= 400 && !enemyAttack && !hurt(a.action) &&
			    !b.hitstop && height <= 85 && a.action != 200 && a.action != 201) {
				_dash = 0;
				if (_knifeLock || b.action >= 6) return respond(keys,4,0,"brake-shot");
				_shot = s.reload;
				return play(keys,"6C","shot");
			}
		} else if (range >= s.shootFrom && !_shot && p2.currentSpirit >= 400 && !hurt(a.action)) {
			_shot = s.reload;
			return play(keys,s.shot,"shot");
		}
		if (!_card && range > 400 && !enemyAttack && p2.cardCount >= 2) {
			unsigned cost;
			const int id = pilot ? selectedCard(p2,cost) : readyCard(p2);
			if ((!pilot && id >= 0 && id < 200) ||
			    (pilot && !_knifeLock && !_dash && id >= 0 && !keepSpell(id) && id != 13)) {
				_card = 140;
				return respond(keys,5,'R',"cycle");
			}
		}
		if (height >= 190 && !_jump && range < 390) {
			_jump = 42;
			return respond(keys,9,'D',"jump");
		}
		if (range > 330 && !_dash && !_approachGap && !enemyAttack) {
			_dash = 13;
			_approachGap = 32;
		}
		if (_dash && range > 214 + lead && !enemyAttack) return respond(keys,6,'D',"dash");
		_dash = 0;
		return press(keys,6);
	}
};
