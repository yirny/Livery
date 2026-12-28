// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants  - the INI's sections, keys and defaults (kIniKeys, with the comments a new
//                file gets), the setting options, the access tiers
//   State      - each setting as last read or chosen, in atomics the game and render threads share
//   Keys       - the hotkey's modifiers and key names; the controller hotkey's buttons
//   INI        - Livery.ini's own writer (WriteIniValues: one read and one write, in the file's
//                encoding, through a temporary file), the template, the keys a newer version
//                adds, and each setting's save and load
//   Page       - the SKSE Menu Framework settings page: hotkey picking, Restore defaults,
//                Release everyone, window skin, NPC access, Gear in unused slots and the rest
//   Settings   - Load at start, RegisterMenu, and the getters and setters the plugin calls
//
// Keep imgui.h out of this file: SKSEMenuFramework.h defines IM_COL32 and other
// ImGui macros of its own. Its ImGuiMCP calls draw with SKSE Menu Framework's
// ImGui context, not the one Hooks.cpp creates.
#include "PCH.h"

#include "Settings.h"

#include "PieceFile.h"
#include "Strings.h"
#include "Utils.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <limits>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <SKSEMenuFramework.h>

#include "sarrai/Palettes.h"

namespace
{
	constexpr auto kIniSection = L"General";
	constexpr auto kFollowersAndSpouseKey = L"FollowersAndSpouse";
	constexpr auto kFriendsKey = L"Friends";
	constexpr auto kOtherNpcsKey = L"OtherNPCs";
	constexpr auto kLivePreviewKey = L"LivePreview";
	constexpr auto kNpcReactionKey = L"NpcReaction";
	constexpr auto kCorpseLootKey = L"CorpseLoot";
	constexpr auto kUnusedSlotsKey = L"UnusedSlots";
	constexpr auto kShowNotificationsKey = L"ShowNotifications";
	constexpr auto kUiSection = L"UI";
	constexpr auto kPaletteKey = L"Palette";
	constexpr auto kMenuSoundsKey = L"MenuSounds";
	constexpr auto kLanguageKey = L"Language";
	constexpr auto kHotkeySection = L"Hotkey";
	constexpr auto kHotkeyKeyKey = L"Key";
	constexpr auto kHotkeyModifierKey = L"Modifier";
	constexpr auto kHotkeyGamepadKey = L"Gamepad";
	constexpr auto kHotkeyGamepadModifierKey = L"GamepadModifier";
	constexpr auto kCameraSection = L"Camera";
	constexpr auto kSpeedPercentKey = L"SpeedPercent";
	constexpr auto kPlayerSection = L"Player";
	constexpr auto kEquipmentKey = L"Equipment";
	constexpr auto kAddMissingKey = L"AddMissingPieces";  // before Equipment; read only to carry it over (MigratedPlayerEquipment)
	constexpr auto kWindowSection = L"Window";
	constexpr auto kShowPlayerInventoryKey = L"ShowPlayerInventory";
	constexpr auto kShowPlayerWornKey = L"ShowPlayerWornPieces";
	constexpr auto kShowSlotColumnKey = L"ShowSlotColumn";
	constexpr auto kShowVariationsKey = L"ShowVariations";
	constexpr auto kItemChestsKey = L"ItemChests";
	constexpr auto kCustomSituationsKey = L"CustomSituations";
	constexpr auto kNpcGroupsKey = L"NpcGroups";
	constexpr auto kHostileGroupsKey = L"HostileGroups";
	constexpr auto kOutfitSortKey = L"OutfitSort";
	constexpr auto kOutfitSortDescendingKey = L"OutfitSortDescending";
	constexpr auto kItemSortKey = L"ItemSort";
	constexpr auto kItemSortDescendingKey = L"ItemSortDescending";
	constexpr auto kStoredItemColumnsKey = L"StoredItemColumns";
	constexpr auto kStoredItemSortKey = L"StoredItemSort";

	// The outfit lists' closed category headings, in Settings::OutfitList's order: category ids
	// joined by commas, 0 for Uncategorized. Not in kIniKeys: the window's state, written as it
	// closes once a heading was closed.
	constexpr std::array<const wchar_t*, 4> kCollapsedCategoriesKeys{ L"CollapsedCategoriesWardrobe", L"CollapsedCategoriesSituations",
		L"CollapsedCategoriesLoad", L"CollapsedCategoriesUpdate" };
	// 1 once the window explained the Wardrobe's storage (Settings::StorageExplained). Not in
	// kIniKeys: the window's state, written once.
	constexpr auto kStorageExplainedKey = L"StorageExplained";

	constexpr auto kTransferSection = L"Transfer";
	constexpr auto kProtectFavoritesKey = L"ProtectFavorites";
	constexpr auto kSituationsSection = L"Situations";
	constexpr auto kSituationsEnableKey = L"Enable";
	constexpr auto kNotifyChangesKey = L"NotifyChanges";
	constexpr auto kDressIntervalKey = L"DressInterval";  // not in kIniKeys: added by hand (docs/DEVELOPMENT.md)
	constexpr auto kUninstallSection = L"Uninstall";
	constexpr auto kReleaseEveryoneKey = L"ReleaseEveryone";
	constexpr auto kDebugSection = L"Debug";  // not in kIniKeys: added by hand for testing (docs/DEVELOPMENT.md)
	constexpr auto kAllowConsoleKey = L"AllowConsole";
	constexpr auto kDumpBipedKey = L"DumpBiped";
	constexpr auto kVariationTestKey = L"VariationTest";

	constexpr auto kPaletteDir = L"Data/SKSE/Plugins/Livery/palettes";
	constexpr auto kDefaultPalette = L"Modern";  // only when Livery.ini lacks [UI] Palette and could not be written (see NewKeyValue)
	constexpr auto kAutoLanguage = L"Auto";      // [UI] Language for the game's own; keep in step with kIniKeys

	constexpr auto kMenuSource = "SKSE Menu Framework";  // the settings page, as the log names it

	constexpr float kDefaultSpeedPercent = 100.0f;  // keep in step with kIniKeys
	constexpr float kMinSpeedPercent = 10.0f;
	constexpr float kMaxSpeedPercent = 200.0f;

	// [Situations] DressInterval, in seconds: the situation poll's interval while someone's turn was
	// left to a later poll. Up to the poll's own interval (1 s), past which it would slow nothing.
	constexpr float kDefaultDressInterval = 0.25f;
	constexpr float kMinDressInterval = 0.05f;
	constexpr float kMaxDressInterval = 1.0f;

	using Key = RE::BSKeyboardDevice::Keys::Key;
	constexpr std::uint32_t kDefaultHotkey = Key::kV;            // keep in step with kIniKeys
	constexpr std::uint32_t kDefaultModifier = Key::kLeftShift;  // keep in step with kIniKeys
	constexpr std::uint32_t kNoModifier = 0;

	// A controller button is its ButtonEvent ID code: an XInput button mask, or 9 / 10 for a trigger.
	using Pad = RE::BSWin32GamepadDevice::Keys::Key;
	constexpr std::uint32_t kNoGamepadButton = 0;  // the controller hotkey's default and its "none"; keep in step with kIniKeys

	// The sort columns as the INI names them, in the lists' column order (Settings::SortOrder).
	constexpr std::array<const wchar_t*, 3> kOutfitSortColumns{ L"Icon", L"Name", L"Custom" };
	constexpr std::array<const wchar_t*, 3> kItemSortColumns{ L"Name", L"Type", L"Slot" };
	constexpr Settings::SortOrder           kDefaultOutfitSort{ 1, false };  // Name ascending; keep in step with kIniKeys
	constexpr Settings::SortOrder           kDefaultItemSort{ 0, false };    // Name ascending; keep in step with kIniKeys

	// The storage popups' columns as the INI names them, in StorageBrowser::Column's order
	// (Settings::ItemTableView), and their view's defaults; keep in step with kIniKeys.
	constexpr std::array<const wchar_t*, 8> kStoredItemColumns{ L"Name", L"Enchantment", L"Improvement", L"Class", L"Type", L"Slot", L"Outfits", L"Collections" };
	constexpr auto                          kDefaultStoredItemColumns = L"Enchantment,Improvement,Class,Type,Outfits";
	constexpr auto                          kDefaultStoredItemSort = L"Name";

	// The profile API reads an INI that starts with this mark (Notepad's "Unicode") as UTF-16 LE,
	// any other in the ANSI code page.
	constexpr std::string_view kUtf16Bom = "\xFF\xFE";

	struct IniKey
	{
		const wchar_t* section;
		const wchar_t* key;
		const wchar_t* defaultValue;
		const wchar_t* comment;  // written as "; " lines above the key; '\n' separates lines
	};

	// Every key the INI can hold, grouped by section. The INI is not shipped: it is
	// created from this table on first start, and keys a newer version adds are
	// appended to the player's file, so an update never resets their settings.
	constexpr std::array<IniKey, 35> kIniKeys{ {
		{ kIniSection, kFollowersAndSpouseKey, L"Full",
			L"What the hotkey lets you do with your followers and spouse. You can always open Livery for yourself.\n"
			L"Full = dress them and save what they wear. SaveOnly = only save what they wear as an outfit. Off = nothing." },
		{ kIniSection, kFriendsKey, L"SaveOnly",
			L"The same, for NPCs who count you as a friend or better." },
		{ kIniSection, kOtherNpcsKey, L"Off",
			L"The same, for every other adult NPC." },
		{ kIniSection, kLivePreviewKey, L"1",
			L"1 = Livery opens with Live Preview on: the game keeps running and the character wears the selected items.\n"
			L"0 = it opens with Live Preview off and the game paused." },
		{ kIniSection, kNpcReactionKey, L"1",
			L"1 = with Live Preview on, the NPC turns toward you and greets you when Livery opens." },
		{ kIniSection, kCorpseLootKey, L"Livery",
			L"Which outfit stays on the corpse of an NPC dressed by Livery.\n"
			L"Both = both outfits. Livery = their original outfit is removed, except a unique NPC's, enchanted items, quest items\n"
			L"and the items listed in Data/SKSE/Plugins/Livery/CorpseLoot. Original = Livery takes back its items and restores their original outfit." },
		{ kIniSection, kUnusedSlotsKey, L"ExceptHeadgear",
			L"What NPCs in a Livery outfit may equip in body slots the outfit doesn't use, such as a helmet you give them.\n"
			L"All = anything. ExceptHeadgear = anything but helmets, hoods and circlets. OutfitOnly = nothing." },
		{ kIniSection, kShowNotificationsKey, L"1",
			L"1 = Livery shows its messages on screen.\n"
			L"0 = only a message when the hotkey cannot open Livery. NotifyChanges requires this to be enabled." },
		{ kUiSection, kPaletteKey, L"Modern",  // a new key gets DetectUiPalette's choice instead (NewKeyValue)
			L"Window skin: a palette file in Data/SKSE/Plugins/Livery/palettes, named without .ini\n"
			L"(Modern, Edge, Vanilla, Nordic, or your own copy of one).\n"
			L"The first time, Livery picks the one that suits your UI mod." },
		{ kUiSection, kMenuSoundsKey, L"1",
			L"1 = Livery plays the game's menu sounds as it opens and as you click in it." },
		{ kUiSection, kLanguageKey, kAutoLanguage,
			L"Language of Livery's window and messages. Auto = the game's language.\n"
			L"Or a language name, such as JAPANESE for Interface/Translations/Livery_JAPANESE.txt." },
		{ kHotkeySection, kHotkeyKeyKey, L"47",
			L"Opens Livery for the NPC under your crosshair, or for yourself if no NPC is targeted.\n"
			L"A DirectInput scan code (47 = V)." },
		{ kHotkeySection, kHotkeyModifierKey, L"42",
			L"Key to hold with the hotkey: 0 = none, 42 = Shift, 29 = Ctrl, 56 = Alt. Left and right count the same." },
		{ kHotkeySection, kHotkeyGamepadKey, L"0",
			L"Opens Livery from a controller, as the hotkey does. 0 = none.\n"
			L"An XInput button code (4096 = A, 8192 = B, 16384 = X, 32768 = Y). In game, set it on Livery's settings page." },
		{ kHotkeySection, kHotkeyGamepadModifierKey, L"0",
			L"Button to hold with it: 0 = none, 256 = LB, 512 = RB, 9 = LT, 10 = RT." },
		{ kCameraSection, kSpeedPercentKey, L"100",
			L"Preview camera speed in percent (10 to 200, 100 = normal): W / A / S / D, mouse drag and wheel zoom.\n"
			L"Hold Shift to move at half speed." },
		{ kPlayerSection, kEquipmentKey, L"ActualItems",  // an INI from before it carries AddMissingPieces over (NewKeyValue)
			L"Where the items you wear come from: ItemsAndCopies, ActualItems or InventoryOnly.\n"
			L"ItemsAndCopies = your inventory and the Wardrobe, and free copies of items you don't have.\n"
			L"ActualItems = your inventory and the Wardrobe, no copies.\n"
			L"InventoryOnly = your inventory only; saving an outfit doesn't store your items in the Wardrobe." },
		{ kWindowSection, kShowPlayerInventoryKey, L"1",
			L"1 = an NPC's window also lists your armor, under \"<your name>'s Inventory\"." },
		{ kWindowSection, kShowPlayerWornKey, L"0",
			L"1 = that list includes your equipped armor. 0 = it leaves it out unless you carry another copy.\n"
			L"In game this is \"Exclude equipped items\", reversed." },
		{ kWindowSection, kShowSlotColumnKey, L"0",
			L"1 = the item list shows a Slot column: each item's body slot numbers (32, 34)." },
		{ kWindowSection, kShowVariationsKey, L"1",
			L"1 = the Dress page lists Variations: items similar to your selection, from your outfits and collections." },
		{ kWindowSection, kItemChestsKey, L"0",
			L"1 = Livery has a Collections tab: a collection holds any number of items, several for one body slot too,\n"
			L"which you can load on the Dress page. Collections are kept in chests.json beside outfits.json." },
		{ kWindowSection, kCustomSituationsKey, L"0",
			L"1 = the Situations page lets you create your own situations, order them and edit every situation's conditions.\n"
			L"0 = situations you made stay in use, but none can be created or edited. They are kept in situations.json." },
		{ kWindowSection, kNpcGroupsKey, L"0",
			L"1 = Assign outfits to entire groups of NPCs, such as guards or bandits, and add a Groups tab to Livery.\n"
			L"0 = NPCs return to their original outfits. Your groups are kept in groups.json." },
		{ kWindowSection, kHostileGroupsKey, L"0",
			L"1 = Allow groups to dress NPCs belonging to hostile factions, such as bandits and Forsworn.\n"
			L"0 = Exclude these NPCs from all groups.\n"
			L"Requires NpcGroups=1." },
		{ kWindowSection, kOutfitSortKey, L"Name",
			L"How Livery sorts its outfit lists: Icon, Name or Custom (the order you drag outfits into). Livery remembers the column label you last clicked." },
		{ kWindowSection, kOutfitSortDescendingKey, L"0",
			L"1 = that order is reversed." },
		{ kWindowSection, kItemSortKey, L"Name",
			L"How Livery sorts its item lists: Name, Type or Slot, remembered the same way.\n"
			L"Slot needs ShowSlotColumn=1; without it, and in an outfit's details, the lists sort by Name." },
		{ kWindowSection, kItemSortDescendingKey, L"0",
			L"1 = that order is reversed." },
		{ kWindowSection, kStoredItemColumnsKey, kDefaultStoredItemColumns,
			L"The columns of Manage Stored Items, beside Name: Enchantment, Improvement, Class, Type, Slot, Outfits, Collections." },
		{ kWindowSection, kStoredItemSortKey, kDefaultStoredItemSort,
			L"How Manage Stored Items sorts its items: up to three of its columns, the one you clicked last first.\n"
			L"A minus before a column (-Improvement) reverses its order." },
		{ kTransferSection, kProtectFavoritesKey, L"1",
			L"1 = your inventory list in an NPC's window leaves out your favorites. Quest items are always left out." },
		{ kSituationsSection, kSituationsEnableKey, L"1",
			L"1 = characters change outfits based on the current situation (Town, Cold, etc.).\n"
			L"0 = everyone wears their default outfit. Your outfit assignments are kept." },
		{ kSituationsSection, kNotifyChangesKey, L"0",
			L"1 = a message tells you when a character changes outfit as a situation (Town, Cold, ...) starts or ends." },
		{ kUninstallSection, kReleaseEveryoneKey, L"0",
			L"1 = each time you load a save, Livery takes its outfits off everyone and tells you, until you set this back to 0.\n"
			L"Use it before you uninstall Livery if you don't have SKSE Menu Framework, whose Livery page has a \"Release everyone\" button." },
	} };

	// A modifier is named by its left-hand code in the INI and the picker; either side counts.
	struct Modifier
	{
		std::uint32_t left;
		std::uint32_t right;
	};
	constexpr std::array<Modifier, 3> kModifiers{ {
		{ Key::kLeftShift, Key::kRightShift },
		{ Key::kLeftControl, Key::kRightControl },
		{ Key::kLeftAlt, Key::kRightAlt },
	} };

	// Every controller button the controller hotkey accepts, with the name the settings page shows.
	struct GamepadButton
	{
		std::uint32_t code;
		const char*   name;
	};
	constexpr std::array<GamepadButton, 16> kGamepadButtons{ {
		{ Pad::kA, "A" },
		{ Pad::kB, "B" },
		{ Pad::kX, "X" },
		{ Pad::kY, "Y" },
		{ Pad::kLeftShoulder, "LB" },
		{ Pad::kRightShoulder, "RB" },
		{ Pad::kLeftTrigger, "LT" },
		{ Pad::kRightTrigger, "RT" },
		{ Pad::kStart, "Start" },
		{ Pad::kBack, "Back" },
		{ Pad::kLeftThumb, "LS" },
		{ Pad::kRightThumb, "RS" },
		{ Pad::kUp, "D-pad Up" },
		{ Pad::kDown, "D-pad Down" },
		{ Pad::kLeft, "D-pad Left" },
		{ Pad::kRight, "D-pad Right" },
	} };
	// The buttons that can be held with the controller hotkey, as Shift, Ctrl and Alt are with the hotkey.
	constexpr std::array<std::uint32_t, 4> kGamepadModifiers{ Pad::kLeftShoulder, Pad::kRightShoulder, Pad::kLeftTrigger,
		Pad::kRightTrigger };

	using Settings::NpcAccess;

	struct NpcAccessOption
	{
		const wchar_t* iniValue;
		Strings::Text  label;
	};
	// In NpcAccess order.
	constexpr std::array<NpcAccessOption, 3> kNpcAccessOptions{ {
		{ L"Full", Strings::Text::kSetFullManagement },
		{ L"SaveOnly", Strings::Text::kSetSaveOnly },
		{ L"Off", Strings::Text::kSetDisabled },
	} };

	struct AccessTierSetting
	{
		const wchar_t* key;
		Strings::Text  label;
		Strings::Text  who;            // the tooltip's first line
		NpcAccess      defaultAccess;  // keep in step with kIniKeys
	};
	// In AccessTier order.
	constexpr std::array<AccessTierSetting, 3> kAccessTiers{ {
		{ kFollowersAndSpouseKey, Strings::Text::kSetFollowers, Strings::Text::kSetFollowersWho, NpcAccess::kFull },
		{ kFriendsKey, Strings::Text::kSetFriends, Strings::Text::kSetFriendsWho, NpcAccess::kSaveOnly },
		{ kOtherNpcsKey, Strings::Text::kSetOtherNpcs, Strings::Text::kSetOtherNpcsWho, NpcAccess::kDisabled },
	} };

	std::array<std::atomic<NpcAccess>, kAccessTiers.size()> g_npcAccess{ NpcAccess::kFull, NpcAccess::kSaveOnly, NpcAccess::kDisabled };

	using Settings::UnusedSlots;

	struct UnusedSlotsOption
	{
		const wchar_t* iniValue;
		Strings::Text  label;
	};
	// In UnusedSlots order.
	constexpr std::array<UnusedSlotsOption, 3> kUnusedSlotsOptions{ {
		{ L"All", Strings::Text::kSetAllowAll },
		{ L"ExceptHeadgear", Strings::Text::kSetExceptHeadgear },
		{ L"OutfitOnly", Strings::Text::kSetBlockAll },
	} };

	constexpr auto kDefaultUnusedSlots = UnusedSlots::kExceptHeadgear;  // keep in step with kIniKeys

	std::atomic<UnusedSlots> g_unusedSlots{ kDefaultUnusedSlots };

	using Settings::CorpseLoot;

	struct CorpseLootOption
	{
		const wchar_t* iniValue;
		Strings::Text  label;
	};
	// In CorpseLoot order.
	constexpr std::array<CorpseLootOption, 3> kCorpseLootOptions{ {
		{ L"Both", Strings::Text::kSetCorpseLootBoth },
		{ L"Livery", Strings::Text::kSetCorpseLootLivery },
		{ L"Original", Strings::Text::kSetCorpseLootOriginal },
	} };

	constexpr auto kDefaultCorpseLoot = CorpseLoot::kLivery;  // keep in step with kIniKeys

	std::atomic<CorpseLoot> g_corpseLoot{ kDefaultCorpseLoot };

	using Settings::PlayerEquipment;

	struct PlayerEquipmentOption
	{
		const wchar_t* iniValue;
		Strings::Text  label;
	};
	// In PlayerEquipment order.
	constexpr std::array<PlayerEquipmentOption, 3> kPlayerEquipmentOptions{ {
		{ L"ItemsAndCopies", Strings::Text::kSetItemsAndCopies },
		{ L"ActualItems", Strings::Text::kSetActualItemsOnly },
		{ L"InventoryOnly", Strings::Text::kSetInventoryOnly },
	} };

	constexpr auto kDefaultPlayerEquipment = PlayerEquipment::kActualItems;  // keep in step with kIniKeys

	std::atomic<PlayerEquipment> g_playerEquipment{ kDefaultPlayerEquipment };

	std::atomic<bool>          g_livePreview{ true };
	std::atomic<bool>          g_npcReaction{ true };
	std::atomic<bool>          g_menuSounds{ true };
	std::atomic<std::uint32_t> g_hotkey{ kDefaultHotkey };
	std::atomic<std::uint32_t> g_modifier{ kDefaultModifier };         // left-hand code of a kModifiers entry, or kNoModifier
	std::atomic<bool>          g_pickingHotkey{ false };               // the settings page waits for the next key
	std::atomic<std::uint32_t> g_gamepadButton{ kNoGamepadButton };    // a kGamepadButtons code, or kNoGamepadButton
	std::atomic<std::uint32_t> g_gamepadModifier{ kNoGamepadButton };  // a kGamepadModifiers code, or kNoGamepadButton
	std::atomic<float>         g_speedPercent{ kDefaultSpeedPercent };
	std::atomic<bool>          g_showPlayerInventory{ true };
	std::atomic<bool>          g_showPlayerWorn{ false };
	std::atomic<bool>          g_showSlotColumn{ false };
	std::atomic<bool>          g_showVariations{ true };
	std::atomic<bool>          g_itemChests{ false };
	std::atomic<bool>          g_customSituations{ false };
	std::atomic<bool>          g_npcGroups{ false };
	std::atomic<bool>          g_hostileGroups{ false };
	std::atomic<bool>          g_protectFavorites{ true };
	std::atomic<bool>          g_situationsEnabled{ true };
	std::atomic<bool>          g_showNotifications{ true };
	std::atomic<bool>          g_notifySituationChanges{ false };
	std::atomic<bool>          g_releaseEveryoneOnLoad{ false };
	std::atomic<bool>          g_allowConsole{ false };
	std::atomic<bool>          g_dumpBiped{ false };
	std::vector<std::string>   g_variationTestPlugins;  // set once by Load, read-only afterwards
	std::atomic<float>         g_dressInterval{ kDefaultDressInterval };
	std::filesystem::path      g_iniPath;     // set once by Load, read-only afterwards
	void (*g_releaseEveryone)() = nullptr;    // set once by RegisterMenu, before the page can render
	void (*g_groupsChanged)() = nullptr;      // the same
	void (*g_situationsChanged)() = nullptr;  // the same

	std::string g_language;  // [UI] Language, empty for Auto; written once in Load, read-only after

	// The sorts the window's lists open with (Settings::OutfitSort, ItemSort).
	std::atomic<Settings::SortOrder> g_outfitSort{ kDefaultOutfitSort };
	std::atomic<Settings::SortOrder> g_itemSort{ kDefaultItemSort };
	std::atomic<Settings::ItemTableView> g_storedItemView;         // Settings::StoredItemView; Load sets it
	std::atomic<bool>                g_sortsChanged{ false };  // since the last SaveSorts
	std::atomic<bool>                g_storageExplained{ false };

	// The outfit lists' closed category headings (Settings::CollapsedCategories), one per
	// Settings::OutfitList, and whether any changed since the last SaveCollapsedCategories.
	// Contract: read and written under g_collapsedLock (the window's thread and the game thread).
	std::mutex                                                              g_collapsedLock;
	std::array<std::vector<std::uint32_t>, kCollapsedCategoriesKeys.size()> g_collapsed;
	bool                                                                    g_collapsedChanged = false;

	// --- Keys -----------------------------------------------------------------

	// Accepts the left or right code of a modifier; nullptr for any other key.
	const Modifier* FindModifier(std::uint32_t a_code)
	{
		for (const auto& modifier : kModifiers) {
			if (a_code == modifier.left || a_code == modifier.right) {
				return &modifier;
			}
		}
		return nullptr;
	}

	// Contract: reads the keyboard's current DirectInput state, so it is only meaningful
	// while a key event is being handled on the input path. Read directly: linking
	// BSWin32KeyboardDevice::IsPressed pulls in virtuals CommonLibSSE-NG does not define.
	bool IsModifierHeld(const Modifier& a_modifier)
	{
		auto* keyboard = RE::BSInputDeviceManager::GetSingleton()->GetKeyboard();
		if (!keyboard) {
			return false;
		}
		const auto& state = keyboard->GetRuntimeData().curState;
		const auto  pressed = [&](std::uint32_t code) { return code < std::size(state) && (state[code] & 0x80) != 0; };
		return pressed(a_modifier.left) || pressed(a_modifier.right);
	}

	// Windows names the key from its scan code; DirectInput marks extended keys with 0x80.
	std::string KeyName(std::uint32_t a_scanCode)
	{
		constexpr std::uint32_t kExtendedBit = 0x80;
		LONG                    lParam = static_cast<LONG>((a_scanCode & ~kExtendedBit) << 16);
		if (a_scanCode & kExtendedBit) {
			lParam |= 1 << 24;
		}
		wchar_t name[64]{};
		if (::GetKeyNameTextW(lParam, name, static_cast<int>(std::size(name))) > 0) {
			return SKSE::stl::utf16_to_utf8(name).value_or(Strings::Format(Strings::Text::kKeyNumber, a_scanCode));
		}
		return Strings::Format(Strings::Text::kKeyNumber, a_scanCode);
	}

	std::string HotkeyName()
	{
		const auto modifier = g_modifier.load();
		const auto key = KeyName(g_hotkey.load());
		return modifier == kNoModifier ? key : KeyName(modifier) + " + " + key;
	}

	// nullptr for a code that is no controller button Livery knows.
	const char* GamepadButtonName(std::uint32_t a_code)
	{
		for (const auto& button : kGamepadButtons) {
			if (button.code == a_code) {
				return button.name;
			}
		}
		return nullptr;
	}

	bool IsGamepadModifier(std::uint32_t a_code)
	{
		return std::ranges::find(kGamepadModifiers, a_code) != kGamepadModifiers.end();
	}

	// Contract: reads the controller's current XInput state, so it is only meaningful while a
	// button event is being handled on the input path. No controller, or one that is not the
	// game's XInput device (Skyrim VR), holds nothing.
	bool IsGamepadModifierHeld(std::uint32_t a_code)
	{
		auto* manager = RE::BSInputDeviceManager::GetSingleton();
		auto* gamepad = manager ? skyrim_cast<RE::BSWin32GamepadDevice*>(manager->GetGamepad()) : nullptr;
		if (!gamepad) {
			return false;
		}
		const auto& state = gamepad->GetRuntimeData().currentState.gamepad;
		switch (a_code) {
		case Pad::kLeftTrigger:
			return state.leftTrigger > REX::W32::XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
		case Pad::kRightTrigger:
			return state.rightTrigger > REX::W32::XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
		default:
			return (state.buttons & a_code) != 0;
		}
	}

	std::string GamepadHotkeyName()
	{
		const auto* button = GamepadButtonName(g_gamepadButton.load());
		if (!button) {
			return "None";
		}
		const auto* modifier = GamepadButtonName(g_gamepadModifier.load());
		return modifier ? std::format("{} + {}", modifier, button) : std::string{ button };
	}

	// --- INI ------------------------------------------------------------------

	// Without a byte order mark the profile API reads an INI in the ANSI code page, so values
	// are written in it too.
	std::string ToAnsi(std::wstring_view a_text)
	{
		const auto  length = static_cast<int>(a_text.size());
		std::string text(static_cast<std::size_t>(::WideCharToMultiByte(CP_ACP, 0, a_text.data(), length, nullptr, 0, nullptr, nullptr)), '\0');
		::WideCharToMultiByte(CP_ACP, 0, a_text.data(), length, text.data(), static_cast<int>(text.size()), nullptr, nullptr);
		return text;
	}

	// Sets a_key in a_section of an INI's text as the profile API does: replaces the key's value,
	// or adds the key below the section's last key (or its header), or adds the section at the
	// end. Names match with ASCII case ignored; every other byte stays, comments included.
	void SetIniValue(std::string& a_text, std::string_view a_section, std::string_view a_key, std::string_view a_value)
	{
		bool        inSection = false;
		std::size_t insertAt = std::string::npos;  // below the section's header or its last key
		for (std::size_t start = 0; start < a_text.size();) {
			const auto newline = a_text.find('\n', start);
			const auto next = newline == std::string::npos ? a_text.size() : newline + 1;
			const auto line = ExampleMod::TrimWhitespace(std::string_view{ a_text }.substr(start, next - start));
			start = next;
			if (line.starts_with('[')) {
				if (inSection) {
					break;  // the next section starts
				}
				const auto close = line.find(']');
				inSection = close != std::string_view::npos &&
				            ExampleMod::CaseInsensitiveEqual(ExampleMod::TrimWhitespace(line.substr(1, close - 1)), a_section);
				if (inSection) {
					insertAt = next;
				}
				continue;
			}
			if (!inSection || line.empty() || line.starts_with(';')) {
				continue;
			}
			const auto equals = line.find('=');
			if (equals != std::string_view::npos && ExampleMod::CaseInsensitiveEqual(ExampleMod::TrimWhitespace(line.substr(0, equals)), a_key)) {
				const auto valueAt = static_cast<std::size_t>(line.data() - a_text.data()) + equals + 1;
				a_text.replace(valueAt, line.size() - equals - 1, a_value);
				return;
			}
			insertAt = next;
		}
		const auto entry = std::format("{}={}\r\n", a_key, a_value);
		if (insertAt == std::string::npos) {
			if (!a_text.empty() && !a_text.ends_with('\n')) {
				a_text += "\r\n";
			}
			a_text += std::format("[{}]\r\n{}", a_section, entry);
			return;
		}
		a_text.insert(insertAt, a_text[insertAt - 1] == '\n' ? entry : "\r\n" + entry);
	}

	// UTF-8 of `a_text`; the conversion refuses an empty string, which is "" here.
	std::string ToUtf8(std::wstring_view a_text)
	{
		return a_text.empty() ? std::string{} : SKSE::stl::utf16_to_utf8(a_text).value_or("");
	}

	// A UTF-16 LE INI's bytes after the mark as UTF-8, which SetIniValue edits; nullopt when
	// they are no UTF-16.
	std::optional<std::string> Utf16IniToUtf8(std::string_view a_bytes)
	{
		if (a_bytes.size() % sizeof(wchar_t) != 0) {
			return std::nullopt;
		}
		std::wstring wide(a_bytes.size() / sizeof(wchar_t), L'\0');
		std::memcpy(wide.data(), a_bytes.data(), a_bytes.size());
		return wide.empty() ? std::optional{ std::string{} } : SKSE::stl::utf16_to_utf8(wide);
	}

	// UTF-8 `a_text` as a UTF-16 LE INI's bytes, the mark first; nullopt when it is no UTF-8.
	std::optional<std::string> Utf8ToUtf16Ini(std::string_view a_text)
	{
		const auto wide = a_text.empty() ? std::optional{ std::wstring{} } : SKSE::stl::utf8_to_utf16(a_text);
		if (!wide) {
			return std::nullopt;
		}
		std::string bytes{ kUtf16Bom };
		bytes.append(reinterpret_cast<const char*>(wide->data()), wide->size() * sizeof(wchar_t));
		return bytes;
	}

	// One setting for WriteIniValues.
	struct IniValue
	{
		std::wstring_view section;
		std::wstring_view key;
		std::wstring_view value;
	};

	// Writes the values in one read and one write of Livery.ini, in the file's own encoding:
	// UTF-16 LE when it starts with kUtf16Bom, else the ANSI code page.
	// Contract: Livery.ini is written only here, never through WritePrivateProfileString: INI
	// cache plugins (PrivateProfileRedirector) keep those writes in memory and drop them when they
	// reload the file. Reads stay on the profile API, since Load reads once at start. Writes come
	// from the settings page's render thread and input path and from Livery's window, so the lock
	// keeps them apart.
	bool WriteIniValues(std::span<const IniValue> a_values)
	{
		static std::mutex     lock;
		const std::lock_guard guard{ lock };

		std::string text;
		if (PieceFile::ReadText(g_iniPath, text) == PieceFile::FileState::kUnreadable) {
			logger::warn("Could not read Livery.ini, so the settings are not saved");
			return false;
		}
		const bool utf16 = text.starts_with(kUtf16Bom);
		if (utf16) {
			auto utf8 = Utf16IniToUtf8(std::string_view{ text }.substr(kUtf16Bom.size()));
			if (!utf8) {
				logger::warn("Could not read Livery.ini as UTF-16, so the settings are not saved");
				return false;
			}
			text = std::move(*utf8);
		}
		for (const auto& value : a_values) {
			const auto encode = [utf16](std::wstring_view a_text) { return utf16 ? ToUtf8(a_text) : ToAnsi(a_text); };
			SetIniValue(text, encode(value.section), encode(value.key), encode(value.value));
		}
		if (utf16) {
			auto bytes = Utf8ToUtf16Ini(text);
			if (!bytes) {
				logger::warn("Could not write Livery.ini as UTF-16, so the settings are not saved");
				return false;
			}
			text = std::move(*bytes);
		}
		return !PieceFile::WriteText(g_iniPath, text, "Livery.ini");  // a failed write leaves the old file
	}

	bool WriteIniValue(std::wstring_view a_section, std::wstring_view a_key, std::wstring_view a_value)
	{
		const std::array values{ IniValue{ a_section, a_key, a_value } };
		return WriteIniValues(values);
	}

	// The palette that suits the player's UI mod, found by a loose file only that mod (or its
	// family) installs, else Vanilla. Edge UI holds Untarnished UI's file too, being built on it,
	// so the Edge checks come first. A UI packed in a BSA is not found. The paths are relative to
	// the working directory, the game folder (MO2's virtual Data included).
	// Contract: only for a [UI] Palette key the INI lacks (a first start), so a palette the
	// player chose is never replaced.
	const wchar_t* DetectUiPalette()
	{
		struct Marker
		{
			const wchar_t* file;
			const wchar_t* palette;
			const char*    ui;  // as the log names it
		};
		constexpr std::array<Marker, 7> kMarkers{ {
			{ L"Data/Interface/fonts_highvoltage.swf", L"Edge", "Edge UI" },
			{ L"Data/Interface/Lato.swf", L"Edge", "Vel'dun UI" },
			{ L"Data/Interface/JostRegular.swf", L"Modern", "Norden UI or Oathvein UI" },
			{ L"Data/Interface/UntarnishedUI/buttonart_config.txt", L"Modern", "Untarnished UI" },
			{ L"Data/Interface/deardiary_dm/config.txt", L"Modern", "Dear Diary DM" },
			{ L"Data/Textures/Interface/menu_scene/LAYER_BG.dds", L"Nordic", "NORDIC UI" },
			{ L"Data/Interface/ImGuiIcons/Fonts/SovngardeLight.ttf", L"Nordic", "Dragonborn UI" },
		} };
		for (const auto& marker : kMarkers) {
			std::error_code ec;
			if (std::filesystem::exists(marker.file, ec)) {
				logger::info("Found {}: palette {}", marker.ui, ToUtf8(marker.palette));
				return marker.palette;
			}
		}
		logger::info("No known UI mod found: palette Vanilla");
		return L"Vanilla";
	}

	// [Player] Equipment as an INI from before it had it chose: Items and copies while its
	// AddMissingPieces created the items the player lacks, else Actual items only.
	const wchar_t* MigratedPlayerEquipment()
	{
		wchar_t value[8]{};
		::GetPrivateProfileStringW(kPlayerSection, kAddMissingKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		const auto mode = std::wstring_view{ value } == L"1" ? PlayerEquipment::kItemsAndCopies : PlayerEquipment::kActualItems;
		return kPlayerEquipmentOptions[static_cast<std::size_t>(mode)].iniValue;
	}

	// The value a key the INI lacks is written with: its kIniKeys default, for [UI] Palette
	// DetectUiPalette's choice, and for [Player] Equipment added to an INI from before it
	// (`a_existingFile`) the old tick's (MigratedPlayerEquipment).
	std::wstring_view NewKeyValue(const IniKey& a_entry, bool a_existingFile)
	{
		const std::wstring_view section = a_entry.section;
		const std::wstring_view key = a_entry.key;
		if (section == kUiSection && key == kPaletteKey) {
			return DetectUiPalette();
		}
		if (a_existingFile && section == kPlayerSection && key == kEquipmentKey) {
			return MigratedPlayerEquipment();
		}
		return a_entry.defaultValue;
	}

	// Writes a fresh INI holding every key with its comment and default.
	void WriteIniTemplate()
	{
		std::wofstream file{ g_iniPath };
		if (!file) {
			logger::warn("Could not create Livery.ini");
			return;
		}
		const wchar_t* section = nullptr;
		for (const auto& entry : kIniKeys) {
			if (!section || std::wcscmp(section, entry.section) != 0) {
				if (section) {
					file << L'\n';
				}
				file << L'[' << entry.section << L"]\n";
				section = entry.section;
			}
			for (std::wstring_view comment = entry.comment; !comment.empty();) {
				const auto end = comment.find(L'\n');
				file << L"; " << comment.substr(0, end) << L'\n';
				comment = end == std::wstring_view::npos ? std::wstring_view{} : comment.substr(end + 1);
			}
			file << entry.key << L'=' << NewKeyValue(entry, false) << L'\n';
		}
		logger::info("Created Livery.ini with default settings");
	}

	// Appends keys a newer version introduced to an INI the player already has, without
	// their comments, all in one write.
	void AddMissingIniKeys()
	{
		constexpr auto        kMissing = L"\x01";  // never a real value
		wchar_t               value[8]{};
		std::vector<IniValue> missing;
		for (const auto& entry : kIniKeys) {
			::GetPrivateProfileStringW(entry.section, entry.key, kMissing, value, static_cast<DWORD>(std::size(value)),
				g_iniPath.c_str());
			if (std::wstring_view{ value } == kMissing) {
				missing.push_back({ entry.section, entry.key, NewKeyValue(entry, true) });
			}
		}
		if (missing.empty() || !WriteIniValues(missing)) {
			return;
		}
		for (const auto& entry : missing) {
			logger::info("Added missing INI key [{}] {}", ToUtf8(entry.section), ToUtf8(entry.key));
		}
	}

	void SaveNpcAccess(std::size_t a_tier, NpcAccess a_access)
	{
		WriteIniValue(kIniSection, kAccessTiers[a_tier].key, kNpcAccessOptions[static_cast<std::size_t>(a_access)].iniValue);
	}

	// A missing key or a value Livery does not know keeps the tier's default.
	void LoadNpcAccess()
	{
		for (std::size_t tier = 0; tier < kAccessTiers.size(); ++tier) {
			wchar_t value[16]{};
			::GetPrivateProfileStringW(kIniSection, kAccessTiers[tier].key, L"", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
			auto access = kAccessTiers[tier].defaultAccess;
			for (std::size_t option = 0; option < kNpcAccessOptions.size(); ++option) {
				if (_wcsicmp(value, kNpcAccessOptions[option].iniValue) == 0) {
					access = static_cast<NpcAccess>(option);
				}
			}
			g_npcAccess[tier] = access;
			logger::info("{} = {}", Strings::English(kAccessTiers[tier].label), Strings::English(kNpcAccessOptions[static_cast<std::size_t>(access)].label));
		}
	}

	void SaveUnusedSlots(UnusedSlots a_mode)
	{
		WriteIniValue(kIniSection, kUnusedSlotsKey, kUnusedSlotsOptions[static_cast<std::size_t>(a_mode)].iniValue);
	}

	// A missing key or a value Livery does not know keeps the default.
	void LoadUnusedSlots()
	{
		wchar_t value[16]{};
		::GetPrivateProfileStringW(kIniSection, kUnusedSlotsKey, L"", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		auto mode = kDefaultUnusedSlots;
		for (std::size_t option = 0; option < kUnusedSlotsOptions.size(); ++option) {
			if (_wcsicmp(value, kUnusedSlotsOptions[option].iniValue) == 0) {
				mode = static_cast<UnusedSlots>(option);
			}
		}
		g_unusedSlots = mode;
		logger::info("UnusedSlots = {}", Strings::English(kUnusedSlotsOptions[static_cast<std::size_t>(mode)].label));
	}

	void SaveCorpseLoot(CorpseLoot a_mode)
	{
		WriteIniValue(kIniSection, kCorpseLootKey, kCorpseLootOptions[static_cast<std::size_t>(a_mode)].iniValue);
	}

	// A missing key or a value Livery does not know keeps the default.
	void LoadCorpseLoot()
	{
		wchar_t value[16]{};
		::GetPrivateProfileStringW(kIniSection, kCorpseLootKey, L"", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		auto mode = kDefaultCorpseLoot;
		for (std::size_t option = 0; option < kCorpseLootOptions.size(); ++option) {
			if (_wcsicmp(value, kCorpseLootOptions[option].iniValue) == 0) {
				mode = static_cast<CorpseLoot>(option);
			}
		}
		g_corpseLoot = mode;
		logger::info("CorpseLoot = {}", Strings::English(kCorpseLootOptions[static_cast<std::size_t>(mode)].label));
	}

	// [Debug] VariationTest: the plugin names it lists, split at commas, spaces trimmed, in the ANSI
	// code page the game's plugin names are in (ToAnsi). A missing key lists none (off); logged only
	// when on.
	void LoadVariationTest()
	{
		constexpr std::size_t kListLength = 2048;  // room for a few dozen plugin names
		std::wstring          list(kListLength, L'\0');
		const auto            length = ::GetPrivateProfileStringW(kDebugSection, kVariationTestKey, L"", list.data(), static_cast<DWORD>(list.size()), g_iniPath.c_str());
		list.resize(length);
		const auto text = ToAnsi(list);
		for (std::size_t at = 0; at <= text.size();) {
			const auto end = (std::min)(text.find(',', at), text.size());
			auto       name = std::string_view{ text }.substr(at, end - at);
			while (!name.empty() && (name.front() == ' ' || name.front() == '\t')) {
				name.remove_prefix(1);
			}
			while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) {
				name.remove_suffix(1);
			}
			if (!name.empty()) {
				g_variationTestPlugins.emplace_back(name);
			}
			at = end + 1;
		}
		if (!g_variationTestPlugins.empty()) {
			logger::info("VariationTest = {} plugin(s): Variations counts their armor as held by an outfit and logs why it lists each row",
				g_variationTestPlugins.size());
		}
	}

	void SaveLivePreview(bool value)
	{
		WriteIniValue(kIniSection, kLivePreviewKey, value ? L"1" : L"0");
	}

	void SaveMenuSounds(bool value)
	{
		WriteIniValue(kUiSection, kMenuSoundsKey, value ? L"1" : L"0");
	}

	void SavePlayerEquipment(PlayerEquipment a_mode)
	{
		WriteIniValue(kPlayerSection, kEquipmentKey, kPlayerEquipmentOptions[static_cast<std::size_t>(a_mode)].iniValue);
	}

	// A missing key (an INI from before it that could not be written) carries the old tick over;
	// a value Livery does not know keeps the default.
	void LoadPlayerEquipment()
	{
		wchar_t value[32]{};
		::GetPrivateProfileStringW(kPlayerSection, kEquipmentKey, L"", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		const wchar_t* read = *value ? value : MigratedPlayerEquipment();
		auto           mode = kDefaultPlayerEquipment;
		for (std::size_t option = 0; option < kPlayerEquipmentOptions.size(); ++option) {
			if (_wcsicmp(read, kPlayerEquipmentOptions[option].iniValue) == 0) {
				mode = static_cast<PlayerEquipment>(option);
			}
		}
		g_playerEquipment = mode;
		logger::info("Player Equipment = {}", Strings::English(kPlayerEquipmentOptions[static_cast<std::size_t>(mode)].label));
	}

	void SaveFlag(const wchar_t* a_section, const wchar_t* a_key, bool a_value)
	{
		WriteIniValue(a_section, a_key, a_value ? L"1" : L"0");
	}

	void SaveSpeedPercent(float a_percent)
	{
		WriteIniValue(kCameraSection, kSpeedPercentKey, std::format(L"{:.0f}", a_percent));
	}

	void SavePalette(const std::wstring& a_stem)
	{
		WriteIniValue(kUiSection, kPaletteKey, a_stem);
	}

	void SaveHotkey(std::uint32_t a_key, std::uint32_t a_modifier)
	{
		const auto       key = std::to_wstring(a_key);
		const auto       modifier = std::to_wstring(a_modifier);
		const std::array values{ IniValue{ kHotkeySection, kHotkeyKeyKey, key }, IniValue{ kHotkeySection, kHotkeyModifierKey, modifier } };
		WriteIniValues(values);
	}

	void SaveGamepadHotkey(std::uint32_t a_button, std::uint32_t a_modifier)
	{
		const auto       button = std::to_wstring(a_button);
		const auto       modifier = std::to_wstring(a_modifier);
		const std::array values{ IniValue{ kHotkeySection, kHotkeyGamepadKey, button },
			IniValue{ kHotkeySection, kHotkeyGamepadModifierKey, modifier } };
		WriteIniValues(values);
	}

	// A missing column or one Livery does not know keeps the default's; a missing direction is ascending.
	Settings::SortOrder LoadSort(const wchar_t* a_columnKey, const wchar_t* a_descendingKey, std::span<const wchar_t* const> a_columns,
		Settings::SortOrder a_default)
	{
		auto    order = a_default;
		wchar_t value[16]{};
		::GetPrivateProfileStringW(kWindowSection, a_columnKey, L"", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		for (std::size_t column = 0; column < a_columns.size(); ++column) {
			if (_wcsicmp(value, a_columns[column]) == 0) {
				order.column = static_cast<int>(column);
			}
		}
		::GetPrivateProfileStringW(kWindowSection, a_descendingKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		order.descending = std::wstring_view{ value } == L"1";
		logger::info("{} = {}{}", SKSE::stl::utf16_to_utf8(a_columnKey).value_or(""),
			SKSE::stl::utf16_to_utf8(a_columns[static_cast<std::size_t>(order.column)]).value_or(""), order.descending ? ", descending" : "");
		return order;
	}

	// The index in kStoredItemColumns of the column `a_name` names, ASCII case ignored; nullopt for
	// one Livery does not know.
	std::optional<int> StoredItemColumnOf(std::wstring_view a_name)
	{
		for (std::size_t column = 0; column < kStoredItemColumns.size(); ++column) {
			const std::wstring_view known{ kStoredItemColumns[column] };
			if (known.size() == a_name.size() && _wcsnicmp(known.data(), a_name.data(), known.size()) == 0) {
				return static_cast<int>(column);
			}
		}
		return std::nullopt;
	}

	// The comma-separated parts of an INI value, spaces around each trimmed, empty ones skipped.
	std::vector<std::wstring_view> CommaParts(std::wstring_view a_text)
	{
		std::vector<std::wstring_view> parts;
		while (!a_text.empty()) {
			const auto end = a_text.find(L',');
			auto       part = a_text.substr(0, end);
			while (!part.empty() && part.front() == L' ') {
				part.remove_prefix(1);
			}
			while (!part.empty() && part.back() == L' ') {
				part.remove_suffix(1);
			}
			if (!part.empty()) {
				parts.push_back(part);
			}
			a_text = end == std::wstring_view::npos ? std::wstring_view{} : a_text.substr(end + 1);
		}
		return parts;
	}

	// The view's columns and sort as the INI writes them: "Class,Type", "-Improvement,Name".
	std::wstring StoredItemColumnsText(const Settings::ItemTableView& a_view)
	{
		std::wstring text;
		for (std::size_t column = 1; column < kStoredItemColumns.size(); ++column) {
			if ((a_view.columns & (1u << column)) != 0) {
				text += (text.empty() ? L"" : L",") + std::wstring{ kStoredItemColumns[column] };
			}
		}
		return text;
	}

	std::wstring StoredItemSortText(const Settings::ItemTableView& a_view)
	{
		std::wstring text;
		for (const auto& key : std::span(a_view.sort).first((std::min)(a_view.sortKeys, a_view.sort.size()))) {
			text += (text.empty() ? L"" : L",") + std::wstring{ key.descending ? L"-" : L"" } + kStoredItemColumns[static_cast<std::size_t>(key.column)];
		}
		return text;
	}

	// [Window] StoredItemColumns and StoredItemSort (Settings::StoredItemView). A column Livery does
	// not know is skipped, Name among the columns too (it is always shown); a sort keeps its first
	// three columns, each once, and sorts by Name with none. A missing key keeps the default.
	Settings::ItemTableView LoadStoredItemView()
	{
		Settings::ItemTableView view;
		wchar_t                 value[256]{};
		::GetPrivateProfileStringW(kWindowSection, kStoredItemColumnsKey, kDefaultStoredItemColumns, value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		for (const auto part : CommaParts(value)) {
			if (const auto column = StoredItemColumnOf(part); column && *column > 0) {
				view.columns |= 1u << *column;
			}
		}
		::GetPrivateProfileStringW(kWindowSection, kStoredItemSortKey, kDefaultStoredItemSort, value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		view.sortKeys = 0;
		for (auto part : CommaParts(value)) {
			const bool descending = part.front() == L'-';
			if (descending) {
				part.remove_prefix(1);
			}
			const auto column = StoredItemColumnOf(part);
			const auto kept = std::span(view.sort).first(view.sortKeys);
			if (column && view.sortKeys < view.sort.size() && std::ranges::none_of(kept, [&](const Settings::SortOrder& a_key) { return a_key.column == *column; })) {
				view.sort[view.sortKeys++] = { *column, descending };
			}
		}
		if (view.sortKeys == 0) {
			view.sort[0] = {};
			view.sortKeys = 1;
		}
		logger::info("StoredItemColumns = {}, StoredItemSort = {}", SKSE::stl::utf16_to_utf8(StoredItemColumnsText(view)).value_or(""),
			SKSE::stl::utf16_to_utf8(StoredItemSortText(view)).value_or(""));
		return view;
	}

	// The ids of a CollapsedCategories key, "3,0,7"; a part that is no id is skipped.
	std::vector<std::uint32_t> ParseIds(std::wstring_view a_text)
	{
		std::vector<std::uint32_t> ids;
		while (!a_text.empty()) {
			const auto         end = a_text.find(L',');
			const auto         part = a_text.substr(0, end);
			wchar_t*           stop = nullptr;
			const std::wstring copy{ part };
			const auto         value = std::wcstoul(copy.c_str(), &stop, 10);
			if (!copy.empty() && stop && *stop == L'\0' && value <= (std::numeric_limits<std::uint32_t>::max)()) {
				ids.push_back(static_cast<std::uint32_t>(value));
			}
			a_text = end == std::wstring_view::npos ? std::wstring_view{} : a_text.substr(end + 1);
		}
		return ids;
	}

	// Every list's closed headings; a missing key closes none.
	void LoadCollapsedCategories()
	{
		constexpr DWORD       kCapacity = 1024;  // wide characters: some hundred ids
		std::wstring          value(kCapacity, L'\0');
		const std::lock_guard guard{ g_collapsedLock };
		for (std::size_t list = 0; list < kCollapsedCategoriesKeys.size(); ++list) {
			const auto length = ::GetPrivateProfileStringW(kWindowSection, kCollapsedCategoriesKeys[list], L"", value.data(), kCapacity, g_iniPath.c_str());
			g_collapsed[list] = ParseIds(std::wstring_view{ value.data(), length });
		}
	}

	bool IsColumnOf(std::span<const wchar_t* const> a_columns, Settings::SortOrder a_order)
	{
		return a_order.column >= 0 && static_cast<std::size_t>(a_order.column) < a_columns.size();
	}

	// --- SKSE Menu Framework page ---------------------------------------------

	// Whether this frame of the page draws its texts in the chosen language; else in English,
	// with kSetFontHint on top.
	// Contract: render thread (RenderSettings sets it first each frame).
	bool g_pageInLanguage = true;

	// Whether SKSE Menu Framework's font has the chosen language's letters (Strings::Probe),
	// which it only has while the player turns that language on in its font settings. A
	// framework without the glyph lookup counts as not having them.
	// Contract: render thread, inside the page.
	bool FontDrawsLanguage()
	{
		using FindGlyph = const ImGuiMCP::ImFontGlyph* (*)(ImGuiMCP::ImFont*, ImGuiMCP::ImWchar);
		static const auto findGlyph = GetMenuFrameworkFunction<FindGlyph>("ImFont_FindGlyphNoFallback");
		const char32_t    probe = Strings::Probe();
		if (probe == 0) {
			return true;
		}
		auto* font = ImGuiMCP::GetFont();
		return findGlyph && font && probe <= 0xFFFF && findGlyph(font, static_cast<ImGuiMCP::ImWchar>(probe)) != nullptr;
	}

	const char* PageText(Strings::Text a_text)
	{
		return g_pageInLanguage ? Strings::Get(a_text) : Strings::English(a_text);
	}

	template <class... Args>
	std::string PageFormat(Strings::Text a_text, const Args&... a_args)
	{
		return std::vformat(PageText(a_text), std::make_format_args(a_args...));
	}

	// The last item's tooltip: `a_text`, then after a blank line `Default: <a_default>`.
	void SettingTooltip(Strings::Text a_text, const char* a_default)
	{
		ImGuiMCP::SetItemTooltip("%s\n\n%s", PageText(a_text), PageFormat(Strings::Text::kSetDefault, a_default).c_str());
	}

	void SettingTooltip(Strings::Text a_text, Strings::Text a_default)
	{
		SettingTooltip(a_text, PageText(a_default));
	}

	// A controller button as the page names it.
	const char* PadLabel(const GamepadButton& a_button)
	{
		using Strings::Text;
		switch (a_button.code) {
		case Pad::kStart:
			return PageText(Text::kPadStart);
		case Pad::kBack:
			return PageText(Text::kPadBack);
		case Pad::kUp:
			return PageText(Text::kPadUp);
		case Pad::kDown:
			return PageText(Text::kPadDown);
		case Pad::kLeft:
			return PageText(Text::kPadLeft);
		case Pad::kRight:
			return PageText(Text::kPadRight);
		default:
			return a_button.name;
		}
	}

	// Contract: SKSE Menu Framework calls this on the game's input path for every event,
	// its menu open or not; returning true keeps the event from the game. Idle unless the
	// settings page is waiting for a key. A modifier pressed alone keeps waiting, so the
	// player can hold it and then press the key it modifies; Esc cancels. A wait the menu
	// closed on ends at the next event, so no later key press in game is taken.
	bool __stdcall OnInput(RE::InputEvent* a_event)
	{
		if (!g_pickingHotkey.load()) {
			return false;
		}
		// No main window: an SKSE Menu Framework too old to say whether it is open.
		if (const auto* window = SKSEMenuFramework::GetMainWindow(); window && !window->IsOpen.load()) {
			g_pickingHotkey = false;
			return false;
		}
		auto* button = a_event ? a_event->AsButtonEvent() : nullptr;
		if (!button || button->GetDevice() != RE::INPUT_DEVICE::kKeyboard || !button->IsDown()) {
			return false;
		}

		const auto code = button->GetIDCode();
		if (code == Key::kEscape) {
			g_pickingHotkey = false;
			return true;
		}
		if (FindModifier(code)) {
			return true;
		}

		auto modifier = kNoModifier;
		for (const auto& candidate : kModifiers) {
			if (IsModifierHeld(candidate)) {
				modifier = candidate.left;
				break;
			}
		}
		g_hotkey = code;
		g_modifier = modifier;
		g_pickingHotkey = false;
		SaveHotkey(code, modifier);
		logger::info("Hotkey = {} ({}, modifier {}) (SKSE Menu Framework)", HotkeyName(), code, modifier);
		return true;
	}

	// Puts every setting on the page but the palette (the player's choice of look, and the
	// camera speed is reset with the rest) back to its default, in memory and in the INI.
	// Contract: render thread (RenderSettings), after the player confirmed. Keep in step
	// with Load and kIniKeys.
	void RestoreDefaultSettings()
	{
		g_pickingHotkey = false;
		g_hotkey = kDefaultHotkey;
		g_modifier = kDefaultModifier;
		SaveHotkey(kDefaultHotkey, kDefaultModifier);
		g_gamepadButton = kNoGamepadButton;
		g_gamepadModifier = kNoGamepadButton;
		SaveGamepadHotkey(kNoGamepadButton, kNoGamepadButton);
		if (!g_situationsEnabled.exchange(true) && g_situationsChanged) {
			g_situationsChanged();
		}
		SaveFlag(kSituationsSection, kSituationsEnableKey, true);
		g_showNotifications = true;
		SaveFlag(kIniSection, kShowNotificationsKey, true);
		g_notifySituationChanges = false;
		SaveFlag(kSituationsSection, kNotifyChangesKey, false);
		g_unusedSlots = kDefaultUnusedSlots;
		SaveUnusedSlots(kDefaultUnusedSlots);
		for (std::size_t tier = 0; tier < kAccessTiers.size(); ++tier) {
			g_npcAccess[tier] = kAccessTiers[tier].defaultAccess;
			SaveNpcAccess(tier, kAccessTiers[tier].defaultAccess);
		}
		g_npcReaction = true;
		SaveFlag(kIniSection, kNpcReactionKey, true);
		g_corpseLoot = kDefaultCorpseLoot;
		SaveCorpseLoot(kDefaultCorpseLoot);
		g_playerEquipment = kDefaultPlayerEquipment;
		SavePlayerEquipment(kDefaultPlayerEquipment);
		g_livePreview = true;
		SaveLivePreview(true);
		g_speedPercent = kDefaultSpeedPercent;
		SaveSpeedPercent(kDefaultSpeedPercent);
		g_showPlayerInventory = true;
		SaveFlag(kWindowSection, kShowPlayerInventoryKey, true);
		g_showPlayerWorn = false;
		SaveFlag(kWindowSection, kShowPlayerWornKey, false);
		g_protectFavorites = true;
		SaveFlag(kTransferSection, kProtectFavoritesKey, true);
		g_showSlotColumn = false;
		SaveFlag(kWindowSection, kShowSlotColumnKey, false);
		g_showVariations = true;
		SaveFlag(kWindowSection, kShowVariationsKey, true);
		g_itemChests = false;
		SaveFlag(kWindowSection, kItemChestsKey, false);
		g_customSituations = false;
		SaveFlag(kWindowSection, kCustomSituationsKey, false);
		g_npcGroups = false;
		SaveFlag(kWindowSection, kNpcGroupsKey, false);
		g_hostileGroups = false;
		SaveFlag(kWindowSection, kHostileGroupsKey, false);
		if (g_groupsChanged) {
			g_groupsChanged();
		}
		g_menuSounds = true;
		SaveMenuSounds(true);
		logger::info("Settings restored to their defaults (SKSE Menu Framework)");
	}

	// Restore default settings, asked once more in a popup.
	// Contract: render thread (RenderSettings).
	void RenderRestoreDefaults()
	{
		using Strings::Text;
		const auto popup = std::string(PageText(Text::kSetRestoreDefaultsTitle)) + "###RestoreDefaults";  // the ID stays in every language
		if (ImGuiMCP::Button(PageText(Text::kSetRestoreDefaults))) {
			ImGuiMCP::OpenPopup(popup.c_str());
		}
		ImGuiMCP::SetItemTooltip("%s", PageText(Text::kSetRestoreDefaultsTip));
		if (!ImGuiMCP::BeginPopupModal(popup.c_str(), nullptr, ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize)) {
			return;
		}
		ImGuiMCP::Text("%s", PageText(Text::kSetRestoreDefaultsQuestion));
		if (ImGuiMCP::Button(PageText(Text::kYes))) {
			RestoreDefaultSettings();
			ImGuiMCP::CloseCurrentPopup();
		}
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Button(PageText(Text::kNo))) {
			ImGuiMCP::CloseCurrentPopup();
		}
		ImGuiMCP::EndPopup();
	}

	// The uninstall step, asked once more in a popup since it undoes every assignment.
	// Contract: render thread (RenderSettings); g_releaseEveryone only queues an SKSE task,
	// which checks whether the release can run now.
	void RenderReleaseEveryone()
	{
		using Strings::Text;
		const auto popup = std::string(PageText(Text::kSetReleaseEveryoneTitle)) + "###ReleaseEveryone";  // the ID stays in every language
		if (ImGuiMCP::Button(PageText(Text::kSetReleaseEveryone))) {
			ImGuiMCP::OpenPopup(popup.c_str());
		}
		ImGuiMCP::SetItemTooltip("%s", PageText(Text::kSetReleaseEveryoneTip));
		if (!ImGuiMCP::BeginPopupModal(popup.c_str(), nullptr, ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize)) {
			return;
		}
		ImGuiMCP::Text("%s", PageText(Text::kSetReleaseEveryoneQuestion));
		if (ImGuiMCP::Button(PageText(Text::kYes))) {
			if (g_releaseEveryone) {
				g_releaseEveryone();
			}
			ImGuiMCP::CloseCurrentPopup();
		}
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Button(PageText(Text::kNo))) {
			ImGuiMCP::CloseCurrentPopup();
		}
		ImGuiMCP::EndPopup();
	}

	// The palette dropdown, one row per palette file by its label, and Restore original palette
	// beside it, shown only while the chosen palette is one Livery ships with its skin or a
	// colour edited. Both take effect the next time the capture window opens.
	// Contract: render thread (RenderSettings).
	void RenderWindowSkin()
	{
		using Strings::Text;
		constexpr float kComboWidthEms = 14.0f;  // the dropdown's width, of the font size

		const auto palettes = Settings::ListPalettes();
		if (palettes.labels.empty()) {
			return;
		}
		const auto popup = std::string(PageText(Text::kSetRestorePaletteTitle)) + "###RestorePalette";  // the ID stays in every language
		ImGuiMCP::AlignTextToFramePadding();
		ImGuiMCP::Text("%s", PageText(Text::kWindowSkin));
		ImGuiMCP::SameLine();
		ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * kComboWidthEms);
		if (ImGuiMCP::BeginCombo("##WindowSkin", palettes.labels[palettes.chosen].c_str())) {
			for (std::size_t i = 0; i < palettes.labels.size(); ++i) {
				ImGuiMCP::PushID(static_cast<int>(i));
				if (ImGuiMCP::Selectable(palettes.labels[i].c_str(), i == palettes.chosen)) {
					Settings::ChoosePalette(i, kMenuSource);
				}
				ImGuiMCP::PopID();
			}
			ImGuiMCP::EndCombo();
		}
		ImGuiMCP::SetItemTooltip("%s", PageText(Text::kSetWindowSkinTip));

		if (palettes.edited) {
			ImGuiMCP::SameLine();
			if (ImGuiMCP::Button(PageText(Text::kSetRestorePalette))) {
				ImGuiMCP::OpenPopup(popup.c_str());
			}
			ImGuiMCP::SetItemTooltip("%s", PageText(Text::kRestoreOriginalPaletteTooltip));
		}
		if (!ImGuiMCP::BeginPopupModal(popup.c_str(), nullptr, ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize)) {
			return;
		}
		ImGuiMCP::Text("%s", PageFormat(Text::kRestorePaletteQuestion, palettes.file).c_str());
		if (ImGuiMCP::Button(PageText(Text::kYes))) {
			Settings::RestoreChosenPalette(kMenuSource);
			ImGuiMCP::CloseCurrentPopup();
		}
		ImGuiMCP::SameLine();
		if (ImGuiMCP::Button(PageText(Text::kNo))) {
			ImGuiMCP::CloseCurrentPopup();
		}
		ImGuiMCP::EndPopup();
	}

	// The gap between two settings under one heading; it scales with the framework's font.
	void SettingGap()
	{
		ImGuiMCP::Spacing();
		ImGuiMCP::Spacing();
	}

	// A heading with a rule, with room above it so the sections read apart.
	// The rule's label and the room under it before the first setting.
	void HeadingRule(const char* a_label)
	{
		constexpr float kRoomBelow = 4.0f;  // pixels
		ImGuiMCP::SeparatorText(a_label);
		ImGuiMCP::Dummy(ImGuiMCP::ImVec2{ 0.0f, kRoomBelow });
	}

	void Heading(const char* a_label)
	{
		constexpr float kRoomAboveInFrames = 0.75f;  // of the frame height, over the setting gap
		SettingGap();
		ImGuiMCP::Dummy(ImGuiMCP::ImVec2{ 0.0f, ImGuiMCP::GetFrameHeight() * kRoomAboveInFrames });
		HeadingRule(a_label);
	}

	// A setting's label before its control, right-aligned in a column `a_columnWidth` wide so
	// the controls of a group line up; 0 puts it flush left.
	void LabelBefore(const char* a_label, float a_columnWidth = 0.0f)
	{
		if (a_columnWidth > 0.0f) {
			ImGuiMCP::SetCursorPosX(ImGuiMCP::GetCursorPosX() + a_columnWidth - ImGuiMCP::CalcTextSize(a_label).x);
		}
		ImGuiMCP::AlignTextToFramePadding();
		ImGuiMCP::Text("%s", a_label);
		ImGuiMCP::SameLine();
	}

	// One dropdown per access tier, their labels right-aligned so the dropdowns line up; a
	// choice takes effect at the next hotkey press.
	// Contract: render thread (RenderSettings).
	void RenderNpcAccess()
	{
		constexpr float kComboWidthEms = 10.0f;  // the dropdown's width, of the font size

		float labelColumn = 0.0f;
		for (const auto& setting : kAccessTiers) {
			labelColumn = (std::max)(labelColumn, ImGuiMCP::CalcTextSize(PageText(setting.label)).x);
		}
		for (std::size_t tier = 0; tier < kAccessTiers.size(); ++tier) {
			const auto& setting = kAccessTiers[tier];
			const auto  current = static_cast<std::size_t>(g_npcAccess[tier].load());
			LabelBefore(PageText(setting.label), labelColumn);
			ImGuiMCP::PushID(static_cast<int>(tier));
			ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * kComboWidthEms);
			if (ImGuiMCP::BeginCombo("##NpcAccess", PageText(kNpcAccessOptions[current].label))) {
				for (std::size_t option = 0; option < kNpcAccessOptions.size(); ++option) {
					if (ImGuiMCP::Selectable(PageText(kNpcAccessOptions[option].label), option == current)) {
						const auto access = static_cast<NpcAccess>(option);
						g_npcAccess[tier] = access;
						SaveNpcAccess(tier, access);
						logger::info("{} = {} ({})", Strings::English(setting.label), Strings::English(kNpcAccessOptions[option].label), kMenuSource);
					}
				}
				ImGuiMCP::EndCombo();
			}
			const auto defaultAccess = PageText(kNpcAccessOptions[static_cast<std::size_t>(setting.defaultAccess)].label);
			ImGuiMCP::SetItemTooltip("%s\n\n%s\n\n%s", PageText(setting.who), PageText(Strings::Text::kSetAccessHelp),
				PageFormat(Strings::Text::kSetDefault, defaultAccess).c_str());
			ImGuiMCP::PopID();
			SettingGap();
		}
	}

	// Takes effect at the next death.
	// Contract: render thread (RenderSettings).
	void RenderCorpseLoot()
	{
		constexpr float kComboWidthEms = 10.0f;  // the dropdown's width, of the font size

		const auto current = static_cast<std::size_t>(g_corpseLoot.load());
		using Strings::Text;
		LabelBefore(PageText(Text::kSetCorpseLoot));
		ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * kComboWidthEms);
		if (ImGuiMCP::BeginCombo("##CorpseLoot", PageText(kCorpseLootOptions[current].label))) {
			for (std::size_t option = 0; option < kCorpseLootOptions.size(); ++option) {
				if (ImGuiMCP::Selectable(PageText(kCorpseLootOptions[option].label), option == current)) {
					const auto mode = static_cast<CorpseLoot>(option);
					g_corpseLoot = mode;
					SaveCorpseLoot(mode);
					logger::info("CorpseLoot = {} ({})", Strings::English(kCorpseLootOptions[option].label), kMenuSource);
				}
			}
			ImGuiMCP::EndCombo();
		}
		const auto help = PageFormat(Text::kSetCorpseLootTip, PageText(Text::kSetCorpseLootLivery), PageText(Text::kSetCorpseLootOriginal));
		const auto defaultLabel = PageText(kCorpseLootOptions[static_cast<std::size_t>(kDefaultCorpseLoot)].label);
		ImGuiMCP::SetItemTooltip("%s\n\n%s", help.c_str(), PageFormat(Text::kSetDefault, defaultLabel).c_str());
	}

	// Takes effect at the next dressing of the player and the next save; the window reads it as it
	// opens.
	// Contract: render thread (RenderSettings).
	void RenderPlayerEquipment()
	{
		constexpr float kComboWidthEms = 10.0f;  // the dropdown's width, of the font size

		const auto current = static_cast<std::size_t>(g_playerEquipment.load());
		using Strings::Text;
		LabelBefore(PageText(Text::kSetPlayerEquipment));
		ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * kComboWidthEms);
		if (ImGuiMCP::BeginCombo("##PlayerEquipment", PageText(kPlayerEquipmentOptions[current].label))) {
			for (std::size_t option = 0; option < kPlayerEquipmentOptions.size(); ++option) {
				if (ImGuiMCP::Selectable(PageText(kPlayerEquipmentOptions[option].label), option == current)) {
					const auto mode = static_cast<PlayerEquipment>(option);
					g_playerEquipment = mode;
					SavePlayerEquipment(mode);
					logger::info("Player Equipment = {} ({})", Strings::English(kPlayerEquipmentOptions[option].label), kMenuSource);
				}
			}
			ImGuiMCP::EndCombo();
		}
		const auto help = PageFormat(Text::kSetPlayerEquipmentTip, PageText(Text::kSetItemsAndCopies), PageText(Text::kSetActualItemsOnly), PageText(Text::kSetInventoryOnly));
		const auto defaultLabel = PageText(kPlayerEquipmentOptions[static_cast<std::size_t>(kDefaultPlayerEquipment)].label);
		ImGuiMCP::SetItemTooltip("%s\n\n%s", help.c_str(), PageFormat(Text::kSetDefault, defaultLabel).c_str());
	}

	// Applies at once: TakeOffExtras reads it at its next run (a 3D load, a trade).
	// Contract: render thread (RenderSettings).
	void RenderUnusedSlots()
	{
		constexpr float kComboWidthEms = 10.0f;  // the dropdown's width, of the font size

		const auto current = static_cast<std::size_t>(g_unusedSlots.load());
		using Strings::Text;
		LabelBefore(PageText(Text::kSetUnusedSlots));
		ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * kComboWidthEms);
		if (ImGuiMCP::BeginCombo("##UnusedSlots", PageText(kUnusedSlotsOptions[current].label))) {
			for (std::size_t option = 0; option < kUnusedSlotsOptions.size(); ++option) {
				if (ImGuiMCP::Selectable(PageText(kUnusedSlotsOptions[option].label), option == current)) {
					const auto mode = static_cast<UnusedSlots>(option);
					g_unusedSlots = mode;
					SaveUnusedSlots(mode);
					logger::info("UnusedSlots = {} ({})", Strings::English(kUnusedSlotsOptions[option].label), kMenuSource);
				}
			}
			ImGuiMCP::EndCombo();
		}
		const auto help = PageFormat(Text::kSetUnusedSlotsTip, PageText(Text::kSetAllowAll), PageText(Text::kSetExceptHeadgear));
		ImGuiMCP::SetItemTooltip("%s\n\n%s", help.c_str(), PageFormat(Text::kSetDefault, PageText(Text::kSetExceptHeadgear)).c_str());
	}

	// One dropdown of the controller hotkey: None, then each button of kGamepadButtons, or only
	// LB, RB, LT and RT for a_holdList. Returns whether the player chose one, put in a_code.
	// Contract: render thread (RenderGamepadHotkey).
	bool GamepadButtonCombo(const char* a_id, bool a_holdList, std::uint32_t& a_code)
	{
		constexpr float kHoldWidthEms = 5.0f;    // the dropdowns' widths, of the font size
		constexpr float kButtonWidthEms = 8.0f;  // fits "D-pad Right"

		const auto  found = std::ranges::find(kGamepadButtons, a_code, &GamepadButton::code);
		const char* none = PageText(Strings::Text::kSetNone);
		bool        chosen = false;
		ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * (a_holdList ? kHoldWidthEms : kButtonWidthEms));
		if (ImGuiMCP::BeginCombo(a_id, found != kGamepadButtons.end() ? PadLabel(*found) : none)) {
			if (ImGuiMCP::Selectable(none, found == kGamepadButtons.end())) {
				a_code = kNoGamepadButton;
				chosen = true;
			}
			for (const auto& button : kGamepadButtons) {
				if (a_holdList && !IsGamepadModifier(button.code)) {
					continue;
				}
				if (ImGuiMCP::Selectable(PadLabel(button), button.code == a_code)) {
					a_code = button.code;
					chosen = true;
				}
			}
			ImGuiMCP::EndCombo();
		}
		return chosen;
	}

	// The controller hotkey's row: a button to hold, then the button. Shown only while the game
	// has a controller enabled, so the page of a player without one looks as it always has.
	// Dropdowns rather than a wait for the next press: SKSE Menu Framework moves through its
	// menu with the controller's buttons whatever OnInput returns. Applies at once.
	// Contract: render thread (RenderSettings).
	void RenderGamepadHotkey()
	{
		using Strings::Text;
		auto* manager = RE::BSInputDeviceManager::GetSingleton();
		if (!manager || !manager->IsGamepadEnabled()) {
			return;
		}
		auto modifier = g_gamepadModifier.load();
		auto button = g_gamepadButton.load();
		SettingGap();
		LabelBefore(PageText(Text::kSetControllerHotkey));
		bool changed = GamepadButtonCombo("##GamepadModifier", true, modifier);
		SettingTooltip(Text::kSetControllerTip, Text::kSetNone);
		ImGuiMCP::SameLine();
		ImGuiMCP::Text("+");
		ImGuiMCP::SameLine();
		changed = GamepadButtonCombo("##GamepadButton", false, button) || changed;
		SettingTooltip(Text::kSetControllerTip, Text::kSetNone);
		if (!changed) {
			return;
		}
		g_gamepadModifier = modifier;
		g_gamepadButton = button;
		SaveGamepadHotkey(button, modifier);
		logger::info("Controller hotkey = {} ({}, modifier {}) ({})", GamepadHotkeyName(), button, modifier, kMenuSource);
	}

	// Contract: SKSE Menu Framework calls this on its render thread every frame
	// the page is shown. The INI is written only when the player clicks.
	// Labels are short; each setting explains itself in a tooltip (CLAUDE.md, player-facing English).
	void __stdcall RenderSettings()
	{
		using Strings::Text;
		g_pageInLanguage = FontDrawsLanguage();
		if (!g_pageInLanguage) {
			// In English: the framework's font lacks the letters a translation would need.
			const auto language = Strings::Get(Text::kLanguageName);
			ImGuiMCP::TextWrapped("%s", std::vformat(Strings::English(Text::kSetFontHint), std::make_format_args(language)).c_str());
			SettingGap();
		}

		HeadingRule(PageText(Text::kSetGeneral));

		// The next key press is taken by OnInput; "###" keeps the button's ID while its text changes.
		ImGuiMCP::AlignTextToFramePadding();
		ImGuiMCP::Text("%s", PageText(Text::kSetHotkey));
		ImGuiMCP::SameLine();
		const bool picking = g_pickingHotkey.load();
		const auto label = (picking ? std::string(PageText(Text::kSetPressKey)) : HotkeyName()) + "###Hotkey";
		if (ImGuiMCP::Button(label.c_str())) {
			g_pickingHotkey = !picking;
		}
		SettingTooltip(Text::kSetHotkeyTip, "Shift + V");

		RenderGamepadHotkey();

		SettingGap();

		// Both apply at once. The tick under it only matters while it is on, so it is greyed otherwise.
		bool showNotifications = g_showNotifications.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetShowNotifications), &showNotifications)) {
			g_showNotifications = showNotifications;
			SaveFlag(kIniSection, kShowNotificationsKey, showNotifications);
			logger::info("ShowNotifications = {} (SKSE Menu Framework)", showNotifications);
		}
		SettingTooltip(Text::kSetShowNotificationsTip, Text::kSetOn);
		ImGuiMCP::Indent();
		ImGuiMCP::BeginDisabled(!showNotifications);
		bool notifyChanges = g_notifySituationChanges.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetSituationNotifications), &notifyChanges)) {
			g_notifySituationChanges = notifyChanges;
			SaveFlag(kSituationsSection, kNotifyChangesKey, notifyChanges);
			logger::info("NotifyChanges = {} (SKSE Menu Framework)", notifyChanges);
		}
		if (showNotifications) {
			SettingTooltip(Text::kSetSituationNotificationsTip, Text::kSetOff);
		} else {
			ImGuiMCP::SetItemTooltip("%s", PageText(Text::kSetNeedsNotifications));
		}
		ImGuiMCP::EndDisabled();
		ImGuiMCP::Unindent();

		SettingGap();

		RenderUnusedSlots();

		// Features that can be turned off or on: situations on by default, the others, which add to
		// the window, off.
		Heading(PageText(Text::kSetOptionalFeatures));

		// Applies at once: the situation poll redresses everyone in reach at its usual pace.
		bool situationsEnabled = g_situationsEnabled.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetEnableSituations), &situationsEnabled)) {
			g_situationsEnabled = situationsEnabled;
			SaveFlag(kSituationsSection, kSituationsEnableKey, situationsEnabled);
			logger::info("Situations Enable = {} (SKSE Menu Framework)", situationsEnabled);
			if (g_situationsChanged) {
				g_situationsChanged();
			}
		}
		SettingTooltip(Text::kSetEnableSituationsTip, Text::kSetOn);

		SettingGap();

		// Takes effect the next time the window opens.
		bool customSituations = g_customSituations.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetEnableCustomSituations), &customSituations)) {
			g_customSituations = customSituations;
			SaveFlag(kWindowSection, kCustomSituationsKey, customSituations);
			logger::info("CustomSituations = {} (SKSE Menu Framework)", customSituations);
		}
		SettingTooltip(Text::kSetEnableCustomSituationsTip, Text::kSetOff);

		SettingGap();

		// Takes effect the next time the window opens.
		bool itemChests = g_itemChests.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetEnableChests), &itemChests)) {
			g_itemChests = itemChests;
			SaveFlag(kWindowSection, kItemChestsKey, itemChests);
			logger::info("ItemChests = {} (SKSE Menu Framework)", itemChests);
		}
		SettingTooltip(Text::kSetEnableChestsTip, Text::kSetOff);

		SettingGap();

		// Read when the window opens and as groups dress (docs/npc-groups.md §8). The tick under
		// it only matters while it is on, so it is greyed otherwise.
		bool npcGroups = g_npcGroups.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetEnableNpcGroups), &npcGroups)) {
			g_npcGroups = npcGroups;
			SaveFlag(kWindowSection, kNpcGroupsKey, npcGroups);
			logger::info("NpcGroups = {} (SKSE Menu Framework)", npcGroups);
			if (g_groupsChanged) {
				g_groupsChanged();
			}
		}
		SettingTooltip(Text::kSetEnableNpcGroupsTip, Text::kSetOff);
		ImGuiMCP::Indent();
		ImGuiMCP::BeginDisabled(!npcGroups);
		bool hostileGroups = g_hostileGroups.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetIncludeHostile), &hostileGroups)) {
			g_hostileGroups = hostileGroups;
			SaveFlag(kWindowSection, kHostileGroupsKey, hostileGroups);
			logger::info("HostileGroups = {} (SKSE Menu Framework)", hostileGroups);
			if (g_groupsChanged) {
				g_groupsChanged();
			}
		}
		SettingTooltip(Text::kSetIncludeHostileTip, Text::kSetOff);
		ImGuiMCP::EndDisabled();
		ImGuiMCP::Unindent();

		// Every tick here is immersive when on; so are the dropdowns' defaults.
		Heading(PageText(Text::kSetImmersion));

		RenderNpcAccess();

		// Takes effect the next time the window opens.
		bool npcReaction = g_npcReaction.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetNpcReaction), &npcReaction)) {
			g_npcReaction = npcReaction;
			SaveFlag(kIniSection, kNpcReactionKey, npcReaction);
			logger::info("NpcReaction = {} (SKSE Menu Framework)", npcReaction);
		}
		SettingTooltip(Text::kSetNpcReactionTip, Text::kSetOn);

		SettingGap();

		RenderPlayerEquipment();

		SettingGap();

		RenderCorpseLoot();

		Heading(PageText(Text::kSetWindow));

		// Takes effect the next time the window opens.
		bool livePreview = g_livePreview.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetLivePreviewOnOpen), &livePreview)) {
			g_livePreview = livePreview;
			SaveLivePreview(livePreview);
			logger::info("LivePreview = {} (SKSE Menu Framework)", livePreview);
		}
		SettingTooltip(Text::kSetLivePreviewOnOpenTip, Text::kSetOn);

		SettingGap();

		// Applies at once; the INI is written when the slider is let go. The label comes first and
		// the slider is a little wider than the Window skin dropdown.
		constexpr float kSliderWidthEms = 16.0f;  // the slider's width, of the font size
		float           percent = g_speedPercent.load();
		LabelBefore(PageText(Text::kSetCameraSpeed));
		ImGuiMCP::SetNextItemWidth(ImGuiMCP::GetFontSize() * kSliderWidthEms);
		if (ImGuiMCP::SliderFloat("##PreviewCameraSpeed", &percent, kMinSpeedPercent, kMaxSpeedPercent, "%.0f%%")) {
			g_speedPercent = std::clamp(percent, kMinSpeedPercent, kMaxSpeedPercent);
		}
		if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
			SaveSpeedPercent(g_speedPercent.load());
			logger::info("SpeedPercent = {:.0f} (SKSE Menu Framework)", g_speedPercent.load());
		}
		ImGuiMCP::SetItemTooltip("%s", PageText(Text::kSetCameraSpeedTip));

		SettingGap();

		// The three below take effect the next time the window opens. The two under the first
		// only matter while it is on, so they are greyed otherwise.
		bool showInventory = g_showPlayerInventory.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetListInventory), &showInventory)) {
			g_showPlayerInventory = showInventory;
			SaveFlag(kWindowSection, kShowPlayerInventoryKey, showInventory);
			logger::info("ShowPlayerInventory = {} (SKSE Menu Framework)", showInventory);
		}
		SettingTooltip(Text::kSetListInventoryTip, Text::kSetOn);
		ImGuiMCP::Indent();
		ImGuiMCP::BeginDisabled(!showInventory);
		// The tick is the opposite of ShowPlayerWornPieces, so that on excludes like the tick
		// below it; the INI key keeps its meaning.
		bool excludeWorn = !g_showPlayerWorn.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetExcludeEquipped), &excludeWorn)) {
			g_showPlayerWorn = !excludeWorn;
			SaveFlag(kWindowSection, kShowPlayerWornKey, !excludeWorn);
			logger::info("ShowPlayerWornPieces = {} (SKSE Menu Framework)", !excludeWorn);
		}
		SettingTooltip(Text::kSetExcludeEquippedTip, Text::kSetOn);
		bool protectFavorites = g_protectFavorites.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetExcludeFavorites), &protectFavorites)) {
			g_protectFavorites = protectFavorites;
			SaveFlag(kTransferSection, kProtectFavoritesKey, protectFavorites);
			logger::info("ProtectFavorites = {} (SKSE Menu Framework)", protectFavorites);
		}
		SettingTooltip(Text::kSetExcludeFavoritesTip, Text::kSetOn);
		ImGuiMCP::EndDisabled();
		ImGuiMCP::Unindent();

		SettingGap();

		// Takes effect the next time the window opens.
		bool showSlots = g_showSlotColumn.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetShowSlotColumn), &showSlots)) {
			g_showSlotColumn = showSlots;
			SaveFlag(kWindowSection, kShowSlotColumnKey, showSlots);
			logger::info("ShowSlotColumn = {} (SKSE Menu Framework)", showSlots);
		}
		SettingTooltip(Text::kSetShowSlotColumnTip, Text::kSetOff);

		// Takes effect the next time the window opens.
		bool showVariations = g_showVariations.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kSetShowVariations), &showVariations)) {
			g_showVariations = showVariations;
			SaveFlag(kWindowSection, kShowVariationsKey, showVariations);
			logger::info("ShowVariations = {} (SKSE Menu Framework)", showVariations);
		}
		SettingTooltip(Text::kSetShowVariationsTip, Text::kSetOn);

		Heading(PageText(Text::kPageAppearance));

		RenderWindowSkin();

		SettingGap();

		// Applies at once.
		bool menuSounds = g_menuSounds.load();
		if (ImGuiMCP::Checkbox(PageText(Text::kPlayMenuSounds), &menuSounds)) {
			Settings::SetMenuSounds(menuSounds, kMenuSource);
		}
		SettingTooltip(Text::kPlayMenuSoundsTooltip, Text::kSetOn);

		Heading(PageText(Text::kSetSystem));

		RenderRestoreDefaults();

		SettingGap();

		RenderReleaseEveryone();
	}
}

namespace Settings
{
	void Load()
	{
		// The game's working directory is the Skyrim folder (MO2's virtual Data included).
		// An absolute path keeps the profile API from searching the Windows folder.
		g_iniPath = std::filesystem::current_path() / L"Data/SKSE/Plugins/Livery.ini";

		// The INI is not shipped with the plugin (see kIniKeys).
		std::error_code ec;
		if (!std::filesystem::exists(g_iniPath, ec)) {
			WriteIniTemplate();
		} else {
			AddMissingIniKeys();
		}

		LoadNpcAccess();
		LoadUnusedSlots();
		LoadCorpseLoot();

		// A missing key keeps the default (on).
		wchar_t value[8]{};
		::GetPrivateProfileStringW(kIniSection, kLivePreviewKey, L"1", value, static_cast<DWORD>(std::size(value)),
			g_iniPath.c_str());
		g_livePreview = std::wstring_view{ value } != L"0";
		logger::info("LivePreview = {}", g_livePreview.load());

		// A missing key keeps the default (on).
		::GetPrivateProfileStringW(kIniSection, kNpcReactionKey, L"1", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_npcReaction = std::wstring_view{ value } != L"0";
		logger::info("NpcReaction = {}", g_npcReaction.load());

		// The palette picks the skin.
		wchar_t chosen[MAX_PATH]{};
		::GetPrivateProfileStringW(kUiSection, kPaletteKey, kDefaultPalette, chosen, static_cast<DWORD>(std::size(chosen)), g_iniPath.c_str());
		Palettes::Load(kPaletteDir, chosen, L"Livery");

		// A missing key keeps the default (on).
		::GetPrivateProfileStringW(kUiSection, kMenuSoundsKey, L"1", value, static_cast<DWORD>(std::size(value)),
			g_iniPath.c_str());
		g_menuSounds = std::wstring_view{ value } != L"0";
		logger::info("MenuSounds = {}", g_menuSounds.load());

		// Auto, or a missing key, is the game's language: Strings::Load reads it, at kDataLoaded.
		wchar_t language[64]{};
		::GetPrivateProfileStringW(kUiSection, kLanguageKey, kAutoLanguage, language, static_cast<DWORD>(std::size(language)), g_iniPath.c_str());
		g_language = ::_wcsicmp(language, kAutoLanguage) == 0 ? std::string{} : ToUtf8(language);

		// An out-of-range key or an unknown modifier keeps the default (Shift + V); 0 is no modifier.
		const auto key = ::GetPrivateProfileIntW(kHotkeySection, kHotkeyKeyKey, kDefaultHotkey, g_iniPath.c_str());
		if (key > Key::kNone && key <= 0xFF) {
			g_hotkey = key;
		}
		const auto modifier = ::GetPrivateProfileIntW(kHotkeySection, kHotkeyModifierKey, kDefaultModifier, g_iniPath.c_str());
		if (modifier == kNoModifier) {
			g_modifier = kNoModifier;
		} else if (const auto* known = FindModifier(modifier)) {
			g_modifier = known->left;
		}
		logger::info("Hotkey = {} ({}, modifier {})", HotkeyName(), g_hotkey.load(), g_modifier.load());

		// A button Livery does not know is none, as is a modifier other than LB, RB, LT or RT.
		const auto gamepadButton = ::GetPrivateProfileIntW(kHotkeySection, kHotkeyGamepadKey, kNoGamepadButton, g_iniPath.c_str());
		g_gamepadButton = GamepadButtonName(gamepadButton) ? gamepadButton : kNoGamepadButton;
		const auto gamepadModifier =
			::GetPrivateProfileIntW(kHotkeySection, kHotkeyGamepadModifierKey, kNoGamepadButton, g_iniPath.c_str());
		g_gamepadModifier = IsGamepadModifier(gamepadModifier) ? gamepadModifier : kNoGamepadButton;
		logger::info("Controller hotkey = {} ({}, modifier {})", GamepadHotkeyName(), g_gamepadButton.load(), g_gamepadModifier.load());

		// A missing or unreadable value keeps the default; one out of range is brought into it.
		wchar_t percent[16]{};
		::GetPrivateProfileStringW(kCameraSection, kSpeedPercentKey, L"", percent, static_cast<DWORD>(std::size(percent)),
			g_iniPath.c_str());
		wchar_t*    end = nullptr;
		const float read = std::wcstof(percent, &end);
		if (end != percent) {
			g_speedPercent = std::clamp(read, kMinSpeedPercent, kMaxSpeedPercent);
		}
		logger::info("SpeedPercent = {:.0f}", g_speedPercent.load());

		LoadPlayerEquipment();

		// A missing key keeps the default.
		::GetPrivateProfileStringW(kWindowSection, kShowPlayerInventoryKey, L"1", value, static_cast<DWORD>(std::size(value)),
			g_iniPath.c_str());
		g_showPlayerInventory = std::wstring_view{ value } != L"0";
		::GetPrivateProfileStringW(kWindowSection, kShowPlayerWornKey, L"0", value, static_cast<DWORD>(std::size(value)),
			g_iniPath.c_str());
		g_showPlayerWorn = std::wstring_view{ value } == L"1";
		::GetPrivateProfileStringW(kTransferSection, kProtectFavoritesKey, L"1", value, static_cast<DWORD>(std::size(value)),
			g_iniPath.c_str());
		g_protectFavorites = std::wstring_view{ value } != L"0";
		logger::info("ShowPlayerInventory = {}, ShowPlayerWornPieces = {}, ProtectFavorites = {}", g_showPlayerInventory.load(), g_showPlayerWorn.load(),
			g_protectFavorites.load());

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kWindowSection, kShowSlotColumnKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_showSlotColumn = std::wstring_view{ value } == L"1";
		logger::info("ShowSlotColumn = {}", g_showSlotColumn.load());

		// A missing key keeps the default (on).
		::GetPrivateProfileStringW(kWindowSection, kShowVariationsKey, L"1", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_showVariations = std::wstring_view{ value } != L"0";
		logger::info("ShowVariations = {}", g_showVariations.load());

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kWindowSection, kItemChestsKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_itemChests = std::wstring_view{ value } == L"1";
		logger::info("ItemChests = {}", g_itemChests.load());

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kWindowSection, kCustomSituationsKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_customSituations = std::wstring_view{ value } == L"1";
		logger::info("CustomSituations = {}", g_customSituations.load());

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kWindowSection, kNpcGroupsKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_npcGroups = std::wstring_view{ value } == L"1";
		logger::info("NpcGroups = {}", g_npcGroups.load());

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kWindowSection, kHostileGroupsKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_hostileGroups = std::wstring_view{ value } == L"1";
		logger::info("HostileGroups = {}", g_hostileGroups.load());

		g_outfitSort = LoadSort(kOutfitSortKey, kOutfitSortDescendingKey, kOutfitSortColumns, kDefaultOutfitSort);
		g_itemSort = LoadSort(kItemSortKey, kItemSortDescendingKey, kItemSortColumns, kDefaultItemSort);
		g_storedItemView = LoadStoredItemView();
		LoadCollapsedCategories();
		::GetPrivateProfileStringW(kWindowSection, kStorageExplainedKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_storageExplained = std::wstring_view{ value } == L"1";

		// A missing key keeps the default (on).
		::GetPrivateProfileStringW(kSituationsSection, kSituationsEnableKey, L"1", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_situationsEnabled = std::wstring_view{ value } != L"0";
		logger::info("Situations Enable = {}", g_situationsEnabled.load());

		// A missing key keeps the default (on).
		::GetPrivateProfileStringW(kIniSection, kShowNotificationsKey, L"1", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_showNotifications = std::wstring_view{ value } != L"0";
		logger::info("ShowNotifications = {}", g_showNotifications.load());

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kSituationsSection, kNotifyChangesKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_notifySituationChanges = std::wstring_view{ value } == L"1";
		logger::info("NotifyChanges = {}", g_notifySituationChanges.load());

		// A missing or unreadable value keeps the default; one out of range is brought into it.
		// Logged only when it differs from the default.
		wchar_t interval[16]{};
		::GetPrivateProfileStringW(kSituationsSection, kDressIntervalKey, L"", interval, static_cast<DWORD>(std::size(interval)),
			g_iniPath.c_str());
		const float readInterval = std::wcstof(interval, &end);
		if (end != interval) {
			g_dressInterval = std::clamp(readInterval, kMinDressInterval, kMaxDressInterval);
		}
		if (g_dressInterval != kDefaultDressInterval) {
			logger::info("DressInterval = {:.2f}", g_dressInterval.load());
		}

		// A missing key keeps the default (off).
		::GetPrivateProfileStringW(kUninstallSection, kReleaseEveryoneKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_releaseEveryoneOnLoad = std::wstring_view{ value } == L"1";
		logger::info("ReleaseEveryoneOnLoad = {}", g_releaseEveryoneOnLoad.load());

		// A missing key keeps the default (off); logged only when on.
		::GetPrivateProfileStringW(kDebugSection, kAllowConsoleKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_allowConsole = std::wstring_view{ value } == L"1";
		if (g_allowConsole) {
			logger::info("AllowConsole = true: the console opens over the window; never save there while it is open");
		}
		::GetPrivateProfileStringW(kDebugSection, kDumpBipedKey, L"0", value, static_cast<DWORD>(std::size(value)), g_iniPath.c_str());
		g_dumpBiped = std::wstring_view{ value } == L"1";
		if (g_dumpBiped) {
			logger::info("DumpBiped = true: the preview logs the biped slots and shapes of the character it dresses");
		}
		LoadVariationTest();
	}

	void RegisterMenu(void (*a_releaseEveryone)(), void (*a_groupsChanged)(), void (*a_situationsChanged)())
	{
		// The module handle, not IsInstalled() (a file check), tells whether the DLL actually loaded.
		if (!GetMenuFrameworkModule()) {
			logger::info("SKSE Menu Framework not loaded; settings are INI only");
			return;
		}
		g_releaseEveryone = a_releaseEveryone;
		g_groupsChanged = a_groupsChanged;
		g_situationsChanged = a_situationsChanged;
		SKSEMenuFramework::SetSection("Livery");
		SKSEMenuFramework::AddSectionItem("Settings", RenderSettings);
		// Registered for the life of the process; the framework owns the returned object.
		SKSEMenuFramework::AddInputEvent(OnInput);
		logger::info("Settings page added to SKSE Menu Framework");
	}

	bool IsHotkey(std::uint32_t a_scanCode)
	{
		if (a_scanCode != g_hotkey.load()) {
			return false;
		}
		const auto modifier = g_modifier.load();
		if (modifier == kNoModifier) {
			return true;
		}
		const auto* known = FindModifier(modifier);
		return known && IsModifierHeld(*known);
	}

	bool IsGamepadHotkey(std::uint32_t a_code)
	{
		const auto button = g_gamepadButton.load();
		if (button == kNoGamepadButton || a_code != button) {
			return false;
		}
		const auto modifier = g_gamepadModifier.load();
		return modifier == kNoGamepadButton || IsGamepadModifierHeld(modifier);
	}

	NpcAccess AccessOf(AccessTier a_tier)
	{
		return g_npcAccess[static_cast<std::size_t>(a_tier)].load();
	}

	UnusedSlots UnusedSlotsMode()
	{
		return g_unusedSlots.load();
	}

	bool LivePreview()
	{
		return g_livePreview.load();
	}

	bool NpcReaction()
	{
		return g_npcReaction.load();
	}

	CorpseLoot CorpseLootMode()
	{
		return g_corpseLoot.load();
	}

	Theme::Skin Skin()
	{
		return Palettes::Skin();
	}

	Theme::Palette Palette()
	{
		return Palettes::Palette();
	}

	PaletteChoices ListPalettes()
	{
		return Palettes::List();
	}

	void ChoosePalette(std::size_t a_index, const char* a_source)
	{
		if (const auto stem = Palettes::Choose(a_index, a_source)) {
			SavePalette(*stem);
		}
	}

	void RestoreChosenPalette(const char* a_source)
	{
		Palettes::RestoreChosen(a_source);
	}

	bool MenuSounds()
	{
		return g_menuSounds.load();
	}

	const std::string& Language()
	{
		return g_language;
	}

	void SetMenuSounds(bool a_on, const char* a_source)
	{
		g_menuSounds = a_on;
		SaveMenuSounds(a_on);
		logger::info("MenuSounds = {} ({})", a_on, a_source);
	}

	float CameraSpeedScale()
	{
		return g_speedPercent.load() / 100.0f;
	}

	PlayerEquipment PlayerEquipmentMode()
	{
		return g_playerEquipment.load();
	}

	bool PlayerAddsMissingPieces()
	{
		return g_playerEquipment.load() == PlayerEquipment::kItemsAndCopies;
	}

	bool ShowPlayerInventory()
	{
		return g_showPlayerInventory.load();
	}

	bool ShowPlayerWornPieces()
	{
		return g_showPlayerWorn.load();
	}

	bool ProtectFavorites()
	{
		return g_protectFavorites.load();
	}

	bool ShowSlotColumn()
	{
		return g_showSlotColumn.load();
	}

	bool ShowVariations()
	{
		return g_showVariations.load();
	}

	bool ItemChests()
	{
		return g_itemChests.load();
	}

	bool CustomSituations()
	{
		return g_customSituations.load();
	}

	bool NpcGroups()
	{
		return g_npcGroups.load();
	}

	bool HostileGroups()
	{
		return g_hostileGroups.load();
	}

	SortOrder OutfitSort()
	{
		return g_outfitSort.load();
	}

	SortOrder ItemSort()
	{
		return g_itemSort.load();
	}

	void SetOutfitSort(SortOrder a_order)
	{
		if (IsColumnOf(kOutfitSortColumns, a_order)) {
			g_outfitSort = a_order;
			g_sortsChanged = true;
		}
	}

	void SetItemSort(SortOrder a_order)
	{
		if (IsColumnOf(kItemSortColumns, a_order)) {
			g_itemSort = a_order;
			g_sortsChanged = true;
		}
	}

	ItemTableView StoredItemView()
	{
		return g_storedItemView.load();
	}

	void SetStoredItemView(const ItemTableView& a_view)
	{
		auto view = a_view;
		view.columns &= (1u << kStoredItemColumns.size()) - 2u;  // Name is always shown
		view.sortKeys = (std::min)(view.sortKeys, view.sort.size());
		const auto known = [](const SortOrder& a_key) { return a_key.column >= 0 && static_cast<std::size_t>(a_key.column) < kStoredItemColumns.size(); };
		if (view.sortKeys == 0 || !std::ranges::all_of(std::span(view.sort).first(view.sortKeys), known)) {
			return;
		}
		g_storedItemView = view;
		g_sortsChanged = true;
	}

	void SaveSorts()
	{
		if (!g_sortsChanged.exchange(false)) {
			return;
		}
		const auto       outfit = g_outfitSort.load();
		const auto       item = g_itemSort.load();
		const auto       stored = g_storedItemView.load();
		const auto       columns = StoredItemColumnsText(stored);
		const auto       sort = StoredItemSortText(stored);
		const std::array values{
			IniValue{ kWindowSection, kOutfitSortKey, kOutfitSortColumns[static_cast<std::size_t>(outfit.column)] },
			IniValue{ kWindowSection, kOutfitSortDescendingKey, outfit.descending ? L"1" : L"0" },
			IniValue{ kWindowSection, kItemSortKey, kItemSortColumns[static_cast<std::size_t>(item.column)] },
			IniValue{ kWindowSection, kItemSortDescendingKey, item.descending ? L"1" : L"0" },
			IniValue{ kWindowSection, kStoredItemColumnsKey, columns },
			IniValue{ kWindowSection, kStoredItemSortKey, sort },
		};
		if (!WriteIniValues(values)) {
			g_sortsChanged = true;  // tried again at the next close
		}
	}

	bool StorageExplained()
	{
		return g_storageExplained.load();
	}

	void SetStorageExplained()
	{
		if (g_storageExplained.exchange(true)) {
			return;
		}
		const std::array values{ IniValue{ kWindowSection, kStorageExplainedKey, L"1" } };
		WriteIniValues(values);  // a failed write explains it again in a later game session
	}

	std::vector<std::uint32_t> CollapsedCategories(OutfitList a_list)
	{
		const std::lock_guard guard{ g_collapsedLock };
		return g_collapsed[static_cast<std::size_t>(a_list)];
	}

	void SetCollapsedCategories(OutfitList a_list, const std::vector<std::uint32_t>& a_folders)
	{
		const std::lock_guard guard{ g_collapsedLock };
		auto&                 kept = g_collapsed[static_cast<std::size_t>(a_list)];
		if (kept != a_folders) {
			kept = a_folders;
			g_collapsedChanged = true;
		}
	}

	void SaveCollapsedCategories()
	{
		std::array<std::wstring, kCollapsedCategoriesKeys.size()> texts;
		{
			const std::lock_guard guard{ g_collapsedLock };
			if (!std::exchange(g_collapsedChanged, false)) {
				return;
			}
			for (std::size_t list = 0; list < texts.size(); ++list) {
				for (const auto id : g_collapsed[list]) {
					texts[list] += (texts[list].empty() ? L"" : L",") + std::to_wstring(id);
				}
			}
		}
		std::array<IniValue, kCollapsedCategoriesKeys.size()> values;
		for (std::size_t list = 0; list < values.size(); ++list) {
			values[list] = { kWindowSection, kCollapsedCategoriesKeys[list], texts[list] };
		}
		if (!WriteIniValues(values)) {
			const std::lock_guard guard{ g_collapsedLock };
			g_collapsedChanged = true;  // tried again at the next close
		}
	}

	bool SituationsEnabled()
	{
		return g_situationsEnabled.load();
	}

	bool ShowNotifications()
	{
		return g_showNotifications.load();
	}

	bool NotifySituationChanges()
	{
		return g_notifySituationChanges.load();
	}

	bool ReleaseEveryoneOnLoad()
	{
		return g_releaseEveryoneOnLoad.load();
	}

	bool AllowConsole()
	{
		return g_allowConsole.load();
	}

	bool DumpBiped()
	{
		return g_dumpBiped.load();
	}

	std::span<const std::string> VariationTestPlugins()
	{
		return g_variationTestPlugins;
	}

	float DressInterval()
	{
		return g_dressInterval.load();
	}
}
