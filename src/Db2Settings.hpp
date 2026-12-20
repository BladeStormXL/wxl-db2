// SPDX-License-Identifier: GPL-3.0-or-later
// What wxl-db2 turns on (off: the client's own function). Read once at start: a change takes effect on the next launch.

#pragma once

#include <wxl/Annotate.hpp>

struct WXL_SETTINGS("Db2") Db2Settings
{
    /// The liquid types and materials, ground effects and their doodads, sound tables, creature and game object
    /// displays and emotes retail DB2 files add, when the archives hold them, beside the client's own (LiquidType,
    /// LiquidMaterial, GroundEffectTexture, GroundEffectDoodad, the sound tables, CreatureDisplayInfo,
    /// CreatureDisplayInfoExtra, CreatureModelData, GameObjectDisplayInfo, Emotes), whose rows stay as the client
    /// loads them.
    WXL_SETTING() bool NativeTables = true;

    /// With NativeTables: retail rows in CreatureDisplayInfo.db2 and CreatureModelData.db2 replace the client's rows of
    /// the same ids (preserving the client's untranslated fields such as sound and blood ids), so updated retail models
    /// exported under Blizzard's original ids appear automatically. Off: the client's own rows stay.
    WXL_SETTING() bool RetailDisplayOverrides = true;

    /// With NativeTables: the retail spell visuals the data holds (SpellVisual, SpellVisualEvent, SpellVisualKit,
    /// SpellVisualKitEffect, SpellVisualKitModelAttach, SpellVisualEffectName, SpellVisualAnim) made into the client's
    /// SpellVisual, SpellVisualKit, SpellVisualEffectName and SpellVisualKitModelAttach rows, each replacing the
    /// client's row of its id. A model attach's scale, which the client's attach has no field for, is carried by the
    /// effect name it points to: the name itself when every attach naming it agrees, else a copy with a new id.
    /// Off: the client's own spell visuals.
    WXL_SETTING() bool RetailSpellVisuals = true;

    /// With RetailSpellVisuals: each retail visual's projectile (the first row of its SpellVisualMissile set: model,
    /// sound, follow-ground, motion, attachments) and the visual flags the client reads (0x1 0x4 0x8 0x10 0x20 0x40
    /// 0x100), as the client's SpellVisual row holds them. Off: a retail visual has no projectile and no flag (a
    /// retail visual in place of the client's then loses its projectile).
    WXL_SETTING() bool RetailSpellMissiles = true;

    /// With RetailSpellVisuals: a retail kit's animation the client could not play as it is: by its AnimKit (no
    /// animation of its own) the AnimKit's first segment (AnimKitSegment, by OrderIndex), past the client's
    /// AnimationData (ids above 505) the first of its retail fallbacks the client has (AnimationData.Fallback; Stand is
    /// none), as the client's kit plays it (start and loop animation). Off: only the animations the client's
    /// AnimationData holds (a retail kit then often plays no cast animation).
    WXL_SETTING() bool RetailSpellAnimations = true;

    /// With RetailSpellVisuals: the model attaches the client would draw on the unit's feet: an origin (-1) attach a
    /// retail positioner places on an attachment of the unit (Positioner, PositionerState, PositionerStateEntry: the
    /// first state's source) goes on that attachment, without the positioner's motion or transform; an attach on the
    /// virtual attachment 56 (VirtualSpellDirected, which no model holds) goes on 38 (SpellHandDirected). Off: the
    /// attaches as retail names them.
    WXL_SETTING() bool RetailSpellAttachments = true;

    /// With RetailSpellVisuals: the moments of a retail visual the client would not play: a second kit of a moment
    /// joins the first (the client plays one kit a moment), a visual without a channel kit plays its precast kit while
    /// the spell channels (a spell the client channels and retail does not, Blizzard), a persistent area kit's first
    /// model becomes its world effect (the model the area's dynamic object draws). Off: the first kit of each moment.
    WXL_SETTING() bool RetailSpellMoments = true;

    /// With RetailSpellVisuals: the kits of the file no visual reaches made too (an export's spell_visual_kits), as kits
    /// that last on a unit: the prop kits an emote names (Emotes.SpellVisualKitID: the scroll of 483 STATE_READ, the
    /// hammer and nail of 887) or that stand for one (the crate 84024), which wxl-modern-m2 plays on a unit in that emote.
    /// Off: no kit beyond what the visuals reach (no prop then).
    WXL_SETTING() bool RetailLoneKits = true;

    /// With NativeTables: the retail weapon enchantment visuals the data holds (ItemVisuals, SpellItemEnchantment) made
    /// into the client's ItemVisualEffects (one row per retail model), ItemVisuals and SpellItemEnchantment rows: a
    /// retail visual replaces the client's of its id, an enchantment the client holds takes the retail visual, one only
    /// retail holds is added with its name and visual. Off: the client's own weapon enchantment visuals.
    WXL_SETTING() bool RetailItemVisuals = true;

    /// With RetailItemVisuals: the most particle and ribbon emitters a retail visual may hold over its five weapon
    /// attachments; a heavier one is left out (the client's row of its id stays). 0: no limit.
    WXL_SETTING(range(0, 200)) int ItemVisualMaxEmitters = 15;

    /// With NativeTables: the retail particle colours the data holds (ParticleColor.db2) joined to the client's
    /// ParticleColor, each replacing the client's row of its id, so a retail item display's ParticleColorID finds its
    /// colours (an id the table lacks paints the item's particles green). Off: the client's own ParticleColor.
    WXL_SETTING() bool RetailParticleColors = true;

    /// With NativeTables: the retail lights the data holds (Light.db2, LightParams.db2, LightSkybox.db2) joined to the
    /// client's Light, LightParams and LightSkybox, after the client turned its own lights into game coordinates: the
    /// Light rows of the maps its Light.dbc lights none of (a row a retail zone light names gets no sphere, its falloffs
    /// 0), their LightParams sets and skyboxes, each only where the client lacks the id. Off: the client's own lights; a
    /// retail map then gets the client's default light.
    WXL_SETTING() bool RetailLights = true;

    /// With NativeTables: the races the data's chrraces.db2 holds and the client's ChrRaces lacks, added as 3.3.5
    /// rows (their displays by ChrRaceXChrModel and ChrModel; the columns retail has no source for logged as
    /// guessed), each a race no player takes (never on the creation screen). Off: the client's own races; an NPC of
    /// another race is then drawn without its extra row.
    WXL_SETTING() bool RetailRaces = true;

    /// With RetailRaces: a race past 32 is added too when its retail row gives it a bit of a 32-bit race mask
    /// (PlayableRaceBit 0 to 31: the Mechagnomes' 37 takes 14). The client makes a race's bit as 1 << (race - 1):
    /// without an extension reading PlayableRaceBit there, a unit of such a race answers a mask as the race its id
    /// folds onto. Off: no race past 32.
    WXL_SETTING() bool RetailRacesPast32 = true;

    /// With RetailRaces: the classes the data's charbaseinfo.db2 gives the races ChrRaces holds and the client's
    /// CharBaseInfo has no row for, less the classes ChrClasses lacks. A player of such a race needs them for its
    /// spells' skill lines; the creation screen for its class buttons. Off: the client's own CharBaseInfo.
    WXL_SETTING() bool RetailRaceClasses = true;

    /// The retail tables' texts in the client's locale (the CVar locale its Data\<locale>\ archives follow: frFR, deDE...): a table is read from
    /// DB2FilesClient\<locale>\<name>.db2, else DBFilesClient\<locale>\<name>.db2, when the data holds that file (the same rows, the
    /// texts of that locale; its header must name the locale), else from the plain file (enUS), DB2FilesClient\<name>.db2
    /// before DBFilesClient\<name>.db2. Off, or an enUS client: the plain files.
    WXL_SETTING() bool LocalizedTables = true;

    /// A classless class a data patch adds past the retail ids, whose characters a customization requirement's class mask
    /// (ChrCustomizationReq.ClassMask) asks as CustomizationClasslessStandIn's: 16, which neither the client's nor
    /// retail's data holds (retail's classes are 1 to 15). 0: none, every class held to its own bit (a class 16 then
    /// takes no choice kept from a class: no face, no eye colour of any 3.3.5a race).
    WXL_SETTING(range(0, 32)) int CustomizationClasslessClass = 16;

    /// With CustomizationClasslessClass: the class whose customization the classless class takes: 1, the warrior's
    /// (every class's own but the death knight's and the demon hunter's). 0: every class's, each requirement's class mask
    /// taken (the death knight's and the demon hunter's choices too).
    WXL_SETTING(range(0, 32)) int CustomizationClasslessStandIn = 1;

    /// Every customization a retail player can have, open to every character (a server where everything is unlocked):
    /// a requirement's class mask, race mask and what is to be earned (an achievement, a quest, an item appearance) no
    /// longer refuse. A requirement without the player bit of ReqType (an NPC's look) or without a row, and the choices
    /// a requirement needs, still do. The server must accept the same (AzerothCore: CharacterCustomization.UnlockAll),
    /// or a creation sent with such a choice fails. Read at start. Off: the rule as the tables write it.
    WXL_SETTING() bool CustomizationUnlockAll = false;

    /// Developer: also read the content packs' listfile.csv files for the FileDataIDs the TextureFilePath and
    /// ModelFilePath tables do not name. Off: no listfile.csv is read.
    WXL_SETTING() bool ListfileFallback = false;
};
