// SPDX-License-Identifier: GPL-3.0-or-later
// The services this extension publishes; each function publishes one table the SDK declares (wxl/abi/).

#pragma once

#include <wxl/abi/Light.h>

namespace wxl_db2
{
    /// The wxl.light table PublishLight offers (src/services/LightService.cpp), for the tests.
    const WXL_LightApi& LightEntry();

    void PublishDb2();        // wxl.db2, wxl/abi/Db2.h
    void PublishFdid();       // wxl.fdid, wxl/abi/Fdid.h
    void PublishLight();      // wxl.light, wxl/abi/Light.h
    void PublishModelData();  // wxl.modeldata, wxl/abi/ModelData.h
    void PublishAppearance(); // wxl.appearance, wxl/abi/Appearance.h
    void PublishSound();      // wxl.sound, wxl/abi/Sound.h
}
