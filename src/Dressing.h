// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "StorageRules.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

// Dresses an actor in a set of armor by handing them the items and equipping them,
// never through their outfit record (docs/design.md §2). With the lock, each worn
// piece gets PreventRemoval (ExtraCannotWear), so the engine's best-gear pass leaves
// that slot alone and better armor given later stays in the inventory, as long as
// OwnOutfitGuard keeps the NPC's own outfit items from taking the piece off first; the
// same lock on their unworn outfit copies keeps the pass's best-armor step from putting
// them on. For the trade-menu filter it disguises the copies it added as outfit items
// (docs/design.md §3).
//
// Contract: every function runs on the game thread (SKSE task).
// The inventory is read again after every native call; an instance is found again only by
// the ExtraUniqueID this module gives it.
namespace Dressing
{
	// One inventory instance of an armor: the armor and the ExtraUniqueID on its extra list. The
	// ID is unique only among the items an actor holds at once: the engine gives an item that
	// arrives the lowest number not in use there, a departed item's too (seen in game,
	// 2026-12-17), so a key kept after its item left names the next item given that number. With
	// baseID 0 the key names no item (a piece whose item left them, Assignments::ForgetGoneItems).
	struct InstanceKey
	{
		RE::FormID    armor = 0;
		RE::FormID    baseID = 0;  // ExtraUniqueID::baseID: the actor who got the tag
		std::uint16_t uniqueID = 0;

		friend bool operator==(const InstanceKey&, const InstanceKey&) = default;
	};

	// A piece an actor wears for their outfit, and what this module changed on it.
	struct Piece
	{
		InstanceKey key;
		bool        added = false;   // this module added the instance: Release can take it back
		bool        locked = false;  // this module put PreventRemoval on it: Release takes that off
	};

	// What Dress and TakeOffExtras do with worn armor that is none of the pieces.
	enum class Others
	{
		kTakeOff,     // comes off as each function says
		kKeep,        // stays: the pieces are a layer over their own clothes
		kTakeOffAll,  // all comes off, even with no piece: they wear Nothing (OutfitRows::kNothing)
	};

	struct Result
	{
		std::vector<Piece>              worn;
		std::vector<InstanceKey>        takenOff;    // their own copies worn before and off now; PutBack puts them on again
		std::vector<RE::TESObjectARMO*> notCarried;  // left out: the actor had none and adding was off
		std::vector<RE::TESObjectARMO*> refused;     // the engine would not put it on (race, a slot another mod locked)
	};

	// How the copy of each armor is picked: the armor of `rules` by the Wardrobe storage's order
	// (docs/wardrobe-storage.md §8: the designated item, else the most tempered with no player
	// enchantment, else plain; a copy with another player enchantment never), a rule's exact item
	// before all while they carry it (a plain one put on while their other copies are locked); any
	// other armor, all with no rules, and the other copies of a rule only for its exact item
	// (PieceRule::wardrobeOrder off), by the order Dress names.
	using Rules = std::vector<StorageRules::PieceRule>;

	// Puts `outfit` on them, per piece the instance they carry (enchanted, else the most
	// tempered, else the one they wear, else plain; for armor of `rules` by their order, a worn
	// copy it never wears taken off first), else a new plain copy when `addMissing`, put on
	// while their other copies of that armor are locked, so the engine picks the new one. A copy
	// the engine put on that `rules` never wears comes off again: the piece counts as refused.
	// A piece sharing a body slot with one put on before it stays off. A worn copy another mod
	// locked stays. With `lock`, every piece gets PreventRemoval. Once a piece is on, worn
	// armor outside the outfit comes off, except non-playable armor that is
	// no outfit item and pieces another mod locked; with Others::kKeep (a layer over their own
	// clothes) it stays, but for what the engine takes off for a slot a piece filled; with
	// Others::kTakeOffAll it comes off even when no piece is on (an empty `outfit` too). Every copy
	// worn before is tagged first, so those that are off at the end, taken off here or by the
	// engine for a slot a piece filled, are listed in `takenOff`, unless a better copy of the
	// same armor took their place.
	Result Dress(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& outfit, bool lock, bool addMissing, Others others, const Rules& rules = {});

	// Puts on again, with PreventRemoval, the pieces they still carry but no longer wear
	// (another mod took them off, which clears the lock), and locks again a worn piece
	// whose lock is gone. A piece off with this module's lock still on (`locked`), which no
	// equip can put on so, has that lock taken off first. A piece they no longer carry, or
	// one off with another mod's lock, is left alone, and so is a shield off with `shieldOff`
	// (the situation's Unequip weapons took it), which only gets this module's lock again when
	// it has none (the preview's suspension took it off). Updates each piece's `locked`; returns
	// how many it put on or locked, those shields left out.
	// Contract: not for the player, whose pieces are not locked.
	std::size_t PutBackOn(RE::Actor& actor, std::vector<Piece>& pieces, bool shieldOff);

	// Takes off worn armor that is none of the pieces and is an outfit item (any ExtraOutfitItem:
	// their own outfit, or another mod's distributed one, which the trade menu hides), wherever it
	// is, or shares a body slot with a piece they wear, or takes a slot no piece has, as [General]
	// UnusedSlots allows (Settings). OwnOutfitGuard and LockOutfitCopies keep the worn-gear pass
	// from putting outfit items on; this catches the rest: an outfit copy that came after the last
	// lock (another mod's outfit change), after fast travel the engine can mark outfit items worn
	// again beside the locked pieces (§6), and a runtime without the guard puts them on. A copy of
	// `lockedCopies` found worn has its lock taken off first, so it can come off. The best-gear
	// pass also fills a slot the outfit leaves empty with armor given to them (a helmet the outfit
	// has not, or one it leaves off on the row). Other armor only in the slots of pieces they no
	// longer wear stays. Non-playable armor that is no outfit item and a piece another mod locked
	// stay, as in Dress.
	// With Others::kKeep (the pieces are a layer over their own clothes, as in Dress) only armor
	// sharing a body slot with a piece they wear comes off, outfit items included: the clothes
	// beside the layer are their own outfit's. With Others::kTakeOffAll (Nothing, a layer over it
	// or not) every such armor comes off, whatever UnusedSlots says, even with no pieces.
	// Otherwise nothing with no pieces (their own clothes). Returns how many came off.
	std::size_t TakeOffExtras(RE::Actor& actor, const std::vector<Piece>& pieces, const std::vector<InstanceKey>& lockedCopies, Others others);

	// Whether they carry a copy of any of the pieces, worn or not.
	bool CarriesAny(RE::Actor& actor, const std::vector<Piece>& pieces);

	// Locks each copy of an outfit item they carry (any ExtraOutfitItem) that is unworn,
	// unlocked and none of the pieces, tagging it: the worn-gear pass's best-armor step does
	// not put a locked unworn copy on (docs/design.md §6), so their outfit items stay off
	// without a take-off after each pass. `lockedCopies` holds the copies this module locked:
	// on return those they still carry locked, then the ones locked here. Returns how many it
	// locked.
	// Contract: an NPC Livery has pieces on or keeps in Nothing; UnlockOutfitCopies runs before anything that puts
	// their own copies on (PutBack, Dress, the preview), since a locked unworn copy cannot be
	// equipped; Replenish unlocks those of the armor it puts on itself.
	std::size_t LockOutfitCopies(RE::Actor& actor, const std::vector<Piece>& pieces, std::vector<InstanceKey>& lockedCopies);

	// Takes the locks LockOutfitCopies set off the copies of `lockedCopies` they still carry.
	void UnlockOutfitCopies(RE::Actor& actor, const std::vector<InstanceKey>& lockedCopies);

	// Takes the lock off each unworn copy of `armor` they carry: for the player, an outfit copy
	// LockOutfitCopies locked on an NPC that the player took from them in a menu, found by its
	// armor since its key did not find it there (in game, 2026-12-08). A lock another mod put on
	// such a copy goes too. Returns how many it unlocked.
	// Contract: not for an NPC Livery dresses, whose locked unworn copies are LockOutfitCopies'.
	std::size_t UnlockUnwornCopies(RE::Actor& actor, const std::vector<RE::FormID>& armor);

	// Puts on, unlocked, each outfit item they carry unworn and unlocked whose body slots no
	// worn armor takes, as the worn-gear pass does for an NPC Livery does not dress: for one
	// whose pieces are all gone, which the guard kept their outfit items off. Returns how many
	// went on.
	std::size_t PutOnOutfitItems(RE::Actor& actor);

	// What Replenish did.
	struct Replenished
	{
		std::size_t             count = 0;  // pieces put on again
		std::vector<RE::FormID> gone;       // the armor of the pieces taken out of `pieces`
		std::vector<RE::FormID> addedGone;  // the armor of the copies this module added that are gone and stay so
	};

	// Puts on again, locked, each piece they no longer carry (taken from them in a menu): a copy
	// of that armor they carry, else, for armor of `copyable` (the Wardrobe outfits they wear)
	// whose piece was theirs or the player's (not `added`), a new plain copy. Their outfit copies
	// of that armor in `lockedCopies` lose LockOutfitCopies' lock and leave the list first, so one
	// can go on; LockOutfitCopies locks again those left unworn. With `shieldOff` (the situation's
	// Unequip weapons, as in PutBackOn) a shield goes off again at once, locked. The piece then
	// names the copy. A copy this module added of `copyable` armor that is gone stays gone, so
	// taking it again and again makes no new copies; its armor is listed in `addedGone`. A piece of
	// other armor with no copy carried leaves `pieces`, its slot left empty, and its armor is
	// listed in `gone`. The copy is picked as Dress picks it, by `rules` for their armor.
	Replenished Replenish(RE::Actor& actor, std::vector<Piece>& pieces, const std::vector<RE::FormID>& copyable, std::vector<InstanceKey>& lockedCopies,
		bool shieldOff, const Rules& rules = {});

	// Puts on, locked, an unworn better copy of each worn piece (enchanted over not, then the
	// more tempered; for armor of `rules` by their order), as Dress would pick it, and takes the
	// replaced copy back when this module added it and it is still plain. The piece then names the copy worn; a piece
	// another mod locked stays. A copy that does not go on leaves the piece as it was. Returns how
	// many it swapped.
	// Contract: not for the player, whose pieces are not locked, and not while the preview has
	// the NPC's locks off.
	std::size_t Upgrade(RE::Actor& actor, std::vector<Piece>& pieces, const Rules& rules = {});

	// Takes the worn copy `piece` names off, its lock first, and hands it to `store`, which moves
	// it away (into the Wardrobe's storage at a save, docs/wardrobe-storage.md §4.1; to the player
	// at Manage Stored Items' Take of an item on loan to them, §6). Once that took, a copy of its
	// armor goes on in its place, locked, picked as Dress picks it by `rules` (one they carry, else
	// a new plain copy, then `added`), and the piece names it; when it did not, the copy goes back
	// on, locked. Their model is rebuilt while the game is halted. Returns whether `store` took.
	// Nothing for a piece not worn or locked by another mod.
	// Contract: an NPC Livery dresses, their locks not suspended (no preview on); `piece` was
	// theirs (not `added`).
	bool StoreAndReplace(RE::Actor& actor, Piece& piece, const std::function<bool()>& store, const Rules& rules = {});

	// Takes off the locks this module set; with `removeCopies`, also takes back the
	// copies it added that are still plain. Instances that were the actor's own stay with them,
	// and so does a copy the player enchanted, tempered or renamed.
	void Release(RE::Actor& actor, const std::vector<Piece>& pieces, bool removeCopies);

	// The values of the copy `key` names (Storage::IdentityOf); nullopt when they do not carry it.
	std::optional<StorageRules::Identity> IdentityOf(RE::Actor& actor, const InstanceKey& key);

	// Whether they wear the copy `key` names.
	bool Wears(RE::Actor& actor, const InstanceKey& key);

	// Whether the rule of `rules` for its armor never wears the copy `key` names, which they carry:
	// one Dress took off for that rule, not for a better copy, is theirs to put back on.
	bool RuleNeverWears(RE::Actor& actor, const Rules& rules, const InstanceKey& key);

	// The keys of the armor items they carry that have an ExtraUniqueID, worn or not.
	std::vector<InstanceKey> CarriedKeys(RE::Actor& actor);

	// Whether the item of `armor` with extra list `extra` (nullptr for one with none) is one of
	// `copies`, copies this module added (Piece::added), and still plain (StorageRules::IsPlain):
	// such a copy is never one of the player's items (docs/wardrobe-storage.md §3). One the player
	// enchanted, tempered or renamed is theirs: Release leaves it with them.
	bool IsAddedCopy(const RE::TESObjectARMO& armor, const RE::ExtraDataList* extra, const std::vector<InstanceKey>& copies);

	// Whether the game skips the actor update that shows an equip change: a menu pauses it
	// (the trade menu), or the capture window froze it (Live Preview off).
	bool GameHalted();

	// Rebuilds their model now from what they wear. Equip calls leave their model as it was
	// until their actor update, which a halted game skips (Dress, Release and PutBack rebuild
	// the player's then). Nothing while their 3D is not loaded.
	void RefreshModel(RE::Actor& actor);

	// Clears the 3D an armor no longer worn left on an NPC: a part of it the engine kept when
	// another armor went on over it (docs/design.md §6), by putting on and off again, unseen, an
	// armor they carry that clears it. Logs what it cleared, or what stays for lack of such armor.
	// Contract: game thread; after the dressing's equip calls, and before a copy that came off
	// leaves their inventory. Dress calls it itself.
	void ClearLeftover3D(RE::Actor& actor);

	// Puts on again, without a lock, the copies of `keys` they still carry: their own pieces
	// Dress took off. A copy gone, already worn or locked is left alone. Returns how many
	// went on.
	std::size_t PutBack(RE::Actor& actor, const std::vector<InstanceKey>& keys);

	// Removes from their inventory each copy of `keys` they carry unworn, but an enchanted copy,
	// a quest item and armor CorpseLootList lists: their own pieces Dress took off, on a corpse
	// ([General] CorpseLoot, docs/corpse-loot.md). Returns how many it removed.
	// Contract: the one place Livery removes an instance that was the actor's own; for a dead
	// NPC who is not unique, after their release (the locks on their copies are off).
	std::size_t RemoveOwnCopies(RE::Actor& actor, const std::vector<InstanceKey>& keys);

	// Marks the copies this module added (`added`) as items of the outfit `outfit`, the way the
	// engine marks an NPC's own outfit items (ExtraOutfitItem), and returns the keys it marked;
	// a copy gone, already marked or no longer plain (IsAddedCopy) is left alone. Nothing is flagged as changed: the mark is a
	// disguise for one engine call, and UnmarkOutfitItems takes it off before anything else runs.
	// Contract: game thread; UnmarkOutfitItems with the returned keys follows in the same call.
	std::vector<InstanceKey> MarkAsOutfitItems(RE::Actor& actor, const std::vector<Piece>& pieces, RE::FormID outfit);

	// Takes the marks MarkAsOutfitItems put on the copies of `keys` off again.
	void UnmarkOutfitItems(RE::Actor& actor, const std::vector<InstanceKey>& keys);

	// The armor they wear, each form once: playable, or an outfit item (an NPC's outfit may be
	// non-playable, the Thieves Guild's variant armor); body-mod parts are left out.
	std::vector<RE::TESObjectARMO*> WornArmor(RE::Actor& actor);

	// Moves one copy of each armor from the player to `npc` with its extra data (enchantment,
	// tempering), as the container menu moves an item: an unworn copy, enchanted, else the most
	// tempered, else plain; the worn copy only with `allowWorn` and no other to give. With
	// `items` (one per armor, or empty), the copy with those values instead (the Dress page's
	// ticked item, docs/wardrobe-storage.md §8.3), none when the player has none. Never one of
	// `copies`, the player's copies this module added (IsAddedCopy). Returns the armor that did
	// not reach `npc`, read from its inventory again after the moves. The outfit mark of an item
	// the player took from an NPC (ExtraOutfitItem) comes off first, off its whole stack, and stays
	// off when the move did not take (docs/wardrobe-storage.md §3).
	// Contract: game thread; `npc` is not the player. A moved copy is the NPC's own from then on:
	// Dress puts it on without counting it `added`, so Release leaves it with them.
	std::vector<RE::TESObjectARMO*> MoveFromPlayer(RE::Actor& player, RE::Actor& npc, const std::vector<RE::TESObjectARMO*>& armor, bool allowWorn,
		const std::vector<InstanceKey>& copies, std::span<const std::optional<StorageRules::Identity>> items = {});

	// Unequips what both hands hold: weapons, a torch, a shield. A spell stays: there is no
	// unequip call for one. A shield that is one of `pieces`, locked by this module, keeps the
	// lock once off, so the worn-gear pass does not put it on again; Release takes it off at the
	// next dressing. Out of combat an NPC stays unarmed until a fight, or until a worn-gear pass
	// puts the weapon on again (docs/design.md §6). Returns how many it unequipped.
	std::size_t UnequipHands(RE::Actor& actor, std::vector<Piece>& pieces);

	// The armor of the shields among `pieces` they carry and do not wear: those UnequipHands took
	// off, while the caller's rules keep a shield off.
	std::vector<RE::FormID> ShieldsOff(RE::Actor& actor, const std::vector<Piece>& pieces);

	// Takes the pieces of `armor` they wear off again, an NPC's locked as UnequipHands leaves a
	// shield, so the worn-gear pass does not put it on again: a dressing puts every piece on, one
	// kept off before it too. The player's gets no lock, as none of their pieces does.
	void TakeOffAgain(RE::Actor& actor, std::vector<Piece>& pieces, std::span<const RE::FormID> armor);
}
