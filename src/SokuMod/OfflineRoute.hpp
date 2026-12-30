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

	// Learn the native title sequence. An input reference is an identity
	// hint only. Never read or write through a pointer supplied by the menu.
	enum TitleSource { Unknown=0, InputRef, MapRef, VerticalRef, MenuCluster,
		SeparateMenuRef, SeparateMenuObserved, PairedTitle };
	bool replayTitle=false;
	int titleStates[5]={-1,-1,-1,-1,-1};
	unsigned titleGoal=4;
	unsigned titleSteps=0, titlePolls=0, titleBound=0;
	int titleSource=Unknown;
	template<class Stream> bool loadTitle(Stream &in) {
		char action, extra;
		if (!(in>>action)) return false;
		if (action=='M') return mode==Play && !(in>>extra);
		// P requires a recorded controller slot and a paired path. A leading A activates
		// the menu only when the recording saw state 0 become state 2.
		if (action=='P') {
			int wake;
			if (!(in>>wake>>pairedRef>>pairedFlags>>device) || (wake!=0 && wake!=1) ||
			    pairedRef<InputRef || pairedRef>VerticalRef || pairedFlags<0 || pairedFlags>7 ||
			    device<0 || device>255 || in>>extra)
				return false;
			titleSource=PairedTitle;
			titleGoal=4+wake;
			for (unsigned i=0;i<titleGoal;++i) titleStates[i]=wake && !i ? 0 : 2;
			replayTitle=true;
			return true;
		}
		if (action!='R') return false;
		for (unsigned i=0;i<4;++i)
			if (!(in>>titleStates[i]) || titleStates[i]<0 || titleStates[i]>1) return false;
		if (!(in>>titleSource) || titleSource<InputRef || titleSource>MenuCluster || in>>extra)
			return false;
		replayTitle=true;
		return true;
	}
	static bool titleContext() {
		using namespace SokuLib;
		return sceneId==SCENE_TITLE && newSceneId==SCENE_TITLE &&
			mainMode!=BATTLE_MODE_VSCLIENT && mainMode!=BATTLE_MODE_VSSERVER &&
			mainMode!=BATTLE_MODE_VSWATCH && subMode!=BATTLE_SUBMODE_REPLAY;
	}
	// Match the actual native poll. A missing or indirect title reference
	// can only use the SDK's menu cluster, never an arbitrary first poll.
	int titleOwner(const Map &map) const {
		const void *ref=titleInput;
		if (ref==&map.input) return InputRef;
		if (ref==&map) return MapRef;
		if (ref==&map.input.verticalAxis) return VerticalRef;
		return &map==&SokuLib::inputMgrs ? MenuCluster : Unknown;
	}
	void titlePoll(Map &map, bool allowed, bool focus) {
		if (!enabled() || failure || phase!=Title) return;
		++titlePolls;
		++intervalPolls;
		const int source=titleOwner(map);
		if (source) ++sourcePolls[source-1];
		else ++unmatched;
		if (!focus) ++unfocused;
		if (!allowed) ++blocked;
		if (!titleContext()) ++outside;
		if (unsafe(map)) ++unsafePolls;
		const bool safe=allowed && focus && titleContext() && !unsafe(map);
		// Retain identities for comparison only. All controller writes
		// occur here on a current poll, never through a saved pointer.
		if (intervalPolls==1 && source==Unknown) {
			witness=&map;
			witnessSafe=safe;
			witnessDevice=static_cast<unsigned char>(map.isPlayer);
			witnessNeutral=neutral(map.input);
			witnessKey=button(map.input);
			if (witnessKey>0) ++witnessEdges;
		}
		if (automatic() && hadFocus && (!allowed || !focus || unsafe(map) ||
		    (replayTitle && (!neutral(map.input) || (titleSteps<titleGoal && !titleContext()))))) {
			stop("title-input-changed"); return;
		}
		// A menu-only confirm reached the cursor but crashed in the
		// native VS Player transition. Use the same single controller
		// throughout, including activation and all three directions.
		if (replayTitle && titleSource==PairedTitle) {
			if (!hadFocus) return;
			if (!safe || source!=Unknown || intervalPolls!=1 || previousWitness!=&map ||
			    witnessDevice!=device || !witnessNeutral) {
				stop("title-controller-changed"); return;
			}
			if (!released || stableSource!=PairedTitle || !pulseDue()) return;
			const auto &sdk=SokuLib::inputMgrs;
			if (stableOwner!=&sdk || titleOwner(sdk)!=pairedRef || !neutral(sdk.input) ||
			    !bufferMatches(sdk)) {
				stop("title-buffer-changed"); return;
			}
			pulse(map.input);
			pollPulse=button(map.input);
			++controllerPulses;
			return;
		}
		if (!source || (replayTitle && source!=titleSource)) return;
		// On a multi-map title a direct reference wins over the cluster.
		// Cluster-only replay is restricted to a single current poll.
		if (source==MenuCluster && intervalPolls!=1) return;
		if (candidate && (candidateSource!=MenuCluster || candidate==&map)) {
			duplicate=true;
			if (replayTitle && hadFocus) stop("title-poll-ambiguous");
			return;
		}
		candidate=&map;
		candidateSource=source;
		titleSafe=safe;
		// Emit only into the current live map after a stable, matching
		// series of neutral callbacks. The native handler owns the scene.
		if (source!=MenuCluster && readyTitlePulse()) pulse(map.input);
		titleKey=button(map.input);
	}
	// The poll hook can run on a different map from the native title
	// handler. Sample the SDK menu buffer at the point of consumption.
	// An unknown cursor reference is only compared, never followed.
	void beforeTitle(int pos, int state, const Keys *keys, bool allowed) {
		inspectTitle(pos,state,keys,allowed);
		if (!pollPulse) return;
		// The controller edge must have reached the SDK through native
		// aggregation before the handler runs. Never manufacture its echo.
		if (!failure && readyTitlePulse() && candidateSource==PairedTitle &&
		    titleKey==pollPulse && intervalPolls==1 && released) {
			injectedKey=pollPulse;
			++menuPulses;
		} else {
			stop("title-controller-not-delivered");
			// Withdraw only our pending edge on a late veto (e.g. focus
			// or owner change). Never touch a cached controller pointer.
			auto &input=SokuLib::inputMgrs.input;
			auto &v=pollPulse==4 ? input.verticalAxis : input.a;
			if (v==1) v=0;
		}
		pollPulse=0;
	}
	int deliveredTitleKey() const { return injectedKey; }
	bool pendingTitleKey() const { return pollPulse!=0; }
private:
	void inspectTitle(int pos, int state, const Keys *keys, bool allowed) {
		if (!enabled() || failure || phase!=Title) return;
		auto &map=SokuLib::inputMgrs;
		if (witness && intervalPolls==1 && !candidate && keys && keys==titleInput &&
		    pos==titlePosition && state==titleState && (!replayTitle || titleSource>MenuCluster)) {
			const int ref=titleOwner(map);
			const bool direct=ref!=MenuCluster;
			const bool paired=direct && (titleSource==PairedTitle ||
				(!replayTitle && titleSource==Unknown && (state==0 || state==2)));
			const int source=paired ? PairedTitle : direct ? SeparateMenuRef : SeparateMenuObserved;
			++separateSamples;
			if (direct) ++menuReferences;
			const int key=button(map.input);
			if (key>0) ++menuEdges;
			// This reference identifies the menu input, not the controller
			// that was polled. Always require a safe controller. For a direct
			// state-2 path also bind the menu's distinct, stable flag pattern.
			const bool safeBuffer=paired ? pairedBuffer(map,ref) : !unsafe(map);
			if (!safeBuffer) ++menuUnsafe;
			const bool disagreement=key<0 || (pollPulse ? key!=pollPulse || !witnessNeutral :
				paired ? witnessKey!=key || witnessNeutral!=neutral(map.input) :
				witnessKey && witnessKey!=key);
			if (disagreement) ++menuConflicts;
			if (pollPulse && key!=pollPulse) {
				stop("title-controller-not-delivered"); return;
			}
			const bool safe=allowed && witnessSafe && titleContext() && safeBuffer && !disagreement;
			if (replayTitle && paired && !safeBuffer) {
				stop("title-buffer-changed"); return;
			}
			if (replayTitle && (source!=titleSource || !safe || (!pollPulse && !neutral(map.input)) ||
			    (hadFocus && witness!=previousWitness))) {
				if (hadFocus || (allowed && !neutral(map.input))) stop("title-menu-changed");
				return;
			}
			candidate=&map;
			candidateSource=source;
			titleSafe=safe;
			titleKey=key;
			menuNeutral=neutral(map.input);
			menuKey=key;
		}
		if (titleSource!=MenuCluster || !readyTitlePulse()) return;
		if (!allowed || !titleContext() || intervalPolls!=1 || duplicate ||
		    candidate!=&map || titleInput!=keys || titlePosition!=pos || titleState!=state ||
		    unsafe(map) || !neutral(map.input)) {
			stop("title-cluster-changed"); return;
		}
		pulse(map.input);
		titleKey=button(map.input);
	}
public:
	void title(int next, int pos, int state, const Keys *keys, bool clear, bool focus) {
		using namespace SokuLib;
		if (!enabled() || failure) return;
		if (phase!=Title) {
			if (phase!=Enter || next!=SCENE_SELECT) stop("unexpected-title");
			return;
		}
		++titles;
		if (!keys) ++nullRefs;
		if (intervalPolls>1) ++multi;
		if (!intervalPolls) ++silentTitle;
		// Preserve the first few title changes even if the SDK buffer
		// proves unrelated. No addresses, bindings or raw input data.
		if (nEvents<16 && witness && ((titles>1 && (pos!=titlePosition || state!=titleState)) ||
		    witnessKey || (menuKey!=-2 && menuKey) || injectedKey)) {
			auto &e=events[nEvents++];
			e={titles,titlePosition,titleState,witnessKey,menuKey,injectedKey,pos,state};
		}
		const bool same=pos==titlePosition && state==titleState;
		const bool separate=candidateSource>MenuCluster;
		const bool bound=titles>1 && candidate && titleInput==keys && titleSafe && clear && focus &&
			!duplicate && (candidateSource<MenuCluster || intervalPolls==1);
		if (bound) ++titleBound;
		const bool stable=bound && candidate==stableOwner && candidateSource==stableSource &&
			(!separate || previousWitness==witness);
		const int key=bound ? titleKey : 0;
		if (automatic() && hadFocus && (!clear || !focus)) stop("lost-title-context");
		if (replayTitle && (!clear || (!focus && titles>=600) ||
		    (next==SCENE_TITLE && (!titleContext() || (hadFocus && titleSteps<titleGoal && !stable)))))
			stop("unexpected-title-state");
		// Noisy supervised starts can still establish a selection and score.
		// Every accepted edge must have a stable source and native response.
		const bool paired=candidateSource==PairedTitle;
		if (!replayTitle && titleSteps && titleSteps<titleGoal && !stable) captureInvalid=true;
		if (!replayTitle && paired && !titleSteps && titleState==0 && key==5) titleGoal=5;
		const bool response=paired ? pairedResponse(next,pos,state,key) :
			titlePosition==int(titleSteps) && titleState>=0 && titleState<=1 &&
			(titleSteps<3 ? key==4 && pos==titlePosition+1 : key==5 && pos==3 && state==2);
		if (!failure && stable && key>0 && (!separate || released) && titleSteps<titleGoal && response) {
			if (!replayTitle) {
				titleStates[titleSteps]=titleState;
				titleSource=candidateSource;
			}
			++titleSteps;
			if (separate) ++menuSteps;
			steady=0;
		} else if (replayTitle && (key>0 || (titleSource==PairedTitle && titleSteps && !same)))
			stop("title-pulse-mismatch");
		else if (!replayTitle && titleSteps && titleSteps<titleGoal && (key || pos!=titlePosition || (paired && !same)))
			captureInvalid=true;
		stableOwner=bound?candidate:nullptr;
		stableSource=bound?candidateSource:Unknown;
		released=bound && separate && menuNeutral && !key;
		previousWitness=witness;
		witness=nullptr;
		menuNeutral=false;
		menuKey=-2;
		injectedKey=0;
		candidate=nullptr;
		candidateSource=Unknown;
		intervalPolls=0;
		duplicate=titleSafe=false;
		titlePosition=pos; titleState=state; titleNext=next; titleInput=keys;
		if (!automatic() || failure) return;
		if (next==SCENE_TITLE) {
			if (bound || (!replayTitle && clear && focus && titleContext())) hadFocus=true;
			if (replayTitle) {
				steady=stable && same && hadFocus ? steady+1 : 0;
				if (titles>=1200) stop("title-state-timeout");
			}
			return;
		}
		if (next!=SCENE_SELECT || !clear || !focus || pos!=3 || state!=2 ||
		    !localMode() || int(subMode)!=submode || (replayTitle && titleSteps!=titleGoal)) {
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
		o << "\"title_probe\":{\"build\":\"SOKU-3J2H-TITLE\",\"replay\":" << (replayTitle?"true":"false")
		  << ",\"goal\":" << titleGoal << ",\"steps\":" << titleSteps << ",\"polls\":" << titlePolls << ",\"bound\":" << titleBound
		  << ",\"source\":" << titleSource << ",\"invalid\":" << (captureInvalid?"true":"false")
		  << ",\"source_polls\":[" << sourcePolls[0] << ',' << sourcePolls[1] << ',' << sourcePolls[2] << ',' << sourcePolls[3] << ']'
		  << ",\"unmatched\":" << unmatched << ",\"null_refs\":" << nullRefs << ",\"multiple\":" << multi
		  << ",\"missing\":" << silentTitle << ",\"unfocused\":" << unfocused << ",\"blocked\":" << blocked
		  << ",\"outside\":" << outside << ",\"unsafe\":" << unsafePolls
		  << ",\"menu\":{\"samples\":" << separateSamples << ",\"direct_refs\":" << menuReferences
		  << ",\"sdk_edges\":" << menuEdges << ",\"poll_edges\":" << witnessEdges
		  << ",\"conflicts\":" << menuConflicts << ",\"unsafe\":" << menuUnsafe << ",\"steps\":" << menuSteps
		  << ",\"paired_samples\":" << pairedSamples << ",\"reference\":" << pairedRef
		  << ",\"flags\":" << pairedFlags << ",\"changes\":" << bufferChanges
		  << ",\"device\":" << device << ",\"poll_pulses\":" << controllerPulses
		  << ",\"pulses\":" << menuPulses << ",\"events\":[";
		for (unsigned i=0;i<nEvents;++i) {
			const auto &e=events[i];
			o << (i?",[":"[") << e.tick << ',' << e.from << ',' << e.state << ',' << e.polled << ','
			  << e.sdk << ',' << e.emitted << ',' << e.to << ',' << e.after << ']';
		}
		o << "]},\"states\":[";
		for (unsigned i=0;i<titleGoal;++i) o << (i?",":"") << titleStates[i];
		o << "]},";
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
	bool hadFocus=false, titleSafe=false, duplicate=false, captureInvalid=false;
	unsigned intervalPolls=0, sourcePolls[4]{}, unmatched=0, unfocused=0, blocked=0;
	unsigned outside=0, unsafePolls=0, nullRefs=0, multi=0, silentTitle=0;
	int titleKey=0, candidateSource=Unknown, stableSource=Unknown;
	const Map *witness=nullptr,*previousWitness=nullptr;
	bool witnessSafe=false, witnessNeutral=false, menuNeutral=false, released=false;
	int pairedRef=Unknown, pairedFlags=-1, initialPause=0, initialSelect=0;
	unsigned char initialRead=0;
	unsigned pairedSamples=0, bufferChanges=0;
	int witnessKey=0, menuKey=-2, pollPulse=0, injectedKey=0;
	int witnessDevice=-1, device=-1;
	unsigned controllerPulses=0;
	unsigned separateSamples=0, menuReferences=0, menuEdges=0, witnessEdges=0, menuConflicts=0, menuSteps=0, menuUnsafe=0, menuPulses=0;
	struct TitleEvent { unsigned tick; int from,state,polled,sdk,emitted,to,after; };
	TitleEvent events[16]{};
	unsigned nEvents=0;
	const Map *candidate=nullptr,*stableOwner=nullptr;
	const Keys *titleInput=nullptr;
	// Match the SDK buffer's flag presence across launches. Never serialize
	// its raw fields. A change even between two nonzero values vetoes input.
	static unsigned char readSlot(const Map &map) {
		// Inspect the secondary slot as a byte. Its boolean semantics
		// on an unpolled aggregate are unverified.
		return *reinterpret_cast<const unsigned char *>(&map.readInKeys);
	}
	bool bufferMatches(const Map &map) const {
		return initialPause==map.pause && initialSelect==map.select && initialRead==readSlot(map);
	}
	bool pairedBuffer(const Map &map,int ref) {
		const auto read=readSlot(map);
		const int flags=(map.pause?1:0) | (map.select?2:0) | (read?4:0);
		if (!pairedSamples) {
			if (!replayTitle) { pairedRef=ref; pairedFlags=flags; device=witnessDevice; }
			initialPause=map.pause;
			initialSelect=map.select;
			initialRead=read;
		}
		++pairedSamples;
		if (ref!=pairedRef || flags!=pairedFlags || witnessDevice!=device || !bufferMatches(map))
			++bufferChanges;
		return !bufferChanges;
	}
	bool waking() const { return titleGoal==5 && titleSteps==0; }
	int expectedPosition() const { return waking() ? 0 : int(titleSteps)-(titleGoal==5); }
	bool pairedResponse(int next,int pos,int state,int key) const {
		if (titlePosition!=expectedPosition() || state!=2) return false;
		if (waking()) return titleState==0 && key==5 && pos==0 && next==SokuLib::SCENE_TITLE;
		if (titleState!=2) return false;
		if (titlePosition<3) return key==4 && pos==titlePosition+1 && next==SokuLib::SCENE_TITLE;
		return key==5 && pos==3 && next==SokuLib::SCENE_SELECT;
	}
	bool pulseDue() const {
		// Two initial samples precede steady-state counting. For an
		// uninterrupted cold start the first possible A is callback 47.
		const unsigned delay=titleSteps ? 18u : waking() ? 44u : 120u;
		return replayTitle && hadFocus && titleSteps<titleGoal && titlePosition==expectedPosition() &&
			titleState==titleStates[titleSteps] && steady>=delay;
	}
	bool readyTitlePulse() const {
		return titleSafe && candidate==stableOwner && candidateSource==titleSource && pulseDue();
	}
	void pulse(Keys &keys) const {
		if (waking() || expectedPosition()==3) keys.a=1;
		else keys.verticalAxis=1;
	}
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
