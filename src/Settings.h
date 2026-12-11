// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "sarrai/Palettes.h"
#include "sarrai/Theme.h"

// User settings from Data/SKSE/Plugins/Livery.ini, editable in game
// through SKSE Menu Framework when it is installed (see Settings.cpp). The INI is
// created with defaults on first start; keys a newer version adds are appended.
namespace Settings
{
	// Contract: call once from SKSEPluginLoad, before any other function here.
	void Load();

	// The page ends with Release everyone, whose popup's Yes calls `a_releaseEveryone` on
	// SKSE Menu Framework's render thread; `a_groupsChanged` is called there too, after the page
	// changed NpcGroups or HostileGroups, and `a_situationsChanged` after it changed
	// SituationsEnabled.
	// Contract: call at kPostLoad, when every SKSE plugin (SKSE Menu Framework
	// included) is loaded. Does nothing when SKSE Menu Framework is not loaded.
	void RegisterMenu(void (*a_releaseEveryone)(), void (*a_groupsChanged)(), void (*a_situationsChanged)());

	// Who the hotkey tells apart among NPCs; the player is always Full management.
	enum class AccessTier
	{
		kFollowersAndSpouse,
		kFriends,
		kOtherNpcs
	};

	// What the hotkey lets the player do with a tier: everything, only save what the NPC wears
	// as an outfit (Request::saveOnly), or nothing.
	enum class NpcAccess
	{
		kFull,
		kSaveOnly,
		kDisabled
	};

	// Safe from any thread.
	NpcAccess AccessOf(AccessTier a_tier);

	// Whether the capture window opens with Live Preview on. Safe from any thread.
	bool LivePreview();

	// Whether a captured NPC turns their head to the player and says a greeting (NpcReaction)
	// when the window opens with Live Preview on. Safe from any thread.
	bool NpcReaction();

	// What the corpse of an NPC Livery dresses holds ([General] CorpseLoot, docs/corpse-loot.md):
	// both outfits; Livery's, their own pieces it took off removed (Dressing::RemoveOwnCopies);
	// or their own, Livery's copies taken back.
	enum class CorpseLoot
	{
		kBoth,
		kLivery,
		kOriginal
	};

	// Safe from any thread.
	CorpseLoot CorpseLootMode();

	// The skin and colours of the palette [UI] Palette or a Window skin dropdown chose, from the
	// files in Data/SKSE/Plugins/Livery/palettes (sarrai-common's Palettes), which Load writes
	// when missing and reads once; Restore original palette rewrites and rereads one. Safe from
	// any thread.
	Theme::Skin    Skin();
	Theme::Palette Palette();

	// What the Window skin dropdowns (the settings page's and the window's Appearance page) show.
	// Safe from any thread.
	using PaletteChoices = Palettes::Choices;
	PaletteChoices ListPalettes();

	// ChoosePalette chooses the palette at `a_index` into ListPalettes().labels and writes it to
	// [UI] Palette; RestoreChosenPalette writes the chosen shipped palette's file back as Livery
	// ships it and rereads it (a file that cannot be written changes nothing). The capture window
	// draws in the result from its next frame. `a_source` names the page in the log.
	// Contract: a render thread (the settings page's or the window's).
	void ChoosePalette(std::size_t a_index, const char* a_source);
	void RestoreChosenPalette(const char* a_source);

	// Whether the capture window plays the game's menu sounds. Safe from any thread.
	bool MenuSounds();

	// Turns the window's menu sounds on or off and writes [UI] MenuSounds; `a_source` names the
	// page in the log. Safe from any thread.
	void SetMenuSounds(bool a_on, const char* a_source);

	// [UI] Language as written, for Strings::Load: a language name such as JAPANESE, or empty for
	// Auto (the game's own). Read once at Load, never written back by Livery. Safe from any thread.
	const std::string& Language();

	// Multiplier on the preview camera's movement, mouse drags and wheel zoom; 1 is normal. Safe from any thread.
	float CameraSpeedScale();

	// Whether dressing the player adds the pieces they do not carry, which creates items. Safe from any thread.
	bool PlayerAddsMissingPieces();

	// What an NPC's capture window lists of the player's armor: any at all, also the pieces the
	// player wears, and whether favorites stay out (quest items always do). Safe from any thread.
	bool ShowPlayerInventory();
	bool ShowPlayerWornPieces();
	bool ProtectFavorites();

	// Whether the capture window's piece list has the Slot column; off, Name and Type only.
	// Read when the window opens. Safe from any thread.
	bool ShowSlotColumn();

	// Whether the capture window has the Chests tab and offers chest items when dressing
	// (docs/chest-ui.md); off, chests.json is still read. Read when the window opens. Safe from
	// any thread.
	bool ItemChests();

	// Whether the Situations page lets the user create situations, order them and edit every
	// situation's conditions (docs/custom-situations.md §1); off, the situations made stay in use
	// and Remove stays. Read when the window opens. Safe from any thread.
	bool CustomSituations();

	// Whether NPC groups are on (docs/npc-groups.md §8): the window has the Groups tab, and groups
	// dress the NPCs who fit them; off, groups.json is still read. Safe from any thread.
	bool NpcGroups();

	// Whether groups may dress members of hostile factions (docs/npc-groups.md §7). Counts only
	// while NpcGroups is on. Safe from any thread.
	bool HostileGroups();

	// A list's sort: its sorted column, numbered as the list numbers its columns, and whether
	// the order is reversed.
	struct SortOrder
	{
		int  column = 0;
		bool descending = false;
	};

	// The sorts the window's lists open with, as the player last chose them by a click on a column
	// label ([Window] OutfitSort, ItemSort): the outfit lists' in OutfitBrowser::SortKey's order
	// (Icon, Name, Custom), the item lists' in the piece list's (Name, Type, Slot). Safe from any thread.
	SortOrder OutfitSort();
	SortOrder ItemSort();

	// Remember a sort the player chose, for SaveSorts to write; a column the list does not have
	// changes nothing. Safe from any thread.
	void SetOutfitSort(SortOrder a_order);
	void SetItemSort(SortOrder a_order);

	// Writes the sorts to the INI in one write when they changed since the last call; a game
	// that crashes before then loses them. Safe from any thread.
	// Contract: writes the file, so call it as the window closes, never per frame.
	void SaveSorts();

	// The outfit lists that each keep their own closed category headings
	// (docs/outfit-categories.md §2): [Window] CollapsedCategoriesWardrobe, ...Situations, ...Load,
	// ...Update.
	enum class OutfitList
	{
		kWardrobe,
		kSituations,
		kLoad,
		kUpdate
	};

	// The list's closed headings as the window last left them: category ids, 0 for
	// Uncategorized. Safe from any thread.
	std::vector<std::uint32_t> CollapsedCategories(OutfitList a_list);

	// Remember the list's closed headings, for SaveCollapsedCategories to write when they differ
	// from those remembered. Safe from any thread.
	void SetCollapsedCategories(OutfitList a_list, const std::vector<std::uint32_t>& a_folders);

	// Writes them to the INI in one write when any changed since the last call, as SaveSorts.
	// Contract: as SaveSorts'.
	void SaveCollapsedCategories();

	// Whether the Dress page's ticks (and Create and Apply) in an NPC's window move the ticked
	// pieces from the player's inventory to the NPC; off, the NPC gets new copies. Safe from any
	// thread.
	bool MoveFromPlayer();

	// Whether situations dress anyone ([Situations] Enable); off, Situations::Evaluate finds
	// none, so everyone wears their Default, and no row or file changes. Safe from any thread.
	bool SituationsEnabled();

	// Whether Livery's HUD messages show ([General] ShowNotifications); off, only those that
	// answer an action that opens no window still show, and the log keeps every one. Safe from
	// any thread.
	bool ShowNotifications();

	// Whether a redress for a situation beginning or ending (the situation poll) shows a HUD
	// message; counts only while ShowNotifications is on. Safe from any thread.
	bool NotifySituationChanges();

	// What an NPC Livery dresses may wear in a body slot their outfit has no item for ([General]
	// UnusedSlots): anything the engine puts on, anything but headgear, or nothing
	// (Dressing::TakeOffExtras takes the rest off).
	enum class UnusedSlots
	{
		kAllowAll,
		kExceptHeadgear,
		kOutfitOnly
	};

	// Safe from any thread.
	UnusedSlots UnusedSlotsMode();

	// Whether every save load releases everyone Livery dresses ([Uninstall] ReleaseEveryone), the
	// uninstall path without SKSE Menu Framework. Read once at Load, never written back by Livery.
	// Safe from any thread.
	bool ReleaseEveryoneOnLoad();

	// Whether the console may open over the window ([Debug] AllowConsole, a testing aid not in the
	// INI template: docs/DEVELOPMENT.md). Read once at Load, before the overlay is installed.
	bool AllowConsole();

	// Whether a save of an outfit stores its actual items in the Wardrobe ([General]
	// StoreActualItems, docs/wardrobe-storage.md §2). kAsk, as an INI from before the setting
	// gets it, until the window's popup before the first save that would store sets it.
	enum class StoreItems
	{
		kOff,
		kOn,
		kAsk,
	};

	// Safe from any thread.
	StoreItems StoreActualItems();

	// StoreActualItems() is kOn: saves store, dressings borrow from the storage and pick by its
	// order (docs/wardrobe-storage.md §8), and Store Items is offered. Safe from any thread.
	bool StoresActualItems();

	// Sets it on or off and writes it to the INI, as the window's popup answers; `a_source` names
	// the page in the log. Safe from any thread.
	void SetStoreActualItems(bool a_on, const char* a_source);

	// The situation poll's interval in seconds while someone's turn was left to a later poll
	// ([Situations] DressInterval, not in the INI template: docs/DEVELOPMENT.md). Read once at
	// Load. Safe from any thread.
	float DressInterval();

	// Whether a keyboard key going down (DirectInput scan code) is the capture hotkey:
	// the configured key, with its modifier held when one is configured.
	// Contract: call from the input path while handling that key's event, since the
	// modifier is read from the keyboard's current state.
	bool IsHotkey(std::uint32_t a_scanCode);

	// Whether a controller button going down (its ButtonEvent ID code) is the controller
	// hotkey ([Hotkey] Gamepad, none by default), with its modifier held when one is set.
	// Contract: call from the input path while handling that button's event, since the
	// modifier is read from the controller's current state. Returns at once while unset.
	bool IsGamepadHotkey(std::uint32_t a_code);
}
