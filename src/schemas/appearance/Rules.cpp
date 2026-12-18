// SPDX-License-Identifier: GPL-3.0-or-later
// Who may take a choice: the one rule a player's list of choices is held to, the mirror of the validation a server
// holding the same tables applies to the list a client sends. Stateless: the tables in, a verdict out.
//
// The rule is TrinityCore's WorldSession::ValidateAppearance and MeetsChrCustomizationReq (CharacterHandler.cpp),
// hardened twice on the refusing side: a requirement id without a row refuses, and ReqType must have bit 0 (guessed:
// "offered to players"; on the 12.1.7 table 3 on every ordinary choice, 2 on the choices of NPC looks alone, 4 on
// "Transmog"). An achievement, a quest or an item appearance always refuses: nothing here knows what a character has
// earned. OverrideArchive and RegionGroupMask are not read.

#include "Rules.hpp"

#include <algorithm>

namespace wxl_db2::appearance
{
    namespace
    {
        constexpr uint64_t kAllRaces = ~uint64_t{0};

        WXL_RuleVerdict Verdict(uint32_t rule, bool ofOption = false, uint32_t requirement = 0, uint32_t neededOption = 0)
        {
            return {rule, ofOption ? 1u : 0u, requirement, neededOption};
        }

        /// A race's bit in a requirement's RaceMasks: ChrRaces.PlayableRaceBit where the set holds the race's row with
        /// a bit of a 32-bit mask, else race - 1 for the races 1 to 32; -1 for a race of no bit.
        int RaceBit(const AppearanceTables& t, uint32_t race)
        {
            if (const auto it = t.raceBits.find(race); it != t.raceBits.end()) return it->second;
            return race >= 1 && race <= 32 ? static_cast<int>(race) - 1 : -1;
        }

        uint32_t g_classlessClass = 0, g_classlessStandIn = 0;
        bool     g_unlockAll = false;

        /// A requirement but for the choices it needs: its row, ReqType, ClassMask, RaceMasks, what is to be earned.
        uint32_t RequirementRule(const AppearanceTables& t, uint32_t requirementId, uint32_t race, uint32_t classId,
                                 const ReqRule** outRule)
        {
            *outRule = nullptr;
            if (!requirementId) return WXL_RULE_ACCEPTED;
            const auto it = t.reqRules.find(requirementId);
            if (it == t.reqRules.end()) return WXL_RULE_NO_REQUIREMENT_ROW;
            const ReqRule& rule = it->second;
            *outRule = &rule;
            if (!(rule.reqType & 1)) return WXL_RULE_NOT_FOR_PLAYERS;
            // Everything unlocked (SetUnlockAll): no class, race or earned condition; the choices needed still are.
            if (g_unlockAll) return WXL_RULE_ACCEPTED;
            if (rule.classMask && !ClassMaskTakes(rule.classMask, classId)) return WXL_RULE_OTHER_CLASS;
            if (rule.raceMask && rule.raceMask != kAllRaces)
            {
                const int bit = RaceBit(t, race);
                if (bit < 0 || !(rule.raceMask & (uint64_t{1} << bit))) return WXL_RULE_OTHER_RACE;
            }
            if (rule.earned) return WXL_RULE_EARNED;
            return WXL_RULE_ACCEPTED;
        }

        bool Holds(const std::vector<uint32_t>& sortedChoices, uint32_t choiceId)
        {
            return std::binary_search(sortedChoices.begin(), sortedChoices.end(), choiceId);
        }
    }

    bool ClassMaskTakes(uint32_t classMask, uint32_t classId)
    {
        if (classId == 0 || classId > 32) return false;
        if (classId == g_classlessClass)
        {
            if (!g_classlessStandIn) return true;
            classId = g_classlessStandIn;
        }
        return (classMask & (1u << (classId - 1))) != 0;
    }

    void SetClasslessClass(uint32_t classId, uint32_t standIn)
    {
        g_classlessClass   = classId <= 32 ? classId : 0;
        g_classlessStandIn = standIn <= 32 ? standIn : 0;
    }
    uint32_t ClasslessClass() { return g_classlessClass; }
    void SetUnlockAll(bool on) { g_unlockAll = on; }
    bool UnlockAll() { return g_unlockAll; }
    uint32_t ClasslessStandIn() { return g_classlessStandIn; }

    uint32_t ModelOf(const AppearanceTables& t, uint32_t chrRaceId, uint32_t sex)
    {
        const auto pair = t.modelByRaceSex.find(RaceSexKey(chrRaceId, sex));
        return pair != t.modelByRaceSex.end() ? pair->second : 0;
    }

    WXL_RuleVerdict OptionVerdict(const AppearanceTables& t, const Character& who, uint32_t optionId)
    {
        if (!who.chrModel) return Verdict(WXL_RULE_NO_MODEL, true);
        const auto option = t.optionRules.find(optionId);
        if (option == t.optionRules.end() || option->second.chrModel != who.chrModel) return Verdict(WXL_RULE_NOT_AN_OPTION, true);
        const ReqRule* rule = nullptr;
        if (const uint32_t refused = RequirementRule(t, option->second.requirement, who.race, who.classId, &rule))
            return Verdict(refused, true, option->second.requirement);
        return Verdict(WXL_RULE_ACCEPTED);
    }

    WXL_RuleVerdict EntryVerdict(const AppearanceTables& t, const Character& who, uint32_t optionId, uint32_t choiceId,
                                 const std::vector<uint32_t>* present)
    {
        if (const WXL_RuleVerdict option = OptionVerdict(t, who, optionId); option.rule) return option;
        const auto choice = t.choiceRules.find(choiceId);
        if (choice == t.choiceRules.end() || choice->second.option != optionId) return Verdict(WXL_RULE_NOT_A_CHOICE);
        const uint32_t requirement = choice->second.requirement;
        const ReqRule* rule = nullptr;
        if (const uint32_t refused = RequirementRule(t, requirement, who.race, who.classId, &rule))
            return Verdict(refused, false, requirement);
        if (rule && present)
            for (const ReqRule::Need& need : rule->needs)
                if (std::none_of(need.choices.begin(), need.choices.end(), [&](uint32_t c) { return Holds(*present, c); }))
                    return Verdict(WXL_RULE_NEEDS_CHOICE, false, requirement, need.optionId);
        return Verdict(WXL_RULE_ACCEPTED);
    }

    uint32_t OwnOption(const AppearanceTables& t, uint32_t choiceId)
    {
        const auto choice = t.choiceRules.find(choiceId);
        return choice != t.choiceRules.end() ? choice->second.option : 0;
    }

    std::vector<uint32_t> LookWithout(const AppearanceTables& t, const WXL_RuledChoice* look, uint32_t lookCount, uint32_t optionId)
    {
        std::vector<uint32_t> present;
        present.reserve(lookCount + 1);
        for (uint32_t i = 0; look && i < lookCount; ++i)
            if ((look[i].optionId ? look[i].optionId : OwnOption(t, look[i].choiceId)) != optionId)
                present.push_back(look[i].choiceId);
        std::sort(present.begin(), present.end());
        return present;
    }

    namespace
    {
        Character Who(const AppearanceTables& t, uint32_t chrRaceId, uint32_t sex, uint32_t classId)
        {
            return {chrRaceId, classId, ModelOf(t, chrRaceId, sex)};
        }

        uint32_t Write(const WXL_RuleVerdict& verdict, WXL_RuleVerdict* out)
        {
            if (out) *out = verdict;
            return verdict.rule;
        }

        /// A list's entries made ready: each entry of no option given its choice's own (an unknown choice is no
        /// choice of any), and of two entries of one option the earlier marked a duplicate. `live[i]` tells the
        /// entries still to judge.
        void Prepare(const AppearanceTables& t, WXL_RuledChoice* list, uint32_t count, std::vector<char>& live)
        {
            live.assign(count, 1);
            for (uint32_t i = 0; i < count; ++i)
            {
                if (!list[i].optionId) list[i].optionId = OwnOption(t, list[i].choiceId);
                list[i].verdict = Verdict(list[i].optionId ? WXL_RULE_ACCEPTED : WXL_RULE_NOT_A_CHOICE);
                live[i] = list[i].optionId != 0;
            }
            for (uint32_t i = 0; i < count; ++i)
                for (uint32_t later = i + 1; list[i].optionId && later < count; ++later)
                    if (list[later].optionId == list[i].optionId)
                    {
                        list[i].verdict = Verdict(WXL_RULE_DUPLICATE_OPTION);
                        live[i] = 0;
                        break;
                    }
        }

        std::vector<uint32_t> ChoicesOf(const WXL_RuledChoice* list, uint32_t count, const std::vector<char>* live)
        {
            std::vector<uint32_t> present;
            present.reserve(count);
            for (uint32_t i = 0; i < count; ++i)
                if (!live || (*live)[i]) present.push_back(list[i].choiceId);
            std::sort(present.begin(), present.end());
            return present;
        }
    }

    uint32_t RuleForOption(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, WXL_RuleVerdict* out)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t) return Write(Verdict(WXL_RULE_NO_MODEL, true), out);
        return Write(OptionVerdict(*t, Who(*t, chrRaceId, sex, classId), optionId), out);
    }

    uint32_t RuleForChoice(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, uint32_t choiceId,
                           const WXL_RuledChoice* look, uint32_t lookCount, WXL_RuleVerdict* out)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t) return Write(Verdict(WXL_RULE_NO_MODEL, true), out);
        const Character who = Who(*t, chrRaceId, sex, classId);
        if (!who.chrModel) return Write(Verdict(WXL_RULE_NO_MODEL, true), out);
        if (!optionId && !(optionId = OwnOption(*t, choiceId))) return Write(Verdict(WXL_RULE_NOT_A_CHOICE), out);
        if (!look) return Write(EntryVerdict(*t, who, optionId, choiceId, nullptr), out);
        // The choice in the place of the look's own entry of its option.
        std::vector<uint32_t> present = LookWithout(*t, look, lookCount, optionId);
        present.insert(std::upper_bound(present.begin(), present.end(), choiceId), choiceId);
        return Write(EntryVerdict(*t, who, optionId, choiceId, &present), out);
    }

    uint32_t OfferedChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, uint32_t optionId, const WXL_RuledChoice* look,
                            uint32_t lookCount, uint32_t* out, uint32_t capacity)
    {
        const AppearanceTables* t = LoadedTables();
        if (!t) return 0;
        const Character who = Who(*t, chrRaceId, sex, classId);
        if (OptionVerdict(*t, who, optionId).rule) return 0;
        const RowList* choices = RowsOf(t->choicesByOption, optionId);
        if (!choices) return 0;
        // The look but for the option's own entry; each candidate joins it in turn.
        const std::vector<uint32_t> around = look ? LookWithout(*t, look, lookCount, optionId) : std::vector<uint32_t>{};
        uint32_t n = 0;
        std::vector<uint32_t> present;
        for (const wdc5::Row* choice : *choices)
        {
            if (look)
            {
                present = around;
                present.insert(std::upper_bound(present.begin(), present.end(), choice->id), choice->id);
            }
            if (EntryVerdict(*t, who, optionId, choice->id, look ? &present : nullptr).rule) continue;
            if (out && n < capacity) out[n] = choice->id;
            ++n;
        }
        return n;
    }

    uint32_t JudgeChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count)
    {
        if (!list) return 0;
        const AppearanceTables* t = LoadedTables();
        if (!t)
        {
            for (uint32_t i = 0; i < count; ++i) list[i].verdict = Verdict(WXL_RULE_NO_MODEL, true);
            return count;
        }
        const Character who = Who(*t, chrRaceId, sex, classId);
        if (!who.chrModel)
        {
            for (uint32_t i = 0; i < count; ++i) list[i].verdict = Verdict(WXL_RULE_NO_MODEL, true);
            return count;
        }
        std::vector<char> live;
        Prepare(*t, list, count, live);
        // As the server reads it: the choices an entry needs are looked for among every entry of the list.
        const std::vector<uint32_t> present = ChoicesOf(list, count, nullptr);
        uint32_t refused = 0;
        for (uint32_t i = 0; i < count; ++i)
        {
            if (live[i]) list[i].verdict = EntryVerdict(*t, who, list[i].optionId, list[i].choiceId, &present);
            refused += list[i].verdict.rule != WXL_RULE_ACCEPTED;
        }
        return refused;
    }

    uint32_t FilterChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, WXL_RuledChoice* list, uint32_t count)
    {
        if (!list) return 0;
        const AppearanceTables* t = LoadedTables();
        if (!t)
        {
            for (uint32_t i = 0; i < count; ++i) list[i].verdict = Verdict(WXL_RULE_NO_MODEL, true);
            return 0;
        }
        const Character who = Who(*t, chrRaceId, sex, classId);
        if (!who.chrModel)
        {
            for (uint32_t i = 0; i < count; ++i) list[i].verdict = Verdict(WXL_RULE_NO_MODEL, true);
            return 0;
        }
        std::vector<char> live;
        Prepare(*t, list, count, live);
        // Each round judges the entries left against the entries left at its start, so the order of the list does
        // not tell which entry goes; an entry out never comes back, and one more goes each round or it ends.
        for (bool changed = true; changed;)
        {
            changed = false;
            const std::vector<uint32_t> present = ChoicesOf(list, count, &live);
            for (uint32_t i = 0; i < count; ++i)
            {
                if (!live[i]) continue;
                list[i].verdict = EntryVerdict(*t, who, list[i].optionId, list[i].choiceId, &present);
                if (list[i].verdict.rule == WXL_RULE_ACCEPTED) continue;
                live[i] = 0;
                changed = true;
            }
        }
        return static_cast<uint32_t>(std::count(live.begin(), live.end(), char{1}));
    }

    uint32_t CompleteChoices(uint32_t chrRaceId, uint32_t sex, uint32_t classId, const uint8_t* legacyBytes, WXL_RuledChoice* given,
                             uint32_t givenCount, WXL_RuledChoice* out, uint32_t capacity)
    {
        if (!given) givenCount = 0;
        const AppearanceTables* t = LoadedTables();
        const Character who = t ? Who(*t, chrRaceId, sex, classId) : Character{};
        const RowList* options = t && who.chrModel ? RowsOf(t->optionsByModel, who.chrModel) : nullptr;
        if (!options)
        {
            for (uint32_t i = 0; i < givenCount; ++i) given[i].verdict = Verdict(WXL_RULE_NO_MODEL, true);
            return 0;
        }

        struct Slot
        {
            uint32_t choice = 0;
            int given = -1; // the index of the given entry it is, -1 for a choice put there
        };
        std::unordered_map<uint32_t, Slot> look; // option -> its choice

        // The given entries that may stand whatever the list holds; what they need is asked once the look is whole.
        std::vector<char> live;
        Prepare(*t, given, givenCount, live);
        for (uint32_t i = 0; i < givenCount; ++i)
        {
            if (!live[i]) continue;
            given[i].verdict = EntryVerdict(*t, who, given[i].optionId, given[i].choiceId, nullptr);
            if (given[i].verdict.rule == WXL_RULE_ACCEPTED) look[given[i].optionId] = {given[i].choiceId, static_cast<int>(i)};
        }
        // Then the choices the client's bytes name, for the options left.
        std::unordered_map<uint32_t, uint32_t> named;
        ChoicesOfBytes(*t, chrRaceId, sex, legacyBytes, *options, named);
        for (const auto& [option, choice] : named)
            if (!look.count(option) && EntryVerdict(*t, who, option, choice, nullptr).rule == WXL_RULE_ACCEPTED)
                look[option] = {choice, -1};

        const auto present = [&look] {
            std::vector<uint32_t> choices;
            choices.reserve(look.size() + 1);
            for (const auto& [option, slot] : look) choices.push_back(slot.choice);
            std::sort(choices.begin(), choices.end());
            return choices;
        };
        // Takes out the entries that lack a choice they need, judged against the look as it stands.
        const auto dropUnmet = [&] {
            const std::vector<uint32_t> choices = present();
            bool dropped = false;
            for (auto it = look.begin(); it != look.end();)
            {
                const WXL_RuleVerdict verdict = EntryVerdict(*t, who, it->first, it->second.choice, &choices);
                if (verdict.rule == WXL_RULE_ACCEPTED)
                {
                    ++it;
                    continue;
                }
                if (it->second.given >= 0) given[it->second.given].verdict = verdict;
                it = look.erase(it);
                dropped = true;
            }
            return dropped;
        };

        // An option without a choice takes its first offered one in the look so far; then an entry that lacks a
        // choice it needs leaves, and its option is offered again. A given entry or a byte's choice taken out does
        // not come back; the rounds are counted all the same (a choice put back may bar another).
        for (size_t round = 0, rounds = options->size() * 2 + 4; round < rounds; ++round)
        {
            bool changed = false;
            for (const wdc5::Row* option : *options)
            {
                if (look.count(option->id) || OptionVerdict(*t, who, option->id).rule) continue;
                const RowList* choices = RowsOf(t->choicesByOption, option->id);
                if (!choices) continue;
                const std::vector<uint32_t> around = present();
                for (const wdc5::Row* choice : *choices)
                {
                    std::vector<uint32_t> with = around;
                    with.insert(std::upper_bound(with.begin(), with.end(), choice->id), choice->id);
                    if (EntryVerdict(*t, who, option->id, choice->id, &with).rule) continue;
                    look[option->id] = {choice->id, -1};
                    changed = true;
                    break;
                }
            }
            changed = dropUnmet() || changed;
            if (!changed) break;
        }
        // Whatever the rounds left: nothing stays that the rule refuses.
        while (dropUnmet()) {}

        uint32_t n = 0;
        for (const wdc5::Row* option : *options)
            if (const auto it = look.find(option->id); it != look.end())
            {
                if (out && n < capacity) out[n] = {option->id, it->second.choice, Verdict(WXL_RULE_ACCEPTED)};
                ++n;
            }
        return n;
    }
}
