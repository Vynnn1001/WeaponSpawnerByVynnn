/*
- Weapon Spawner By Vynnn
- Created by Vynnn with AI assistance.
 */

#include <windows.h>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

#include "plugin.h"
#include "eWeaponType.h"
#include "CModelInfo.h"
#include "CWeaponModelInfo.h"
#include "CWeaponInfo.h"
#include "CStreaming.h"
#include "CWorld.h"
#include "CText.h"
#include "CFont.h"
#include "CSprite2d.h"
#include "CPad.h"
#include "CTimer.h"
#include "CCutsceneMgr.h"
#include "CMenuManager.h"

using namespace plugin;

namespace {

enum class MenuScreen {
    Main,
    CategorySelect,
    WeaponList,
    ManualInput,
    AmmoInput
};

enum class WeaponSource {
    Original,
    Addon
};

enum class WeaponCategory : int {
    Melee = 0,
    Handguns,
    Shotguns,
    SMGs,
    AssaultRifles,
    Rifles,
    Heavy,
    Throwables,
    Special,
    All,
    Count
};

struct WeaponEntry {
    int weaponType;
    int modelId;
    std::string displayName;
    WeaponCategory category;
    bool hasAmmo;
};

constexpr int kWeapUnarmed = 0;
constexpr int kWeapM4      = 31;

bool g_MenuOpen = false;
bool g_ControlsLockedByMod = false;
unsigned short g_SavedPadDisableFlags = 0;
MenuScreen g_Screen = MenuScreen::Main;
MenuScreen g_PrevScreenBeforeAmmo = MenuScreen::WeaponList;

WeaponSource g_SelectedSource = WeaponSource::Original;
WeaponCategory g_SelectedCategory = WeaponCategory::Melee;

int g_MainIndex = 0;
int g_CategoryIndex = 0;
int g_ListIndex = 0;
constexpr int kItemsPerPage = 8;
constexpr size_t kMaxManualDigits = 5;
constexpr size_t kMaxAmmoDigits = 5;

constexpr int kAddonIdMin = 21000;
constexpr int kAddonIdMax = 22000;

std::vector<WeaponEntry> g_OriginalWeapons;
std::vector<WeaponEntry> g_AddonWeapons;
std::vector<WeaponEntry> g_FilteredWeapons;

WeaponEntry g_PendingWeapon{};
std::string g_ManualIdBuffer;
std::string g_AmmoBuffer;
std::string g_StatusMessage = "Ready.";

bool g_PrevKeyState[256] = { false };

bool IsKeyJustPressed(int vk) {
    bool isDown = (GetAsyncKeyState(vk) & 0x8000) != 0;
    bool justPressed = isDown && !g_PrevKeyState[vk];
    g_PrevKeyState[vk] = isDown;
    return justPressed;
}

void UpdateKeyStates() {
    for (int vk = 0; vk < 256; ++vk) {
        g_PrevKeyState[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
    }
}

const char* GetCategoryLabel(WeaponCategory cat) {
    switch (cat) {
        case WeaponCategory::Melee:         return "1. Melee";
        case WeaponCategory::Handguns:      return "2. Handguns";
        case WeaponCategory::Shotguns:      return "3. Shotguns";
        case WeaponCategory::SMGs:          return "4. Submachine Guns";
        case WeaponCategory::AssaultRifles: return "5. Assault Rifles";
        case WeaponCategory::Rifles:        return "6. Rifles";
        case WeaponCategory::Heavy:         return "7. Heavy Weapons";
        case WeaponCategory::Throwables:    return "8. Throwables";
        case WeaponCategory::Special:       return "9. Special / Gear";
        case WeaponCategory::All:           return "10. All Weapons";
        default:                            return "Unknown";
    }
}

const char* GetCategoryShortName(WeaponCategory cat) {
    switch (cat) {
        case WeaponCategory::Melee:         return "MELEE";
        case WeaponCategory::Handguns:      return "HANDGUNS";
        case WeaponCategory::Shotguns:      return "SHOTGUNS";
        case WeaponCategory::SMGs:          return "SMGS";
        case WeaponCategory::AssaultRifles: return "ASSAULT";
        case WeaponCategory::Rifles:        return "RIFLES";
        case WeaponCategory::Heavy:         return "HEAVY";
        case WeaponCategory::Throwables:    return "THROW";
        case WeaponCategory::Special:       return "SPECIAL";
        case WeaponCategory::All:           return "ALL";
        default:                            return "LIST";
    }
}

CBaseModelInfo* SafeGetModelInfo(int modelId) {
    if (modelId < 0 || modelId >= CModelInfo::ms_modelInfoCount) return nullptr;

    CBaseModelInfo* info = nullptr;
    __try {
        info = CModelInfo::ms_modelInfoPtrs[modelId];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        info = nullptr;
    }
    return info;
}

bool IsValidWeaponModel(int modelId, CWeaponModelInfo** outWeapInfo = nullptr) {
    CBaseModelInfo* baseInfo = SafeGetModelInfo(modelId);
    if (!baseInfo) return false;

    bool valid = false;
    __try {
        if (baseInfo->GetModelType() == MODEL_INFO_WEAPON) {
            valid = true;
            if (outWeapInfo) {
                *outWeapInfo = reinterpret_cast<CWeaponModelInfo*>(baseInfo);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        valid = false;
    }
    return valid;
}

WeaponCategory ClassifyWeaponType(int weaponType) {
    if (weaponType >= 1 && weaponType <= 15) return WeaponCategory::Melee;
    if (weaponType >= 22 && weaponType <= 24) return WeaponCategory::Handguns;
    if (weaponType >= 25 && weaponType <= 27) return WeaponCategory::Shotguns;
    if (weaponType == 28 || weaponType == 29 || weaponType == 32) return WeaponCategory::SMGs;
    if (weaponType == 30 || weaponType == 31) return WeaponCategory::AssaultRifles;
    if (weaponType == 33 || weaponType == 34) return WeaponCategory::Rifles;
    if (weaponType >= 35 && weaponType <= 38) return WeaponCategory::Heavy;
    if ((weaponType >= 16 && weaponType <= 18) || weaponType == 39) return WeaponCategory::Throwables;
    return WeaponCategory::Special;
}

bool WeaponUsesAmmo(int weaponType) {
    if (weaponType >= 1 && weaponType <= 15) return false;
    if (weaponType == 40 || weaponType == 44 || weaponType == 45 || weaponType == 46) return false;
    return true;
}

std::string ResolveAddonWeaponName(int modelId, CWeaponModelInfo* weapInfo) {
    if (!weapInfo) return "Weapon_" + std::to_string(modelId);
    return "AddonWeapon_" + std::to_string(modelId);
}

void BuildWeaponLists() {
    g_OriginalWeapons.clear();
    g_AddonWeapons.clear();

    const std::vector<WeaponEntry> kVanillaCatalog = {
        {  1, 331, "Brass Knuckles",       WeaponCategory::Melee,         false },
        {  2, 333, "Golf Club",            WeaponCategory::Melee,         false },
        {  3, 334, "Nightstick",           WeaponCategory::Melee,         false },
        {  4, 335, "Knife",                WeaponCategory::Melee,         false },
        {  5, 336, "Baseball Bat",         WeaponCategory::Melee,         false },
        {  6, 337, "Shovel",               WeaponCategory::Melee,         false },
        {  7, 338, "Pool Cue",             WeaponCategory::Melee,         false },
        {  8, 339, "Katana",               WeaponCategory::Melee,         false },
        {  9, 341, "Chainsaw",             WeaponCategory::Melee,         false },
        { 10, 321, "Purple Dildo",         WeaponCategory::Melee,         false },
        { 11, 322, "Small Vibrator",       WeaponCategory::Melee,         false },
        { 12, 323, "Large Vibrator",       WeaponCategory::Melee,         false },
        { 13, 324, "Silver Vibrator",      WeaponCategory::Melee,         false },
        { 14, 325, "Flowers",              WeaponCategory::Melee,         false },
        { 15, 326, "Cane",                 WeaponCategory::Melee,         false },

        { 22, 346, "9mm Pistol",           WeaponCategory::Handguns,      true  },
        { 23, 347, "Silenced 9mm",         WeaponCategory::Handguns,      true  },
        { 24, 348, "Desert Eagle",         WeaponCategory::Handguns,      true  },

        { 25, 349, "Pump Shotgun",         WeaponCategory::Shotguns,      true  },
        { 26, 350, "Sawn-off Shotgun",     WeaponCategory::Shotguns,      true  },
        { 27, 351, "Combat Shotgun",       WeaponCategory::Shotguns,      true  },

        { 28, 352, "Micro SMG (Uzi)",      WeaponCategory::SMGs,          true  },
        { 29, 353, "MP5",                  WeaponCategory::SMGs,          true  },
        { 32, 372, "Tec-9",                WeaponCategory::SMGs,          true  },

        { 30, 355, "AK-47",                WeaponCategory::AssaultRifles, true  },
        { 31, 356, "M4 Carbine",           WeaponCategory::AssaultRifles, true  },

        { 33, 357, "Country Rifle",        WeaponCategory::Rifles,        true  },
        { 34, 358, "Sniper Rifle",         WeaponCategory::Rifles,        true  },

        { 35, 359, "Rocket Launcher",      WeaponCategory::Heavy,         true  },
        { 36, 360, "Heat-Seeking RPG",     WeaponCategory::Heavy,         true  },
        { 37, 361, "Flamethrower",         WeaponCategory::Heavy,         true  },
        { 38, 362, "Minigun",              WeaponCategory::Heavy,         true  },

        { 16, 342, "Frag Grenade",         WeaponCategory::Throwables,    true  },
        { 17, 343, "Tear Gas",             WeaponCategory::Throwables,    true  },
        { 18, 344, "Molotov Cocktail",     WeaponCategory::Throwables,    true  },
        { 39, 363, "Satchel Charge",       WeaponCategory::Throwables,    true  },

        { 40, 364, "Detonator",            WeaponCategory::Special,       false },
        { 41, 365, "Spray Can",            WeaponCategory::Special,       true  },
        { 42, 366, "Fire Extinguisher",    WeaponCategory::Special,       true  },
        { 43, 367, "Camera",               WeaponCategory::Special,       true  },
        { 44, 368, "Night Vision Goggles", WeaponCategory::Special,       false },
        { 45, 369, "Thermal Goggles",      WeaponCategory::Special,       false },
        { 46, 371, "Parachute",            WeaponCategory::Special,       false }
    };

    auto sortAlpha = [](const WeaponEntry& a, const WeaponEntry& b) {
        size_t len = (std::min)(a.displayName.size(), b.displayName.size());
        for (size_t i = 0; i < len; ++i) {
            unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a.displayName[i])));
            unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b.displayName[i])));
            if (ca != cb) return ca < cb;
        }
        if (a.displayName.size() != b.displayName.size()) {
            return a.displayName.size() < b.displayName.size();
        }
        return a.weaponType < b.weaponType;
    };

    g_OriginalWeapons = kVanillaCatalog;
    std::sort(g_OriginalWeapons.begin(), g_OriginalWeapons.end(), sortAlpha);

    // Scan Fastman92 Limit Adjuster Add-on Weapon IDs (21000 - 22000)
    for (int id = kAddonIdMin; id <= kAddonIdMax; ++id) {
        CWeaponModelInfo* weapInfo = nullptr;
        if (IsValidWeaponModel(id, &weapInfo)) {
            int wType = static_cast<int>(weapInfo->m_weaponInfo);
            if (wType <= 0) {
                wType = kWeapM4;
            }
            g_AddonWeapons.push_back({
                wType,
                id,
                ResolveAddonWeaponName(id, weapInfo),
                ClassifyWeaponType(wType),
                WeaponUsesAmmo(wType)
            });
        }
    }
    std::sort(g_AddonWeapons.begin(), g_AddonWeapons.end(), sortAlpha);
}

const std::vector<WeaponEntry>& GetSourcePool(WeaponSource src) {
    return (src == WeaponSource::Original) ? g_OriginalWeapons : g_AddonWeapons;
}

int GetCategoryCount(WeaponSource src, WeaponCategory cat) {
    const auto& pool = GetSourcePool(src);
    if (cat == WeaponCategory::All) {
        return static_cast<int>(pool.size());
    }
    int count = 0;
    for (const auto& entry : pool) {
        if (entry.category == cat) {
            ++count;
        }
    }
    return count;
}

void ApplyCategoryFilter(WeaponSource src, WeaponCategory cat) {
    g_SelectedSource = src;
    g_SelectedCategory = cat;
    g_FilteredWeapons.clear();

    const auto& pool = GetSourcePool(src);
    for (const auto& entry : pool) {
        if (cat == WeaponCategory::All || entry.category == cat) {
            g_FilteredWeapons.push_back(entry);
        }
    }
}

bool TryResolveManualInput(int inputId, WeaponEntry& outEntry) {
    for (const auto& entry : g_OriginalWeapons) {
        if (entry.weaponType == inputId) {
            outEntry = entry;
            return true;
        }
    }

    for (const auto& entry : g_OriginalWeapons) {
        if (entry.modelId == inputId) {
            outEntry = entry;
            return true;
        }
    }

    CWeaponModelInfo* weapInfo = nullptr;
    if (IsValidWeaponModel(inputId, &weapInfo)) {
        int wType = static_cast<int>(weapInfo->m_weaponInfo);
        if (wType <= 0) {
            wType = kWeapM4;
        }
        outEntry = {
            wType,
            inputId,
            "Weapon Model [" + std::to_string(inputId) + "]",
            ClassifyWeaponType(wType),
            WeaponUsesAmmo(wType)
        };
        return true;
    }

    return false;
}

void GiveWeaponToPlayer(const WeaponEntry& entry, int ammoCount) {
    CPed* player = FindPlayerPed(-1);
    if (!player) {
        g_StatusMessage = "Failed: Player not found.";
        return;
    }

    if (entry.modelId > 0) {
        CStreaming::RequestModel(entry.modelId, 0);
        CStreaming::LoadAllRequestedModels(false);

        if (!CStreaming::HasModelLoaded(entry.modelId)) {
            g_StatusMessage = "Error: Failed to load model " + std::to_string(entry.modelId) + ".";
            return;
        }
    }

    int finalAmmo = entry.hasAmmo ? (std::max)(1, ammoCount) : 1;
    eWeaponType wType = static_cast<eWeaponType>(entry.weaponType);

    player->GiveWeapon(wType, finalAmmo, true);
    player->SetCurrentWeapon(wType);

    if (entry.modelId > 0) {
        CStreaming::SetModelIsDeletable(entry.modelId);
        CStreaming::SetModelTxdIsDeletable(entry.modelId);
    }

    if (entry.hasAmmo) {
        g_StatusMessage = "Given: " + entry.displayName + " (" + std::to_string(finalAmmo) + " ammo)";
    } else {
        g_StatusMessage = "Given: " + entry.displayName + " [Melee/Gear]";
    }
}

void RemoveHeldWeaponFromPlayer() {
    CPed* player = FindPlayerPed(-1);
    if (!player) {
        g_StatusMessage = "Failed: Player not found.";
        return;
    }

    CWeapon* activeWeapon = player->GetWeapon();
    if (!activeWeapon) {
        g_StatusMessage = "Hands are already empty.";
        return;
    }

    eWeaponType heldType = activeWeapon->m_eWeaponType;
    int heldId = static_cast<int>(heldType);
    if (heldId == kWeapUnarmed) {
        g_StatusMessage = "Hands are already empty.";
        return;
    }

    player->ClearWeapon(heldType);
    player->SetCurrentWeapon(static_cast<eWeaponType>(kWeapUnarmed));
    g_StatusMessage = "Removed held weapon [ID " + std::to_string(heldId) + "].";
}

void RemoveAllWeaponsFromPlayer() {
    CPed* player = FindPlayerPed(-1);
    if (!player) {
        g_StatusMessage = "Failed: Player not found.";
        return;
    }

    player->ClearWeapons();
    player->SetCurrentWeapon(static_cast<eWeaponType>(kWeapUnarmed));
    g_StatusMessage = "All weapons cleared from bag.";
}

void OpenAmmoPrompt(const WeaponEntry& entry, MenuScreen returnScreen) {
    g_PendingWeapon = entry;
    g_PrevScreenBeforeAmmo = returnScreen;
    g_AmmoBuffer = entry.hasAmmo ? "100" : "1";
    g_Screen = MenuScreen::AmmoInput;
    g_StatusMessage = entry.hasAmmo
        ? "Enter ammo count and press ENTER."
        : "No ammo needed. Press ENTER to equip.";
}

void SyncPlayerControlLock() {
    CPad* pad = CPad::GetPad(0);
    if (!pad) return;

    if (g_MenuOpen) {
        if (!g_ControlsLockedByMod) {
            g_SavedPadDisableFlags = pad->DisablePlayerControls;
            g_ControlsLockedByMod = true;
        }
        pad->Clear(false, true);
        pad->DisablePlayerControls |= 1;
    } else if (g_ControlsLockedByMod) {
        pad->DisablePlayerControls = g_SavedPadDisableFlags;
        g_ControlsLockedByMod = false;
    }
}

bool IsGameBusy() {
    return FrontEndMenuManager.m_bMenuActive || CTimer::m_UserPause || CTimer::m_CodePause || CCutsceneMgr::ms_running;
}

bool IsGameWindowForeground() {
    HWND fg = GetForegroundWindow();
    return fg && RsGlobal.ps && fg == RsGlobal.ps->window;
}

void HandleInput() {
    if (IsGameBusy()) {
        g_MenuOpen = false;
        SyncPlayerControlLock();
        UpdateKeyStates();
        return;
    }

    if (!IsGameWindowForeground()) {
        UpdateKeyStates();
        return;
    }

    bool ctrlHeld = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    bool sixPressed = ctrlHeld && (IsKeyJustPressed('6') || IsKeyJustPressed(VK_NUMPAD6));

    if (ctrlHeld && sixPressed) {
        g_MenuOpen = !g_MenuOpen;
        if (g_MenuOpen) {
            BuildWeaponLists();
            g_Screen = MenuScreen::Main;
            g_MainIndex = 0;
            g_CategoryIndex = 0;
            g_ListIndex = 0;
            g_ManualIdBuffer.clear();
            g_AmmoBuffer.clear();
            g_StatusMessage = "Ori: " + std::to_string(g_OriginalWeapons.size()) +
                              " | Addon: " + std::to_string(g_AddonWeapons.size());
        }
        SyncPlayerControlLock();
        UpdateKeyStates();
        return;
    }

    SyncPlayerControlLock();

    if (!g_MenuOpen) {
        UpdateKeyStates();
        return;
    }

    bool upPressed = IsKeyJustPressed(VK_UP);
    bool downPressed = IsKeyJustPressed(VK_DOWN);
    bool leftPressed = IsKeyJustPressed(VK_LEFT);
    bool rightPressed = IsKeyJustPressed(VK_RIGHT);
    bool enterPressed = IsKeyJustPressed(VK_RETURN);
    bool backPressed = IsKeyJustPressed(VK_BACK);

    if (g_Screen == MenuScreen::Main) {
        constexpr int kMainCount = 5;
        if (upPressed) {
            g_MainIndex = (g_MainIndex - 1 + kMainCount) % kMainCount;
        } else if (downPressed) {
            g_MainIndex = (g_MainIndex + 1) % kMainCount;
        } else if (enterPressed) {
            if (g_MainIndex == 0) {
                g_SelectedSource = WeaponSource::Original;
                g_CategoryIndex = 0;
                g_Screen = MenuScreen::CategorySelect;
                g_StatusMessage = "Select an Original category.";
            } else if (g_MainIndex == 1) {
                g_SelectedSource = WeaponSource::Addon;
                g_CategoryIndex = 0;
                g_Screen = MenuScreen::CategorySelect;
                g_StatusMessage = g_AddonWeapons.empty()
                    ? ("No IDs found in " + std::to_string(kAddonIdMin) + "-" + std::to_string(kAddonIdMax) + ".")
                    : "Select an Add-on FLA category.";
            } else if (g_MainIndex == 2) {
                g_Screen = MenuScreen::ManualInput;
                g_ManualIdBuffer.clear();
                g_StatusMessage = "Type Weapon/Model ID and press ENTER.";
            } else if (g_MainIndex == 3) {
                RemoveHeldWeaponFromPlayer();
            } else if (g_MainIndex == 4) {
                RemoveAllWeaponsFromPlayer();
            }
        } else if (backPressed) {
            g_MenuOpen = false;
            SyncPlayerControlLock();
        }
    } else if (g_Screen == MenuScreen::CategorySelect) {
        constexpr int kCatCount = static_cast<int>(WeaponCategory::Count);
        if (backPressed) {
            g_Screen = MenuScreen::Main;
            g_StatusMessage = "Back to main menu.";
        } else if (upPressed) {
            g_CategoryIndex = (g_CategoryIndex - 1 + kCatCount) % kCatCount;
        } else if (downPressed) {
            g_CategoryIndex = (g_CategoryIndex + 1) % kCatCount;
        } else if (enterPressed) {
            WeaponCategory chosenCat = static_cast<WeaponCategory>(g_CategoryIndex);
            ApplyCategoryFilter(g_SelectedSource, chosenCat);
            g_ListIndex = 0;
            g_Screen = MenuScreen::WeaponList;

            if (g_FilteredWeapons.empty()) {
                g_StatusMessage = "No weapons in this category.";
            } else {
                g_StatusMessage = std::string(GetCategoryShortName(chosenCat)) +
                                  " (" + std::to_string(g_FilteredWeapons.size()) + " found).";
            }
        }
    } else if (g_Screen == MenuScreen::WeaponList) {
        int total = static_cast<int>(g_FilteredWeapons.size());

        if (backPressed) {
            g_Screen = MenuScreen::CategorySelect;
            g_StatusMessage = "Select a category.";
        } else if (total > 0) {
            if (upPressed) {
                g_ListIndex = (g_ListIndex - 1 + total) % total;
            } else if (downPressed) {
                g_ListIndex = (g_ListIndex + 1) % total;
            } else if (leftPressed) {
                g_ListIndex -= kItemsPerPage;
                if (g_ListIndex < 0) g_ListIndex = 0;
            } else if (rightPressed) {
                g_ListIndex += kItemsPerPage;
                if (g_ListIndex >= total) g_ListIndex = total - 1;
            } else if (enterPressed) {
                OpenAmmoPrompt(g_FilteredWeapons[g_ListIndex], MenuScreen::WeaponList);
            }
        }
    } else if (g_Screen == MenuScreen::ManualInput) {
        if (!ctrlHeld) {
            for (int d = 0; d <= 9; ++d) {
                if (IsKeyJustPressed('0' + d) || IsKeyJustPressed(VK_NUMPAD0 + d)) {
                    if (g_ManualIdBuffer.size() < kMaxManualDigits) {
                        g_ManualIdBuffer.push_back(static_cast<char>('0' + d));
                    }
                }
            }
        }

        if (backPressed) {
            if (!g_ManualIdBuffer.empty()) {
                g_ManualIdBuffer.pop_back();
            } else {
                g_Screen = MenuScreen::Main;
                g_StatusMessage = "Back to main menu.";
            }
        } else if (enterPressed) {
            if (g_ManualIdBuffer.empty()) {
                g_StatusMessage = "Enter a Weapon/Model ID first!";
            } else {
                int targetId = std::stoi(g_ManualIdBuffer);
                WeaponEntry resolved{};
                if (TryResolveManualInput(targetId, resolved)) {
                    OpenAmmoPrompt(resolved, MenuScreen::ManualInput);
                } else {
                    g_StatusMessage = "Error: ID " + std::to_string(targetId) + " is not a weapon.";
                }
            }
        }
    } else if (g_Screen == MenuScreen::AmmoInput) {
        if (!ctrlHeld && g_PendingWeapon.hasAmmo) {
            for (int d = 0; d <= 9; ++d) {
                if (IsKeyJustPressed('0' + d) || IsKeyJustPressed(VK_NUMPAD0 + d)) {
                    if (g_AmmoBuffer.size() < kMaxAmmoDigits) {
                        g_AmmoBuffer.push_back(static_cast<char>('0' + d));
                    }
                }
            }
        }

        if (backPressed) {
            if (g_PendingWeapon.hasAmmo && !g_AmmoBuffer.empty()) {
                g_AmmoBuffer.pop_back();
            } else {
                g_Screen = g_PrevScreenBeforeAmmo;
                g_StatusMessage = "Cancelled weapon selection.";
            }
        } else if (enterPressed) {
            if (g_PendingWeapon.hasAmmo && g_AmmoBuffer.empty()) {
                g_StatusMessage = "Enter ammo amount first!";
            } else {
                int ammoVal = g_PendingWeapon.hasAmmo ? (std::max)(1, (std::min)(99999, std::stoi(g_AmmoBuffer))) : 1;
                GiveWeaponToPlayer(g_PendingWeapon, ammoVal);
                g_Screen = g_PrevScreenBeforeAmmo;
            }
        }
    }

    UpdateKeyStates();
}

inline float SX(float x) {
    return x * (static_cast<float>(RsGlobal.maximumWidth) / 640.0f);
}
inline float SY(float y) {
    return y * (static_cast<float>(RsGlobal.maximumHeight) / 448.0f);
}
inline float PxToVirtualX(float px) {
    return px / (static_cast<float>(RsGlobal.maximumWidth) / 640.0f);
}

constexpr float kGlyphHeight = 26.0f;
constexpr float kMinShrink = 0.62f;

inline float TextY(float rowTop, float rowHeight, float scaleH) {
    return rowTop + (rowHeight - scaleH * kGlyphHeight) * 0.5f + 1.0f;
}

void ApplyFontState(float scaleW, float scaleH, const CRGBA& color) {
    CFont::SetBackground(false, false);
    CFont::SetProportional(true);
    CFont::SetJustify(false);
    CFont::SetOrientation(ALIGN_LEFT);
    CFont::SetWrapx(SX(640.0f));
    CFont::SetCentreSize(SX(640.0f));
    CFont::SetRightJustifyWrap(0.0f);
    CFont::SetAlphaFade(255.0f);
    CFont::SetEdge(0);
    CFont::SetDropShadowPosition(1);
    CFont::SetDropColor(CRGBA(0, 0, 0, 230));
    CFont::SetScale(SX(scaleW), SY(scaleH));
    CFont::SetFontStyle(FONT_SUBTITLES);
    CFont::SetColor(color);
}

float MeasureTextV(const char* text, float scaleW, float scaleH) {
    ApplyFontState(scaleW, scaleH, CRGBA(255, 255, 255, 255));
    return PxToVirtualX(CFont::GetStringWidth(text, true, false));
}

void DrawTextFit(float x, float y, float scaleW, float scaleH, const CRGBA& color,
                 bool rightAlign, const std::string& textIn, float maxW) {
    if (textIn.empty()) return;

    std::string text = textIn;
    float w = MeasureTextV(text.c_str(), scaleW, scaleH);

    if (maxW > 0.0f && w > maxW) {
        float k = (std::max)(maxW / w, kMinShrink);
        scaleW *= k;
        scaleH *= k;
        w = MeasureTextV(text.c_str(), scaleW, scaleH);

        if (w > maxW) {
            while (text.size() > 1) {
                text.pop_back();
                std::string candidate = text + "..";
                w = MeasureTextV(candidate.c_str(), scaleW, scaleH);
                if (w <= maxW) {
                    text = candidate;
                    break;
                }
            }
        }
    }

    float drawX = rightAlign ? (x - w) : x;
    ApplyFontState(scaleW, scaleH, color);
    CFont::PrintString(SX(drawX), SY(y), text.c_str());
}

void DrawBox(float x, float y, float w, float h, const CRGBA& color) {
    CSprite2d::DrawRect(CRect(SX(x), SY(y), SX(x + w), SY(y + h)), color);
}

void RenderMenu() {
    if (!g_MenuOpen) return;
    if (IsGameBusy()) return;

    const CRGBA colBorder(96, 96, 104, 255);
    const CRGBA colBgDark(14, 14, 16, 232);
    const CRGBA colHeaderBg(26, 26, 30, 248);
    const CRGBA colSubHeaderBg(20, 20, 24, 245);
    const CRGBA colRowSelected(64, 64, 72, 238);
    const CRGBA colRowEven(20, 20, 23, 180);
    const CRGBA colAccentWhite(245, 245, 245, 255);
    const CRGBA colTextWhite(248, 248, 248, 255);
    const CRGBA colTextSilver(195, 195, 202, 255);
    const CRGBA colTextGray(138, 138, 146, 255);

    const float panelX = 16.0f;
    const float panelY = 34.0f;
    const float panelW = 205.0f;
    const float headerH = 20.0f;
    const float subHeaderH = 13.0f;
    const float rowH = 14.0f;
    const float statusH = 13.0f;
    const float footerH = 13.0f;
    const float bodyPad = 2.0f;
    const float padL = 7.0f;
    const float padR = 6.0f;

    const float hdrSW = 0.27f, hdrSH = 0.58f;
    const float langSW = 0.15f, langSH = 0.32f;
    const float subSW = 0.19f, subSH = 0.40f;
    const float rowSW = 0.21f, rowSH = 0.45f;
    const float idSW = 0.18f, idSH = 0.40f;
    const float statSW = 0.18f, statSH = 0.38f;
    const float footSW = 0.16f, footSH = 0.34f;

    int visibleRows = 5;
    if (g_Screen == MenuScreen::CategorySelect) {
        visibleRows = static_cast<int>(WeaponCategory::Count);
    } else if (g_Screen == MenuScreen::WeaponList) {
        visibleRows = g_FilteredWeapons.empty()
            ? 1
            : (std::min)(kItemsPerPage, static_cast<int>(g_FilteredWeapons.size()));
    } else if (g_Screen == MenuScreen::ManualInput || g_Screen == MenuScreen::AmmoInput) {
        visibleRows = 3;
    }

    const float bodyH = static_cast<float>(visibleRows) * rowH + bodyPad * 2.0f;
    const float totalH = headerH + subHeaderH + bodyH + statusH + footerH;

    DrawBox(panelX - 1.0f, panelY - 1.0f, panelW + 2.0f, totalH + 2.0f, colBorder);
    DrawBox(panelX, panelY, panelW, totalH, colBgDark);

    DrawBox(panelX, panelY, panelW, headerH, colHeaderBg);
    DrawBox(panelX, panelY, 2.5f, headerH, colAccentWhite);

    const char* langTag = "ENG/US";
    const float langW = MeasureTextV(langTag, langSW, langSH);
    DrawTextFit(panelX + panelW - padR, TextY(panelY, headerH, langSH), langSW, langSH,
                colTextGray, true, langTag, 0.0f);
    DrawTextFit(panelX + padL + 2.0f, TextY(panelY, headerH, hdrSH), hdrSW, hdrSH,
                colTextWhite, false, "Weapon Spawner By Vynnn",
                panelW - (padL + 2.0f) - padR - langW - 6.0f);

    const float subY = panelY + headerH;
    DrawBox(panelX, subY, panelW, subHeaderH, colSubHeaderBg);
    DrawBox(panelX, subY + subHeaderH - 0.7f, panelW, 0.7f, colBorder);

    std::string subLeft;
    std::string subRight;
    if (g_Screen == MenuScreen::Main) {
        subLeft = "MAIN MENU";
        subRight = "5 OPTIONS";
    } else if (g_Screen == MenuScreen::CategorySelect) {
        subLeft = (g_SelectedSource == WeaponSource::Original)
            ? "ORIGINAL CATEGORIES"
            : "ADD-ON FLA CATEGORIES";
        subRight = "10 TYPES";
    } else if (g_Screen == MenuScreen::WeaponList) {
        const char* srcTag = (g_SelectedSource == WeaponSource::Original) ? "ORI" : "FLA";
        subLeft = std::string(srcTag) + " - " + GetCategoryShortName(g_SelectedCategory) + " (A-Z)";

        char counterBuf[32];
        if (g_FilteredWeapons.empty()) {
            snprintf(counterBuf, sizeof(counterBuf), "0 / 0");
        } else {
            snprintf(counterBuf, sizeof(counterBuf), "%d / %d",
                     g_ListIndex + 1, static_cast<int>(g_FilteredWeapons.size()));
        }
        subRight = counterBuf;
    } else if (g_Screen == MenuScreen::ManualInput) {
        subLeft = "MANUAL SPAWN";
        subRight = "WEAP / MDL ID";
    } else {
        subLeft = "SET AMMO AMOUNT";
        subRight = "MAX 99999";
    }

    const float subTextY = TextY(subY, subHeaderH, subSH);
    const float subRightW = MeasureTextV(subRight.c_str(), subSW, subSH);
    DrawTextFit(panelX + panelW - padR, subTextY, subSW, subSH, colTextGray, true, subRight, 0.0f);
    DrawTextFit(panelX + padL, subTextY, subSW, subSH, colTextSilver, false, subLeft,
                panelW - padL - padR - subRightW - 6.0f);

    const float bodyTop = subY + subHeaderH;
    const float curY = bodyTop + bodyPad;

    auto drawRowBackground = [&](float ry, bool sel, bool alt) {
        if (sel) {
            DrawBox(panelX + 2.0f, ry, panelW - 4.0f, rowH - 1.0f, colRowSelected);
            DrawBox(panelX + 2.0f, ry, 2.0f, rowH - 1.0f, colAccentWhite);
        } else if (alt) {
            DrawBox(panelX + 2.0f, ry, panelW - 4.0f, rowH - 1.0f, colRowEven);
        }
    };

    const float rowTextX = panelX + padL + 2.0f;
    const float rowTextMaxW = panelW - (padL + 2.0f) - padR;

    if (g_Screen == MenuScreen::Main) {
        char oriLabel[48];
        snprintf(oriLabel, sizeof(oriLabel), "1. Original Weapons (%d)", static_cast<int>(g_OriginalWeapons.size()));

        char addonLabel[48];
        snprintf(addonLabel, sizeof(addonLabel), "2. Add-on FLA (%d)", static_cast<int>(g_AddonWeapons.size()));

        const char* items[5] = {
            oriLabel,
            addonLabel,
            "3. Manual Spawn (ID)",
            "4. Remove Held Weapon",
            "5. Remove All Weapons"
        };

        for (int i = 0; i < 5; ++i) {
            float ry = curY + i * rowH;
            bool sel = (i == g_MainIndex);
            drawRowBackground(ry, sel, i % 2 == 1);
            DrawTextFit(rowTextX, TextY(ry, rowH - 1.0f, rowSH), rowSW, rowSH,
                        sel ? colTextWhite : colTextSilver, false, items[i], rowTextMaxW);
        }
    } else if (g_Screen == MenuScreen::CategorySelect) {
        constexpr int kCatCount = static_cast<int>(WeaponCategory::Count);
        for (int i = 0; i < kCatCount; ++i) {
            float ry = curY + i * rowH;
            bool sel = (i == g_CategoryIndex);
            drawRowBackground(ry, sel, i % 2 == 1);

            WeaponCategory cat = static_cast<WeaponCategory>(i);
            int count = GetCategoryCount(g_SelectedSource, cat);

            char countBuf[24];
            snprintf(countBuf, sizeof(countBuf), "(%d)", count);
            const float countW = MeasureTextV(countBuf, idSW, idSH);

            const float textY = TextY(ry, rowH - 1.0f, rowSH);
            const float countY = TextY(ry, rowH - 1.0f, idSH);

            DrawTextFit(panelX + panelW - padR, countY, idSW, idSH,
                        sel ? colTextWhite : colTextGray, true, countBuf, 0.0f);
            DrawTextFit(rowTextX, textY, rowSW, rowSH,
                        sel ? colTextWhite : colTextSilver, false,
                        GetCategoryLabel(cat), rowTextMaxW - countW - 5.0f);
        }
    } else if (g_Screen == MenuScreen::WeaponList) {
        if (g_FilteredWeapons.empty()) {
            DrawTextFit(rowTextX, TextY(curY, rowH - 1.0f, rowSH), rowSW, rowSH, colTextGray, false,
                        "No weapons in this category.", rowTextMaxW);
        } else {
            int total = static_cast<int>(g_FilteredWeapons.size());
            int pageStart = (g_ListIndex / kItemsPerPage) * kItemsPerPage;
            int pageEnd = (std::min)(pageStart + kItemsPerPage, total);

            for (int idx = pageStart; idx < pageEnd; ++idx) {
                int row = idx - pageStart;
                float ry = curY + row * rowH;
                bool sel = (idx == g_ListIndex);
                drawRowBackground(ry, sel, row % 2 == 1);

                const float textY = TextY(ry, rowH - 1.0f, rowSH);
                const float idTextY = TextY(ry, rowH - 1.0f, idSH);

                int shownId = (g_SelectedSource == WeaponSource::Original)
                    ? g_FilteredWeapons[idx].weaponType
                    : g_FilteredWeapons[idx].modelId;

                char idBuf[24];
                snprintf(idBuf, sizeof(idBuf), "[%d]", shownId);
                const float idW = MeasureTextV(idBuf, idSW, idSH);
                DrawTextFit(panelX + panelW - padR, idTextY, idSW, idSH,
                            sel ? colTextWhite : colTextGray, true, idBuf, 0.0f);

                DrawTextFit(rowTextX, textY, rowSW, rowSH,
                            sel ? colTextWhite : colTextSilver, false,
                            g_FilteredWeapons[idx].displayName, rowTextMaxW - idW - 5.0f);
            }
        }
    } else if (g_Screen == MenuScreen::ManualInput) {
        DrawTextFit(rowTextX, TextY(curY, rowH, rowSH), rowSW, rowSH, colTextSilver, false,
                    "Enter Weapon/Model ID (e.g. 31 / 21000):", rowTextMaxW);

        const float boxY = curY + rowH;
        DrawBox(panelX + padL, boxY, panelW - padL * 2.0f, rowH, colBorder);
        DrawBox(panelX + padL + 1.0f, boxY + 1.0f, panelW - padL * 2.0f - 2.0f, rowH - 2.0f, colRowSelected);

        std::string inputDisplay = g_ManualIdBuffer.empty() ? "_" : (g_ManualIdBuffer + "_");
        DrawTextFit(panelX + padL + 5.0f, TextY(boxY, rowH, 0.50f), 0.24f, 0.50f, colTextWhite, false,
                    inputDisplay, panelW - padL * 2.0f - 10.0f);

        std::string previewText = "Preview: -";
        if (!g_ManualIdBuffer.empty()) {
            int typedId = std::stoi(g_ManualIdBuffer);
            WeaponEntry resolved{};
            if (TryResolveManualInput(typedId, resolved)) {
                previewText = "Preview: " + resolved.displayName;
            } else {
                previewText = "Preview: invalid weapon ID";
            }
        }
        const float previewTop = curY + rowH * 2.0f + 1.0f;
        DrawTextFit(rowTextX, TextY(previewTop, rowH - 1.0f, subSH), subSW, subSH, colTextGray, false,
                    previewText, rowTextMaxW);
    } else if (g_Screen == MenuScreen::AmmoInput) {
        std::string promptLabel = g_PendingWeapon.hasAmmo
            ? "Enter Ammo Count (1 - 99999):"
            : "Melee / Gear (Fixed 1 Unit):";
        DrawTextFit(rowTextX, TextY(curY, rowH, rowSH), rowSW, rowSH, colTextSilver, false,
                    promptLabel, rowTextMaxW);

        const float boxY = curY + rowH;
        DrawBox(panelX + padL, boxY, panelW - padL * 2.0f, rowH, colBorder);
        DrawBox(panelX + padL + 1.0f, boxY + 1.0f, panelW - padL * 2.0f - 2.0f, rowH - 2.0f, colRowSelected);

        std::string ammoDisplay = g_PendingWeapon.hasAmmo
            ? (g_AmmoBuffer.empty() ? "_" : (g_AmmoBuffer + "_"))
            : "1 (N/A)";
        DrawTextFit(panelX + padL + 5.0f, TextY(boxY, rowH, 0.50f), 0.24f, 0.50f, colTextWhite, false,
                    ammoDisplay, panelW - padL * 2.0f - 10.0f);

        std::string selectedText = "Weapon: " + g_PendingWeapon.displayName;
        const float previewTop = curY + rowH * 2.0f + 1.0f;
        DrawTextFit(rowTextX, TextY(previewTop, rowH - 1.0f, subSH), subSW, subSH, colTextGray, false,
                    selectedText, rowTextMaxW);
    }

    const float statusY = bodyTop + bodyH;
    DrawBox(panelX, statusY, panelW, statusH, colSubHeaderBg);
    DrawBox(panelX, statusY, panelW, 0.7f, colBorder);
    DrawTextFit(panelX + padL, TextY(statusY, statusH, statSH), statSW, statSH, colTextWhite, false,
                g_StatusMessage, panelW - padL - padR);

    const float footerY = statusY + statusH;
    DrawBox(panelX, footerY, panelW, footerH, colHeaderBg);

    const char* hint = "";
    if (g_Screen == MenuScreen::ManualInput) {
        hint = "[0-9] Type  [ENTER] Next  [BKSP] Del/Back";
    } else if (g_Screen == MenuScreen::AmmoInput) {
        hint = "[0-9] Ammo  [ENTER] Give  [BKSP] Del/Back";
    } else if (g_Screen == MenuScreen::Main) {
        hint = "[UP/DN] Select  [ENTER] Run  [BKSP] Close";
    } else if (g_Screen == MenuScreen::CategorySelect) {
        hint = "[UP/DN] Select  [ENTER] Open  [BKSP] Back";
    } else {
        hint = "[UP/DN] Select  [</>] Page  [ENTER] Pick  [BKSP] Back";
    }
    DrawTextFit(panelX + padL, TextY(footerY, footerH, footSH), footSW, footSH, colTextGray, false,
                hint, panelW - padL - padR);
}

class WeaponSpawnerByVynnn {
public:
    WeaponSpawnerByVynnn() {
        Events::gameProcessEvent += [] {
            HandleInput();
        };

        Events::drawingEvent += [] {
            RenderMenu();
        };
    }
} g_WeaponSpawnerByVynnn;

} // namespace