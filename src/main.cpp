cat << 'EOF' > src/main.cpp
#include <wups.h>
#include <wups/config/WUPSConfigItemMultipleValues.h>
#include <wups/config_api.h>
#include <wups/storage.h>
#include <vpad/input.h>
#include <cstring>
#include <span>
#include <utility>

WUPS_PLUGIN_NAME("Gamepad Remapper");
WUPS_PLUGIN_DESCRIPTION("Disable or remap any Wii U GamePad button");
WUPS_PLUGIN_VERSION("v1.0");
WUPS_PLUGIN_AUTHOR("CustomDev");
WUPS_PLUGIN_LICENSE("GPL");

WUPS_USE_WUT_DEVOPTAB();
WUPS_USE_STORAGE("gamepad_remapper");

constexpr uint32_t ACTION_MASKS[] = {
    0xFFFFFFFF, 0x00000000,
    0x00008000, 0x00004000, 0x00002000, 0x00001000,
    0x00000200, 0x00000100, 0x00000800, 0x00000400,
    0x00000020, 0x00000010, 0x00000080, 0x00000040,
    0x00000008, 0x00000004, 0x00000002
};

struct ButtonMapping {
    const char* name;
    const char* configKey;
    uint32_t vpadMask;
    uint32_t defaultAction;
    uint32_t action;
};

ButtonMapping mappings[] = {
    {"D-Pad Left",  "map_left",  0x00000800, 1, 1},
    {"D-Pad Right", "map_right", 0x00000400, 0, 0},
    {"D-Pad Up",    "map_up",    0x00000200, 0, 0},
    {"D-Pad Down",  "map_down",  0x00000100, 0, 0},
    {"Button A",    "map_a",     0x00008000, 0, 0},
    {"Button B",    "map_b",     0x00004000, 0, 0},
    {"Button X",    "map_x",     0x00002000, 0, 0},
    {"Button Y",    "map_y",     0x00001000, 0, 0},
    {"Button L",    "map_l",     0x00000020, 0, 0},
    {"Button R",    "map_r",     0x00000010, 7, 7},
    {"Button ZL",   "map_zl",    0x00000080, 0, 0},
    {"Button ZR",   "map_zr",    0x00000040, 0, 0},
    {"Plus (+)",    "map_plus",  0x00000008, 0, 0},
    {"Minus (-)",   "map_minus", 0x00000004, 0, 0},
    {"Home",        "map_home",  0x00000002, 0, 0},
};

static constexpr WUPSConfigItemMultipleValues::ValuePair values[] = {
    {0, "Default"}, {1, "DISABLED"},
    {2, "A"}, {3, "B"}, {4, "X"}, {5, "Y"},
    {6, "Up"}, {7, "Down"}, {8, "Left"}, {9, "Right"},
    {10, "L"}, {11, "R"}, {12, "ZL"}, {13, "ZR"},
    {14, "Plus"}, {15, "Minus"}, {16, "Home"}
};

uint32_t RemapBitmask(uint32_t raw) {
    uint32_t remapped = raw;
    uint32_t added = 0;
    for (size_t i = 0; i < 15; i++) {
        uint32_t act = mappings[i].action;
        if (act == 0 || act > 16) continue;
        if (raw & mappings[i].vpadMask) {
            remapped &= ~mappings[i].vpadMask;
            added |= ACTION_MASKS[act];
        }
    }
    return remapped | added;
}

void OnConfigChanged(ConfigItemMultipleValues* item, uint32_t newValue) {
    if (!item || !item->identifier) return;
    for (size_t i = 0; i < 15; i++) {
        if (std::strcmp(item->identifier, mappings[i].configKey) == 0) {
            mappings[i].action = newValue;
            WUPSStorageAPI::Store(mappings[i].configKey, mappings[i].action);
            break;
        }
    }
}

WUPSConfigAPICallbackStatus ConfigMenuOpenedCallback(WUPSConfigCategoryHandle rootHandle) {
    WUPSConfigCategory cat = WUPSConfigCategory::Create("Button Mappings");
    for (size_t i = 0; i < 15; i++) {
        cat.add(WUPSConfigItemMultipleValues::CreateFromValue(
            mappings[i].configKey, mappings[i].name,
            mappings[i].defaultAction, mappings[i].action,
            std::span(values), &OnConfigChanged
        ));
    }
    WUPSConfigCategory root(rootHandle);
    root.add(std::move(cat));
    return WUPSCONFIG_API_CALLBACK_RESULT_SUCCESS;
}

void ConfigMenuClosedCallback() {
    WUPSStorageAPI::SaveStorage();
}

INITIALIZE_PLUGIN() {
    WUPSConfigAPIOptionsV1 configOptions = {.name = "Gamepad Remapper"};
    WUPSConfigAPI_Init(configOptions, ConfigMenuOpenedCallback, ConfigMenuClosedCallback);
    for (size_t i = 0; i < 15; i++) {
        WUPSStorageAPI::GetOrStoreDefault(mappings[i].configKey, mappings[i].action, mappings[i].defaultAction);
    }
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buffers, uint32_t count, VPADReadError *outError) {
    int32_t result = real_VPADRead(chan, buffers, count, outError);
    if (result > 0 && buffers != nullptr) {
        for (int32_t i = 0; i < result; i++) {
            buffers[i].hold    = RemapBitmask(buffers[i].hold);
            buffers[i].trigger = RemapBitmask(buffers[i].trigger);
            buffers[i].release = RemapBitmask(buffers[i].release);
        }
    }
    return result;
}

WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);
EOF
