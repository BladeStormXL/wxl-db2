// SPDX-License-Identifier: GPL-3.0-or-later
// A character's choices and geosets on real tables: WXL_DB2_APPEARANCE_DIR names a folder holding DBFilesClient\ with
// the character tables (a deployment's db patch), or that DBFilesClient folder itself; skipped without. Goblins (race 9): the client's appearance bytes
// through ChrCustomizationConversion, a death knight's eyes, earrings that need their ears, the first allowed choices
// of a display without them, and each recipe's governed geosets.

#include "AppearanceRoot.hpp"
#include "Check.hpp"

#include "schemas/appearance/AppearanceStore.hpp"
#include "schemas/appearance/Rules.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace
{
    using test::Check;
    namespace app = wxl_db2::appearance;

    std::vector<uint32_t> Resolve(uint32_t race, uint32_t sex, uint32_t cls, const uint8_t* bytes,
                                  std::vector<uint32_t> extra = {})
    {
        uint32_t out[64];
        const uint32_t n = app::ResolveChoices(race, sex, cls, bytes, extra.data(), static_cast<uint32_t>(extra.size()), out, 64);
        return {out, out + n};
    }

    /// ResolveGivenChoices: the look, the given choices' fates written back.
    std::vector<uint32_t> Given(uint32_t race, uint32_t sex, uint32_t cls, const uint8_t* bytes, std::vector<WXL_GivenChoice>& given)
    {
        uint32_t out[64];
        const uint32_t n = app::ResolveGivenChoices(race, sex, cls, bytes, given.data(), static_cast<uint32_t>(given.size()), out, 64);
        return {out, out + n};
    }

    std::vector<WXL_GivenChoice> Choices(std::initializer_list<uint32_t> ids)
    {
        std::vector<WXL_GivenChoice> v;
        for (uint32_t id : ids) v.push_back({0, id, 99, 99});
        return v;
    }

    bool Has(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }
    bool Has16(const std::vector<uint16_t>& v, uint16_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }

    /// The values an appearance byte may take, as text: "9 (0-8)", "13 (0-9 12-14)", "0".
    std::string Values(uint32_t race, uint32_t sex, uint32_t cls, uint32_t byte)
    {
        uint8_t v[256];
        const uint32_t n = app::LegacyValues(race, sex, cls, byte, v, 256);
        std::string text = std::to_string(n);
        for (uint32_t i = 0; i < n;)
        {
            uint32_t j = i;
            while (j + 1 < n && v[j + 1] == v[j] + 1) ++j;
            text += (i ? " " : " (") + std::to_string(v[i]) + (j > i ? "-" + std::to_string(v[j]) : "");
            i = j + 1;
        }
        return n ? text + ")" : text;
    }

    /// A race, sex and class's five bytes: "skin ..., face ..., hair ..., colour ..., facial ...".
    std::string Bytes(uint32_t race, uint32_t sex, uint32_t cls)
    {
        return "skin " + Values(race, sex, cls, 0) + ", face " + Values(race, sex, cls, 1) + ", hair " + Values(race, sex, cls, 2) +
               ", colour " + Values(race, sex, cls, 3) + ", facial " + Values(race, sex, cls, 4);
    }

    void Print(const char* what, uint32_t race, uint32_t sex, const std::vector<uint32_t>& choices)
    {
        app::Recipe r;
        app::BuildForCharacter(race, sex, choices.data(), static_cast<uint32_t>(choices.size()), r);
        std::printf("%s: %zu choices:", what, choices.size());
        for (uint32_t c : choices)
            std::printf(" %u(%s)", c, app::ChoiceName(c) ? app::ChoiceName(c) : "?");
        std::printf("\n  shown:");
        for (uint16_t g : r.geosets)
            std::printf(" %u", g);
        std::printf("\n  governed: %zu\n", r.governed.size());
    }
}

int main()
{
    const char* dir = std::getenv("WXL_DB2_APPEARANCE_DIR");
    if (!dir || !*dir)
    {
        std::printf("no WXL_DB2_APPEARANCE_DIR: skipped\n");
        return 77;
    }
    const std::filesystem::path root = test::AppearanceRoot(dir);
    if (root.empty())
    {
        std::printf("skipped: WXL_DB2_APPEARANCE_DIR holds no DBFilesClient\\ with chrcustomizationchoice.db2\n");
        return 77;
    }
    std::filesystem::current_path(root);
    Check(app::Status().loaded, "the appearance tables load");
    if (!app::Status().loaded)
        std::printf("  %s\n", app::Status().error.c_str());
    Check(app::Status().conversions > 0 && app::Status().reqs > 0 && app::Status().reqChoices > 0,
          "the conversion and requirement tables load");

    // goblin male: ChrModel 17; female 18 (ChrRaceXChrModel).
    Check(app::ChrModelForRace(9, 0) == 17 && app::ChrModelForRace(9, 1) == 18, "goblins are ChrModels 17 and 18");
    uint32_t race = 0, sex = 9;
    // The retail goblin models are CreatureModelData 831 and 832, which in 3.3.5 are every goblin NPC's model: the
    // delivered tables renumber them 32001 and 32002 (displays 6894 and 6895: 200001 and 200002), so that the 3.3.5
    // goblins keep their own model and no ChrModel.
    Check(app::ChrModelForCreatureModel(32001, race, sex) == 17 && race == 9 && sex == 0, "CreatureModelData 32001 is ChrModel 17");
    Check(app::ChrModelForCreatureModel(32002, race, sex) == 18 && race == 9 && sex == 1, "CreatureModelData 32002 is ChrModel 18");
    Check(app::ChrModelForCreatureModel(831, race, sex) == 0 && app::ChrModelForCreatureModel(832, race, sex) == 0,
          "CreatureModelData 831 and 832 (the 3.3.5 goblins) are no ChrModel");
    Check(app::DisplayForChrModel(17) == 200001 && app::DisplayForChrModel(18) == 200002,
          "the goblin ChrModels are drawn with displays 200001 and 200002");
    // The retail player displays (ChrModel.DisplayID): the human woman's 56658 (ChrModel 2), the dwarf man's 49242.
    Check(app::DisplayForChrModel(app::ChrModelForRace(1, 1)) == 56658, "the human woman's ChrModel is drawn with display 56658");
    Check(app::DisplayForChrModel(app::ChrModelForRace(3, 0)) == 49242, "the dwarf man's ChrModel is drawn with display 49242");
    Check(app::DisplayForChrModel(0) == 0, "no display for an unknown ChrModel");

    // No bytes: one choice per option, the first allowed: hair Topknot (1456), no earrings (9153), no nose ring (9166).
    const std::vector<uint32_t> none = Resolve(9, 0, 0, nullptr);
    Print("male, no bytes", 9, 0, none);
    // 13 options; Eye Style's choices are all of a requirement not offered at creation (ReqType 2): left without.
    Check(none.size() == 12, "a choice for each option offered at creation (12 of 13)");
    Check(Has(none, 1456) && Has(none, 9153) && Has(none, 9166), "the first allowed: Topknot, no earrings, no nose ring");

    // Bytes (skin 0, face 0, hair style 0, hair colour 0, facial hair 0): the conversion's choices.
    const uint8_t zero[5] = {0, 0, 0, 0, 0};
    const std::vector<uint32_t> fromBytes = Resolve(9, 0, 0, zero);
    Print("male, bytes 0", 9, 0, fromBytes);
    Check(Has(fromBytes, 1426), "skin byte 0 -> Skin Color 1426 (conversion 1376)");
    Check(Has(fromBytes, 1488), "facial hair byte 0 -> Ears 'Sharp' 1488");

    // A death knight: the Eye Color choice kept for class 6 (5676: geosets 1701 and 5100).
    const std::vector<uint32_t> dk = Resolve(9, 0, 6, zero);
    Print("male death knight", 9, 0, dk);
    Check(Has(dk, 5676), "a death knight takes the eyes kept for its class");
    // Its face: the converted one (1446) is of every class but death knights (ClassMask 32735): the first allowed, 1451.
    Check(Has(dk, 1451) && !Has(dk, 1446), "and a face its requirement allows it");
    app::Recipe r;
    app::BuildForCharacter(9, 0, dk.data(), static_cast<uint32_t>(dk.size()), r);
    Check(Has16(r.geosets, 1701) && Has16(r.governed, 1702) && Has16(r.governed, 5100), "its glow shown, the other eyes governed");

    // Earrings "Studs" (9158) need the ears 'Sharp' (1488); with 'Round' (1489) they are put back to none.
    const std::vector<uint32_t> studs = Resolve(9, 0, 0, zero, {1489, 9158});
    Check(Has(studs, 1489) && !Has(studs, 9158) && Has(studs, 9153), "earrings that need other ears put back to none");
    const std::vector<uint32_t> studsSharp = Resolve(9, 0, 0, zero, {1488, 9158});
    Check(Has(studsSharp, 9158), "earrings kept with the ears they need");

    // Governed: the hair style option governs every hair geoset; a style shows one.
    app::BuildForCharacter(9, 0, fromBytes.data(), static_cast<uint32_t>(fromBytes.size()), r);
    Check(Has16(r.governed, 2) && Has16(r.governed, 22) && Has16(r.governed, 4001) && Has16(r.governed, 3508),
          "hair, chin and earrings geosets governed");

    // A creature display of geoset data: gnoll2.m2's 122080, one geoset of each of its 13 groups.
    app::Recipe creature;
    if (app::BuildForCreature(122080, creature))
    {
        std::vector<uint16_t> g = creature.geosets;
        std::sort(g.begin(), g.end());
        const std::vector<uint16_t> want = {102, 202, 303, 401, 502, 605, 702, 802, 903, 1001, 1102, 1201, 1302};
        Check(g == want, "display 122080's geosets: group GeosetIndex + 1 at GeosetValue");
    }

    // An NPC's look (CreatureDisplayInfoOption, when the set holds it): extra 156939 names a goblin male's 13 choices,
    // kept as they are; then the deployed HD NPCs' extras, each checked only in a set of its race (a full retail one).
    if (app::Status().displayOptions > 0)
    {
        const struct { uint32_t extra, race, sex; } npcs[] = {
            {156939, 9, 0}, {157680, 1, 0}, {157681, 1, 1}, {157682, 8, 0}, {157683, 8, 1}, {157979, 2, 0}, {157980, 2, 1},
        };
        for (const auto& e : npcs)
        {
            if (!app::ChrModelForRace(e.race, e.sex))
                continue;
            uint32_t named[64], out[64], namedCount = 0;
            const uint32_t m = std::min<uint32_t>(app::ExtraChoices(e.extra, named, 64), 64);
            const uint32_t k = app::ResolveExtraChoices(e.extra, e.race, e.sex, 0, out, 64, &namedCount);
            const std::vector<uint32_t> look(out, out + k);
            char what[64];
            std::snprintf(what, sizeof what, "extra %u (race %u sex %u, %u named)", e.extra, e.race, e.sex, namedCount);
            Print(what, e.race, e.sex, look);
            if (e.extra == 156939) Check(m == 13 && namedCount == 13, "extra 156939 names 13 choices");
            Check(m > 0 && k >= m, "an NPC's extra row gives a choice per option it names, at least");
            Check(std::all_of(named, named + m, [&](uint32_t c) { return Has(look, c); }), "and every one kept as it is");
            app::Recipe rec;
            Check(app::BuildForCharacter(e.race, e.sex, look.data(), k, rec) && !rec.geosets.empty(), "its recipe builds");
        }
        uint32_t out[64], namedCount = 7;
        Check(app::ResolveExtraChoices(1, 9, 0, 0, out, 64, &namedCount) == 0 && namedCount == 0,
              "an extra row of no option names nothing (the bytes' way)");
    }

    for (uint32_t s = 0; s < 2; ++s)
    {
        const std::vector<uint32_t> c = Resolve(9, s, 0, nullptr);
        Print(s ? "female, no bytes" : "male, no bytes (again)", 9, s, c);
    }

    // What a look names beside its recipe (ExtrasForCharacter), when the set holds the races and the three tables
    // (ChrCustomizationBoneSet, ChrCustItemGeoModify, ChrCustomizationCondModel).
    {
        app::Extras extras;
        // A goblin: geosets and materials only, no bone set (the race has none).
        const std::vector<uint32_t> goblin = Resolve(9, 0, 0, nullptr);
        Check(app::ExtrasForCharacter(9, 0, goblin.data(), static_cast<uint32_t>(goblin.size()), extras), "a goblin's extras build");
        Check(extras.elements[WXL_ELEMENT_GEOSET] > 0 && extras.elements[WXL_ELEMENT_MATERIAL] > 0 &&
                  extras.elements[WXL_ELEMENT_BONE_SET] == 0 && extras.boneSets.empty() && !extras.condModelCreatureModelDataId,
              "a goblin names geosets and materials, no bone set, no model");
        Check(!app::ExtrasForCharacter(250, 0, goblin.data(), 1, extras), "no extras for a race of no ChrModel");

        if (app::Status().boneSets && app::ChrModelForRace(3, 0))
        {
            // A dwarf man of no bytes: his first face's bone set, a file of dwarfmale_hd.m2 (FileDataID 878772).
            const std::vector<uint32_t> dwarf = Resolve(3, 0, 0, nullptr);
            Check(app::ExtrasForCharacter(3, 0, dwarf.data(), static_cast<uint32_t>(dwarf.size()), extras), "a dwarf's extras build");
            std::printf("dwarf man, no bytes: %u bone set element(s), %zu named", extras.elements[WXL_ELEMENT_BONE_SET], extras.boneSets.size());
            for (const WXL_BoneSet& b : extras.boneSets)
                std::printf(" (file %u, model %u, choice %u)", b.boneFileDataId, b.modelFileDataId, b.choiceId);
            std::printf("\n");
            Check(extras.elements[WXL_ELEMENT_BONE_SET] == 1 && extras.boneSets.size() == 1 && extras.missingRows == 0,
                  "a dwarf's face names one bone set");
            Check(!extras.boneSets.empty() && extras.boneSets[0].modelFileDataId == 878772 && extras.boneSets[0].boneFileDataId &&
                      Has(dwarf, extras.boneSets[0].choiceId),
                  "of dwarfmale_hd.m2, by a choice of the look");
        }
        if (app::Status().boneSets && app::Status().condModels && app::ChrModelForRace(2, 0))
        {
            // An orc man: each face has a bone set for the hunched model and one for the upright one, by the Upright
            // option's choice (438 Hunched, 439 Upright: the conditional model, CreatureModelData 10882).
            std::vector<uint32_t> orc = Resolve(2, 0, 0, nullptr);
            Check(Has(orc, 438) && !Has(orc, 439), "an orc of no bytes is hunched");
            Check(app::ExtrasForCharacter(2, 0, orc.data(), static_cast<uint32_t>(orc.size()), extras), "an orc's extras build");
            Check(extras.boneSets.size() == 1 && extras.boneSets[0].modelFileDataId == 917116 && !extras.condModelCreatureModelDataId,
                  "hunched: one bone set, of orcmale_hd.m2, no other model");
            const uint32_t hunchedFile = extras.boneSets.empty() ? 0 : extras.boneSets[0].boneFileDataId;
            std::replace(orc.begin(), orc.end(), 438u, 439u);
            Check(app::ExtrasForCharacter(2, 0, orc.data(), static_cast<uint32_t>(orc.size()), extras), "an upright orc's extras build");
            Check(extras.boneSets.size() == 1 && extras.boneSets[0].modelFileDataId == 1968587 &&
                      extras.boneSets[0].boneFileDataId != hunchedFile,
                  "upright: the same face's other bone set, of orcmaleupright.m2");
            Check(extras.elements[WXL_ELEMENT_COND_MODEL] == 1 && extras.condModelCreatureModelDataId == 10882,
                  "upright: the conditional model 10882");
            std::printf("upright orc: model data %u, file %u\n", extras.condModelCreatureModelDataId, extras.condModelFileDataId);
        }
        if (app::Status().itemGeoModifies && app::ChrModelForRace(5, 0))
        {
            // An undead man: Skin Type Bony (6527, the first) changes no item geoset; Mottled (6528) changes the
            // cloak's (group 15) values 2 to 10 into 11 to 19.
            std::vector<uint32_t> undead = Resolve(5, 0, 0, nullptr);
            Check(Has(undead, 6527), "an undead of no bytes is bony");
            Check(app::ExtrasForCharacter(5, 0, undead.data(), static_cast<uint32_t>(undead.size()), extras) &&
                      extras.itemGeoModifies.empty(),
                  "bony: no item geoset change");
            std::replace(undead.begin(), undead.end(), 6527u, 6528u);
            Check(app::ExtrasForCharacter(5, 0, undead.data(), static_cast<uint32_t>(undead.size()), extras) &&
                      extras.itemGeoModifies.size() == 9 && extras.elements[WXL_ELEMENT_ITEM_GEO_MODIFY] == 9,
                  "mottled: nine item geoset changes");
            bool cloak = !extras.itemGeoModifies.empty();
            for (const WXL_ItemGeoModify& change : extras.itemGeoModifies)
                cloak = cloak && change.geosetType == 15 && change.replacement == change.original + 9;
            Check(cloak, "each the cloak's value n shown as n + 9");
        }
    }

    // A blood elf man's demon hunter blindfold (option 118, Flame 1721: the model 7760203 attached) is textured by a
    // material of the demon hunter's eye colours alone (element 205333 with eyes 7641: material 104984, resource
    // 1104896; 205334 with eyes 62819: 104985, resource 1104895; texture type 9). Everything unlocked, other eyes (6568)
    // take the first; locked, they take none (the pair cannot be chosen); the demon hunter's blue eyes keep theirs.
    if (app::ChrModelForRace(10, 0) == 19 && app::ChoiceName(1721) && app::ChoiceName(6568))
    {
        auto blindfold = [](uint32_t eyes, uint32_t& resource, size_t& attached) {
            const uint32_t look[] = {1721, eyes};
            app::Recipe r;
            app::BuildForCharacter(10, 0, look, 2, r);
            resource = 0;
            for (const WXL_TextureLayer& l : r.layers)
                if (l.textureType == 9) resource = resource ? 0xFFFFFFFFu : l.materialResourceId;
            attached = r.attached.size();
        };
        uint32_t resource = 0;
        size_t attached = 0;
        blindfold(6568, resource, attached);
        Check(attached == 1 && resource == 0, "locked: a blindfold with other eyes paints no texture of type 9");
        app::SetUnlockAll(true);
        blindfold(6568, resource, attached);
        Check(attached == 1 && resource == 1104896, "unlocked: a blindfold with other eyes takes the fel green eyes' texture");
        blindfold(62819, resource, attached);
        Check(resource == 1104895, "unlocked: with the demon hunter's blue eyes, their own texture alone");
        app::SetUnlockAll(false);
    }

    // The values the client's five appearance bytes may take (LegacyValues): the conversion's, less those whose choices
    // a new player of the class may not take. Counted on the deployed tables by an independent reader (Tools\python
    // db2 with the same rule): goblins, whose skins 9 to 11 and faces past the first half are a death knight's and
    // skins 12 to 18 NPCs' (ReqType 2), 19 "Transmog" (ReqType 4).
    std::printf("goblin man: %s; death knight: %s\n", Bytes(9, 0, 1).c_str(), Bytes(9, 0, 6).c_str());
    std::printf("goblin woman: %s; death knight: %s\n", Bytes(9, 1, 1).c_str(), Bytes(9, 1, 6).c_str());
    Check(Bytes(9, 0, 1) == "skin 9 (0-8), face 5 (0-4), hair 19 (0-18), colour 12 (0-11), facial 25 (0-24)",
          "a goblin man's bytes: 9 skins, 5 faces, 19 hair styles, 12 colours, 25 of the ears to nose ring byte");
    Check(Bytes(9, 0, 6) == "skin 12 (0-11), face 5 (5-9), hair 19 (0-18), colour 12 (0-11), facial 25 (0-24)",
          "a goblin death knight: the 3 skins and the 5 faces kept for its class");
    Check(Bytes(9, 1, 1) == "skin 9 (0-8), face 10 (0-9), hair 17 (0-16), colour 12 (0-11), facial 25 (0-24)" &&
              Bytes(9, 1, 6) == "skin 12 (0-11), face 8 (10-17), hair 17 (0-16), colour 12 (0-11), facial 25 (0-24)",
          "a goblin woman's bytes, and a death knight's");
    {
        // Every value of every byte gives, through ResolveChoices, a look whose choices stand (none put back to
        // another): the converted choice of the byte's own option is in the look.
        uint32_t wrong = 0, looks = 0;
        for (const uint32_t cls : {1u, 6u})
            for (uint32_t sex = 0; sex < 2; ++sex)
                for (uint32_t byte = 0; byte < 5; ++byte)
                {
                    uint8_t v[256], base[5] = {};
                    for (uint32_t b = 0; b < 5; ++b) // a valid look to start from: each byte's first value
                        if (app::LegacyValues(9, sex, cls, b, v, 256)) base[b] = v[0];
                    const std::vector<uint32_t> first = Resolve(9, sex, cls, base);
                    const uint32_t n = app::LegacyValues(9, sex, cls, byte, v, 256);
                    for (uint32_t i = 1; i < n; ++i)
                    {
                        uint8_t bytes[5] = {base[0], base[1], base[2], base[3], base[4]};
                        bytes[byte] = v[i];
                        ++looks;
                        if (Resolve(9, sex, cls, bytes) == first) ++wrong;
                    }
                }
        std::printf("goblins: %u looks of one byte changed, %u the same as the first\n", looks, wrong);
        Check(looks > 200 && wrong == 0, "each value of a byte changes the goblin's choices");
    }
    Check(app::LegacyValues(9, 0, 1, 5, nullptr, 0) == 0 && app::LegacyValues(250, 0, 1, 0, nullptr, 0) == 0,
          "no value for a byte past the fifth, nor for a race of no ChrModel");
    {
        uint8_t two[2] = {0xEE, 0xEE};
        Check(app::LegacyValues(9, 0, 1, 0, two, 2) == 9 && two[0] == 0 && two[1] == 1 && app::LegacyValues(9, 0, 1, 0, nullptr, 0) == 9,
              "the count is of all the values, whatever the room given");
    }
    if (app::ChrModelForRace(37, 0))
    {
        std::printf("mechagnome man: %s; death knight: %s\n", Bytes(37, 0, 1).c_str(), Bytes(37, 0, 6).c_str());
        std::printf("mechagnome woman: %s\n", Bytes(37, 1, 1).c_str());
        Check(Bytes(37, 0, 1) == "skin 15 (0-14), face 5 (0-4), hair 7 (0-6), colour 7 (0-6), facial 6 (0-5)",
              "a mechagnome man's bytes: 15 skins, 5 faces, 7 hair styles, 7 colours, 6 facial hairs");
        Check(Bytes(37, 1, 1) == "skin 15 (0-14), face 6 (0-5), hair 8 (0-7), colour 7 (0-6), facial 0",
              "a mechagnome woman's: no facial hair byte");
        Check(Bytes(37, 0, 6) == "skin 15 (0-14), face 0, hair 7 (0-6), colour 7 (0-6), facial 6 (0-5)",
              "a mechagnome death knight has no face of before 9.0: its face byte holds no value");
    }
    if (app::ChrModelForRace(1, 0))
    {
        std::printf("human man: %s; death knight: %s\n", Bytes(1, 0, 1).c_str(), Bytes(1, 0, 6).c_str());
        Check(Bytes(1, 0, 1) == "skin 10 (0-9), face 12 (0-11), hair 17 (0-16), colour 13 (0-12), facial 9 (0-8)",
              "a human man's bytes");
        Check(Values(1, 0, 6, 0) == "13 (0-9 12-14)", "a human death knight's skins: the ten and its own three");
    }
    // Choices given for one character (ResolveGivenChoices), on a goblin man (ChrModel 17).
    {
        // None given: ResolveChoices' own look, for every value of every byte.
        uint32_t same = 0, looks = 0;
        for (const uint32_t cls : {0u, 1u, 6u})
            for (uint32_t sex = 0; sex < 2; ++sex)
                for (uint32_t byte = 0; byte < 5; ++byte)
                    for (uint32_t value = 0; value < 32; ++value)
                    {
                        uint8_t bytes[5] = {};
                        bytes[byte] = static_cast<uint8_t>(value);
                        std::vector<WXL_GivenChoice> nothing;
                        ++looks;
                        same += Given(9, sex, cls, bytes, nothing) == Resolve(9, sex, cls, bytes);
                    }
        std::vector<WXL_GivenChoice> nothing;
        same += Given(9, 0, 0, nullptr, nothing) == Resolve(9, 0, 0, nullptr);
        ++looks;
        std::printf("given choices: %u looks of none given, %u the same as ResolveChoices'\n", looks, same);
        Check(same == looks, "no given choice: the look ResolveChoices gives, byte for byte");

        // One given: its option takes it, the others keep the bytes' choices.
        auto round = Choices({1489});
        const std::vector<uint32_t> withRound = Given(9, 0, 0, zero, round);
        Check(round[0].fate == WXL_GIVEN_KEPT && round[0].shownChoice == 1489 && round[0].optionId != 0 && Has(withRound, 1489) &&
                  !Has(withRound, 1488) && Has(withRound, 1426) && withRound.size() == fromBytes.size(),
              "a given choice takes its option, its option written back, the bytes' other choices kept");

        // Earrings "Studs" (9158) need the ears 'Sharp' (1488).
        auto studsRound = Choices({1489, 9158});
        const std::vector<uint32_t> a = Given(9, 0, 0, zero, studsRound);
        Check(studsRound[0].fate == WXL_GIVEN_KEPT && studsRound[1].fate == WXL_GIVEN_NEEDS_CHOICE && studsRound[1].shownChoice == 9153 &&
                  Has(a, 9153) && !Has(a, 9158),
              "a given choice that needs another the look lacks is left out, its option at its first allowed choice");
        auto studsSharpGiven = Choices({9158, 1488});
        const std::vector<uint32_t> b = Given(9, 0, 0, zero, studsSharpGiven);
        Check(studsSharpGiven[0].fate == WXL_GIVEN_KEPT && studsSharpGiven[1].fate == WXL_GIVEN_KEPT && Has(b, 9158) && Has(b, 1488),
              "and kept with the choice it needs, in any order");

        // Who may take a choice is not asked: a face of every class but death knights (1446) given to one stays, and
        // the class's own eyes (5676) do not replace given eyes.
        auto dkFace = Choices({1446});
        const std::vector<uint32_t> c = Given(9, 0, 6, zero, dkFace);
        Check(dkFace[0].fate == WXL_GIVEN_KEPT && Has(c, 1446) && Has(c, 5676), "a given choice is not held to its class");
        const uint32_t eyeOption = [&] {
            auto probe = Choices({5676});
            Given(9, 0, 6, zero, probe);
            return probe[0].optionId;
        }();
        uint32_t otherEyes = 0;
        for (uint32_t i = 0; i < app::ChoiceCount(eyeOption) && !otherEyes; ++i)
        {
            WXL_ChrChoice e{};
            if (app::ChoiceAt(eyeOption, i, e) && e.id != 5676) otherEyes = e.id;
        }
        auto eyes = Choices({otherEyes});
        const std::vector<uint32_t> d = Given(9, 0, 6, zero, eyes);
        Check(otherEyes && eyes[0].fate == WXL_GIVEN_KEPT && Has(d, otherEyes) && !Has(d, 5676),
              "the class's own choice does not replace a given one");

        // What is left out, and why; the look then the bytes' own.
        const uint32_t womanOption = [&] {
            WXL_ChrOption o{};
            return app::OptionAt(18, 0, o) ? o.id : 0;
        }();
        WXL_ChrChoice womans{};
        app::ChoiceAt(womanOption, 0, womans);
        std::vector<WXL_GivenChoice> bad = {
            {0, 0x00FFFFFF, 99, 99},          // no such choice
            {0, womans.id, 99, 99},           // a goblin woman's
            {womanOption, 1489, 99, 99},      // ears given with another option
            {0, 1489, 99, 99},                // ears, then ears again: the last one wins
            {0, 1488, 99, 99},
        };
        const std::vector<uint32_t> e = Given(9, 0, 0, zero, bad);
        Check(bad[0].fate == WXL_GIVEN_UNKNOWN_CHOICE && bad[1].fate == WXL_GIVEN_OTHER_MODEL && bad[2].fate == WXL_GIVEN_OPTION_MISMATCH &&
                  bad[3].fate == WXL_GIVEN_DUPLICATE_OPTION && bad[4].fate == WXL_GIVEN_KEPT,
              "unknown, another model's, a wrong option, a duplicate: each left out with its reason");
        Check(womans.id && e == fromBytes, "and the look is the bytes' own");
        Check(bad[3].shownChoice == 1488 && bad[1].shownChoice == 0, "a left out choice tells what its option shows");

        // A race of no ChrModel: nothing, every given choice another model's; a null list is none given.
        auto lost = Choices({1489});
        Check(Given(250, 0, 0, zero, lost).empty() && lost[0].fate == WXL_GIVEN_OTHER_MODEL, "no ChrModel: every given choice left out");
        uint32_t out[64];
        Check(app::ResolveGivenChoices(9, 0, 0, zero, nullptr, 5, out, 64) == fromBytes.size(), "a null list is none given");
        auto judged = Choices({1489, 9158});
        Check(app::ResolveGivenChoices(9, 0, 0, zero, judged.data(), 2, nullptr, 0) == 0 && judged[1].fate == WXL_GIVEN_NEEDS_CHOICE,
              "without room for the look, the given choices are judged all the same");

        // Every choice of every option given alone: kept, or left out for a choice it needs; then some choice of
        // another option given with it keeps it. One choice an option, whatever is given.
        for (uint32_t sex = 0; sex < 2; ++sex)
        {
            const uint32_t model = app::ChrModelForRace(9, sex);
            uint32_t alone = 0, needing = 0, freed = 0, wide = 0;
            std::vector<uint32_t> all;
            for (uint32_t i = 0; i < app::OptionCount(model); ++i)
            {
                WXL_ChrOption o{};
                app::OptionAt(model, i, o);
                for (uint32_t k = 0; k < app::ChoiceCount(o.id); ++k)
                {
                    WXL_ChrChoice ch{};
                    if (app::ChoiceAt(o.id, k, ch)) all.push_back(ch.id);
                }
            }
            for (uint32_t id : all)
            {
                auto one = Choices({id});
                const std::vector<uint32_t> look = Given(9, sex, 1, zero, one);
                wide += look.size() > app::OptionCount(model);
                ++alone;
                if (one[0].fate != WXL_GIVEN_NEEDS_CHOICE) continue;
                ++needing;
                for (uint32_t with : all)
                {
                    auto two = Choices({with, id});
                    Given(9, sex, 1, zero, two);
                    if (two[0].fate == WXL_GIVEN_KEPT && two[1].fate == WXL_GIVEN_KEPT)
                    {
                        ++freed;
                        break;
                    }
                }
            }
            std::printf("goblin sex %u: %u choices given alone, %u need a choice the bytes' look lacks, %u of them kept with another "
                        "given choice\n", sex, alone, needing, freed);
            Check(alone > 100 && needing > 0 && freed == needing && wide == 0,
                  "each choice that needs another is kept once the other is given too");
        }
    }
    return test::Result();
}
