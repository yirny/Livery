// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "StorageRules.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

// The Wardrobe's storage (docs/wardrobe-storage.md): the player's real items, kept in a
// container Livery places in the save and nobody can reach in the world. The container's
// contents are the only record of what is stored; the co-save holds its reference alone
// (record STOR), so the storage is the save's, not the character's.
//
// Livery never deletes, copies or creates a stored item: an item goes in by Store and comes out
// by Take or ReturnAll, one at a time, each move checked by the counts on both sides. A dressing
// borrows items (Lend), which stay the storage's while they are worn and go back as they come off
// (Settle) or at a release (Release), or go to the player by Take (EndPlayerLoan, TakeLoan), or
// back to the storage for someone else (Recall); a
// save of an outfit stores its items or keeps those worn on loan (KeepSaved). The items of their
// own it took come back to them with their own clothes (TakeBack), and an NPC's, and the
// player's worn ones, at their release. The loans (record LOAN), everyone's own items (record
// OWND) and each outfit's designated items (record DSGN) are kept in the co-save.
//
// Contract: every function runs on the game thread (SKSE task); the capture window never calls
// here. The Live Preview dresses through the inventory, so the caller ends it before Candidates,
// Store, Take, TakeLoan, Recall, TakeBack, Lend, Settle, EndLoansGone, Release, SavedItems or KeepSaved read an actor's
// items.
namespace Storage
{
	using Identity = StorageRules::Identity;

	// The values of one item of `a_armor`: `a_extra` its extra list, nullptr for an item with none.
	Identity IdentityOf(const RE::TESObjectARMO& a_armor, const RE::ExtraDataList* a_extra);

	// An item's values in a co-save record, as LOAN, OWND and DSGN hold them (and Assignments'
	// RDSG): the armor's FormID, the enchantment's (0 for none), the tempering only with `a_health`
	// (a designation compares none), then the name (16-bit length, then its bytes). ReadItem's
	// `a_resolved` is false when the plugin of the armor or the enchantment is not loaded now; it
	// returns false when the record ends early.
	// Contract: in the co-save callbacks.
	bool WriteItem(SKSE::SerializationInterface& a_intfc, const Identity& a_item, bool a_health);
	bool ReadItem(SKSE::SerializationInterface& a_intfc, Identity& a_item, bool a_health, bool& a_resolved);

	// One stored item, or one that may be stored, with those that have the same values.
	struct Item
	{
		RE::TESObjectARMO*   armor = nullptr;
		Identity             identity;
		RE::EnchantmentItem* enchantment = nullptr;  // the item's own, else the armor's; nullptr for none
		std::size_t          count = 1;              // the items with these values (StorageRules::SameItem)
	};

	// Whether an item may be stored at all: the caller's rule on the item, of that armor with that
	// extra list (nullptr for one with none), asked beside the rules on the item itself
	// (Candidates). A copy Livery added (Dressing::IsAddedCopy) is refused by it.
	using Allowed = std::function<bool(RE::TESObjectARMO&, const RE::ExtraDataList*)>;

	// As the window opens: while no container is recorded, the one container of Livery's the
	// save holds becomes the container again (a lost co-save, or one a Livery without STOR
	// wrote); with several, none. Searches once per loaded game; nothing while one is recorded.
	void FindLostContainer();

	// The stored items, those with the same values once, with their count; empty while there is
	// no container.
	std::vector<Item> Stored();

	// The items of `a_owner` that may be stored: items of a plugin's armor that `a_allowed` accepts,
	// not worn, not a favorite, not a quest item, not an outfit item of theirs, not locked by
	// Livery and not on loan to them (an unworn one goes back by Settle). Those with the same
	// values are listed once, with their count.
	std::vector<Item> Candidates(RE::Actor& a_owner, const Allowed& a_allowed);

	// Whether the plain limit refuses item `a_item` a new storing (docs/wardrobe-storage.md §3): a
	// plain one while the Wardrobe manages a plain item of its armor, stored or on loan to anyone.
	// A return is never judged so.
	bool RefusesPlain(const Identity& a_item);

	// Moves one item of `a_owner` with these values into the container, which is placed at the
	// first call. False, with nothing changed, when no such item may be stored (Candidates), the
	// plain limit refuses it (RefusesPlain, asked right before the move), the container cannot be
	// used, or the move did not take.
	bool Store(RE::Actor& a_owner, const Identity& a_item, const Allowed& a_allowed);

	// Moves one stored item with these values to the player. False, with nothing changed, when
	// none is stored or the move did not take. One that was an NPC's own is theirs no more.
	bool Take(const Identity& a_item);

	// Release everyone's part, after Assignments::ReleaseEveryone: each actor in memory with an
	// item on loan or of their own in the storage is released (Release), then every stored item
	// goes to the player, and the container, once empty with no item on loan, is deleted and
	// forgotten with the NPCs' own items. Returns how many items reached the player.
	std::size_t ReturnAll();

	// --- Loans (docs/wardrobe-storage.md §8) ---

	// Before a dressing: for each piece of `a_pieces` whose best item in the storage should go to
	// them (StorageRules::ShouldLend; a plain one only with `a_plainToo`, the player, even the item
	// a rule names `exact`: StorageRules::MayLend), one such item moves to them and is recorded as
	// on loan; a rule only for that item (PieceRule::wardrobeOrder off) lends nothing else.
	// Nothing while there is no container. An item of an NPC's own lent to someone else is theirs
	// no more.
	// The items kept for the player's outfits in use (docs/wardrobe-storage.md §8.9): their needs
	// (StorageRules::NeedsOf), the items the player has (on loan to them, or theirs) that may
	// answer one, and those with the storage's as KeepFor read them. Empty: nothing kept.
	struct Keep
	{
		std::vector<StorageRules::Need> needs;
		std::vector<Identity>           playerHas;
		std::vector<Identity>           available;  // playerHas and the stored items, as KeepFor read them
	};

	// Whether an item the player carries is no item of theirs (a copy Livery added to them).
	using NotTheirs = std::function<bool(const RE::TESObjectARMO&, const RE::ExtraDataList*)>;

	// The Keep of `a_wanted`, the pieces of the player's outfits in use (Assignments::
	// PlayerOutfitPieces), as the player's inventory, less those `a_notTheirs` names, and the
	// storage hold their items now (Assignments::KeepForPlayer).
	// Contract: game thread; no preview on the player.
	Keep KeepFor(std::span<const StorageRules::Wanted> a_wanted, const NotTheirs& a_notTheirs);

	// Whether stored item `a_item` is kept for the player by `a_keep` (StorageRules::KeptForPlayer),
	// the items as KeepFor read them: a list built with one Keep reads the storage once.
	bool KeptForPlayer(const Keep& a_keep, const Identity& a_item);

	// With `a_keep` (an NPC's dressing), an item the player's outfits need that is the last one
	// they may have is not lent, but the one the dressing was told to put on (PieceRule::exact).
	void Lend(RE::Actor& a_actor, std::span<const StorageRules::PieceRule> a_pieces, bool a_plainToo, const Keep* a_keep = nullptr);

	// Which items of their own in the storage TakeBack gives back to them.
	using Back = std::function<bool(const StorageRules::Owned&)>;

	// Before a dressing (§8.1): each item of their own in the storage (one a save stored or kept
	// on loan, not lent to anyone since) that `a_back` accepts comes back to them, goes on without
	// a lock, and is on loan to them again. Nothing while there is no container. Returns how many
	// came back.
	std::size_t TakeBack(RE::Actor& a_actor, const Back& a_back);

	// After a dressing: each item on loan to them that they carry unworn goes back into the
	// storage, their own included; one they no longer carry (sold, given away) is no longer on
	// loan, nor theirs if it was. A loan whose return did not take stays, and is tried again at
	// the next dressing.
	void Settle(RE::Actor& a_actor);

	// As a trade or container menu that listed their items closes: each item on loan to them that
	// they no longer carry (the player took it there) is no longer on loan, nor theirs if it was,
	// as Settle would find at their next dressing; one they carry, worn or not, stays on loan.
	// Nothing moves. Returns how many loans ended.
	// Contract: before anything adds a copy to them (Dressing::Replenish), which would answer the
	// loan of a plain item.
	std::size_t EndLoansGone(RE::Actor& a_actor);

	// At a release (§7). An item of their own on loan to them stays with them. The player: any
	// other item on loan to them stays where it is too, and is no longer on loan. An NPC: any
	// other item on loan that they carry, worn or not, goes back into the storage. Then each item
	// of their own found in the storage by its values comes back to them, and one they wore at
	// the save goes on while nothing they wear covers its body slots; one lent to someone else,
	// taken, or changed since does not. Their own items are forgotten. Returns how many items went
	// back into the storage.
	// Contract: Livery's locks on them are off (Dressing::Release), or a worn one would stay, and
	// an NPC's own pieces are back on (Dressing::PutBack) before an item of theirs goes on.
	std::size_t Release(RE::Actor& a_actor);

	// At a death: the items on loan to them stay on the corpse and are no longer on loan, and
	// their own items in the storage stay there.
	void ForgetDead(RE::FormID a_actor);

	// Whether one item with these values is on loan to them.
	bool IsLent(RE::FormID a_actor, const Identity& a_item);

	// Manage Stored Items' Take of an item on loan to the player (docs/wardrobe-storage.md §6):
	// one loan to them with these values ends, and the item stays where it is, a worn one on.
	// False, with nothing changed, when none is on loan to them.
	bool EndPlayerLoan(const Identity& a_item);

	// Manage Stored Items' Take of an item on loan to an NPC (§6): one loan to them with these
	// values ends and one such item they carry unworn moves to the player; with `a_worn`, one they
	// wear instead, taken off first (refused while a lock keeps it on: Livery's piece goes through
	// Assignments::StoreWornPiece, which takes it off and calls this without `a_worn`). One of their
	// own is theirs no more. False, with nothing changed, when no such loan or item is found or the
	// move did not take (a worn one goes on again).
	// Contract: no preview on (it dresses through the inventory); the caller rebuilds their model
	// while the game is halted.
	bool TakeLoan(RE::Actor& a_borrower, const Identity& a_item, bool a_worn);

	// The Dress page's tick on an item on loan to someone else, as it goes on (§8.3): as TakeLoan,
	// but the item goes back into the storage, where the dressing that follows lends it to the
	// window's actor (Lend), which ends an NPC's own item's record then. False, with nothing
	// changed, also while there is no container.
	// Contract: as TakeLoan's.
	bool Recall(RE::Actor& a_borrower, const Identity& a_item, bool a_worn);

	// An item on loan: to whom, and its values.
	struct LoanedItem
	{
		RE::FormID actor = 0;
		Identity   item;
	};

	// Every item on loan now, one entry each: what the Dress page lists, greyed, under Stored
	// Items for anyone else (docs/wardrobe-storage.md §8.3).
	std::vector<LoanedItem> Loans();

	// --- Designated items (§8) ---

	// The item outfit `a_outfit`'s piece of armor `a_armor` is to wear; nullopt for none.
	std::optional<Identity> Designated(std::uint32_t a_outfit, RE::FormID a_armor);

	// Outfit `a_outfit`'s designated items, one per armor; empty for none.
	std::vector<Identity> Designations(std::uint32_t a_outfit);

	// The library outfit `a_outfit` changed: its designations for armor not in `a_pieces` (its
	// loaded pieces now) go; with none (the outfit removed), all of them.
	void KeepDesignations(std::uint32_t a_outfit, std::span<RE::TESObjectARMO* const> a_pieces);

	// At a co-save load (docs/wardrobe-edit.md §5): the designations keep only the armor
	// `a_holds(outfit, armor)` says their outfit still holds. Returns how many went.
	std::size_t KeepHeldDesignations(const std::function<bool(std::uint32_t, RE::FormID)>& a_holds);

	// The user's choice at an update (§4.1): outfit `a_outfit`'s designations for the armor of
	// `a_armors` go, so Designate gives those pieces the items saved now, or none for a plain one.
	// Returns how many went.
	std::size_t Undesignate(std::uint32_t a_outfit, std::span<const RE::FormID> a_armors);

	// --- Collections' representatives (docs/wardrobe-storage.md §8.8) ---

	// The kinds collection `a_chest` shows its armor by (the armor is each one's `item`), one per
	// armor at most; empty for none.
	std::vector<Identity> Representatives(std::uint32_t a_chest);

	// From now on collection `a_chest` shows its armor `a_armor` by the kind `a_kind` names (its
	// tempering left out); nullopt by none. Returns whether it changed.
	bool Represent(std::uint32_t a_chest, RE::FormID a_armor, const std::optional<Identity>& a_kind);

	// Collection `a_chest` changed: its representatives of armor not in `a_pieces` (its loaded
	// items now) go; with none (the collection removed), all of them.
	void KeepRepresentatives(std::uint32_t a_chest, std::span<RE::TESObjectARMO* const> a_pieces);

	// At a co-save load: the representatives keep only the armor `a_holds(collection, armor)`
	// says their collection still holds. Returns how many went.
	std::size_t KeepHeldRepresentatives(const std::function<bool(std::uint32_t, RE::FormID)>& a_holds);

	// Whether this save had its first designations (AddFirstDesignations); a save written before
	// the order came had not.
	bool DesignatedOnce();

	// The first dressing by the order in this save: adds StorageRules::FirstDesignations of
	// `a_worn` and records that it ran, so it never runs again for this save.
	void AddFirstDesignations(std::span<const StorageRules::Designation> a_worn);

	// --- A save of a Wardrobe outfit (§4) ---

	// The item of their own a saved piece stands for, as the window's row marks it, and what the
	// save does with it now (StorageRules::OnSave): kNone also for one that may not be stored
	// (Candidates' rules, a worn one's lock by Livery aside).
	struct SavedItem
	{
		Identity               item;
		StorageRules::SaveMove move = StorageRules::SaveMove::kNone;
	};

	// A real item a save takes for its armor (SavedItems): its values, and whether it is the one
	// they wear, as a window's rows tell a worn item from an unworn one with its values.
	struct WantedItem
	{
		Identity item;
		bool     worn = false;
	};

	// One per armor of `a_armor`, nullopt for armor they carry no item of: the one they wear,
	// else the best they carry (a player enchantment first, then the most tempered); with
	// `a_giving` (the player's in an NPC's window) the best one not worn, the worn one only when
	// they carry no other. `a_replaceable` names the worn items a copy may replace
	// (StorageRules::OnSave); empty for none. `a_items`, one per armor or empty: the item with
	// these values (StorageRules::SameItem), worn or not as it says first, in place of that choice
	// (the Dress page's ticked item, docs/wardrobe-storage.md §8.3), nullopt when they carry none
	// of it; nullopt entries choose as above.
	std::vector<std::optional<SavedItem>> SavedItems(RE::Actor& a_owner, std::span<RE::TESObjectARMO* const> a_armor, bool a_giving, const Allowed& a_allowed,
		const Allowed& a_replaceable, std::span<const std::optional<WantedItem>> a_items = {});

	// Does what `a_saved.move` says for one item of `a_owner` with its values, asked again (OnSave):
	// kStore moves it into the storage (Store); kKeepOnLoan records the one they wear as on loan
	// to them, the container placed first, never a plain one of an NPC's (it stays theirs,
	// unmanaged) nor one the plain limit refuses. False, with nothing changed, when that move is
	// not due now or did not take, and for kReplace, which the caller does (StoreReplaced, once the
	// item is off). An NPC's item, and one the player wears, is recorded as their own (TakeBack,
	// Release).
	bool KeepSaved(RE::Actor& a_owner, const SavedItem& a_saved, const Allowed& a_allowed);

	// A save's kReplace, once the worn item is off: Store, and an NPC's item is recorded as their
	// own, worn at the save (TakeBack, Release).
	bool StoreReplaced(RE::Actor& a_owner, const Identity& a_item, const Allowed& a_allowed);

	// A save's designations: StorageRules::FirstDesignations of `a_saved`, the player-enchanted
	// items saved, each for its outfit. Returns how many it added.
	std::size_t Designate(std::span<const StorageRules::Designation> a_saved);

	// The co-save records STOR, LOAN, OWND, DSGN and CREP, written and read with Assignments'
	// records (Assignments.cpp's callbacks). Save writes STOR only while there is a container,
	// LOAN only while an item is on loan, OWND only while anyone has an item of their own
	// recorded, DSGN once the first designations ran or a save designated an item, CREP while a
	// collection has a representative. Load returns whether the record was this module's.
	void Save(SKSE::SerializationInterface& a_intfc);
	bool Load(SKSE::SerializationInterface& a_intfc, std::uint32_t a_type, std::uint32_t a_version);
	void Revert();
}
