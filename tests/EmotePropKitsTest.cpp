// SPDX-License-Identifier: GPL-3.0-or-later
// The emotes' prop kits on an export: the kits of its spell_visual_kits no visual reaches are made
// (RetailLoneKits) as kits that last on a unit, their attaches as retail names them. An attach's retail Scale has no
// field in the client's attach, so the attach points to an effect name that carries it: the name itself when every
// attach naming it agrees and nothing else uses it, else a copy of the name with a new id. In 12.1.7 the crate's,
// the barrel's and the tray's kits (84024, 84020, 100915) are the state kits of visuals 67300, 67295 and 78857 and
// their names are shared with other attaches, so their attaches point to copies at 0.5, 0.6 and 0.5; the banner toy's
// lone kit (130787, name 36541 at 0.6) is the case that needs no copy. The test follows each attach's effect name id.
//
// WXL_DB2_EXPORT_DIR: an export's dbfilesclient folder (deploy_client\assets\.staging\dbfilesclient). Skipped (77)
// without it, or when the export holds none of these kits.

#include "schemas/spellvisual/SpellVisuals.hpp"

#include "Check.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    using namespace wxl_db2;
    using namespace wxl_db2::client;
    using spellvisual::RetailTables;
    using test::Check;
    namespace fs = std::filesystem;

    std::string Lower(std::string s)
    {
        for (char& c : s)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::vector<uint8_t> FileIn(const char* dir, const std::string& name)
    {
        std::error_code ec;
        for (const auto& e : fs::directory_iterator(dir, ec))
            if (Lower(e.path().filename().string()) == name)
            {
                std::ifstream in(e.path(), std::ios::binary);
                return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
            }
        return {};
    }

    bool ModelName(uint32_t id, char* out, uint32_t size)
    {
        std::snprintf(out, size, "fdid\\%u.m2", id);
        return false;
    }

    template <class R>
    const R* Find(const std::vector<R>& rows, int32_t id)
    {
        for (const R& r : rows)
            if (r.m_id == id)
                return &r;
        return nullptr;
    }

    bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

    /// The model path of the made name `id`; "" when none is made.
    std::string PathOf(const spellvisual::Built& b, int32_t id)
    {
        for (size_t i = 0; i < b.names.size(); ++i)
            if (b.names[i].m_id == id)
                return b.paths[i];
        return {};
    }

    struct Prop
    {
        int32_t kit, attach, attachment, name;
        float scale;   // what the attach's effect name carries: the name's Scale times the attach's
        const char* what;
    };
    // Emotes.db2 12.1.7 SpellVisualKitID and the "8.0 ... New Anim" spells' state kits (spellvisualkit*.db2 12.1.7).
    constexpr Prop kProps[] = {
        {29521, 17577, 22, 8860, 1.0f, "483 STATE_READ, 762, 744: the scroll"},
        {41419, 28273, 22, 8860, 1.0f, "588 STATE_READ_AND_TALK: the scroll"},
        {20941, 9642, 22, 8860, 1.0f, "616 STATE_READ_AND_SIT: the scroll"},
        {87335, 352400, 22, 8860, 1.0f, "715 STATE_READ_AND_SIT_CHAIR_MED: the scroll"},
        {87008, 351968, 22, 30857, 1.0f, "887 STATE_WAHAMMERLOOP: the hammer"},
        {87008, 352833, 21, 30858, 1.0f, "887 STATE_WAHAMMERLOOP: the nail"},
        {84024, 348412, 22, 30385, 0.5f, "8.0 Carry Crate New Anim: the crate"},
        {84020, 347243, 22, 30577, 0.6f, "8.0 Carry Barrel New Anim: the barrel"},
        {84021, 347244, 22, 30386, 1.0f, "8.0 Carry Sack New Anim: the sack"},
        {84869, 348742, 22, 30441, 1.0f, "8.0 Wheelbarrow New Anim: the wheelbarrow"},
        // wxl-modern-m2's role table: one retail kit per role.
        {37129, 24021, 1, 17821, 1.0f, "Hammer Hold Aura: the hammer (173)"},
        {97615, 366235, 1, 171, 1.0f, "Cosmetic - Vulpera Mining: the mining pick (233)"},
        {245827, 592278, 1, 50145, 1.0f, "the lumber axe (234)"},
        {16419, 6005, 22, 3367, 1.0f, "Drunken Singing Worgen Pirate: the foaming mug (418, 751)"},
        {46964, 32648, 1, 21600, 1.0f, "Grabbing the Fishing Rod: the rod (379)"},
        {84023, 347245, 22, 30856, 1.0f, "Scrubbing Floor: the brush (722)"},
        {100915, 372458, 22, 32759, 0.5f, "Carry Drink Tray: the tray (1058)"},
        {17867, 6921, 1, 5355, 0.5f, "Holding Loot: the sack (1071)"},
        {195879, 524386, 1, 45109, 1.0f, "Earthen - Shovel: the shovel (1024)"},
        // Emote 1050 STATE_WORK_HERBALISM (SYCTHE): its own kit (Emotes.SpellVisualKitID).
        {211857, 546729, 1, 43731, 1.0f, "1050 STATE_WORK_HERBALISM: the scythe"},
        // A lone kit no visual reaches whose attach is scaled: its name takes the attach's 0.6.
        {130787, 414213, 22, 36541, 0.6f, "the covenant banner toy: the banner"},
    };
}

int main()
{
    const char* dir = std::getenv("WXL_DB2_EXPORT_DIR");
    if (!dir || !*dir || FileIn(dir, "spellvisualkit.db2").empty())
    {
        std::printf("skipped: set WXL_DB2_EXPORT_DIR (an export's dbfilesclient folder)\n");
        return 77;
    }
    std::vector<uint8_t> files[RetailTables::Count];
    for (int i = 0; i < RetailTables::Count; ++i)
        files[i] = FileIn(dir, RetailTables::FileName(static_cast<RetailTables::Index>(i)));
    RetailTables t;
    std::string error;
    Check(t.LoadBytes(files, &error), ("the export's visual tables decode " + error).c_str());
    if (!t[RetailTables::Kit].Find(84024))
    {
        std::printf("skipped: the export holds no prop kit\n");
        return 77;
    }
    spellvisual::Built b;
    spellvisual::Build(t, &ModelName, b);
    std::printf("     %zu visuals, %zu kits (%u lone), %zu attaches, %zu names (%u given their attaches' scale, %u copies "
                "for attaches of another scale, %u attaches left unscaled)\n", b.visuals.size(), b.kits.size(),
                b.lost.loneKits, b.attaches.size(), b.names.size(), b.lost.foldedNames, b.lost.scaleCopies,
                b.lost.unscaledAttaches);
    // The ids of the copies are past every id of the retail name table.
    uint32_t highestName = 0;
    for (const wdc5::Row& r : t[RetailTables::EffectName].Rows())
        highestName = std::max(highestName, r.id);
    for (const Prop& p : kProps)
    {
        const SpellVisualKitModelAttachRec* a = Find(b.attaches, p.attach);
        const int32_t nameId = a ? a->m_spellVisualEffectNameID : 0;
        const SpellVisualEffectNameRec* n = Find(b.names, nameId);
        const SpellVisualEffectNameRec* original = Find(b.names, p.name);
        std::printf("     kit %d attach %d: %s; name %d (the attach's: %d) scale %.3f (%.3f..%.3f)\n", p.kit, p.attach,
                    p.what, p.name, nameId, n ? n->m_scale : -1.0f, n ? n->m_minAllowedScale : -1.0f,
                    n ? n->m_maxAllowedScale : -1.0f);
        Check(Find(b.kits, p.kit) && a && a->m_parentSpellVisualKitID == p.kit && a->m_attachmentID == p.attachment,
              (std::string(p.what) + ": its kit made, the attach on its attachment").c_str());
        // The attach's effect name: the original or a copy of it (same model), carrying the attach's scale.
        Check(n && original && (nameId == p.name || (nameId > static_cast<int32_t>(highestName) &&
                                                      PathOf(b, nameId) == PathOf(b, p.name))),
              (std::string(p.what) + ": its effect name the original or a copy of it, past the table's ids").c_str());
        Check(n && Near(n->m_scale, p.scale), (std::string(p.what) + ": its effect name at the attach's scale").c_str());
        // The scale window moves with the scale: Min/MaxAllowedScale multiplied by the same factor.
        Check(n && original && original->m_scale > 0.0f &&
                  Near(n->m_minAllowedScale, original->m_minAllowedScale * (n->m_scale / original->m_scale)) &&
                  Near(n->m_maxAllowedScale, original->m_maxAllowedScale * (n->m_scale / original->m_scale)),
              (std::string(p.what) + ": its effect name's allowed scales multiplied too").c_str());
    }
    spellvisual::Options off;
    off.loneKits = false;
    spellvisual::Built none;
    spellvisual::Build(t, &ModelName, none, off);
    // 211857 and 130787 are lone in 12.1.7 (no visual reaches them); 84024 is a visual's state kit, made either way.
    Check(!Find(none.kits, 211857) && !Find(none.attaches, 546729) && !Find(none.kits, 130787) && !Find(none.attaches, 414213),
          "RetailLoneKits off: no lone prop kit");
    return test::Result();
}
