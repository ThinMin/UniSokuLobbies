"""Build one 32-bit object against a local SokuLib/src folder, without linking.
The stubs only replace unrelated drawing, deck, and platform dependencies.
Use GNU g++ on Linux. No 32-bit C runtime or Windows SDK required.
"""
from pathlib import Path
import os, subprocess, tempfile, sys
from textwrap import dedent
root=Path(__file__).resolve().parents[2]
sdk=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else root/'src/SokuMod/SokuLib/src'
if not (sdk/'BattleManager.hpp').exists():
    sys.exit('Pass the path to your SokuLib/src directory.')
with tempfile.TemporaryDirectory() as d:
    tmp=Path(d)
    for h in ('array','vector','string','cmath','cstdint','windows.h'):
        (tmp/h).write_text('#pragma once\n')
    scene=(sdk/'Scenes.hpp').read_bytes().split(b'enum Scene {',1)[1].split(b'};',1)[0].decode('ascii')
    scenes=(sdk/'Scenes.hpp').read_bytes()
    select=scenes[scenes.index(b'struct InputHandler {'):scenes.index(b'struct Battle {')].decode('ascii')
    (tmp/'SokuLib.hpp').write_text(dedent('''
        #pragma once
        #define SOKULIB_DRAWUTILS_HPP
        #define SOKULIB_DEQUE_HPP
        #define SOKULIB_VECTOR2_HPP
        #define SOKULIB_MAP_HPP
        #define SOKULIB_STACK_HPP
        #define SOKULIB_SOKUFCT_HPP
        #define SOKULIB_SPRITE_HPP
        #define SOKULIB_STRING_HPP

        #define __cdecl __attribute__((cdecl))
        #define __stdcall __attribute__((stdcall))
        using uint32_t = unsigned int;
        namespace std {
            class string;
            template<typename> class vector;
            template<typename, unsigned> class array;
            inline float fabs(float x) { return __builtin_fabsf(x); }
            inline bool isfinite(float x) { return __builtin_isfinite(x); }
        }
        namespace SokuLib {
            namespace DrawUtils { using DxSokuColor=unsigned; }
            template<typename T> struct Vector2 { T x,y; };
            using Vector2f=Vector2<float>;
            using Vector2i=Vector2<int>;

            template<typename> struct Vector { char data[16]; };
            template<typename> struct Deque { char data[0x14]; unsigned size() const; const unsigned short *begin() const; };
            template<typename> struct Dequeue { char data[0x14]; };
            struct Sprite { char data[0x94]; };
            struct String { char data[0x1c]; };
            struct SpriteEx { char data[0xe8]; };
            enum Scene { @SCENE@ };
            extern Scene &sceneId, &newSceneId;
        }
        #include "BattleManager.hpp"
        #include "Character.hpp"
        #include "BattleMode.hpp"
        namespace SokuLib {
            struct SceneBase { void *VTable; };
            struct CTile { char data[0xa4]; };
            struct CDesign;
            @SELECT@
        }
    ''').replace('@SCENE@',scene).replace('@SELECT@',select))
    (tmp/'layout.cpp').write_text(dedent('''
        #include "CpuArcade.hpp"
        #include "ArcadeP2.hpp"
        #include "OfflineDuel.hpp"
        #include "OfflineRoute.hpp"
        using namespace SokuLib;
        static_assert(sizeof(void*)==4);
        static_assert(sizeof(KeyInput)==32);
        #define AT(T, x, n) static_assert(__builtin_offsetof(T, x)==n, #T "." #x)
        AT(Title,menuInputHandler.keys,0x618);
        AT(Title,menuInputHandler.pos,0x61c);
        AT(Title,menuState,0x688);
        AT(Select,leftKeys,0x10);
        AT(Select,rightKeys,0x14);
        AT(Select,leftCursor.keys,0x130);
        AT(Select,rightCursor.keys,0x144);
        AT(Select,leftSelect.keys,0x158);
        AT(Select,rightSelect.keys,0x180);
        AT(Select,leftCursor.cursorPos,0x134);
        AT(Select,rightCursor.cursorPos,0x148);
        AT(Select,leftSelect.deck,0x15c);
        AT(Select,rightSelect.deck,0x184);
        AT(Select,leftSelectionStage,0x22c0);
        AT(Select,rightSelectionStage,0x22c1);
        AT(Select,selectedStage,0x2438);
        AT(Select,selectedMusic,0x244c);
        AT(KeymapManager, isPlayer, 0x04);
        AT(KeymapManager, input, 0x38);
        AT(KeymapManager, pause, 0x58);
        AT(KeyManager, keymapManager, 0);
        AT(ObjectManager, position, 0xec);
        AT(ObjectManager, speed, 0xf4);
        AT(CharacterManager, objects, 0x6f8);
        AT(ObjListManager, list, 0x58);
        AT(ObjectManager, hp, 0x184);
        AT(ObjectManager, action, 0x13c);
        AT(ObjectManager, frameCount, 0x144);
        AT(ObjectManager, hitstop, 0x196);
        AT(ObjectManager, frameData, 0x158);
        AT(ObjectManager, hitBoxCount, 0x1cb);
        AT(ObjectManager, hitBoxes, 0x220);
        AT(FrameData, frameFlags, 0x4c);
        AT(FrameData, attackFlags, 0x50);
        AT(CharacterManager, characterIndex, 0x34c);
        AT(CharacterManager, currentSpirit, 0x49e);
        AT(CharacterManager, timeStop, 0x4a8);
        AT(Combo, nbHits, 4);
        AT(Combo, limit, 8);
        AT(CharacterManager, combo, 0x4b0);
        AT(CharacterManager, effectiveWeather, 0x52c);
        AT(CharacterManager, cardCount, 0x5e6);
        AT(CharacterManager, score, 0x573);
        AT(CharacterManager, skillMap, 0x6c4);
        AT(GameStartParams, stageId, 4);
        AT(GameStartParams, leftPlayerInfo, 8);
        AT(PlayerInfo, effectiveDeck, 8);
        AT(GameStartParams, rightPlayerInfo, 0x28);
        AT(GameStartParams, randomSeed, 0x48);
        AT(CharacterManager, hand, 0x5e8);
        AT(HandContainer, handCardBase, 4);
        AT(HandContainer, selectedCard, 12);
        AT(HandContainer, size, 16);
        AT(Card, cost, 2);
        AT(CharacterManager, keyManager, 0x750);
        AT(BattleManager, leftCharacterManager, 0xc);
        AT(BattleManager, rightCharacterManager, 0x10);
        AT(BattleManager, matchState, 0x88);
        AT(BattleManager, currentRound, 0x904);
        bool probe(ArcadeP2 &c, CpuArcade &arcade, BattleManager &battle, KeymapManager &map, unsigned now)
        {
            c.sample(battle, now, arcade.inLocalBattle(), arcade.lunatic());
            return c.apply(map, arcade.inLocalBattle());
        }
    '''))
    subprocess.run([os.environ.get('CXX','g++'), '-std=c++17','-m32','-ffreestanding','-nostdinc++',
                    '-Wall','-Wextra','-Werror','-Wno-invalid-offsetof','-Wno-deprecated-declarations','-c',str(tmp/'layout.cpp'),
                    '-I'+str(tmp),'-I'+str(sdk),'-I'+str(root/'src/SokuMod'),'-o',str(tmp/'layout.o')],check=True)
    print('32-bit interface compilation and field offsets passed.')
