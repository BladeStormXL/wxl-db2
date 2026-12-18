// SPDX-License-Identifier: GPL-3.0-or-later
// The extension's entry: the native table loads, its services and the per-frame light refresh.

#include "Db2Settings.settings.hpp"
#include "names/PackNames.hpp"
#include "native/Install.hpp"
#include "schemas/appearance/Rules.hpp"
#include "schemas/light/LightStore.hpp"
#include "services/Services.hpp"
#include "table/Db2Table.hpp"
#include "table/TableLocale.hpp"

#include "wxl/wxl.hpp"

using namespace wxl;

namespace
{
    void LogTexts(bool warning, const char* text)
    {
        if (warning)
            Log::Warn("{}", text);
        else
            Log::Info("{}", text);
    }

    // One line a table the services and the wrapped loads decode (wxl.db2, lighting, appearance, sound kits...): its
    // file read through the client and its decoding, before the line of what was made from it.
    void LogTableTime(const wxl_db2::LoadTime& t)
    {
        if (t.loaded)
            Log::Info("time: {}: read in {:.2f} ms, decoded in {:.2f} ms ({} rows, {} bytes)", t.path, t.readMs, t.decodeMs,
                      t.rows, t.fileBytes);
        else
            Log::Info("time: {}: read in {:.2f} ms, decoded in {:.2f} ms, not loaded", t.path, t.readMs, t.decodeMs);
    }
}

class Db2 : public Extension
{
    Settings<Db2Settings> m_settings;

    void OnStart() override
    {
        m_settings.Start();
        // Before any table load: the locale itself is read at the first one (the client sets it after the archives open).
        wxl_db2::locale::Configure(m_settings.Values().LocalizedTables, &LogTexts);
        wxl_db2::SetLoadTimeLog(&LogTableTime);
        wxl_db2::InstallNative(m_settings.Values());
        wxl_db2::names::SetListfileFallback(m_settings.Values().ListfileFallback);
        wxl_db2::appearance::SetClasslessClass(uint32_t(m_settings.Values().CustomizationClasslessClass),
                                               uint32_t(m_settings.Values().CustomizationClasslessStandIn));
        if (wxl_db2::appearance::ClasslessClass() && wxl_db2::appearance::ClasslessStandIn())
            Log::Info("customization: class {} takes class {}'s customization (settings CustomizationClasslessClass, CustomizationClasslessStandIn)",
                      wxl_db2::appearance::ClasslessClass(), wxl_db2::appearance::ClasslessStandIn());
        else if (wxl_db2::appearance::ClasslessClass())
            Log::Info("customization: class {} takes every requirement's class mask (setting CustomizationClasslessClass, "
                      "CustomizationClasslessStandIn 0)",
                      wxl_db2::appearance::ClasslessClass());
        wxl_db2::appearance::SetUnlockAll(m_settings.Values().CustomizationUnlockAll);
        if (wxl_db2::appearance::UnlockAll())
            Log::Info("customization: every choice a retail player can have is open to every character: no class, race or earned "
                      "condition (setting CustomizationUnlockAll)");
        wxl_db2::PublishDb2();
        wxl_db2::PublishFdid();
        wxl_db2::PublishLight();
        wxl_db2::PublishModelData();
        wxl_db2::PublishAppearance();
        wxl_db2::PublishSound();
        wxl_db2::light::InstallRefresh();
        Log::Info("DB2 table service + FileDataID resolver + lighting tables + ModelFileData"
                  " + appearance recipes + sound kits published");
    }
};

Export<Db2> extension;
