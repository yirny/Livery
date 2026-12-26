// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "GroupRules.h"
#include "OutfitIcons.h"
#include "OutfitRows.h"
#include "SituationRules.h"
#include "StorageRules.h"
#include "Strings.h"
#include "sarrai/FreeCamera.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace RE
{
	class InputEvent;
}

// The "name this outfit" window drawn with ImGui (see CaptureWindow.cpp).
//
// Contract: Open, Close, SetError, Switch, SetOutfits, SetConditionsHeld, SetSituationsNow,
// SetTargets and RefusePreview run on the game thread; FeedInput and Draw run in the overlay menu's PostDisplay
// (sarrai-common, Overlay.cpp);
// QueueInput runs on the game thread from the input dispatch hook. All state is
// guarded by one mutex. Nothing here touches the outfit library or the
// assignments: the Save page's Create and Update hand the outfit (and Create and Apply
// the row it is worn for) to Request::onSave, the Wardrobe page's Duplicate and Remove the
// outfit to Request::onManageDuplicate and onManageRemove, its Wear Now the outfits
// and their rows to onManageApply and its ticks one row to onSituationsSave, the Edit page's session
// to onEditBegin, onEditSave, onEditRevert and onEditDone, its New category popup,
// category editor and that editor's Remove to onFolderCreate, onFolderUpdate and onFolderRemove,
// the Category field to onOutfitFolder, a drop in an outfit list to onOutfitPlace or onFolderPlace,
// the Situations page's edits as they are saved, New Situation..., Duplicate, Remove (a situation)
// and Restore Presets go to Request::onSituationsSave, onSituationCreate, onSituationDuplicate,
// onSituationRemove and onRestorePresets, the Edit situation popup's conditions to onCheckConditions,
// the Situation List's asks what applies now to onCheckSituations, the Groups page's New Group...,
// Duplicate, edits as they are saved, Remove and Restore Presets to onGroupCreate,
// onGroupDuplicate, onGroupsSave, onGroupRemove and onGroupRestorePresets, the Dress page's and the Situations
// page's title dropdown, and the Groups page's Dress and Set Situations, to onListTargets and
// onSwitchTarget,
// the Dress page's ticks to Request::onDressTicks (a group's to onGroupTicks),
// its Update to onUpdateWorn,
// Restore to Request::onRestore, a group's Clear Group Outfits (the Dress page's or the Groups
// page's) to onClearGroup, each piece tick to
// Request::onPieceToggled, the Wardrobe page's storage popups to onStorageList, onStore and onTake,
// the Retrieve popup to onRetrieve,
// each outfit selected on the outfit pages to
// Request::onPreviewPieces and the Live Preview tick to Request::onPreviewOn /
// onPreviewOff, in an SKSE task.
namespace CaptureWindow
{
	// The group of Request::categories (docs/outfit-management-ui.md §1): Default and the
	// situations, the actor's "Situations for #{Name}" rows. Never stored in the library.
	constexpr const char* kSituationGroup = "Situation";

	struct CategoryOption
	{
		std::string group;  // kSituationGroup
		std::string name;   // the row's name
	};

	// Where a piece comes from: the Capture page lists the pieces under one heading per
	// group, in this order.
	enum class PieceGroup
	{
		kLiveryOutfit,  // worn, put on by Livery from the library outfit Request::outfitName names, or a piece of it they do not wear
		kLiveryLayer,   // as kLiveryOutfit for the library layer Request::layerName names, over that outfit
		kNotInLibrary,  // worn, put on by Livery, not a library outfit (outfit id 0, or the outfit left the library); "Not in Wardrobe"
		kUnmanaged,     // worn, not put on by Livery, an outfit item (ExtraOutfitItem of any outfit)
		kCarried,       // in the actor's inventory, not worn, or worn but neither put on by Livery nor an outfit item
		kPlayer,        // an NPC's window only: in the player's inventory, not the NPC's
		kStorage,       // the Dress page's item rows only (PieceItem): in the Wardrobe's storage, "Stored Items"
		kNotCarried     // only a library outfit has it; listed while that outfit is loaded
	};

	// Where a real item of a piece's armor is (docs/wardrobe-storage.md §8.3).
	enum class ItemPlace
	{
		kTarget,   // the window's actor's inventory
		kPlayer,   // the player's, in an NPC's window
		kStorage,  // the Wardrobe's storage
	};

	// What a save that holds a piece does with the Wardrobe's storage for the item its row stands
	// for (docs/wardrobe-storage.md §4), as the game had it last; both false where a save stores
	// nothing (a group, an actor the storage does not reach).
	struct PieceStorage
	{
		bool stores = false;  // it goes into the storage, or stays on its wearer on loan, or a copy replaces it (StorageRules::SaveMove)
		// Which of those, kNone where it does not (StorageRules::GoesIntoStorage).
		StorageRules::SaveMove move = StorageRules::SaveMove::kNone;
		// The item's values (Storage::SavedItems); nullopt while nobody carries one. One with a
		// player enchantment may be designated (Storage::Designate), and one that is not the
		// outfit's designated item (DesignatedItem) is asked about before an update.
		std::optional<StorageRules::Identity> item;
	};

	// One real item of a piece's armor, or those with the same values in one place, on a row of its
	// own on the Dress page (docs/wardrobe-storage.md §8.3).
	struct PieceItem
	{
		StorageRules::Identity item;
		ItemPlace              place = ItemPlace::kTarget;
		// The item the piece's own row stands for, listed under the piece's heading (Piece::group):
		// the one they wear, else the one a dressing of the outfit they wear puts on, else the one
		// they or the player would hand over. Only the first item can be; the others are listed under
		// their place's heading (Inventory, #{Player}'s Inventory, Stored Items).
		bool         primary = false;
		std::string  name;              // as the row shows it: the name the player gave it, else the armor's, with the count after it for two or more
		bool         worn = false;      // the window's actor wears it
		bool         favorite = false;  // one of the player's favorites: a star after its name
		std::string  enchantment;       // as Piece::enchantment
		std::string  temper;            // as Piece::temper
		std::string  onLoan;            // the hover text of the filled wardrobe of an item on loan to the window's actor from the Wardrobe; "" for none
		std::string  copy;              // the hover text of the outlined wardrobe of a copy Livery added to the window's actor; "" for none
		std::string  unavailable;       // why it cannot be ticked, its row greyed (`Worn by {0}.`); "" when it can
		// A stored item kept for the player's outfits (docs/wardrobe-storage.md §8.9), in an NPC's
		// window: its hover text (`Reserved for your outfits.` / `Followers won't equip this item
		// automatically.`), which a tick still takes; "" for none.
		std::string  kept;
		// A stored plain item in an NPC's window, never lent to them (StorageRules::MayLend): its hover
		// text (`Followers wear copies of unmodified items instead.`, `A copy will be worn instead.`).
		// A tick still takes it, and the dressing puts on a copy of its armor; it stays stored. ""
		// for none.
		std::string  copyOnly;
		PieceStorage storage;           // what a save does with it, as Piece::storage
		// On loan to an NPC it may be taken from as the ticks go on (docs/wardrobe-storage.md §8.3):
		// their FormID, 0 for none; the hover text of its person mark (`Worn by {0}.`, `Held by
		// {0}.`), their name, whether they wear it (a tick asks first), and whether a copy then goes
		// on them in its place (a piece Livery put on them) or they go without.
		std::uint32_t lentTo = 0;
		std::string   holder;
		// The hover text of its person mark while the Dress page's tick on it would take it from them
		// (docs/wardrobe-storage.md §8.3): whom it leaves, what that changes, and when it moves.
		std::string   taking;
		std::string   lentToName;
		bool          lentWorn = false;
		bool          copyInstead = false;
	};

	struct Piece
	{
		std::string   name;              // the armor's display name
		bool          selected = false;  // initial state of its checkbox
		std::uint32_t slots = 0;         // body slot mask; ticking the piece unticks others sharing a slot
		PieceGroup    group = PieceGroup::kCarried;
		std::string   type;             // the Type column (ArmorInfo::TypeOf); "" for none
		int           typeOrder = 0;    // what the Type column sorts by
		std::string   slotText;         // the Slot column: its body slots by number, lowest first ("32, 34")
		int           slotOrder = 0;    // what the Slot column sorts by: its lowest slot
		std::string   icon;             // PieceIcons' key of the icon left of its name; "" for none
		std::uint32_t iconColor = 0;    // the icon's tint, 0xRRGGBB
		std::uint32_t armor = 0;        // the armor's FormID, which the items a row's outfit leaves off name (OutfitRows::Exclusion)
		std::string   enchantment;      // the hover text of the mark after an enchanted piece's name; "" for none (no mark)
		bool          playerEnchanted = false;  // that enchantment is the player's (an item's own), its mark in its own colour
		std::string   temper;           // the hover text of the mark after a tempered piece's name, its quality ("Fine"); "" for none (no mark)
		bool          npcOnly = false;  // non-playable: an NPC's own outfit item, which no outfit or chest takes (PieceFile::ToPieces)
		// Its look, as Variations reads it (VariationRules, VariationWords): the name of the armor it
		// takes its look from (its template), else its own; its ArmorAddons' FormIDs, ascending;
		// the words of that name its plugin uses often; and its armor class (light, heavy or
		// clothing, as the game numbers them).
		std::string                lookName;
		std::vector<std::uint32_t> addons;
		std::vector<std::string>   frequentWords;
		std::uint32_t              armorClass = 0;
		PieceStorage               storage;
		// Its real items, each a row of the Dress page in place of the piece's own, which it lists
		// only while the first is not `primary`; empty lists the piece alone (a group, an NPC whose
		// 3D is not loaded, Save only, or nobody has one).
		std::vector<PieceItem> items;
	};

	// One frame of mouse and key input over the game rather than the window,
	// for the preview camera.
	using ViewInput = FreeCamera::ViewInput;

	// A piece of an outfit or a chest whose form is not found (its plugin is not loaded), as the
	// file keeps it, for the count line's tooltip.
	struct UnloadedPiece
	{
		std::string plugin;
		std::string name;  // as saved; its FormID within the plugin when the file has no name
	};

	// An item a library outfit designates for one of its pieces (docs/wardrobe-storage.md §8.2),
	// as the game had it last.
	struct DesignatedItem
	{
		StorageRules::Identity item;   // its values; the tempering is no part of a designation
		Piece                  piece;  // its name, icon and marks; `selected`, `group` and `slots` are not read
		// The player carries an item it names: the Dress page's warning on it, for an NPC whose list
		// leaves it out, says so (docs/wardrobe-storage.md §8.4).
		bool withPlayer = false;
	};

	// An outfit already in the library, listed on the outfit pages.
	struct ExistingOutfit
	{
		std::string              name;
		OutfitIcons::Icon        icon;
		std::vector<std::size_t> pieces;  // indices into Request::pieces of its loaded pieces, ascending, no repeats
		// Its pieces whose plugin is not loaded. They have no armor form to list, so an
		// update leaves them in the outfit unless the user removes them (Missing items popup).
		std::size_t                unloadedPieces = 0;
		std::vector<UnloadedPiece> unloaded;             // the same pieces, by plugin (ASCII case ignored)
		std::uint32_t              id = 0;               // the library's id, handed back in SaveRequest::outfit
		bool                       layer = false;        // worn over the outfit beneath (Library::Outfit::layer)
		bool                       keepBeneath = false;  // a layer that keeps the items beneath (Library::Outfit::keepBeneath)
		std::uint32_t              folder = 0;           // its category's id (Request::folders); 0 for none (Library::Outfit::folder)
		std::size_t                order = 0;            // its place in the library's file, each category's custom order (docs/outfit-categories.md §4)
		// Who has it among Livery's assignments in this save, one line each, for Remove's
		// popup: "Lydia: Default, Town", the actor's FormID when not in memory.
		std::vector<std::string> users;
		// Its designated items in this save (Storage::Designations), one per armor; empty for none.
		std::vector<DesignatedItem> designated;
	};

	// A category of the Wardrobe (docs/outfit-categories.md; Library::Folder), a heading over its
	// outfits in the outfit lists.
	struct FolderInfo
	{
		std::uint32_t id = 0;  // the library's id, handed back to the handlers
		std::string   name;
		std::string   icon;  // PieceIcons' key, with no colour of its own (Library::Folder::icon)
	};

	// What the category editor saves.
	struct FolderEdit
	{
		std::uint32_t folder = 0;
		std::string   name;  // trimmed, non-empty
		std::string   icon;  // as FolderInfo::icon
	};

	// A chest (docs/chest-ui.md), listed on the Chests page and offered by Add from
	// Chest...; never worn.
	struct ChestInfo
	{
		std::string                name;
		std::vector<std::size_t>   pieces;              // indices into Request::pieces of its loaded items, ascending, no repeats
		std::size_t                unloadedPieces = 0;  // its items whose plugin is not loaded; an update leaves them in it
		std::vector<UnloadedPiece> unloaded;            // the same items, by plugin (ASCII case ignored)
		std::uint32_t              id = 0;              // Chests' id, handed back in ChestEdit::chest
		std::string                color;              // an OutfitIcons::kColors key; bone-white when the file has none
		// The kinds it shows its armor by in this game save (docs/wardrobe-storage.md §8.8;
		// Storage::Representatives), the armor each one's `item`, one per armor at most.
		std::vector<StorageRules::Identity> representatives;
	};

	// An armor the collection editor's visit stores an item of (Request::onChestStore): its FormID,
	// and the kind the collection shows it by (ChestInfo::representatives; nullopt for none).
	struct ChestStoreItem
	{
		std::uint32_t                         armor = 0;
		std::optional<StorageRules::Identity> kind;
	};

	// A real item of the Wardrobe's storage (docs/wardrobe-storage.md), or one on loan from it, or
	// one of the player's that may go into it, listed on Manage Stored Items' tabs.
	struct StorageItem
	{
		Piece       piece;               // its name with its count, icon, marks, type and slots; `selected` and `group` are not read
		std::string name;                // its name without the count: the one the player gave it, else the armor's (the search, the Name sort)
		bool        fromPlayer = false;  // a logged item (StoreLog): the player's, not the NPC's
		std::size_t count = 1;           // the items with the same values the row stands for (Storage::Item::count)
		bool        lendable = false;    // in the storage with no player enchantment: a dressing of the player may borrow it for any outfit
		float       health = 1.0f;       // its tempering (ExtraHealth), 1 for none
		std::string className;           // the Class column (ArmorInfo::ClassOf): Light, Heavy, Clothing, Jewelry; "" for none
		int         classOrder = 0;      // what the Class column sorts by
		// The library outfits that use it (ExistingOutfit::id): those holding its armor, or for one
		// with a player enchantment those that designate it, for everyone or on someone's row
		// (docs/wardrobe-storage.md §8.2, §8.3). Empty: `Not used in any outfit.`
		std::vector<std::uint32_t> outfits;
		std::vector<std::uint32_t> collections;  // the collections holding its armor (ChestInfo::id)
		// On loan (Manage Stored Items only): the hover text of its person mark, `Worn by {0}.` or
		// `Held by {0}.`, with why it cannot be taken on a line of its own; "" for one in the storage.
		std::string holder;
		// Its tab's Take or Store may move it: not one on loan to an NPC whose 3D is not loaded, nor
		// one the plain limit refuses (docs/wardrobe-storage.md §3), whose greyed row says so
		// (`refusal`, "" for none).
		bool        takeable = true;
		std::string refusal;
		// Worn by an NPC it is on loan to (`borrower`, their name): Take asks first, saying whether a
		// copy goes on in its place (`copyInstead`, a piece Livery put on them) or they go without.
		std::string borrower;
		bool        copyInstead = false;
	};

	// The lists of Manage Stored Items' tabs, as the game has them.
	struct StorageLists
	{
		std::vector<StorageItem> stored;    // Stored Items: in the storage and on loan
		std::vector<StorageItem> storable;  // Your Inventory: the player's that may be stored, whoever the window's target is
	};

	// The items the window's last save that stored one put into the Wardrobe's storage
	// (docs/wardrobe-storage.md §6.2), as many of each as the storage still holds: the line under
	// the Dress, Save and Wardrobe pages and its Retrieve popup. Empty for none.
	struct StoreLog
	{
		std::vector<StorageItem> items;    // the player's first (`fromPlayer`), then the NPC's, each by name
		std::string              npcName;  // whose the NPC's items were; "" while none is listed
		// The player's items the plain limit kept from the last save or Store that kept one, those
		// named alike once with their count; shown only while `items` is empty (§3).
		std::vector<std::string> kept;
		std::size_t              keptCount = 0;  // the items `kept` stands for
	};

	// An NPC group not removed (docs/npc-groups.md), listed on the Groups page in groups.json's
	// order.
	struct GroupInfo
	{
		std::string key;                // groups.json's, handed back to the handlers
		std::string name;               // as shown (GroupTable::DisplayName)
		bool        preset = false;     // one Livery installs, which Restore Presets brings back
		bool        hasOutfit = false;  // an outfit in at least one row
		std::string unable;             // why it dresses no one, a short note; "" when it can
		std::size_t members = 0;        // the NPCs it dresses now, for Remove's popup
		std::string color;              // an OutfitIcons palette key
		// Its conditions as groups.json has them, their forms' FormIDs resolved
		// (GroupRules::Form::formID), which the Groups page's editor edits.
		std::vector<GroupRules::Row> conditions;
	};

	// What the Groups page's editor saves of the selected group.
	struct GroupEdit
	{
		std::string                                 key;
		std::string                                 name;        // as shown: trimmed, non-empty
		std::optional<std::vector<GroupRules::Row>> conditions;  // nullopt while they are as groups.json has them
		std::string                                 color;       // an OutfitIcons palette key
	};

	// A faction or race the Groups page's editor names, and its picker offers (docs/npc-groups.md §9).
	struct GroupFormChoice
	{
		GroupRules::Form form;  // its FormID resolved; 0 when its plugin is not loaded
		// As shown: a shipped faction's label (GroupFactions::kShipped) in the chosen language,
		// else its name in game, else its plugin and FormID.
		std::string label;
		std::string tip;             // on hover: its editor ID when known, then its plugin and FormID
		bool        offered = true;  // the picker lists it: loaded, and not a shipped hostile faction while the hostile setting is off
		bool        npc = false;     // a faction the window's NPC is in: the picker lists these first, a line under them
		// A faction's section in the picker (GroupFactions::Section), a gap between two; 0 for a race.
		std::uint8_t section = 0;
	};

	// An actor or an NPC group the target dropdown offers as the window's target
	// (docs/target-switching.md §3).
	struct TargetChoice
	{
		std::uint32_t actor = 0;  // their FormID, handed to Request::onSwitchTarget; 0 for a group
		std::string   group;      // a group's key (GroupInfo::key), handed to Request::onSwitchTarget; "" for an actor
		std::string   name;
		std::string   color;             // a group's palette key; "" for an actor
		bool          current = false;   // the window's target now
		bool          unloaded = false;  // an actor whose 3D is not loaded (docs/target-switching.md §7): greyed in the list
	};

	// What the chest editor saves.
	struct ChestEdit
	{
		std::uint32_t            chest = 0;
		std::string              name;    // trimmed, non-empty
		std::string              color;   // an OutfitIcons::kColors key
		std::vector<std::size_t> pieces;  // indices into Request::pieces, ascending; may be empty
	};

	// One of the actor's rows as they have it now (docs/situation-management-ui.md §1): the
	// Default, or a situation.
	struct RowAssignment
	{
		OutfitRows::Row row;  // its items not in the Wardrobe included (OutfitRows::Row::pieces)
	};

	// A row of Request::assigned: the Default or a situation not removed, as situations.json
	// has it (docs/situation-management-ui.md §2).
	struct SituationInfo
	{
		Situations::Situation situation = Situations::Situation::kDefault;  // its key, which the handlers take
		std::string           name;
		bool                  user = false;  // one the user defined (docs/custom-situations.md), not a preset
		std::string           color;         // an OutfitIcons palette key; "" for the Default, which has no star
		SituationRules::Rules rules;         // every situation's but the Default's, which the page edits with Request::customSituations
		// Who has outfits on its list in this save, one line each, for the Remove situation? popup:
		// "Lydia: 2 outfits", the actor's FormID when not in memory. Empty for the Default.
		std::vector<std::string> holders;
	};

	// A situation's name, and its rules, as the Situations page leaves them.
	struct SituationEdit
	{
		Situations::Situation                situation = Situations::Situation::kDefault;
		std::string                          name;   // trimmed, non-empty
		std::optional<SituationRules::Rules> rules;  // when they changed; nullopt keeps them. Never the Default's
		std::optional<std::string>           color;  // a palette key, when it changed; nullopt keeps it. Never the Default's
	};

	// A real item the Dress page ticked (Piece::items): its piece, an index into Request::pieces,
	// its values and where it is; for one on loan to an NPC, who (PieceItem::lentTo), 0 for none.
	struct TickedItem
	{
		std::size_t            piece = 0;
		StorageRules::Identity item;
		ItemPlace              place = ItemPlace::kTarget;
		std::uint32_t          lentTo = 0;
		bool                   worn = false;  // as PieceItem::worn: a save takes that one, not an unworn twin
	};

	// One of the actor's rows as the Situations page leaves it.
	struct RowEdit
	{
		Situations::Situation situation = Situations::Situation::kDefault;
		OutfitRows::Row       row;
	};

	// What the Situations page saves.
	struct SituationSave
	{
		std::vector<SituationEdit> edits;  // the situations whose name, colour or rules changed; empty for none
		// The situations of Request::situations after the Default, in the order the user left
		// them, when it changed; else empty.
		std::vector<Situations::Situation> order;
		std::vector<RowEdit>               rows;  // every row of Request::assigned when any changed, else empty
		// The outfit selected on the Situations page, less the items the row it was selected under
		// leaves off, as indices into Request::pieces: a preview begun again after the redress shows
		// it; nullopt for what the actor wears then.
		std::optional<std::vector<std::size_t>> previewPieces;
		// The die of this situation's random row, which the actor wears now, was clicked: after
		// `rows`, that row's picks are made again and go on (Assignments::PickAnother).
		std::optional<Situations::Situation> reroll;
		// Refresh was pressed: after `rows`, the actor is dressed anew for the situations that
		// apply now, even in what they wear and with no edit to save (Assignments::Refresh). On a
		// group the handler reads it as any save: the preview follows the rows (FollowMemberPreview).
		bool refresh = false;
		// The Wardrobe page's ticks of a group's member (Request::member), alone in the save: the
		// library outfit they wear now and its items unticked (armor FormIDs), which dress them for
		// now (Assignments::WearMemberTicks); no row changes.
		struct MemberTicks
		{
			std::uint32_t              outfit = 0;
			std::vector<std::uint32_t> excluded;
		};
		std::optional<MemberTicks> memberTicks;
		// The Wardrobe page's item dropdown chose for a row in `rows` a kind only an NPC has on loan
		// (docs/wardrobe-storage.md §8.7), after the user agreed: these items (TickedItem::lentTo, item)
		// go back into the storage from them before the actor is dressed for the rows, so that
		// dressing lends one to the actor.
		std::vector<TickedItem> recall;
	};

	// The actor is an NPC group's member (docs/npc-groups.md §6): the library outfits they wear now
	// as the base and the layer (0 for none) and the items of those they leave off now, their rows'
	// and their adjustment's (Assignments::MemberLeavesOff), which the Wardrobe page's ticks of
	// those outfits read and change for now (SituationSave::memberTicks).
	struct MemberWear
	{
		std::uint32_t              base = 0;
		std::uint32_t              layer = 0;
		std::vector<std::uint32_t> excluded;  // armor FormIDs

		bool operator==(const MemberWear&) const = default;
	};

	// A choice of the item dropdown (docs/wardrobe-storage.md §8.7) as Request::onDesignate hands it
	// over: on the actor's row `row`, library outfit `outfit`'s piece of armor `armor` wears the
	// kind `item` names (its armor, player enchantment and name; the tempering is no part of it), or
	// with nullopt what the outfit designates (`Use Outfit Default`).
	struct ItemDesignation
	{
		std::uint32_t                         outfit = 0;
		std::uint32_t                         armor = 0;
		std::optional<StorageRules::Identity> item;
		Situations::Situation                 row = Situations::Situation::kDefault;
	};

	// The Dress page's ticks as Request::onDressTicks hands them over: indices into
	// Request::pieces (ascending, maybe empty), and those of them the window lists under Player's
	// Inventory now (PieceGroup::kPlayer, or an item there), which move to the NPC first or are
	// copied; and the real item ticked for each of them that has one, in their order.
	struct DressTicks
	{
		std::vector<std::size_t> pieces;
		std::vector<std::size_t> fromPlayer;
		std::vector<TickedItem>  items;
	};

	// The Dress page's ticks on a group target as Request::onGroupTicks or SaveRequest::groupTicks
	// hand them over: indices into Request::pieces (ascending, maybe empty), with what the preview
	// shows the actor in view wearing as its member (Request::wornOutfit, wornFor, wornLayer,
	// wornLayerFor), whose items the ticks leave off.
	struct GroupTicks
	{
		std::vector<std::size_t>             pieces;
		std::uint32_t                        outfit = 0;
		Situations::Situation                row = Situations::Situation::kDefault;
		std::uint32_t                        layer = 0;
		std::optional<Situations::Situation> layerRow;
	};

	// What the Save page and the Wardrobe page's Save hand over: the outfit to write, and for
	// Create and Apply, the Update tab with Apply Now or the Wardrobe page's Save and Apply the one
	// row (an index into Request::assigned) that gets it and is dressed for.
	struct SaveRequest
	{
		std::uint32_t            outfit = 0;  // the outfit the Update tab replaces; 0 for Create
		std::string              name;        // trimmed, non-empty
		std::vector<std::size_t> pieces;      // the Save page's ticked indices into Request::pieces, ascending, never empty
		// The outfit's icon: the Wardrobe page's, or the Create tab's for a new outfit; nullopt
		// keeps the one it has (the Save page's Update tab).
		std::optional<OutfitIcons::Icon> icon;
		// Whether it is a layer (Library::Outfit::layer): the Wardrobe page's tick, or the Create
		// tab's for a new outfit; nullopt keeps what it is (the Save page's Update tab).
		std::optional<bool> layer;
		// With `layer`: whether it keeps the items beneath (Library::Outfit::keepBeneath), by the
		// tick under the Layer tick.
		std::optional<bool> keepBeneath;
		// The row the outfit goes to, as the Wardrobe page's Apply gives it (the situation the
		// actor wears another outfit for now, after the user agreed, else the Default); nullopt
		// for a save that changes no row.
		std::optional<std::size_t> applyRow;
		// The Save page with `applyRow`: those of `pieces` the window lists under Player's
		// Inventory, which move first; those that do not move stay out of the dressing. Empty
		// otherwise.
		std::vector<std::size_t> fromPlayer;
		// On a group target (Request::groupTarget), a save of the Save page that applies the
		// outfit (`applyRow`) or updates the one the preview shows the actor in view wearing: the
		// Dress page's ticks, which go on the group's rows after the write as at a close
		// (Request::onGroupTicks). nullopt otherwise.
		std::optional<GroupTicks> groupTicks;
		// With `applyRow` from the Wardrobe page: the armor (FormIDs) the outfit leaves off on that
		// row, the items unticked in its piece list; empty wears all its items, as Create and
		// Apply always does.
		std::vector<std::uint32_t> excluded;
		// An update only: the outfit's pieces whose form is not found (ExistingOutfit::unloaded)
		// leave it, by the Missing items popup's Remove; false keeps them.
		bool removeMissing = false;
		// An item of `pieces` goes into the storage or may be designated (Piece::storage), which the
		// game asks again; false lets a save that dresses nobody leave the storage, the Live Preview
		// and the Dress page alone.
		bool keepsItems = false;
		// An update only: the armor (FormIDs) whose designated item the user gave up for the item
		// saved now, on the popup that asked (Storage::Undesignate); the others keep theirs.
		std::vector<std::uint32_t> redesignate;
		// The real item the Dress page ticked for each of `pieces` that has one
		// (docs/wardrobe-storage.md §8.3): the one the save designates, stores or hands over.
		std::vector<TickedItem> items;
	};

	// What the Edit page writes of the library outfit it edits (Request::onEditSave, onEditDone;
	// docs/wardrobe-edit.md §3.3): the whole outfit as the page shows it.
	struct EditSave
	{
		std::uint32_t outfit = 0;
		std::string   name;  // trimmed, non-empty: the one typed, or the outfit's own while that cannot be kept
		// Its loaded pieces: the page's ticked indices into Request::pieces, ascending, never empty,
		// none Piece::npcOnly. Those whose plugin is not loaded stay, unless `removeMissing`.
		std::vector<std::size_t> pieces;
		OutfitIcons::Icon        icon;
		bool                     layer = false;
		bool                     keepBeneath = false;    // counts only with `layer`
		bool                     removeMissing = false;  // Clean Up, after the Missing items popup's Remove
	};

	// One outfit the Wardrobe page's Wear Now gives (Request::onManageApply): library outfit
	// `outfit` for row `row` of Request::assigned, leaving `excluded` (armor FormIDs, the items
	// unticked in its piece list) off there.
	struct ManageApply
	{
		std::uint32_t              outfit = 0;
		std::size_t                row = 0;
		std::vector<std::uint32_t> excluded;
	};

	// What Done on the Edit page hands over (Request::onEditDone; docs/wardrobe-edit.md §4).
	struct EditDone
	{
		std::optional<EditSave> save;  // the edits not written yet; nullopt for none
		// The real item the page chose for each of its ticked pieces that has one (Piece::items), as
		// SaveRequest::items: the one Done designates or stores.
		std::vector<TickedItem> items;
		// The armor (FormIDs) of the pieces the outfit held as the page opened whose chosen item
		// changed: what the outfit designates for them goes, and the item chosen is designated when
		// it has a player enchantment.
		std::vector<std::uint32_t> redesignate;
	};

	// The line under the title. With no outfit, `lead` alone is the whole sentence ("" for no
	// line). With one: `lead`, the outfit's icon and name, `link`, the situation's mark and name,
	// `tail`; the names and marks stand out of the grey.
	// The line under the actor's name: `lead` alone with no `outfit`, else sentence `text` with
	// {0} the outfit after its icon, {1} the situation after its mark and {2} `gaps`.
	struct ActorSummary
	{
		std::string   lead;
		Strings::Text text{};
		std::string   outfit;
		std::string   iconKey;            // OutfitIcons::Icon::key
		bool          iconBadge = false;  // the icon is a layer's: under its badge, `outfit` in the layer's colour
		std::string   situation;
		std::string   situationColor;              // the situation's palette key; "" with the Default
		bool          situationIsDefault = false;  // marked with the Default's form, not the situations' star
		std::string   gaps;                        // `, 1 item not worn`, `, 2 extra items worn`, both, or ""
		// With `outfit`: the NPC group it is from, the actor being the group's member, named on a
		// line of its own under the Dress page's line and as the Situations page's subtitle; "" for
		// none.
		std::string memberOf;
		std::string memberColor;  // that group's palette key; "" with no memberOf
		// A group target's (docs/target-switching.md §6): the actor in view the preview dresses as
		// its member, named on a line of its own, `Previewing on #{Name}`, over the Dress page's
		// line (the outfit and the situation, or `lead` saying why the group gives them nothing)
		// and as the Situations page's subtitle; "" for none.
		std::string previewingOn;
	};

	struct Request
	{
		std::string        actorName;          // the title line names them
		std::string        playerName;         // PieceGroup::kPlayer's heading names them; "" for "Player"
		ActorSummary       actorSummary;       // under the title line
		bool               dressed = false;    // Livery has pieces on the character, which shows Restore
		std::size_t        piecesNotWorn = 0;  // of those, the ones they wear no copy of now (taken back in the trade menu, taken off)
		std::size_t        extraWorn = 0;      // worn armor Livery did not put on, while it has pieces on them
		std::string        outfitName;         // the library outfit of PieceGroup::kLiveryOutfit's heading
		std::uint32_t      wornOutfit = 0;     // that outfit's library id, which the Dress page's Update updates; 0 for none
		std::vector<Piece> pieces;             // shown as a checkbox list; Save needs at least one ticked
		bool               previewOn = false;  // Live Preview is on as the window opens; off, the window freezes the game
		std::string        previewNote;        // why Live Preview cannot be on, shown over its greyed tick; "" when it can
		std::string        suggestedName;      // the Create tab's name as the window opens; after a Create, OutfitList::suggestedName
		// A far target's (docs/target-switching.md §6): the actor in view's name for the tick
		// under the greyed Live Preview, `Preview on #{Name}`, which turns the preview on and off
		// through onPreviewOn and onPreviewOff as Live Preview's tick does; "" hides it. Off as the
		// window opens or switches.
		std::string inViewName;
		// The name the Inventory heading (PieceGroup::kCarried) names, `#{Name}'s Inventory`, while
		// the pieces under it are another actor's (a group as the target, docs/target-switching.md
		// §7); "" for the target's own, `Inventory`.
		std::string inventoryOwner;
		// The target is an NPC group (docs/target-switching.md §7, docs/npc-groups.md §9):
		// `actorName` is its name, `assigned` its rows, and `wornOutfit`, `wornFor`, `wornLayer` and
		// `wornLayerFor` what the preview shows the actor in view wearing as its member, so a random
		// row's die draws for that preview alone. The items an outfit leaves off on the group's
		// rows change as an actor's do: by the ticks of an outfit's details opened from a row, by
		// the Wardrobe page's Apply, and by the Dress page's ticks of the outfit and the layer the
		// preview shows (onGroupTicks); its other ticks give it nothing (docs/realtime-dress.md).
		// The Wardrobe page's Apply and Create and Apply give the Default (their popups name "this
		// group") or the situation the preview wears another outfit for.
		bool groupTarget = false;
		// The target group's key (GroupInfo::key), so the Groups page's Dress and Set Situations
		// only turn the page for it; "" unless `groupTarget`.
		std::string targetGroup;
		// The target group's colour (an OutfitIcons palette key) while `groupTarget`; "" otherwise.
		std::string groupColor;
		// The target is an NPC whose 3D is not loaded (docs/target-switching.md §7): the window shows
		// them as a dressing for the Default alone would leave them (`wornOutfit` and `wornLayer` the
		// Default's), and nothing they wear changes while it is open, so a random row's die is no
		// button and the ticks go on their rows for their next dressing (onDressTicks).
		bool unloaded = false;
		// What `wornOutfit` is worn for as a row's key, kDefault for the default: Manage
		// Wardrobe's Apply offers that situation.
		Situations::Situation wornFor = Situations::Situation::kDefault;
		// The library layer Livery has on them over that (docs/design.md §7 Layers), 0 for none,
		// its name, and the row it is from, which a row that drew no layer names too.
		std::uint32_t                        wornLayer = 0;
		std::string                          layerName;
		std::optional<Situations::Situation> wornLayerFor;
		// kSituationGroup, one entry per row of `assigned`, in its order. The outfit lists tag
		// and sort by them.
		std::vector<CategoryOption>  categories;
		std::vector<ExistingOutfit>  existingOutfits;  // listed on the outfit pages and the Update tab, in display order
		std::vector<FolderInfo>      folders;          // the Wardrobe's categories, in the lists' order; none shows the lists with no headings
		// The Dress page's Recently Saved (docs/wardrobe-storage.md §8.5): the outfits saved last,
		// library ids, newest first, StorageRules::kRecentOutfits at most; kept by the game until
		// it closes, and replaced by SetOutfits.
		std::vector<std::uint32_t>   recentOutfits;
		std::vector<SituationInfo>   situations;       // one per row of `assigned`: the Default, then the situations not removed
		std::vector<RowAssignment>   assigned;         // one per row, in `situations`' order
		std::vector<std::string>     restoreChanges;   // what Restore Presets would change, one line each; empty while every preset is as installed
		SituationRules::PlaceChoices places;           // what the Situations page's Add place popup offers, read at Open
		// What the never-worn mark knows of the places of every situation's rules and of `places`
		// (Situations::PlaceFacts), read at Open.
		std::vector<SituationRules::PlaceFact> placeFacts;
		// The Situations page offers New Situation..., the order's drag and the condition editor
		// (Settings::CustomSituations at Open); off, `places` and the spells are empty.
		bool customSituations = false;
		// Situations dress anyone (Settings::SituationsEnabled at Open); off, the Situations page
		// stays editable and says so in a line over its columns.
		bool situationsEnabled = true;
		// The actor is the player: a condition's target dropdown names both the wearer and the
		// player after them, so its help says which is which.
		bool actorIsPlayer = false;
		// What the Situations page's Add spell popup offers: the actor's spells (read at Open), with
		// Show player spells those and the player's together (read at Open; empty in the player's
		// own window), and with Show all spells every one (Situations::AllSpells, valid until the
		// game closes).
		std::vector<SituationRules::SpellChoice>     spells;
		std::vector<SituationRules::SpellChoice>     spellsWithPlayer;
		std::span<const SituationRules::SpellChoice> allSpells;
		// The chests (docs/chest-ui.md), in display order, with `offersChests`: the Chests tab
		// and Add from Chest... (Settings::ItemChests at Open; never with `saveOnly`).
		// Their items are in `pieces` as PieceGroup::kNotCarried, like the outfits' (listed while
		// a chest is loaded). Off, `chests` is empty.
		std::vector<ChestInfo> chests;
		bool                   offersChests = false;
		// [Debug] VariationTest (docs/DEVELOPMENT.md): the pieces of the armor its plugins define
		// (VariationTest::HeldArmor), in `pieces` as PieceGroup::kNotCarried, which Variations counts
		// as held by an outfit; ascending, empty while it is off. Indices stay valid until the
		// window closes, as SetOutfits replaces none of them.
		std::vector<std::size_t> variationTest;
		// The Wardrobe's storage (docs/wardrobe-storage.md), with `offersStorage`: the Wardrobe
		// page's Manage Stored Items (never with `saveOnly`, on a group or for an NPC whose 3D is
		// not loaded). At Open `storage.stored` alone is filled, for the link's count;
		// onStorageList fills both lists.
		StorageLists storage;
		bool         offersStorage = false;
		// With `offersStorage`: the last save's stored items, as SetOutfits replaces them
		// (OutfitList::storeLog); kept by the game across a switch, dropped as the window closes.
		StoreLog storeLog;
		// The NPC groups not removed (docs/npc-groups.md §9), in groups.json's order, and what
		// Restore Presets would change on the Groups page, one line each (empty while every
		// preset is as installed), with `offersGroups`: the Groups tab (Settings::NpcGroups at
		// Open; never with `saveOnly`). Off, both are empty.
		std::vector<GroupInfo>   groups;
		std::vector<std::string> groupRestoreChanges;
		bool                     offersGroups = false;
		// What the Groups page's editor names and its pickers offer, with `offersGroups`, read at
		// Open, each form once: the factions (the shipped ones, the actor's, those the groups
		// hold) and the races (the playable ones, those the groups hold).
		std::vector<GroupFormChoice> groupFactions;
		std::vector<GroupFormChoice> groupRaces;
		// The ticks move PieceGroup::kPlayer pieces to the NPC as they go on; off (an NPC whose 3D is
		// not loaded, a group), the NPC gets copies.
		bool movesFromPlayer = true;
		// The NPC is the player's follower now (the teammate flag, at Open): the player can trade
		// with them, so no word is said before items move to them (docs/realtime-dress.md).
		bool follower = false;
		// The player's favorites are left out of PieceGroup::kPlayer (quest items always are).
		bool protectsFavorites = true;
		// Armor of the player's is left out of PieceGroup::kPlayer only because all they have of it
		// are copies Livery added to them, which never move (Dressing::IsAddedCopy).
		bool copiesLeftOut = false;
		// The Dress page's count line ends in `Add from Wardrobe...` (and `Add from Collection...`);
		// off only for Save only. With no copies for the player a row no real item fills is greyed
		// (docs/wardrobe-storage.md §8.4).
		bool offersWardrobe = true;
		// A group's member's outfits worn now (docs/npc-groups.md §6); nullopt for one who is no
		// member.
		std::optional<MemberWear> member;
		// The player gets no copies (Settings::PlayerAddsMissingPieces off): every piece list fades
		// PieceGroup::kNotCarried rows and says why on hover. Their ticks stay as they are: not
		// carrying an item now leaves nothing off the outfit for good.
		bool carriedOnly = false;
		// A dressing of the actor may borrow from the storage (docs/wardrobe-storage.md §8.1): the
		// player but while they dress from their inventory only (Settings::PlayerEquipment), an NPC
		// with Full management who is no group's member. With `carriedOnly`, a stored item the player
		// may borrow counts as carried (FadesNotCarried).
		bool borrowsStored = true;
		// The window only saves what the actor wears as an outfit: `pieces` holds only that, its
		// ticks stay as they are and dress nobody, and the Wardrobe and Situations tabs, Update and
		// Create and Apply are gone. A Live Preview here must not dress them (onPieceToggled, onPreviewPieces empty).
		// SetOutfits keeps its `actorSummary`.
		bool saveOnly = false;

		// Runs on the game thread when the user saves on the Save page: after Create, after
		// Create and Apply (its popup first when it gives a situation or replaces the Default),
		// or after confirming the Update tab's popup (with Apply Now, the Apply popup in its place
		// when it asks first). The library write comes first; a refused or failed write assigns
		// nothing. Only Create and Apply and an update with Apply Now change a row
		// (`save.applyRow`). Those and an update of the outfit the actor wears dress them first
		// in the Dress page's ticks handed over (onDressTicks; a group's rows take
		// `save.groupTicks`), after the write; the other saves leave the ticks to the window,
		// which puts them back to what they wear (docs/realtime-dress.md).
		// The window stays open: it must end by calling SetOutfits(), with the library as
		// written, the actor's pieces as they are dressed now when it dressed them (Create and
		// Apply, Update of the outfit they wear) and after Create the next name for the Create
		// tab, or SetError().
		std::function<void(const SaveRequest& save)> onSave;

		// Run on the game thread for an actor target (docs/realtime-dress.md), where the ticks
		// dress the actor and the Dress page has no Apply: each time the Dress page's ticks
		// change, with them, or nullopt once they are what the actor wears (a pick of `pieces`'
		// `selected`, or the ticks of the last SetOutfits with OutfitList::actorPieces). The ticks
		// last handed over go on as the window closes or turns to another target, or with a save
		// that dresses the actor (onSave, onUpdateWorn), with no other handler of the window's
		// (an NPC whose 3D is not loaded on their rows for their next dressing); a tab leaves
		// them as they are. Empty on a group (onGroupTicks).
		std::function<void(const std::optional<DressTicks>& ticks)> onDressTicks;
		// Run on the game thread for a group target (`groupTarget`) as the window closes or turns
		// to another target, queued before the close or the switch: the items of the outfit and
		// the layer the preview shows left unticked go on their rows as left off
		// (OutfitRows::ExcludedByTicks), the write first; the other ticks give the group nothing
		// (HasUnappliedTicks). It calls neither SetOutfits() nor SetError(). A save that applies
		// or updates the outfit the preview shows hands the ticks with it (SaveRequest::groupTicks).
		// Empty for an actor.
		std::function<void(const GroupTicks& ticks)> onGroupTicks;
		// Run on the game thread with onDressTicks when the user presses the Dress page's Update:
		// library outfit `outfit` (`wornOutfit`) takes `outfitPieces`, the ticks less the layer's
		// pieces, first, its pieces whose form is not found leaving it too with `removeMissing`
		// (SaveRequest::removeMissing); a refused or failed write changes nothing. Then the actor
		// is dressed in `ticks` as the close dresses them. `redesignate` is as
		// SaveRequest::redesignate. On a group (`groupTarget`) it runs
		// with no onDressTicks: the outfit the preview shows is updated and nobody is dressed. It
		// must end by calling SetOutfits(), with their pieces as dressed, or SetError().
		std::function<void(std::uint32_t outfit, const std::vector<std::size_t>& outfitPieces, const DressTicks& ticks, bool removeMissing,
			const std::vector<std::uint32_t>& redesignate)>
			onUpdateWorn;

		// Runs on the game thread when the user presses Restore, shown while
		// `dressed`, with Live Preview's tick. Empty hides it. It must end by calling Switch(),
		// Close() or SetError().
		std::function<void(bool previewOn)> onRestore;

		// Runs on the game thread when the user confirms Clear Group Outfits on group `key`: the
		// Dress page's on a group (`groupTarget`), shown in Restore's place and greyed while no row
		// of `assigned` holds an outfit, or the Groups page's on the selected group, greyed while it
		// has none (GroupInfo::hasOutfit). Every outfit leaves the group's rows, the write first.
		// Empty hides both. It must end by calling SetOutfits() or SetError().
		std::function<void(const std::string& key)> onClearGroup;

		// Run on the game thread for the Edit page (docs/wardrobe-edit.md §3, §4), a session from its
		// Edit... on the Wardrobe page to its Done: onEditBegin as it opens on library outfit
		// `outfit`, which the handler keeps as stored then (it calls neither SetOutfits() nor
		// SetError()); onEditSave with its edits, shortly after the last one, or Clean Up's after the
		// Missing items popup's Remove; onEditRevert by Revert Changes after its popup, which writes
		// the outfit back as it was as the session began; onEditDone by Done or Escape, with the
		// edits not written yet, if any, and the items chosen, then ends the session (§4). Each write
		// comes first, and a refused or failed one changes nothing else; no row and no designated item
		// changes before Done, and nobody is dressed before it. onEditSave and onEditRevert must end
		// by calling SetOutfits() (after onEditRevert with OutfitList::editReverted set) or
		// SetError(); onEditDone by SetOutfits() with OutfitList::editDone set, or SetError() for a
		// write refused, the session going on. A close the window did not ask for ends the session in
		// the close's own handler (Request::onClose). Empty greys Edit....
		std::function<void(std::uint32_t outfit)> onEditBegin;
		std::function<void(const EditSave& edit)> onEditSave;
		std::function<void(std::uint32_t outfit)> onEditRevert;
		std::function<void(const EditDone& done)> onEditDone;

		// Runs on the game thread when the user confirms the Wardrobe page's Remove of library
		// outfit `outfit`. The library write comes first; a refused or failed write assigns nothing.
		// The window stays open: it must end by calling SetOutfits() with the library as written,
		// or SetError(). Empty greys Remove.
		std::function<void(std::uint32_t outfit)> onManageRemove;

		// Runs on the game thread when the user presses the Wardrobe page's Duplicate:
		// library outfit `outfit` as the library has it is copied under `name`, an unused one; no
		// row changes. The library write comes first. As onManageRemove, it must end by calling
		// SetOutfits(), with OutfitList::duplicatedOutfit naming the copy, or SetError(). Empty
		// greys the link.
		std::function<void(std::uint32_t outfit, const std::string& name)> onManageDuplicate;

		// Runs on the game thread when the user presses the Wardrobe page's Wear Now (on a group
		// "Apply to #{Name}"): each of `applies`, the selected outfit, or a base and a layer selected
		// together (docs/wardrobe-edit.md §2.1), goes as the library has it to the actor for its row
		// of `assigned` (the situation they wear another outfit for now, when the user agreed in
		// Apply's popup, the one they wear it for, or the Default), leaving its `excluded` off
		// there, and they are dressed once for their situations now. The window stays open: it must
		// end by calling SetOutfits(), with the actor's pieces as they are dressed now, or
		// SetError(). Empty greys the button.
		std::function<void(const std::vector<ManageApply>& applies)> onManageApply;

		// Run on the game thread from the Wardrobe page's categories (docs/outfit-categories.md §6):
		// onOutfitFolder with the outfit and the category (`folder`, 0 for none) the Category
		// field chose, onFolderCreate with the New category popup's name and icon and the selected
		// outfit, which goes into it (0 from Add Category..., which moves none), onFolderUpdate with
		// the category editor's edits, shortly after the
		// last one or as the editor is left, onFolderRemove with the category its Remove popup
		// confirmed. Each writes outfits.json first; a refused or failed write changes nothing. No
		// outfit's name, items, icon or layer flags and no row change, and nobody is redressed.
		// Each must end by calling SetOutfits(), with OutfitList::folderChange set, or SetError().
		// Empty greys the field, the link or the button.
		std::function<void(std::uint32_t outfit, std::uint32_t folder)>                             onOutfitFolder;
		std::function<void(const std::string& name, const std::string& icon, std::uint32_t outfit)> onFolderCreate;
		std::function<void(const FolderEdit& edit)>                                                 onFolderUpdate;
		std::function<void(std::uint32_t folder)>                                                   onFolderRemove;

		// Run on the game thread from a drop in an outfit list (docs/outfit-categories.md §5):
		// onOutfitPlace with the outfit dropped, which goes right before outfit `anchor`, or right
		// after it with `after`, in its category, or with `anchor` 0 last in category `folder` (0 for
		// none); onFolderPlace with the category dropped, which goes right before category `anchor`,
		// or right after it with `after`, or last with `anchor` 0. As the handlers above, but each
		// must end by calling SetOutfits() with OutfitList::dropped set too, or SetError(). Empty
		// leaves the lists with no grip and no drag, but on the Situations page, whose rows drag
		// onto its situations.
		std::function<void(std::uint32_t outfit, std::uint32_t folder, std::uint32_t anchor, bool after)> onOutfitPlace;
		std::function<void(std::uint32_t folder, std::uint32_t anchor, bool after)>                       onFolderPlace;

		// Run on the game thread from the Situations page (docs/situation-management-ui.md §5, §6;
		// docs/custom-situations.md §7): onSituationsSave with the page's edits, shortly after
		// the last one or as the page is left, or with them and `reroll` as a die is clicked or
		// `refresh` as Refresh is; the Wardrobe page's ticks go through it too, as one row whose
		// outfit leaves the unticked items off (docs/wardrobe-edit.md §2.2),
		// onSituationCreate with the New situation popup's name (no conditions; OutfitList::
		// createdSituation names it), onSituationDuplicate with the situation the Edit situation
		// popup's Duplicate was pressed on and the copy's name (its conditions, right after it;
		// createdSituation names it too), onSituationRemove with the situation Remove Situation's
		// popup confirmed, onRestorePresets after Restore Presets' popup. Each writes
		// situations.json first, when it has anything to write, and a refused or failed write
		// changes no row; each must end by calling SetOutfits() or SetError(). Empty greys the
		// button.
		std::function<void(const SituationSave& save)>                             onSituationsSave;
		std::function<void(const std::string& name)>                               onSituationCreate;
		std::function<void(Situations::Situation source, const std::string& name)> onSituationDuplicate;
		std::function<void(Situations::Situation situation)>                       onSituationRemove;
		std::function<void()>                                                      onRestorePresets;
		// Run on the game thread while the Edit situation popup is open on a situation with
		// conditions, twice a second and after each edit: whether each of `rows` (its conditions
		// as edited) is met for the actor now (Situations::RowsHold), handed back to
		// SetConditionsHeld with `ask`; nothing while the actor is gone. Empty leaves the Applies
		// text uncoloured.
		std::function<void(std::uint32_t ask, const std::vector<SituationRules::Row>& rows)> onCheckConditions;
		// Run on the game thread while the Situations page shows its Situation List, twice a
		// second: the situations that apply to the actor now, the one worn first
		// (Assignments::SituationsNow), handed back to SetSituationsNow with `ask`; nothing while
		// the actor is gone. Empty leaves the headings uncoloured.
		std::function<void(std::uint32_t ask)> onCheckSituations;

		// Run on the game thread from the Chests page and the chest editor (docs/chest-ui.md):
		// onChestCreate with the New chest popup's name and colour (an empty chest), onChestUpdate with the
		// editor's edits, shortly after the last one or as the editor is left, onChestRemove with
		// the Remove popup confirmed. Each writes chests.json
		// first; a refused or failed write changes nothing. No chest is ever worn, so no row
		// changes. Each must end by calling SetOutfits(), with `chests` as written, or SetError().
		// Empty greys the button.
		std::function<void(const std::string& name, const std::string& color)> onChestCreate;
		std::function<void(const ChestEdit& edit)>                             onChestUpdate;
		std::function<void(std::uint32_t chest)>                               onChestRemove;

		// Run on the game thread from the Wardrobe page's storage popups (docs/wardrobe-storage.md):
		// onStorageList as Manage Stored Items opens, onStore with its Your Inventory tab's ticked
		// rows (indices into `storage.storable` as last handed over, ascending) and onTake with
		// its Stored Items tab's (into `storage.stored`). A move takes one real item at a time and
		// creates, copies or deletes none; one that did not take is named in OutfitList::error.
		// Each must end by calling SetOutfits() with `storage` as the game has it then, or
		// SetError(). Empty greys the button.
		std::function<void()>                                      onStorageList;
		std::function<void(const std::vector<std::size_t>& items)> onStore;
		std::function<void(const std::vector<std::size_t>& items)> onTake;
		// Run on the game thread with the Retrieve popup's ticked rows (indices into
		// `storeLog.items` as last handed over, ascending): each row's items, as many as it
		// counts, go to the player, as onTake moves them. Must end as onTake does.
		std::function<void(const std::vector<std::size_t>& items)> onRetrieve;
		// Run on the game thread from the item dropdown (docs/wardrobe-storage.md §8.7): onDesignate
		// by a choice on the Dress page, which writes the actor's row (Assignments::Designate) and
		// dresses nobody (the Dress page's ticks go on as ever; the Wardrobe page's choice goes
		// through onSituationsSave, which dresses them at once); onStoreItem by `Store` under
		// `AVAILABLE TO STORE`, which stores one of the player's items with the values `item` as
		// onStore stores a row. onDesignate must end by calling SetOutfits() or SetError(),
		// onStoreItem as onStore does. Empty: no dropdown.
		std::function<void(const ItemDesignation& choice)>      onDesignate;
		std::function<void(const StorageRules::Identity& item)> onStoreItem;
		// Run on the game thread from the collection editor (docs/wardrobe-storage.md §8.8):
		// onChestRepresent by its item dropdown's choice, which records kind `kind` as what
		// collection `chest` shows its armor `armor` by (Storage::Represent) and must end by calling
		// SetOutfits() or SetError(); onChestStore as the editor is left as the user asked (Back,
		// Dress with Collection..., the window's close), with the armor its visit added and that
		// whose kind it chose: one of the player's items of each goes into the storage, and it
		// ends as onStore does. Never by the editor's own save of its edits, nor a close the
		// window did not ask for. Empty: no dropdown there, nothing stored.
		std::function<void(std::uint32_t chest, std::uint32_t armor, const StorageRules::Identity& kind)> onChestRepresent;
		std::function<void(const std::vector<ChestStoreItem>& items)>                                     onChestStore;
		// Run on the game thread by Recently Saved's Clear, after the window emptied
		// `recentOutfits`: the game forgets the history too. No outfit or item changes, and
		// nothing is handed back.
		std::function<void()> onClearRecent;

		// Run on the game thread from the Groups page (docs/npc-groups.md §9): onGroupCreate with
		// the New group popup's name and colour (a group at the bottom with no conditions and no outfit),
		// onGroupDuplicate with the group Duplicate was pressed on and the copy's name (its
		// conditions and rows, right after it); OutfitList::createdGroup names the new group,
		// onGroupsSave with the page's edits, shortly after the last one, as another group is
		// selected or as the page is left: the selected group as its editor left it (`edit`;
		// nullopt when it is as written) and the keys of `groups` in the order the user dragged
		// them to (`order`; empty when it is as written), in one write; onGroupRemove with the
		// group Remove's popup confirmed, onGroupRestorePresets after Restore Presets' popup.
		// Each writes groups.json first (Duplicate and Remove group-rows.json after it); a refused
		// or failed write changes nothing. Each must end by calling SetOutfits(), with `groups` as
		// written, or SetError(). Empty greys the button.
		std::function<void(const std::string& name, const std::string& color)>                           onGroupCreate;
		std::function<void(const std::string& key, const std::string& name)>                             onGroupDuplicate;
		std::function<void(const std::optional<GroupEdit>& edit, const std::vector<std::string>& order)> onGroupsSave;
		std::function<void(const std::string& key)>                                                      onGroupRemove;
		std::function<void()>                                                                            onGroupRestorePresets;

		// Run on the game thread from the title of the Dress page and of the Situations page, the
		// target dropdown (docs/target-switching.md §3, §4): onListTargets each time it opens,
		// which hands the actors and groups it offers back to SetTargets with `ask`; onSwitchTarget
		// with the actor or the group picked (TargetChoice::actor, group; the Groups page's Dress
		// and Set Situations pick its selected group) and Live Preview's tick
		// now, once the page's edits are saved, which leaves the target before as the
		// window's close does and must end by calling Switch() with the new target's Request, or
		// SetError(). Both empty leave the titles plain.
		std::function<void(std::uint32_t ask)>                                             onListTargets;
		std::function<void(std::uint32_t actor, const std::string& group, bool previewOn)> onSwitchTarget;

		// Run on the game thread when the user ticks Live Preview: onPreviewOn
		// with the ticked indices into `pieces` (ascending, maybe empty) returns
		// "" once the preview is on, or why it cannot be (the tick then stays
		// greyed for the rest of the window); onPreviewOff ends it. Set both or
		// neither; neither greys the tick. The window keeps the game running while
		// the preview is on and freezes it while it is off.
		std::function<std::string(const std::vector<std::size_t>& pieces)> onPreviewOn;
		std::function<void()>                                              onPreviewOff;

		// Runs on the game thread each time the user ticks (true) or unticks
		// (false) pieces[index], in click order, Live Preview on or off. Empty
		// for nothing to do.
		std::function<void(std::size_t index, bool ticked)> onPieceToggled;

		// Runs on the game thread when the live preview should show exactly these
		// indices into `pieces` (ascending, maybe empty): an outfit selected on the
		// Load or Update Existing page, then the ticked pieces again when the user
		// deselects it or goes back without loading it, Live Preview on or off.
		// Empty for nothing to do.
		std::function<void(const std::vector<std::size_t>& pieces)> onPreviewPieces;

		// Runs on the game thread for each frame with input over the game rather
		// than the window, and for each frame while the preview camera glides.
		// Keys count only while no item of the window is active (a name being
		// typed, a popup open); a drag only when it began over the game. Live
		// Preview on or off: the camera moves in the frozen game too. Empty for none.
		std::function<void(const ViewInput& input)> onViewInput;

		// Runs on the game thread once the window has closed, whatever closed it:
		// Escape, the game hiding the menu, a load, or onRestore calling Close() where it cannot
		// turn the window to the actor again.
		// Empty for nothing to do.
		std::function<void()> onClose;
	};

	// What the Dress page lists, as Open would list it now: the captured actor's pieces after they
	// were redressed while the window is open, those of an NPC whose 3D is not loaded after their
	// rows changed, or the actor in view's as the preview on them as a group's member shows them
	// and after it.
	struct ActorPieces
	{
		std::vector<PieceGroup>  groups;          // one per Request::pieces
		std::vector<std::size_t> ticked;          // the listed pieces they wear, ascending
		std::string              outfitName;      // as Request::outfitName
		std::uint32_t            wornOutfit = 0;  // as Request::wornOutfit
		// As Request::wornFor.
		Situations::Situation wornFor = Situations::Situation::kDefault;
		// As Request::wornLayer, layerName and wornLayerFor.
		std::uint32_t                        wornLayer = 0;
		std::string                          layerName;
		std::optional<Situations::Situation> wornLayerFor;
		// One per Request::pieces: the hover texts of each row's marks (Piece::enchantment and
		// temper) for the copy it stands for now; empty leaves the rows' marks as they are.
		std::vector<std::string>  enchantments;
		std::vector<std::uint8_t> playerEnchanted;  // Piece::playerEnchanted, 1 for true; with `enchantments`
		std::vector<std::string>  tempers;
		// One per Request::pieces: Piece::storage now; empty, or another size, for none.
		std::vector<PieceStorage> storage;
		// One per Request::pieces: Piece::items now; empty, or another size, leaves every piece
		// with none.
		std::vector<std::vector<PieceItem>> items;
	};

	// What SetOutfits replaces in the open window's Request, as Open had them.
	struct OutfitList
	{
		std::vector<ExistingOutfit> existingOutfits;  // indices into Request::pieces as the window has them
		std::vector<std::uint32_t>  recentOutfits;    // as Request::recentOutfits
		bool                        savedRecent = false;  // a save went into them since the last list, its outfit their first already or not
		std::vector<FolderInfo>     folders;
		std::vector<CategoryOption> categories;
		std::vector<RowAssignment>  assigned;
		std::vector<SituationInfo>  situations;
		std::vector<std::string>    restoreChanges;
		std::vector<ChestInfo>      chests;  // empty while Request::offersChests is off
		std::vector<GroupInfo>      groups;  // empty while Request::offersGroups is off, as groupRestoreChanges
		std::vector<std::string>    groupRestoreChanges;
		ActorSummary                actorSummary;
		bool                        dressed = false;    // as Request::dressed
		std::size_t                 piecesNotWorn = 0;  // as Request::piecesNotWorn
		std::size_t                 extraWorn = 0;      // as Request::extraWorn
		std::optional<MemberWear>   member;             // as Request::member
		// Set when the change redressed the captured actor (with Live Preview on, the handler
		// began the preview again), or changed what ActorPieces says otherwise; the Dress page then
		// follows it.
		std::optional<ActorPieces> actorPieces;
		// With `actorPieces` after a storage request moved an item, which gives no new instruction
		// on what they wear: the Dress page's ticks that differ from what they wore stay, over what
		// they wear now, and its loaded outfit stays (docs/wardrobe-storage.md §6).
		bool keepTicks = false;
		// After onStorageList, onStore or onTake: the storage popups' lists, which start again
		// with nothing ticked; nullopt leaves Request::storage as it is.
		std::optional<StorageLists> storage;
		// Otherwise the stored items now, as StorageLists::stored, after any change, since a
		// dressing lends and returns stored items (docs/wardrobe-storage.md §8.1); nullopt leaves
		// them as they are.
		std::optional<std::vector<StorageItem>> stored;
		// With `stored`: the last save's stored items now (Request::storeLog). `newStoreLog`: a
		// save just replaced them, and the line lights up. `explainStorage`: that save was the
		// first ever to store an item (Settings::StorageExplained), and the window explains the
		// storage once.
		std::optional<StoreLog> storeLog;
		bool                    newStoreLog = false;
		bool                    explainStorage = false;
		// After the Save page's Create: the first "New Outfit NNN" the library does not have yet,
		// which the Create tab's name starts again from; "" leaves the tab as it is.
		std::string suggestedName;
		// After the Save page's Create: the new outfit's id, which the Dress page then holds as
		// its loaded outfit, as Load does; 0 otherwise.
		std::uint32_t created = 0;
		// After onManageDuplicate: the copy's id, which the Wardrobe page then selects; 0 otherwise.
		std::uint32_t duplicatedOutfit = 0;
		// After onEditDone: the Edit page's session ended, and the window goes back to the Wardrobe
		// page. After onEditRevert: the Edit page's edits start again from the outfit as written.
		bool editDone = false;
		bool editReverted = false;
		// After a category write (onOutfitFolder, onFolderCreate, onFolderUpdate, onFolderRemove),
		// which changes no outfit: the Wardrobe page keeps its selected outfit's unsaved edits, and
		// the Situations page its edits, which no category write changes either.
		bool folderChange = false;
		// With folderChange, after a drop in an outfit list (onOutfitPlace, onFolderPlace): the
		// headings stay open or closed as they are, where the other category writes open the
		// selected outfit's, and the Save page's Update tab stays.
		bool dropped = false;
		// After onSituationCreate or onSituationDuplicate: the new situation, which the Situations
		// page then selects with its Edit situation popup open; nullopt otherwise.
		std::optional<Situations::Situation> createdSituation;
		// After onGroupCreate or onGroupDuplicate: the new group's key, which the Groups page then
		// selects; "" otherwise.
		std::string createdGroup;
		// The target's name (Request::actorName) when a group target was renamed since, on the
		// Groups page or by Restore Presets; "" leaves it as it is.
		std::string targetName;
		// The target group's colour while one is the target; "" leaves Request::groupColor as it is.
		std::string targetColor;
		// A refusal the window shows with the list (the Groups page's Remove of the target group,
		// when the window cannot turn back to the actor it opened on; a group's Default that
		// group-rows.json did not take after the library write took); "" shows none.
		std::string error;
	};

	void Open(Request request);
	void Close();
	void SetError(const std::string& message);

	// Ends onSwitchTarget: the open window turns to the actor or group `request` is for, as Open would
	// build it, on the page it shows (the Dress page for a window that only saves;
	// docs/target-switching.md §4), where it stands on the screen. The old Request's onClose is
	// dropped unrun: the handler left that target already.
	// The game freezes or runs as `request.previewOn` says.
	void Switch(Request request);

	// Request::onListTargets' answer to `ask`: the actors the target dropdown offers, in its
	// order. Only the answer to the latest ask is shown.
	void SetTargets(std::uint32_t ask, std::vector<TargetChoice> targets);

	// Request::onCheckConditions' answer to `ask`: whether each condition is met now, one per
	// row asked. The Applies text colours its conditions by the answer to the latest ask only.
	void SetConditionsHeld(std::uint32_t ask, std::vector<bool> held);
	// Request::onCheckSituations' answer to `ask`: what applies now. The Situation List colours
	// its headings by the answer to the latest ask only.
	void SetSituationsNow(std::uint32_t ask, const Situations::Applicable& now);
	bool IsOpen();

	// Ends a dressing, a Save page save, or a Wardrobe page or Situations page change the library,
	// situations.json or the actor's rows took: the window shows `list` and lets the user
	// edit again, Restore shown while `list.dressed`. A Save page save goes back to the Dress
	// page, as Back does, the Create tab starting again from `list.suggestedName` with its icon
	// following the ticks when that is set; the outfit a Create made (`list.created`) becomes
	// the loaded outfit. The pages'
	// selections, the loaded outfit and the Update tab's outfit are found again by id (none
	// when gone; the Update tab is left when the wardrobe is empty), each
	// list keeps its search, sort and folded headings, the Dress page drops ticks on
	// pieces it no longer lists, the Situations page's edits start again from the rows and the
	// situations (its selected situation and folded headings found again by key), the Groups
	// page's order starts again from `list.groups` unless they are the groups it listed (its
	// selection found again by key), and Manage Wardrobe's edits start again from the library, or
	// the preview shows the Dress page's ticks when its outfit is gone. The heading of the pieces Livery put on
	// from Request::wornOutfit takes the outfit's name now; when the outfit is gone they
	// join the other worn pieces and Update no longer offers it.
	// With `list.actorPieces` the Dress page lists the pieces as they say, its ticks become
	// the pieces worn, the loaded outfit is let go, and the preview is left as the handler
	// began it; with `list.keepTicks` too, the ticks changed from what they wore stay and the
	// loaded outfit stays.
	// Contract: `list.actorPieces->groups` has one group per Request::pieces.
	void SetOutfits(OutfitList list);

	// SetOutfits for a change the game made rather than the window (the worn-gear pass's
	// take-off after a dressing): nothing while the window waits for a change of its own,
	// whose handler's SetOutfits shows what it finds then.
	// Contract: as SetOutfits'.
	void SetOutfitsWhileIdle(OutfitList list);

	// The live preview could not start again after a change made while it was on: the
	// Live Preview tick goes off and greys with `reason`, and the game freezes, as when
	// it cannot start at Open.
	void RefusePreview(const std::string& reason);

	// Also moves the game's cursor from the mouse moves, except during a drag
	// over the game, whose moves go to onViewInput instead: the game itself sees
	// no input while the window is open (sarrai-common, Overlay.cpp).
	void QueueInput(RE::InputEvent* const* events);

	// Contract: after ImGui_ImplWin32_NewFrame and before ImGui::NewFrame.
	void FeedInput();

	// Contract: between ImGui::NewFrame and ImGui::Render.
	void Draw();
}
