"""Writes rando/quest_table.hpp: the side quests whose reward the randomizer changes.

  python -I gen_quest_table.py <romfs dir>

One row per reward (a spot of placement.hpp), and the events that hand it out. All of them
are "GetDemo<GetItemByName>" calls that lead to the flag "<quest>_Finish(ed)" being set, so
each is handed over once (datagen/out/getdemo_calls_190.json has every call of 1.9.0; no script here makes it).
A quest with several endings has one reward, whichever of them it is.

Left alone:
  - what the story takes: the Champion's Tunic, the Thunder Helm, the piece of the Flamebreaker
    set, the Master Sword, the Zora armor;
  - rewards of more than one thing at once, which go another way (GetManyItemsByName);
  - minigames and people who trade the same thing again and again;
  - Medals and pictures, which are proof of something and no use otherwise.
The last four are the Champions' Ballad: each Champion's ability made stronger.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from formats import Sarc, yaz0_decompress  # noqa: E402

OUT = os.path.join(HERE, '..', 'src', 'rando', 'quest_table.hpp')
# key (never change one: saves go by it), vanilla item, [(flow, event)], [vanilla item of each event, if they differ]
QUESTS = [
    ('Bottle_Mes', 'PutRupee_Gold', [('Bottle_Mes', 19)]),
    ('Carnivorous_Boy', 'PutRupee_Silver', [('Carnivorous_Boy', 35)]),
    ('FironeMini_GiantHorse', 'PutRupee_Silver', [('FironeMini_GiantHorse', 37)]),
    ('FironeMini_HeartPond', 'PutRupee_Silver', [('FironeMini_HeartPond', 23), ('FironeMini_HeartPond', 46, 'PutRupee_Red')]),
    ('FironeMini_HorseEnemy', 'Item_PlantGet_Q', [('FironeMini_HorseEnemy', 20)]),
    ('FironeMini_TerribleThunder', 'Armor_046_Head', [('FironeMini_TerribleThunder', 30)]),
    ('Gerudo_Ch_FindingValetta', 'PutRupee_Silver', [('Gerudo_Ch_FindingValetta', 12)]),
    ('Gerudo_Ch_Poison', 'Item_Fruit_F', [('Gerudo_Ch_Poison', 14)]),
    ('Gerudo_Ch_SandWarm', 'PutRupee_Gold', [('Gerudo_Ch_SandWarm', 11)]),
    ('Gerudo_Ch_SnowBoots', 'Armor_141_Lower', [('Gerudo_Ch_SnowBoots', 3)]),
    ('Gerudo_Ch_SnowMT', 'Armor_049_Lower', [('Gerudo_Ch_SnowMT', 93)]),
    ('Gerudo_HorseBuyer', 'PutRupee_Gold', [('Gerudo_HorseBuyer', 13)]),
    ('Giant_ZoraMini', 'PutRupee_Silver', [('Npc_Zora036', 51)]),
    ('GoronCityMini_BeatGolem', 'PutRupee_Silver', [('Npc_Goron017', 56)]),
    ('HatenoMini_LoveInsects', 'PutRupee_Silver', [('Npc_HatenoVillage022', 73)]),
    ('HigakkareMini_StrangeMan', 'PutRupee_Silver', [('Npc_TamourHatago004', 33)]),
    ('HutagoHatago_Ch_001', 'PutRupee_Purple', [('HutagoHatago_Ch_001', 8)]),
    ('HyrulePlainMini_Balloon', 'Item_Ore_J', [('HyrulePlainMini_Balloon', 22)]),
    ('Kakariko_Ch_004', 'PutRupee_Purple', [('Kakariko_Ch_004', 27)]),
    ('Kakariko_Ch_005', 'Item_Ore_H', [('Npc_Kakariko004', 49), ('Kakariko_Ch_005', 66), ('Kakariko_Ch_005', 98)]),
    ('Kakariko_Ch_006', 'PutRupee_Red', [('Npc_Kakariko010', 32)]),
    ('Kakariko_Cha_003', 'PutRupee_Purple', [('Npc_Kakariko005', 43), ('Npc_Kakariko005', 46)]),
    ('KorokMini_RiddleShiren', 'Item_Ore_A', [('KorokMini_RiddleShiren', 66)]),
    ('KorokMini_RodShiren', 'PutRupee_Silver', [('KorokMini_RodShiren', 31), ('KorokMini_RodShiren', 32, 'PutRupee_Gold')]),
    ('KorokMini_UMAShiren', 'PutRupee_Silver', [('KorokMini_UMAShiren', 27)]),
    ('MarittaMini_BigWhales', 'PutRupee_Gold', [('MarittaMini_BigWhales', 35), ('MarittaMini_BigWhales', 39), ('MarittaMini_BigWhales', 42)]),
    ('MinakkareMini_Dragonfly', 'PutRupee_Silver', [('Npc_TamourPlainHatago_002', 111)]),
    ('My_Hero', 'Item_Ore_J', [('My_Hero', 37)]),
    ('OneHundred', 'PutRupee_Gold', [('OneHundred', 4)]),
    ('RitoMini_IceGolem', 'PutRupee_Silver', [('Npc_HighMountain037', 48)]),
    ('RitoMini_Flint', 'PutRupee_Silver', [('Npc_HighMountain040', 77)]),
    ('RitoMini_Cook', 'PutRupee_Silver', [('Npc_HighMountain041', 84)]),
    ('UMiiMini_GiveCake', 'PutRupee_Gold', [('Npc_UMiiVillage010', 52)]),
    ('UMiiMini_RichmansHobby', 'PutRupee_Red', [('Npc_UMiiVillage009', 50)]),
    ('Zora_FlogMini', 'Item_PlantGet_H', [('Npc_Zora011', 56)]),
    ('ZoraMini_HarvestingStone', 'Item_Ore_A', [('Npc_Zora013', 72), ('Npc_Zora013', 82)]),
    ('ZoraMini_ReliefSearch', 'Item_Ore_A', [('Npc_Zora035', 28)]),
    ('Oasis_Drug_Challenge', 'PutRupee_Purple', [('Oasis_Drug_Challenge', 5)]),
    ('RinelSearch', 'Armor_006_Lower', [('RinelSearch', 36)]),
    ('RitoUmayadoMini_HotRecipe', 'PutRupee_Purple', [('RitoUmayadoMini_HotRecipe', 30)]),
    ('RiversideMini_CastleWeapon', 'PutRupee_Gold', [('RiversideMini_CastleWeapon', 50)]),
    ('RiversideMini_RoyalRecipe', 'PutRupee_Silver', [('RiversideMini_RoyalRecipe', 42)]),
    ('SetugenUmayadoMini_Umahonephoto', 'PutRupee_Silver', [('SetugenUmayadoMini_Umahonephoto', 24)]),
    ('UotoriMini_RecipeSea', 'PutRupee_Purple', [('UotoriMini_RecipeSea', 43)]),
    ('UotoriMini_RecoverBay', 'PutRupee_Silver', [('UotoriMini_RecoverBay', 27)]),
]
BALLAD = [('Ballad_Rito', 'Obj_DLC_HeroSoul_Rito', [('Demo622_1', 168)], "Champion Revali's Song"),
          ('Ballad_Zora', 'Obj_DLC_HeroSoul_Zora', [('Demo622_2', 157)], "Champion Mipha's Song"),
          ('Ballad_Goron', 'Obj_DLC_HeroSoul_Goron', [('Demo622_0', 150)], "Champion Daruk's Song"),
          ('Ballad_Gerudo', 'Obj_DLC_HeroSoul_Gerudo', [('Demo622_3', 172)], "Champion Urbosa's Song")]


def titles(romfs):
    from gen_chest_places import msbt                   # it needs gen_chest_table.py, which needs this file
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup_USen.pack'), 'rb').read())
    msg = Sarc(yaz0_decompress(boot[next(n for n in boot if n.endswith('.ssarc'))]))
    out = {}
    for q in QUESTS:
        text = msbt(msg[f'QuestMsg/QL_{q[0]}.msbt'])
        name = next(v for k, v in text.items() if 'name' in k.lower() or 'title' in k.lower())
        out[q[0]] = re.sub(r'[^ -~]', '', name.replace('\u2019', "'").replace('\u2018', "'").replace('\u201c', "'").replace('\u201d', "'")
                           .replace('\u00e9', 'e').replace('\u2013', '-').replace('\u2026', '...')).strip()
    return out


def rows(romfs):
    t = titles(romfs)
    return [(q[0], q[1], q[2], t[q[0]]) for q in QUESTS] + BALLAD


def main():
    all_rows = rows(sys.argv[1])
    L = ['#pragma once', '// Generated by datagen/gen_quest_table.py, which says what is in here and what isn\'t. Do not edit.',
         '#include <cstdint>', '', 'namespace Rando::QuestTable {', '',
         '// key: how a save names it. vanilla: what it gives in the original game.',
         'struct Quest { const char* key; const char* title; const char* vanilla; };',
         f'inline constexpr unsigned kQuestCount = {len(all_rows)}, kSideQuestCount = {len(QUESTS)};     // the rest: the Champions\' Ballad',
         'inline constexpr Quest kQuests[kQuestCount] = {']
    L += [f'    {{"{k}", "{t}", "{v}"}},' for k, v, _, t in all_rows]
    calls = [(e[0], e[1], e[2] if len(e) > 2 else v, i) for i, (k, v, es, _) in enumerate(all_rows) for e in es]
    L += ['};', '', '// The events that hand them out.', 'struct Call { const char* flowchart; uint16_t event; const char* vanilla; uint8_t quest; };',
          f'inline constexpr unsigned kCallCount = {len(calls)};', 'inline constexpr Call kCalls[kCallCount] = {']
    L += [f'    {{"{f}", {e}, "{v}", {i}}},' for f, e, v, i in calls]
    L += ['};', '', '}  // namespace Rando::QuestTable', '']
    open(OUT, 'w', newline='\n').write('\n'.join(L))
    print(f'{len(all_rows)} quests, {len(calls)} events')
    for r in all_rows:
        print('  ', r[0], '|', r[3])


if __name__ == '__main__':
    main()
