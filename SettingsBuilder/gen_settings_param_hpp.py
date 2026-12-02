"""Generate SettingsParam.hpp page/setting/option enums from settings.json.

The five built-in Pulsar pages and their enums remain fixed because they are
not described by settings.json. Every JSON page becomes a UserType page.

Usage:
    python3 gen_settings_param_hpp.py settings.json SettingsParam.hpp
"""

import json
import re
import sys
from pathlib import Path

FIXED_PAGE_COUNT = 5
MAX_RADIO_COUNT = 6
MAX_SCROLLER_COUNT = 5

# This section is intentionally retained from the hand-maintained header.
FIXED_ENUMS = r'''//SETTINGS ENUM, for the page, DO NOT FORGET THE +6 for scrollers (see menu settings for example)
//Use these 3 for "u32 setting" in GetSettingValue, the return will be the value of the other enums
enum MenuSettings {
    SETTINGMENU_RADIO_FASTMENUS = 0,
    SETTINGMENU_RADIO_LAYOUT = 1,
    SETTINGMENU_RADIO_MUSIC = 2,
    SETTINGMENU_SCROLL_BOOT = 0 + 6
};

enum RaceSettings {
    SETTINGRACE_RADIO_MII,
    SETTINGRACE_RADIO_SPEEDUP,
    SETTINGRACE_RADIO_BATTLE,
    SETTINGRACE_RADIO_BLUES,
    SETTINGRACE_RADIO_SOM,
    SETTINGRACE_SCROLL_SOM = 0 + 6
};

enum HostSettings {
    SETTINGHOST_RADIO_HOSTWINS = 0,
    SETTINGHOST_RADIO_CC = 1,
    SETTINGHOST_ALLOW_MIIHEADS = 2,
    SETTINGHOST_SCROLL_GP_RACES = 0 + 6
};

enum OTTSettings {
    SETTINGOTT_ONLINE = 0,
    SETTINGOTT_OFFLINE = 1,
    SETTINGOTT_ALLOWCHANGECOMBO = 2,
    SETTINGOTT_ALLOWUMTS = 3,
    SETTINGOTT_MUTEPTANDPLAYERS = 4,
};

enum KOSettings {
    SETTINGKO_ENABLED = 0,
    SETTINGKO_FINAL = 1,
    SETTINGKO_KOPERRACE = 0 + 6,
    SETTINGKO_RACESPERKO = 1 + 6,
};

//MENU SETTINGS
enum MenuSettingFastMenus { MENUSETTING_FASTMENUS_DISABLED = 0x0, MENUSETTING_FASTMENUS_ENABLED = 0x1 };
enum MenuSettingLayout { MENUSETTING_LAYOUT_DEFAULT = 0x0, MENUSETTING_LAYOUT_ALPHABETICAL = 0x1 };
enum MenuSettingMusic { MENUSETTING_MUSIC_DEFAULT = 0x0, MENUSETTING_MUSIC_DISABLE_ALL = 0x1, MENUSETTING_MUSIC_DISABLE_RACE = 0x2 };
enum MenuSettingBoot { MENUSETTING_BOOT_DISABLED, MENUSETTING_BOOT_L1, MENUSETTING_BOOT_L2, MENUSETTING_BOOT_L3, MENUSETTING_BOOT_L4 };

//RACE SETTINGS
enum RaceSettingMII { RACESETTING_MII_DISABLED = 0x0, RACESETTING_MII_ENABLED = 0x1 };
enum RaceSettingSPEEDUP { RACESETTING_SPEEDUP_DISABLED = 0x0, RACESETTING_SPEEDUP_ENABLED = 0x1 };
enum RaceSettingBATTLE { RACESETTING_BATTLE_GLITCH_DISABLED = 0x0, RACESETTING_BATTLE_GLITCH_ENABLED = 0x1 };
enum RaceSettingBLUES { RACESETTING_DRAGGABLE_BLUES_DISABLED = 0x0, RACESETTING_DRAGGABLE_BLUES_ENABLED = 0x1 };
enum RaceSettingSOM { RACESETTING_SOM_LEFT = 0x0, RACESETTING_SOM_RIGHT = 0x1, RACESETTING_SOM_DISABLED = 0x2 };
enum RaceSettingSOMDigits { HOSTSETTING_SOM_DIGITS_0, HOSTSETTING_SOM_DIGITS_1, HOSTSETTING_SOM_DIGITS_2, HOSTSETTING_SOM_DIGITS_3 };

//HOST SETTINGS
enum HostSettingHAW { HOSTSETTING_HOSTWINS_DISABLED, HOSTSETTING_HOSTWINS_ENABLED };
enum HostSettingHostCC { HOSTSETTING_CC_NORMAL, HOSTSETTING_CC_150, HOSTSETTING_CC_100, HOSTSETTING_CC_MIRROR };
enum HostSettingMiiHeads { HOSTSETTING_ALLOW_MIIHEADS_ENABLED, HOSTSETTING_ALLOW_MIIHEADS_DISABLED };
enum HostSettingGPRACES { HOSTSETTING_GP_RACES_4, HOSTSETTING_GP_RACES_8, HOSTSETTING_GP_RACES_12, HOSTSETTING_GP_RACES_24, HOSTSETTING_GP_RACES_32, HOSTSETTING_GP_RACES_64, HOSTSETTING_GP_RACES_2 };

//OTT SETTINGS
enum OTTSettingOnline { OTTSETTING_ONLINE_DISABLED, OTTSETTING_ONLINE_NORMAL, OTTSETTING_ONLINE_FEATHER };
enum OTTSettingOffline { OTTSETTING_OFFLINE_DISABLED, OTTSETTING_OFFLINE_NORMAL, OTTSETTING_OFFLINE_FEATHER };
enum OTTSettingCombo { OTTSETTING_COMBO_DISABLED, OTTSETTING_COMBO_ENABLED };
enum OTTSettingUMTs { OTTSETTING_UMTS_DISABLED, OTTSETTING_UMTS_ENABLED };

//KO SETTINGS
enum KOSettingEnabled { KOSETTING_DISABLED, KOSETTING_ENABLED };
enum KOSettingFINAL { KOSETTING_FINAL_DISABLED, KOSETTING_FINAL_ALWAYS };
enum KOSettingKOPerRace { KOSETTING_KOPERRACE_1, KOSETTING_KOPERRACE_2, KOSETTING_KOPERRACE_3, KOSETTING_KOPERRACE_4 };
enum KOSettingRacesPerKO { KOSETTING_RACESPERKO_1, KOSETTING_RACESPERKO_2, KOSETTING_RACESPERKO_3, KOSETTING_RACESPERKO_4 };
'''


def ident(value):
    """Convert display text to a stable C++ identifier fragment."""
    value = re.sub(r"[^A-Za-z0-9]+", "_", str(value)).strip("_").upper()
    if not value:
        value = "UNNAMED"
    if value[0].isdigit():
        value = "N_" + value
    return value


def pascal(value):
    return "".join(part.title() for part in ident(value).lower().split("_"))


def build_pages(data):
    pages = data.get("pages")
    if not isinstance(pages, list):
        raise ValueError('settings.json must contain a "pages" array')
    ordered = sorted(pages, key=lambda p: p["page"])
    ids = [p.get("cpp_page") for p in ordered]
    if any(not x for x in ids):
        raise ValueError('Every page needs a non-empty "cpp_page" field')
    if len(ids) != len(set(ids)):
        raise ValueError('Every "cpp_page" value must be unique')
    return ordered


def render_page_enums(pages):
    user_types = []
    blocks = []
    used_enum_names = set()
    used_option_types = set()

    for page in pages:
        # Page labels commonly end in "Settings" for display purposes, but
        # that suffix is redundant in the C++ identifiers.
        page_id = ident(page["cpp_page"])
        if page_id.endswith("_SETTINGS"):
            page_id = page_id[:-len("_SETTINGS")]
        page_type = f"SETTINGSTYPE_{page_id}"
        user_types.append(page_type)
        setting_enum = pascal(page['cpp_page'])
        if setting_enum in used_enum_names:
            raise ValueError(f"Duplicate generated enum name: {setting_enum}")
        used_enum_names.add(setting_enum)

        entries = []
        for kind, key, offset in (("RADIO", "radios", 0), ("SCROLL", "scrollers", 6)):
            items = page.get(key, [])
            limit = MAX_RADIO_COUNT if kind == "RADIO" else MAX_SCROLLER_COUNT
            if len(items) > limit:
                raise ValueError(f"{page['cpp_page']}: too many {key} (maximum {limit})")
            for index, item in enumerate(items):
                item_id = ident(item.get("name", f"{kind}_{index}"))
                entries.append(f"    SETTING_{page_id}_{kind}_{item_id} = {index + offset}")

                option_type = pascal(page['cpp_page']) + pascal(item.get("name", f"{kind}_{index}"))
                if option_type in used_option_types:
                    raise ValueError(f"Duplicate generated option enum name: {option_type}")
                used_option_types.add(option_type)
                options = item.get("options", [])
                if not options:
                    raise ValueError(f"{page['cpp_page']} / {item.get('name')}: no options defined")
                option_entries = []
                seen = set()
                for option_index, option in enumerate(options):
                    option_id = ident(option.get("name", f"OPTION_{option_index}"))
                    if option_id in seen:
                        option_id += f"_{option_index}"
                    seen.add(option_id)
                    option_entries.append(f"    {page_id}_{item_id}_{option_id} = {option_index}")
                blocks.append(f"enum {option_type} {{\n" + ",\n".join(option_entries) + "\n};")

        if not entries:
            entries.append(f"    SETTING_{page_id}_NONE = 0")
        blocks.insert(len(blocks), f"// {page['cpp_page']} page settings\nenum {setting_enum} {{\n" + ",\n".join(entries) + "\n};")

    user_enum = "enum UserType {\n" + ",\n".join(f"    {name}" for name in user_types) + "\n};"
    return user_enum, "\n\n".join(blocks)


def render_hpp(data):
    pages = build_pages(data)
    user_enum, generated_enums = render_page_enums(pages)
    page_count = FIXED_PAGE_COUNT + len(pages)
    return f'''#ifndef _SETTINGS_PARAMS_
#define _SETTINGS_PARAMS_
#include <kamek.hpp>
#include <PulsarSystem.hpp>
#include <Config.hpp>

namespace Pulsar {{
namespace UI {{ class SettingsPanel; }}
namespace Settings {{

class Params {{
public:
    static const int pulsarPageCount = {FIXED_PAGE_COUNT};
    static const int userPageCount = {len(pages)};
    static const int pageCount = pulsarPageCount + userPageCount;

    static const int maxRadioCount = {MAX_RADIO_COUNT};
    static const int maxScrollerCount = {MAX_SCROLLER_COUNT};

    static u8 radioCount[pageCount];
    static u8 scrollerCount[pageCount];
    static u8 buttonsPerPagePerRow[pageCount][maxRadioCount];
    static u8 optionsPerPagePerScroller[pageCount][maxScrollerCount];
}};

// Built-in Pulsar pages are fixed; JSON pages are appended as user pages.
enum Type {{
    SETTINGSTYPE_MENU,
    SETTINGSTYPE_RACE,
    SETTINGSTYPE_HOST,
    SETTINGSTYPE_OTT,
    SETTINGSTYPE_KO,
}};

{user_enum}

}}//namespace Settings

{FIXED_ENUMS}
// JSON-generated user page settings and option values.
{generated_enums}

}}//namespace Pulsar

#endif
'''


if __name__ == "__main__":
    input_path = Path("settings.json")
    output_path = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("SettingsParam.hpp")
    with input_path.open("r", encoding="utf-8") as f:
        data = json.load(f)
    output_path.write_text(render_hpp(data), encoding="utf-8")
    print(f"Wrote {output_path}")
