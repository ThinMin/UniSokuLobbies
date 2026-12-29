#pragma once
#include <SokuLib.hpp>

// A route is a set of observed, ordered menu choices. Never equate a
// cursor position with a fighter ID or a stage cursor with a stage ID.
// No file access, allocation or desktop input in the keymap callback.
class OfflineRoute {
public:
	enum Mode { Off, Observe, Play, Batch };
	enum Phase { Title, Enter, Select, Loading, Fight };
	using Map = SokuLib::KeymapManager;
	using Keys = SokuLib::KeyInput;
	struct Pose {
		int v[8]{};
		bool same(const Pose &b) const {
			for (int i=0;i<8;++i) if (v[i]!=b.v[i]) return false;
			return true;
		}
		template<class S> void write(S &s) const {
			for (int i=0;i<8;++i) s << (i ? "," : "") << v[i];
		}
	};
	// Values 1 and 2 retain the original independent-map protocol. The
	// other three identify a single menu input, never a battle controller.
	enum Channel { Left=1, Right, LeftOnly, Shared, RightOnly };
	struct Step { Pose when; int seat, key; };

	static bool channelFits(int channel,const Pose &p) {
		const int l=p.v[2],r=p.v[3];
		switch (channel) {
		case Left: case Right: return true;
		case LeftOnly: return (l==0 || l==1 || l==3) && r==0;
		case Shared: return l==3 && (r==0 || r==1);
		case RightOnly: return l==3 && (r==1 || r==3);
		default: return false;
		}
	}
	struct Change { Pose at; unsigned tick, flags; };
	// Match SDK menu references to this interval's native polls by identity.
	// A pointer stored by the menu is never itself used as a map to read or
	// write inputs. In particular, cursor and deck keys point to KeyInput.
	struct Poll {
		Map *map;
		const Keys *input;
		Keys keys;
		bool blocked;
	};
	struct Binding {
		const Poll *poll=nullptr;
		unsigned sources=0;
		bool conflict=false;
	};
	struct Target {
		int a=-1,b=-1,x=-1,y=-1,stage=-1;
		bool valid() const {
			return a>=0 && a<20 && b>=0 && b<20 && x>=0 && x<4 && y>=0 && y<4 &&
				((stage>=0 && stage<=5) || (stage>=10 && stage<=18) || (stage>=30 && stage<=34));
		}
		bool matches(const Target &v) const {
			return a==v.a && b==v.b && x==v.x && y==v.y && stage==v.stage;
		}
		static Target current() {
			const auto &p=SokuLib::gameParams;
			return {int(p.leftPlayerInfo.character),int(p.rightPlayerInfo.character),
			        p.leftPlayerInfo.deck,p.rightPlayerInfo.deck,p.stageId};
		}
		template<class S> void write(S &s) const {
			s << '[' << a << ',' << b << ',' << x << ',' << y << ',' << stage << ']';
		}
	};
	static constexpr unsigned capacity=128;
	Mode mode=Off;
	Phase phase=Title;
	Target target{}, observed{}, actual{};
	const char *failure=nullptr, *issue=nullptr;
	Step steps[capacity]{};
	Change changes[capacity*2]{};
	unsigned count=0, sent=0, nChanges=0, ticks=0, titles=0;
	int titlePosition=-1,titleState=-1,titleNext=-1,submode=-1;
	bool targetChecked=false;
	bool automatic() const { return mode==Play || mode==Batch; }
	bool enabled() const { return mode!=Off; }
	bool usable() const { return !issue && !failure && count && targetChecked && (mode==Observe || sent==count); }
	void stop(const char *why) {
		if (!failure) failure=why;
		pending=nullptr;
	}
	static bool localMode() {
		using namespace SokuLib;
		return mainMode==BATTLE_MODE_VSPLAYER &&
			(subMode==BATTLE_SUBMODE_PLAYING1 || subMode==BATTLE_SUBMODE_PLAYING2);
	}
	bool channelsValid() const {
		if (!count) return false;
		if (steps[0].seat<=Right) {
			for (unsigned i=0;i<count;++i)
				if (steps[i].seat!=Left && steps[i].seat!=Right) return false;
			return true;
		}
		if (submode!=SokuLib::BATTLE_SUBMODE_PLAYING2 || steps[0].seat!=LeftOnly) return false;
		int previous=LeftOnly;
		for (unsigned i=0;i<count;++i) {
			const auto &step=steps[i];
			if (!channelFits(step.seat,step.when)) return false;
			if (step.seat!=previous && (step.seat!=previous+1 || !i || steps[i-1].key!=5)) return false;
			previous=step.seat;
		}
		return previous==RightOnly && steps[count-1].key==5;
	}
	template<class Stream> bool load(Stream &in) {
		if (!(in>>target.a>>target.b>>target.x>>target.y>>target.stage>>submode>>count) ||
		    !target.valid() || (submode!=SokuLib::BATTLE_SUBMODE_PLAYING1 &&
		    submode!=SokuLib::BATTLE_SUBMODE_PLAYING2) || !count || count>capacity) return false;
		for (unsigned i=0;i<count;++i) {
			auto &s=steps[i];
			for (int &v:s.when.v) if (!(in>>v)) return false;
			if (!(in>>s.seat>>s.key) || s.seat<Left || s.seat>RightOnly || s.key<1 || s.key>5) return false;
		}
		char extra;
		return !(in>>extra) && channelsValid();
	}

	// Let the native title handler initialize VS Player. Only a route
	// learned on a completed local run can request title input. Never
	// call the game's mode setter or replace the returned scene here.
	bool replayTitle=false;
	int titleStates[4]={-1,-1,-1,-1};
	unsigned titleSteps=0, titlePolls=0, titleBound=0;
	template<class Stream> bool loadTitle(Stream &in) {
		char action, extra;
		if (!(in>>action)) return false;
		if (action=='M') return mode==Play && !(in>>extra);
		if (action!='R') return false;
		for (int &v:titleStates) if (!(in>>v) || v<0 || v>1) return false;
		replayTitle=true;
		return !(in>>extra);
	}
	static bool titleContext() {
		using namespace SokuLib;
		return sceneId==SCENE_TITLE && newSceneId==SCENE_TITLE &&
			mainMode!=BATTLE_MODE_VSCLIENT && mainMode!=BATTLE_MODE_VSSERVER &&
			mainMode!=BATTLE_MODE_VSWATCH && subMode!=BATTLE_SUBMODE_REPLAY;
	}
	// This is the only place a title pulse can be emitted. Match the
	// preceding title callback's input reference to this native poll.
	void titlePoll(Map &map, bool allowed) {
		if (!enabled() || failure || phase!=Title) return;
		++titlePolls;
		if (titleInput!=&map.input) return;
		const bool bound=allowed && titleContext() && !unsafe(map);
		if (bound) ++titleBound;
		if (replayTitle && (!bound || !neutral(map.input) || titlePolled) && hadFocus) {
			stop("title-input-changed"); return;
		}
		if (!bound || titlePolled || (replayTitle && !hadFocus)) { titleKey=-1; titlePolled=true; return; }
		titlePolled=true;
		if (replayTitle && titleSteps<4 && titlePosition==int(titleSteps) &&
		    titleState==titleStates[titleSteps] && steady>=(titleSteps?18u:120u)) {
			if (titleSteps==3) map.input.a=1;
			else map.input.verticalAxis=1;
		}
		titleKey=button(map.input);
	}
	void title(int next, int pos, int state, const Keys *keys, bool clear, bool focus) {
		using namespace SokuLib;
		if (!enabled() || failure) return;
		if (phase!=Title) {
			if (phase!=Enter || next!=SCENE_SELECT) stop("unexpected-title");
			return;
		}
		++titles;
		const bool same=pos==titlePosition && state==titleState;
		const bool bound=keys && titleInput==keys;
		const int key=titlePolled ? titleKey : 0;
		titlePolled=false;
		if (replayTitle && (!clear || (hadFocus && !focus) || (!focus && titles>=600) ||
		    (next==SCENE_TITLE && (!titleContext() || (hadFocus && titleSteps<4 && !bound)))))
			stop("unexpected-title-state");
		if (focus && clear && bound && key>0 && titleSteps<4 && titlePosition==int(titleSteps)
		    && titleState>=0 && titleState<=1 &&
		    (titleSteps<3 ? (key==4 && pos==titlePosition+1) : (key==5 && pos==3))) {
			if (!replayTitle) titleStates[titleSteps]=titleState;
			++titleSteps;
			steady=0;
		} else if (replayTitle && key>0) stop("title-pulse-mismatch");
		titlePosition=pos; titleState=state; titleNext=next; titleInput=keys;
		if (!automatic() || failure) return;
		if (next==SCENE_TITLE) {
			if (replayTitle) {
				if (focus && clear && bound) hadFocus=true;
				steady=focus && same && hadFocus ? steady+1 : 0;
				if (titles>=1200) stop("title-state-timeout");
			}
			return;
		}
		// The selection hook independently requires the recorded local
		// submode before accepting any polled map or sending a selection.
		if (next!=SCENE_SELECT || !clear || !focus || pos!=3 || state!=2 ||
		    !localMode() || int(subMode)!=submode || (replayTitle && titleSteps!=4)) {
			stop("unexpected-native-selection"); return;
		}
		phase=Enter;
		steady=0;
		titleInput=nullptr;
	}

	// Called after the existing native poll (and any checked replay pulse).
	// Do not infer the player from poll order, physical device or key values.
	void polled(Map &map, bool allowed) {
		using namespace SokuLib;
		if (!enabled() || failure || !allowed || !localMode() ||
		    sceneId!=SCENE_SELECT || newSceneId!=SCENE_SELECT ||
		    (phase!=Select && phase!=(automatic()?Enter:Title))) return;
		unsigned i=0;
		while (i<nPoll && polls[i].map!=&map) ++i;
		if (i==8) { overflow=true; return; }
		if (i==nPoll) ++nPoll;
		polls[i]={&map,&map.input,map.input,unsafe(map)};
	}

	void before(const SokuLib::Select &s, bool allowed) {
		using namespace SokuLib;
		if (!enabled() || failure) return;
		if (!allowed || !localMode() || sceneId!=SCENE_SELECT || newSceneId!=SCENE_SELECT ||
		    (phase!=Select && phase!=(automatic()?Enter:Title))) { stop("unexpected-selection"); return; }
		if (phase!=Select && mode==Observe) submode=int(subMode);
		if (int(subMode)!=submode) { stop("submode-change"); return; }
		phase=Select;
		Pose pose{{s.leftCursor.cursorPos,s.rightCursor.cursorPos,
			int(s.leftSelectionStage),int(s.rightSelectionStage),
			s.leftSelect.deck,s.rightSelect.deck,int(s.selectedStage),int(s.selectedMusic)}};
		const auto left=resolve(s.leftKeys,s.leftCursor.keys,s.leftSelect.keys);
		const auto right=resolve(s.rightKeys,s.rightCursor.keys,s.rightSelect.keys);
		// Offline PLAYING2 can transfer one menu map from left to both
		// references and then to right. Require the direct input, cursor
		// and deck to agree on the same poll for every attached side.
		const bool conflict=overflow || left.conflict || right.conflict;
		const bool same=left.poll && left.poll==right.poll;
		const bool dual=!conflict && !same && left.poll && right.poll;
		int channel=0;
		if (!conflict && nPoll==1 && submode==BATTLE_SUBMODE_PLAYING2) {
			const bool leftAttached=left.sources==14, rightAttached=right.sources==14;
			if (leftAttached && rightAttached && same) channel=Shared;
			else if (leftAttached && !s.rightKeys && !s.rightCursor.keys && !s.rightSelect.keys)
				channel=LeftOnly;
			else if (rightAttached && !s.leftKeys && !s.leftCursor.keys && !s.leftSelect.keys)
				channel=RightOnly;
			if (!channelFits(channel,pose)) channel=0;
		}
		const bool ambiguous=conflict || (same && channel!=Shared);
		const bool ready=dual || channel;
		// While shared, the first fighter is locked. Consume this poll
		// exactly once even though the menu exposes it through both sides.
		const Poll *a=ambiguous || channel==Shared?nullptr:left.poll;
		const Poll *b=ambiguous?nullptr:right.poll;
		const unsigned flags=channel==Shared?11u:ambiguous?3u:(a?1u:0u)|(b?2u:0u)|(dual?4u:0u);
		const bool moved=nChanges && !changes[nChanges-1].at.same(pose);
		const bool hadPolls=nPoll!=0;
		++ticks;
		if (!hadPolls) ++silent;
		if (ambiguous) ++conflicts;
		if (dual) ++paired;
		if (channel) ++single[channel-LeftOnly];
		if (a) { ++mapped[0]; sources[0]|=left.sources; }
		if (b) { ++mapped[1]; sources[1]|=right.sources; }
		if (s.leftKeys) ++references[0];
		if (s.rightKeys) ++references[1];
		if (s.leftCursor.keys) ++cursors[0];
		if (s.rightCursor.keys) ++cursors[1];
		if (s.leftSelect.keys) ++decks[0];
		if (s.rightSelect.keys) ++decks[1];
		if (nPoll>maxPolls) maxPolls=nPoll;
		bool activity=false;
		for (unsigned i=0;i<nPoll;++i)
			if (!neutral(polls[i].keys)) activity=true;
		nPoll=0; overflow=false; // discard membership before any early return
		if (!nChanges || moved || changes[nChanges-1].flags!=flags) {
			if (nChanges<capacity*2) changes[nChanges++]={pose,ticks,flags};
			else if (!issue) issue="state-log-full";
			steady=0;
		}
		if ((a && a->blocked) || (b && b->blocked)) { stop("menu-pause-select-or-replay"); return; }
		const int l=a?button(a->keys):0,r=b?button(b->keys):0;
		if (!automatic()) {
			// A partially visible menu is still a valid observation. Keep
			// available taps, even if we cannot safely replay the route.
			if (!ready && (moved || activity || count) && !issue) issue="incomplete-menu-inputs";
			if (l<0 || r<0 || (l && r)) issue="use-single-direction-or-confirm";
			else if (l || r) {
				if (count==capacity) issue="route-full";
				else {
					steps[count++]={pose,channel?channel:(l?Left:Right),l?l:r};
					++taps[l?0:1];
				}
			}
			if ((a && !neutral(a->keys)) || (b && !neutral(b->keys))) {
				if (++held>14 && !issue) issue="held-menu-key";
			} else held=0;
			return;
		}
		if (!ready) {
			if (pending || sent || ++wait>180) stop("missing-select-maps");
			return;
		}
		// Only a pulse delivered via the intended native poll can consume
		// a step. Wait boundedly for animations to reach the next observed
		// state. No guessing, looping through fighters or fallback confirms.
		if (pending) { stop("select-poll-missing"); return; }
		auto owner=[&](int seat)->const Poll *{
			if (dual) return seat==Left?a:seat==Right?b:nullptr;
			return seat==channel?(channel==LeftOnly?a:b):nullptr;
		};
		if (delivered) {
			const auto &last=steps[sent-1];
			const auto *who=owner(last.seat);
			if (!last.when.same(pose) || !who || who->map!=delivered ||
			    (who==a ? (l!=last.key || r) : (r!=last.key || l))) {
				stop("select-delivery-changed"); return;
			}
			delivered=nullptr; wait=steady=0;
			return;
		}
		if (activity) { stop("manual-menu-input"); return; }
		if (++wait>240) { stop("selection-state-timeout"); return; }
		if (sent==count || ++steady<(sent?12u:60u)) return;
		const auto &next=steps[sent];
		if (next.when.same(pose)) {
			const auto *who=owner(next.seat);
			if (who) pending=who->map;
		}
	}

	void apply(Map &map, bool allowed) {
		using namespace SokuLib;
		if (!automatic() || phase!=Select || failure || !pending) return;
		if (!allowed || !localMode() || int(subMode)!=submode ||
		    sceneId!=SCENE_SELECT || newSceneId!=SCENE_SELECT) { stop("lost-select-context"); return; }
		if (&map!=pending) return;
		if (unsafe(map) || !neutral(map.input)) { stop("select-interrupted"); return; }
		switch(steps[sent].key) {
		case 1: map.input.horizontalAxis=-1;break;
		case 2: map.input.horizontalAxis=1;break;
		case 3: map.input.verticalAxis=-1;break;
		case 4: map.input.verticalAxis=1;break;
		case 5: map.input.a=1;break;
		default: stop("invalid-step");return;
		}
		delivered=pending;
		pending=nullptr;
		++sent;
	}

	void loading() {
		if (!enabled() || failure) return;
		observed=Target::current();
		if (mode==Observe) {
			target=observed;
			if (!issue && (!channelsValid() || !taps[0] || !taps[1])) issue="incomplete-menu-inputs";
		}
		if (phase!=Select || !localMode() || int(SokuLib::subMode)!=submode || !target.valid() ||
		    !target.matches(observed) || (automatic() && (pending || delivered || sent!=count)))
			{ stop("selection-mismatch"); return; }
		phase=Loading;
	}
	void first(const SokuLib::BattleManager &battle) {
		if (!enabled() || failure || targetChecked) return;
		actual=Target::current();
		actual.a=battle.leftCharacterManager.characterIndex;
		actual.b=battle.rightCharacterManager.characterIndex;
		if (phase!=Loading || !localMode() || int(SokuLib::subMode)!=submode || !target.matches(actual) || !target.matches(Target::current()))
			{ stop("battle-mismatch"); return; }
		targetChecked=true;
		phase=Fight;
	}
	template<class Stream> void write(Stream &o) const {
		o << "\"title_probe\":{\"build\":\"SOKU-3J2D-TITLE\",\"replay\":" << (replayTitle?"true":"false")
		  << ",\"steps\":" << titleSteps << ",\"polls\":" << titlePolls << ",\"bound\":" << titleBound
		  << ",\"states\":[" << titleStates[0] << ',' << titleStates[1] << ',' << titleStates[2] << ',' << titleStates[3] << "]},";
		o << "\"input_probe\":{\"build\":\"SOKU-3J2B-INPUTS\",\"max_polls\":" << maxPolls
		  << ",\"no_polls\":" << silent << ",\"ambiguous\":" << conflicts << ",\"both\":" << paired
		  << ",\"single_map_ticks\":[" << single[0] << ',' << single[1] << ',' << single[2] << ']'
		  << ",\"manager_refs\":[" << references[0] << ',' << references[1]
		  << "],\"cursor_refs\":[" << cursors[0] << ',' << cursors[1]
		  << "],\"deck_refs\":[" << decks[0] << ',' << decks[1]
		  << "],\"mapped\":[" << mapped[0] << ',' << mapped[1]
		  << "],\"sources\":[" << sources[0] << ',' << sources[1]
		  << "],\"taps\":[" << taps[0] << ',' << taps[1] << "]},";
		o << "\"phase\":" << int(phase) << ",\"title\":[" << titles << ',' << titlePosition << ','
		  << titleState << ',' << titleNext << "],\"submode\":" << submode << ",\"target\":";
		target.write(o); o << ",\"selected\":"; observed.write(o); o << ",\"live\":"; actual.write(o);
		o << ",\"verified\":" << (targetChecked?"true":"false") << ",\"usable\":" << (usable()?"true":"false")
		  << ",\"error\":\"" << (failure?failure:"") << "\",\"issue\":\"" << (issue?issue:"")
		  << "\",\"sent\":" << sent << ",\"ticks\":" << ticks << ",\"steps\":[";
		for (unsigned i=0;i<count;++i) {
			o << (i?",[":"["); steps[i].when.write(o); o << ',' << steps[i].seat << ',' << steps[i].key << ']';
		}
		o << "],\"changes\":[";
		for (unsigned i=0;i<nChanges;++i) {
			o << (i?",[":"[") << changes[i].tick << ',' << changes[i].flags << ',';
			changes[i].at.write(o); o << ']';
		}
		o << ']';
	}
	static bool unsafe(const Map &m) { return m.pause || m.select || m.readInKeys; }
	static bool neutral(const Keys &k) {
		return !(k.horizontalAxis || k.verticalAxis || k.a || k.b || k.c || k.d || k.changeCard || k.spellcard);
	}
private:
	Poll polls[8]{};
	unsigned nPoll=0, maxPolls=0, silent=0, conflicts=0, paired=0;
	unsigned single[3]{}, mapped[2]{}, taps[2]{}, sources[2]{}, references[2]{}, cursors[2]{}, decks[2]{};
	bool overflow=false;
	Binding resolve(const SokuLib::KeyManager *manager, const Keys *cursor, const Keys *deck) const {
		Binding found{};
		// Require a unique, currently polled owner. Do not follow the menu's
		// nested pointer into a potentially unrelated or inactive map.
		const void *ref=manager;
		bool direct=false;
		for (unsigned i=0;i<nPoll;++i)
			if (ref==polls[i].input || ref==polls[i].map) direct=true;
		const auto *inner=manager && !direct && nPoll?manager->keymapManager:nullptr;
		for (unsigned i=0;i<nPoll;++i) {
			const auto &p=polls[i];
			const unsigned mask=(inner==p.map?1u:0u) | (cursor==p.input?2u:0u) |
				(deck==p.input?4u:0u) | ((ref==p.input || ref==p.map)?8u:0u);
			if (!mask) continue;
			if (found.poll && found.poll!=&p) found.conflict=true;
			found.poll=&p;
			found.sources|=mask;
		}
		return found;
	}
	unsigned steady=0, wait=0, held=0;
	bool hadFocus=false, titlePolled=false;
	int titleKey=0;
	const Keys *titleInput=nullptr;
	const Map *pending=nullptr,*delivered=nullptr;
	static int button(const Keys &k) {
		if (k.b || k.c || k.d || k.changeCard || k.spellcard ||
		    int(k.horizontalAxis!=0)+int(k.verticalAxis!=0)+int(k.a!=0)>1) return -1;
		if (k.horizontalAxis==-1) return 1;
		if (k.horizontalAxis==1) return 2;
		if (k.verticalAxis==-1) return 3;
		if (k.verticalAxis==1) return 4;
		return k.a==1 ? 5 : 0;
	}
};
