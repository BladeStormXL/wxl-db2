// SPDX-License-Identifier: GPL-3.0-or-later
// Who may take a choice (Rules.cpp), for the other appearance sources: the verdict of one option or one entry.

#pragma once

#include "AppearanceTables.hpp"

#include <unordered_map>
#include <vector>

namespace wxl_db2::appearance
{
    /// The character a rule is asked for: its race, its class (0: none, every requirement naming classes refuses)
    /// and its race and sex's ChrModel (0: none).
    struct Character
    {
        uint32_t race = 0, classId = 0, chrModel = 0;
    };

    /// Whether a requirement's ClassMask (a class's bit 1 << (class - 1)) takes a class: the classless class
    /// (SetClasslessClass) is asked as its stand-in class, or passes every mask with the stand-in 0; class 0 and a class
    /// past 32 never.
    bool ClassMaskTakes(uint32_t classMask, uint32_t classId);

    /// The classless class a data patch adds (0: none) and the class whose bit stands for it in a requirement's
    /// ClassMask (0: every mask takes it). The requirement's other conditions (race, ReqType, what is to be earned, the
    /// choices it needs) still apply.
    void SetClasslessClass(uint32_t classId, uint32_t standIn);
    uint32_t ClasslessClass();
    uint32_t ClasslessStandIn();

    /// Everything unlocked: a requirement's class mask, race mask and what is to be earned no longer refuse (ReqType's
    /// player bit, a requirement without a row and the choices a requirement needs still do). Off by default.
    void SetUnlockAll(bool on);
    bool UnlockAll();

    /// The ChrModel of a race and sex, 0 when none.
    uint32_t ModelOf(const AppearanceTables& t, uint32_t chrRaceId, uint32_t sex);

    /// The option a choice belongs to, 0 when the choice (or its option) has no row.
    uint32_t OwnOption(const AppearanceTables& t, uint32_t choiceId);

    /// Whether an option is open to a character (WXL_AppearanceApi::RuleForOption).
    WXL_RuleVerdict OptionVerdict(const AppearanceTables& t, const Character& who, uint32_t optionId);

    /// Whether an entry may stand: its option, the choice, its requirement, and the choices it needs among `present`
    /// (the list's choice ids, sorted; null: not asked).
    WXL_RuleVerdict EntryVerdict(const AppearanceTables& t, const Character& who, uint32_t optionId, uint32_t choiceId,
                                 const std::vector<uint32_t>* present);

    /// A look's choice ids but those of one option's entries, sorted.
    std::vector<uint32_t> LookWithout(const AppearanceTables& t, const WXL_RuledChoice* look, uint32_t lookCount, uint32_t optionId);

    /// The choices the client's five appearance bytes name, by option (Choices.cpp; null bytes: none).
    void ChoicesOfBytes(const AppearanceTables& t, uint32_t chrRaceId, uint32_t sex, const uint8_t* legacyBytes,
                        const RowList& options, std::unordered_map<uint32_t, uint32_t>& chosen);
}
