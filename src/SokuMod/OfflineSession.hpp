#pragma once

#include "OfflineDuel.hpp"
#include "OfflineRoute.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>

// All files live in a fresh, launcher-created directory inside the test
// copy. Open on module initialization and publish from scene callbacks only.
class OfflineSession {
	using Path = std::filesystem::path;
	Path _dir;
	std::string _id;
	bool _announced = false, _published = false, _warned = false;
	OfflineDuel _duel;
	OfflineRoute _route;
	bool _logged=false, _stopped=false, _close=false, _released=false;
	unsigned _neutral=0, _moves[2]{}, _rematchTicks=0, _releaseFrame=0;
	float _positions[2]{};
	bool _manual=false;
	unsigned _streak[2]{};
	std::string_view _releaseStatus="waiting-for-rematch", _lastRelease{};
	unsigned _releaseResets=0;
	bool _releaseArmed=false;

	void releaseProgress() noexcept
	{
		if (!_releaseArmed || _released || _lastRelease==_releaseStatus) return;
		const bool verified=_moves[0]>=3 && _moves[1]>=3 && _neutral>=15 && _duel.clean();
		const bool saved=publish("release.json",[&](std::ostream &o){
			o << "{\"run\":\"" << _id << "\",\"verified\":" << (verified?"true":"false")
			  << ",\"status\":\"" << _releaseStatus << "\",\"neutral\":" << _neutral
			  << ",\"isolated_movement\":[" << _moves[0] << ',' << _moves[1]
			  << "],\"samples\":" << _rematchTicks << ",\"resets\":" << _releaseResets
			  << ",\"paired\":" << _duel.stats().paired << "}\n";
		});
		if (saved) {
			_lastRelease=_releaseStatus;
			_released=verified;
		}
	}
	void breakRelease(const char *reason) {
		if (_manual) ++_releaseResets;
		_manual=false;
		_neutral=_moves[0]=_moves[1]=_streak[0]=_streak[1]=0;
		_releaseStatus=reason;
	}

	// Observe a new playable 0-0 rematch without arming either seat.
	// Only counts and movement evidence leave the process.
	void manual(const SokuLib::BattleManager &b, unsigned frame, bool allowed)
	{
		if (_released || !_releaseArmed) return;
		const auto &a=b.leftCharacterManager;
		const auto &z=b.rightCharacterManager;
		if (b.matchState!=2 || a.score || z.score) {
			if (_manual) breakRelease("waiting-for-rematch");
			return;
		}
		if (!allowed || !OfflineDuel::local()) { breakRelease("waiting-for-focused-local-play"); return; }
		const auto *l=a.keyManager?a.keyManager->keymapManager:nullptr;
		const auto *r=z.keyManager?z.keyManager->keymapManager:nullptr;
		if (!l || !r || l==r || OfflineRoute::unsafe(*l) || OfflineRoute::unsafe(*r)) {
			breakRelease("waiting-for-two-battle-inputs");
			return;
		}
		if (_manual && frame==_releaseFrame) return;
		const bool adjacent=_manual && frame==_releaseFrame+1;
		if (!adjacent) breakRelease("waiting-for-neutral");
		_manual=true;
		_releaseFrame=frame;
		++_rematchTicks;
		const SokuLib::KeyInput *keys[2]={&l->input,&r->input};
		float pos[2]={a.objectBase.position.x,z.objectBase.position.x};
		if (_neutral<15) {
			if (OfflineRoute::neutral(*keys[0]) && OfflineRoute::neutral(*keys[1])) ++_neutral;
			else _neutral=0;
		}
		for (unsigned i=0;i<2;++i) {
			const int x=keys[i]->horizontalAxis;
			const float d=pos[i]-_positions[i];
			bool moved=(d>0 && x>0) || (d<0 && x<0);
			if (adjacent && _neutral>=15 && moved && OfflineRoute::neutral(*keys[1-i])) {
				if (++_streak[i]>_moves[i]) _moves[i]=_streak[i];
			} else _streak[i]=0;
			_positions[i]=pos[i];
		}
		_releaseStatus=_neutral<15?"waiting-for-neutral":
			_moves[0]<3 && _moves[1]<3?"waiting-for-separate-movement":
			_moves[0]<3?"waiting-for-P1":_moves[1]<3?"waiting-for-P2":"verified";
	}

	int _checkpoint=-1;
	void diagnostics() noexcept
	{
		if (!_route.enabled()) return;
		// Retain a small last-known phase even if the engine exits before
		// selection.json. Never do file I/O inside SetInputs.
		const int point=1000*int(_route.phase)+int(_route.phase==OfflineRoute::Title ?
			3*_route.titleSteps+(_route.titles>0)+(_route.deliveredTitleKey()!=0) : _route.sent);
		if (_route.automatic() && _checkpoint!=point && !_logged) {
			_checkpoint=point;
			publish("progress.json",[&](std::ostream &o){
				o << "{\"run\":\"" << _id << "\",\"phase\":" << int(_route.phase)
				  << ",\"before_native_key\":" << _route.deliveredTitleKey()
				  << ",\"title_steps\":" << _route.titleSteps << ",\"sent\":" << _route.sent
				  << ",\"title\":[" << _route.titles << ',' << _route.titlePosition << ','
				  << _route.titleState << ',' << _route.titleNext << "]}\n";
			});
		}
		if (!_logged && (_route.failure || _route.targetChecked)) {
			_logged=publish("selection.json",[&](std::ostream &o){
				o << "{\"run\":\"" << _id << "\",\"mode\":" << int(_route.mode) << ',';
				_route.write(o);
				o << "}\n";
			});
			if (!_logged) _route.stop("selection-write-failed");
		}
		if (_route.failure && !_stopped) {
			_stopped=publish("error.txt",[&](std::ostream &o){o << _route.failure << '\n';});
		}
		releaseProgress();
	}
	using Clock = std::chrono::steady_clock;
	Clock::time_point _start{}, _last{};
	Clock::duration _active{};
	unsigned _intervals = 0, _lastRound = 0;
	bool _continuous = false, _selected = false;
	unsigned _seed = 0, _stage = 0, _characters[2]{}, _decks[2]{};

	OfflineSession(const Path &dir, const std::string &id, bool left, bool right, bool early)
		: _dir(dir), _id(id), _duel(left,right,early) {}

	template<class Write> bool publish(const char *name, Write write) const noexcept
	{
		try {
			const auto final = _dir / name;
			const auto tmp = _dir / (std::string(name) + ".part");
			std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
			if (!out) return false;
			write(out);
			out.close();
			if (!out) return false;
			std::filesystem::rename(tmp, final);
			return true;
		} catch (...) {
			return false;
		}
	}

	static const char *level(const OfflineDuel::Side &s) { return s.lunatic ? "Lunatic" : "Hard"; }

	static void writeSide(std::ostream &out, const OfflineDuel::Side &side, unsigned id, unsigned score)
	{
		const auto &r = side.bot.report();
		out << "{\"character\":\"" << ArcadeCombat::name(id) << "\",\"id\":" << id
		    << ",\"level\":\"" << level(side) << "\",\"score\":" << score
		    << ",\"maps\":" << r.bound << ",\"inputs\":" << r.applied
		    << ",\"active_inputs\":" << side.activeInputs
		    << ",\"replaced\":" << r.replaced << ",\"suspended\":" << r.suspended
		    << ",\"hp_lost\":" << r.p2Loss << ",\"hurt_starts\":" << r.hurtStarts
		    << ",\"best_combo\":" << r.bestCombo << ",\"skills\":" << r.specials
		    << ",\"spells\":" << r.spells << "}";
	}

	bool trace(const char *name, const OfflineDuel::Side &side, const char *seat) const
	{
		return publish(name,[&](std::ostream &out) {
			const auto &r = side.bot.report();
			// Compatibility with the event reader. P2 always means the bot
			// under review. For the left trace, P1 is the physical right seat.
			out << "Local AI | samples " << r.samples << " | live " << r.playable
			    << " | maps " << r.bound << " | inputs " << r.applied
			    << " | attack " << r.attackFrames << " | guard " << r.guardFrames
			    << " | state mask " << r.states << '\n'
			    << "Combat | P2 " << ArcadeCombat::name(r.fighter) << " | P1 HP lost " << r.p1Loss
			    << " | P2 HP lost " << r.p2Loss << " | best combo " << r.bestCombo
			    << " | skills " << r.specials << " | spells " << r.spells << '\n'
			    << "Defense | hurt starts " << r.hurtStarts << " | from attack " << r.afterAttack
			    << " | from dash " << r.afterDash << " | from block " << r.afterBlock << '\n'
			    << "AI 3E | " << level(side) << " | rising inputs " << r.risingInputs
			    << " | replaced " << r.replaced << " | suspended " << r.suspended
			    << " | pending " << (r.bound-r.applied-r.replaced-r.suspended)
			    << " | P1 " << ArcadeCombat::name(r.opponent) << '\n';
			side.bot.trace().write(out);
			out << "Duel 3J.1 | both AI | trace P2 = physical " << seat << " | run " << _id << '\n';
		});
	}

public:
	// The environment value alone is insufficient. Require the corresponding
	// one-use launch directory with a valid pair of difficulty choices.
	static std::unique_ptr<OfflineSession> open(const wchar_t *folder, const char *token) noexcept
	{
		try {
			if (!folder || !*folder || !token) return {};
			const std::string id(token);
			if (id.size()!=16 || id.find_first_not_of("0123456789abcdef") != std::string::npos) return {};
			const auto dir = Path(folder) / "Duels" / id;
			if (std::filesystem::exists(dir / "ready.txt") || std::filesystem::exists(dir / "result.json")) return {};
			std::ifstream request(dir / "request.txt", std::ios::binary);
			std::string version, levels, extra;
			if (!(request >> version >> levels) || levels.size()!=2 ||
			    levels.find_first_not_of("HL") != std::string::npos) return {};
			const auto mode = version=="SOKU-DUEL-3J2-OBS" ? OfflineRoute::Observe :
				version=="SOKU-DUEL-3J2-AUTO" ? OfflineRoute::Play :
				version=="SOKU-DUEL-3J2-BATCH" ? OfflineRoute::Batch : OfflineRoute::Off;
			const bool early = mode!=OfflineRoute::Off || version == "SOKU-DUEL-3J1A-STOP";
			if ((!early && version != "SOKU-DUEL-3J1A" && version != "SOKU-DUEL-3J1") || request >> extra)
				return {};
			std::unique_ptr<OfflineSession> game(new OfflineSession(dir,id,levels[0]=='L',levels[1]=='L',early));
			game->_route.mode=mode;
			if (game->_route.automatic()) {
				std::ifstream route(dir/"route.txt",std::ios::binary);
				std::ifstream title(dir/"title.txt",std::ios::binary);
				if (!route || !game->_route.load(route) || !title || !game->_route.loadTitle(title)) return {};
			}
			if (!game->publish("ready.txt",[&](std::ostream &out) { out << version << ' ' << id << ' ' << levels << '\n'; }))
				return {};
			return game;
		} catch (...) {
			return {};
		}
	}

	OfflineDuel &duel() { return _duel; }
	OfflineRoute &route() { return _route; }
	bool preflight() const {
		return _route.enabled() && !_route.failure && _duel.state()==OfflineDuel::State::Waiting;
	}
	void beforeTitle(int pos, int state, const SokuLib::KeyInput *keys, bool allowed) {
		if (!preflight() && !_route.pendingTitleKey()) return;
		_route.beforeTitle(pos,state,keys,allowed);
		// Keep a durable pre-call checkpoint if the native handler
		// never returns. This runs in the scene, outside SetInputs.
		if (_route.deliveredTitleKey() || _route.failure) diagnostics();
	}
	void interrupt() {
		if (_route.enabled() && !_duel.done() && _route.phase>=OfflineRoute::Loading)
			_route.stop("battle-interrupted");
		_duel.interrupt();
	}
	bool closeRequested() {
		const bool ok=_close;
		_close=false;
		return ok;
	}
	void afterSelect(int next) {
		if (!preflight()) return;
		if (next==SokuLib::SCENE_LOADING) _route.loading();
		else if (next!=SokuLib::SCENE_SELECT) _route.stop("left-selection");
		diagnostics();
	}

	// Capture what the engine exposes at the select -> loading transition.
	// It can still change before the first playable tick. Never feed it back.
	void selected()
	{
		if (_duel.state()!=OfflineDuel::State::Waiting || SokuLib::mainMode!=SokuLib::BATTLE_MODE_VSPLAYER ||
		    SokuLib::subMode==SokuLib::BATTLE_SUBMODE_REPLAY) return;
		const auto &p = SokuLib::gameParams;
		_selected = true;
		_stage = p.stageId;
		_seed = p.randomSeed;
		_characters[0] = static_cast<unsigned>(p.leftPlayerInfo.character);
		_characters[1] = static_cast<unsigned>(p.rightPlayerInfo.character);
		_decks[0] = p.leftPlayerInfo.deck;
		_decks[1] = p.rightPlayerInfo.deck;
	}

	void sample(const SokuLib::BattleManager &battle, unsigned frame, bool eligible, bool focused)
	{
		if (_route.enabled()) {
			if (_duel.done()) {
				manual(battle,frame,eligible && focused);
				return;
			}
			if (_route.failure) return;
			if (!eligible || !OfflineDuel::local() || int(SokuLib::subMode)!=_route.submode)
				_route.stop("unexpected-battle");
			else if (battle.matchState==2) {
				if (!focused) _route.stop("lost-battle-focus");
				else _route.first(battle);
			}
			if (_route.failure) { _duel.interrupt(); _duel.exitBattle(); return; }
		}
		const auto &s = _duel.stats();
		const auto before = s.liveTicks, previous = s.lastFrame;
		const auto waiting = _duel.state()==OfflineDuel::State::Waiting;
		_duel.sample(battle, frame, eligible, focused);
		if (_duel.state()==OfflineDuel::State::Waiting) return;
		const auto now = Clock::now();
		if (waiting) _start = now;
		if (!focused || battle.matchState!=2) _continuous = false;
		if (s.liveTicks==before) return;
		if (_continuous && frame==previous+1 && _lastRound==s.rounds) {
			_active += now - _last;
			++_intervals;
		}
		_lastRound = s.rounds;
		_continuous = true;
		_last = now;
	}

	void scene(bool leaving) noexcept
	{
		diagnostics();
		if (_route.failure && !_duel.done()) _duel.exitBattle();
		if (_published || _duel.state()==OfflineDuel::State::Waiting) return;
		if (leaving) _duel.exitBattle();
		const auto &s = _duel.stats();
		if (!_announced) {
			_announced = publish("started.txt",[&](std::ostream &out) {
				out << ArcadeCombat::name(s.fighter[0]) << ' ' << level(_duel.left()) << " vs "
				    << ArcadeCombat::name(s.fighter[1]) << ' ' << level(_duel.right()) << '\n';
			});
		}
		const auto &progress = _duel.progress();
		if (!_warned && progress.warning()) {
			_warned = publish("warning.txt",[&](std::ostream &out) {
				out << "No HP loss or score change for " << OfflineProgress::warnAfter
				    << " continuous live intervals at tick " << progress.warning()
				    << ". Keep the game focused. Waiting for a result.\n";
			});
		}
		if (!_duel.done()) return;
		_published = true;
		const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-_start).count();
		const auto measured = std::chrono::duration_cast<std::chrono::microseconds>(_active).count();
		const bool leftOK = trace("left.txt",_duel.left(),"left");
		const bool rightOK = trace("right.txt",_duel.right(),"right");
		// Write the completion record last. A score alone cannot validate both controllers.
		const bool finished = _duel.state()==OfflineDuel::State::Finished;
		const bool complete = leftOK && rightOK && !_duel.left().bot.trace().truncated()
		                      && !_duel.right().bot.trace().truncated();
		const bool ok = publish("result.json",[&](std::ostream &out) {
			out << "{\"runner\":\"3J.1\",\"run\":\"" << _id << "\",\"status\":\""
			    << (finished ? "finished" : "aborted") << "\",\"reason\":\"" << _duel.reason()
			    << "\",\"winner\":\"" << (!finished ? "none" : s.score[0]==2 ? "P1" : "P2")
			    << "\",\"clean_delivery\":" << (_duel.clean() ? "true" : "false")
			    << ",\"delivery_ok\":" << (_duel.deliveryOk() ? "true" : "false")
			    << ",\"terminal_score\":" << (finished ? "true" : "false")
			    << ",\"trace_complete\":" << (complete ? "true" : "false")
			    << ",\"progress\":";
			progress.write(out, _duel.stopOnStall());
			out << ",\"traces_saved\":" << (leftOK && rightOK ? "true" : "false")
			    << ",\"match_ms\":" << elapsed << ",\"active_us\":" << measured
			    << ",\"measured_intervals\":" << _intervals << ",\"selection\":";
			if (!_selected) out << "null";
			else out << "{\"stage\":" << _stage << ",\"seed\":" << _seed
			         << ",\"fighter_ids\":[" << _characters[0] << ',' << _characters[1]
			         << "],\"deck_slots\":[" << _decks[0] << ',' << _decks[1] << "]}";
			out << ",\"stage\":" << s.stage << ",\"seed\":" << s.seed
			    << ",\"first_frame\":" << s.firstFrame << ",\"last_frame\":" << s.lastFrame
			    << ",\"live_ticks\":" << s.liveTicks << ",\"rounds\":" << s.rounds
			    << ",\"paired\":" << s.paired << ",\"partial\":" << s.partial
			    << ",\"blocked\":" << s.blocked << ",\"frame_gaps\":" << s.gaps
			    << ",\"invalid_maps\":" << s.invalidMaps << ",\"phase_mask\":" << s.states
			    << ",\"p1\":";
			writeSide(out,_duel.left(),s.fighter[0],s.score[0]);
			out << ",\"p2\":";
			writeSide(out,_duel.right(),s.fighter[1],s.score[1]);
			out << "}\n";
		});
		if (ok && _duel.clean() && (_route.mode==OfflineRoute::Observe || _route.mode==OfflineRoute::Play)) {
			_releaseArmed=true;
			releaseProgress();
		}
		if (ok && _route.mode==OfflineRoute::Batch && _route.usable() && _duel.deliveryOk() &&
		    (finished || std::string_view(_duel.reason())=="repeated-guard-stall" ||
		     std::string_view(_duel.reason())=="live-tick-limit") && !_route.failure)
			_close=true;
		if (!ok) publish("error.txt",[](std::ostream &out){out << "Cannot save result.json\n";});
	}
};
