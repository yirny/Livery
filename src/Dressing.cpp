// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Inventory - armor copies with extra data, found again by ExtraUniqueID; the lock; the
//               outfit-item mark for the trade-menu filter
//   Equip     - choose an instance per piece, put it on, take off the rest; choose the
//               player's copy to give away
//   Leftover 3D - find the 3D an armor no longer worn left in a biped entry, and clear it
//   API       - GameHalted / RefreshModel / ClearLeftover3D / Dress / PutBackOn / TakeOffExtras / CarriesAny / LockOutfitCopies /
//               UnlockOutfitCopies / UnlockUnwornCopies / PutOnOutfitItems / Replenish / Upgrade /
//               StoreAndReplace / Release / PutBack / IdentityOf / Wears / RuleNeverWears / CarriedKeys / IsAddedCopy /
//               RemoveOwnCopies / MarkAsOutfitItems / UnmarkOutfitItems / WornArmor / MoveFromPlayer /
//               UnequipHands / ShieldsOff / TakeOffAgain
//
// The inventory helpers follow src/OutfitPreview.cpp, itself from Tailor 3.0's
// src/player/PlayerWardrobe.cpp; setting ExtraCannotWear directly follows Tailor's
// src/wig/WigEquipment.cpp. docs/design.md §6 lists what was verified in game.
#include "PCH.h"

#include "Dressing.h"

#include "CorpseLootList.h"
#include "Settings.h"
#include "Storage.h"

#include <algorithm>
#include <cstring>
#include <optional>
#include <utility>

// wingdi.h rewrites any GetObject call to GetObjectA/W; BGSDefaultObjectManager::GetObject is not one.
#undef GetObject

namespace
{
	// --- Constants ------------------------------------------------------------

	// Headgear for [General] UnusedSlots: helmets, hoods and circlets each take one of these
	// (body slots 30, 31, 41, 42).
	using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
	constexpr auto kHeadgearSlots = std::to_underlying(Slot::kHead) | std::to_underlying(Slot::kHair) | std::to_underlying(Slot::kLongHair) |
	                                std::to_underlying(Slot::kCirclet);

	// --- Inventory ------------------------------------------------------------

	struct Copy
	{
		RE::TESObjectARMO* armor = nullptr;
		RE::ExtraDataList* extra = nullptr;
	};

	// Every armor copy with extra data, optionally of one armor. Plain copies have no
	// extra list and are only counted by the engine. Native calls can rebuild extra
	// lists, so the copies are read again after any call that changes the inventory.
	std::vector<Copy> Copies(RE::Actor& actor, const RE::TESObjectARMO* only = nullptr)
	{
		std::vector<Copy> copies;
		auto*             changes = actor.GetInventoryChanges();
		if (!changes || !changes->entryList) {
			return copies;
		}
		for (auto* entry : *changes->entryList) {
			auto* armor = entry && entry->object ? entry->object->As<RE::TESObjectARMO>() : nullptr;
			if (!armor || (only && armor != only) || !entry->extraLists) {
				continue;
			}
			for (auto* extra : *entry->extraLists) {
				if (extra) {
					copies.push_back({ armor, extra });
				}
			}
		}
		return copies;
	}

	// Calls `act` on each copy `match` accepts, reading the inventory again before
	// each call because the act changes it; at most as many calls as copies matched at first.
	template <class Match, class Act>
	void ForEachCopy(RE::Actor& actor, Match match, Act act)
	{
		for (auto left = std::ranges::count_if(Copies(actor), match); left > 0; --left) {
			const auto copies = Copies(actor);
			const auto found = std::ranges::find_if(copies, match);
			if (found == copies.end()) {
				return;
			}
			act(*found);
		}
	}

	std::int32_t CountOf(RE::Actor& actor, RE::TESObjectARMO& armor)
	{
		const auto inventory = actor.GetInventory([&armor](RE::TESBoundObject& item) { return &item == &armor; });
		const auto found = inventory.find(&armor);
		return found != inventory.end() ? found->second.first : 0;
	}

	// Non-playable armor (skin, body-mod parts) is never part of an outfit, unless the copy is an
	// outfit item: an NPC's outfit may be non-playable so it cannot be looted (the Thieves Guild's
	// variant armor), and those are their clothes.
	bool IsGear(const Copy& copy)
	{
		return (copy.armor->formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) == 0 || copy.extra->HasType<RE::ExtraOutfitItem>();
	}

	std::optional<Dressing::InstanceKey> KeyOf(const RE::TESObjectARMO& armor, const RE::ExtraDataList& extra)
	{
		const auto* id = extra.GetByType<RE::ExtraUniqueID>();
		if (!id) {
			return std::nullopt;
		}
		return Dressing::InstanceKey{ armor.GetFormID(), id->baseID, id->uniqueID };
	}

	std::optional<Dressing::InstanceKey> KeyOf(const Copy& copy)
	{
		return KeyOf(*copy.armor, *copy.extra);
	}

	// Whether `copy` has none of the values the player gives an item: no enchantment, tempering
	// or name of theirs (StorageRules::IsPlain). A copy this module added that is no longer plain
	// is the player's work, and stays with the actor (Dressing::IsAddedCopy).
	bool IsPlainCopy(const Copy& copy)
	{
		return StorageRules::IsPlain(Storage::IdentityOf(*copy.armor, copy.extra));
	}

	// Gives the copy an ExtraUniqueID when it has none, so it is found again as itself
	// after any number of native calls and across saves.
	Dressing::InstanceKey Tag(RE::Actor& actor, const Copy& copy)
	{
		if (const auto key = KeyOf(copy)) {
			return *key;
		}
		auto* id = new RE::ExtraUniqueID(actor.GetFormID(), actor.GetInventoryChanges()->GetNextUniqueID());
		copy.extra->Add(id);
		actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
		return { copy.armor->GetFormID(), id->baseID, id->uniqueID };
	}

	Copy Find(RE::Actor& actor, const Dressing::InstanceKey& key)
	{
		if (key.baseID == 0) {
			return {};  // a key that names no item (Dressing::InstanceKey)
		}
		for (const auto& copy : Copies(actor)) {
			if (const auto found = KeyOf(copy); found && *found == key) {
				return copy;
			}
		}
		return {};
	}

	// Their worn gear, each copy tagged.
	std::vector<Dressing::InstanceKey> WornKeys(RE::Actor& actor)
	{
		std::vector<Dressing::InstanceKey> keys;
		for (const auto& copy : Copies(actor)) {
			if (copy.extra->GetWorn() && IsGear(copy)) {
				keys.push_back(Tag(actor, copy));
			}
		}
		return keys;
	}

	// The worn copy of this armor; empty when none is worn.
	Copy WornCopy(RE::Actor& actor, const RE::TESObjectARMO& armor)
	{
		for (const auto& copy : Copies(actor, &armor)) {
			if (copy.extra->GetWorn()) {
				return copy;
			}
		}
		return {};
	}

	// ExtraCannotWear is the game's PreventRemoval: on a worn copy it keeps the piece on,
	// on an unworn one it keeps the copy from being equipped.
	bool IsLocked(const RE::ExtraDataList& extra)
	{
		return extra.HasType<RE::ExtraCannotWear>();
	}

	// What a corpse keeps of their own whatever [General] CorpseLoot says: an enchanted copy, a
	// quest item, or armor a CorpseLoot file lists.
	bool KeptOnCorpse(const Copy& copy)
	{
		return copy.armor->formEnchanting || copy.extra->HasType<RE::ExtraEnchantment>() || copy.extra->HasQuestObjectAlias() ||
		       CorpseLootList::IsListed(copy.armor->GetFormID());
	}

	// Contract: the copy has no lock yet.
	void Lock(RE::Actor& actor, RE::ExtraDataList& extra)
	{
		extra.Add(new RE::ExtraCannotWear());
		actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
	}

	// An ExtraOutfitItem naming `outfit`. CommonLibSSE-NG declares the class without a
	// constructor, so it is built the way the library's own extra-data constructors build one:
	// on the engine's heap, where ExtraDataList::RemoveByType frees it, with the engine's vtable.
	RE::ExtraOutfitItem* MakeOutfitItemMark(RE::FormID outfit)
	{
		auto* mark = RE::malloc<RE::ExtraOutfitItem>();
		if (!mark) {
			return nullptr;
		}
		std::memset(static_cast<void*>(mark), 0, sizeof(RE::ExtraOutfitItem));  // next = nullptr
		if (!SKSE::stl::emplace_vtable(mark)) {
			RE::free(mark);
			return nullptr;
		}
		mark->id = outfit;
		return mark;
	}

	// --- Equip ----------------------------------------------------------------

	// An instance to dress them in; a plain copy has no extra list, and the equip
	// manager picks one of those itself.
	struct Instance
	{
		RE::ExtraDataList* extra = nullptr;  // nullptr: a plain copy
		// A plain copy that goes on while their other copies of the armor are locked
		// (EquipPicked): the item the dressing was told to put on, which the engine, given no extra
		// list, could pass over for one of those.
		bool alone = false;
	};

	// A copy's rank, a higher one the better: the item the dressing was told to put on
	// (PieceRule::exact) first; then an enchanted one, or by a rule the designated item
	// (StorageRules::RankFor); then the most tempered.
	struct Rank
	{
		bool  exact = false;
		bool  first = false;
		float health = 1.0f;  // 1 = not tempered

		friend auto operator<=>(const Rank&, const Rank&) = default;
	};

	Rank RankOf(const RE::ExtraDataList& extra)
	{
		const auto* health = extra.GetByType<RE::ExtraHealth>();
		return { .first = extra.HasType<RE::ExtraEnchantment>(), .health = health ? health->health : 1.0f };
	}

	// The copy's rank for `armor`, by `rule` when there is one (`extra` nullptr: a plain copy);
	// nullopt for a copy the rule never wears. A rule only for its exact item
	// (PieceRule::wardrobeOrder off) ranks the other copies as no rule does.
	std::optional<Rank> RankOf(const RE::TESObjectARMO& armor, const RE::ExtraDataList* extra, const StorageRules::PieceRule* rule)
	{
		if (rule && (rule->exact || rule->wardrobeOrder)) {
			const auto rank = StorageRules::RankFor(Storage::IdentityOf(armor, extra), *rule);
			if (rank && (rank->exact || rule->wardrobeOrder)) {
				return Rank{ .exact = rank->exact, .first = rank->designated, .health = rank->health };
			}
			if (rule->wardrobeOrder) {
				return std::nullopt;
			}
		}
		return extra ? RankOf(*extra) : Rank{};
	}

	const StorageRules::PieceRule* RuleFor(const Dressing::Rules& rules, const RE::TESObjectARMO& armor)
	{
		const auto found = std::ranges::find(rules, armor.GetFormID(), &StorageRules::PieceRule::armor);
		return found != rules.end() ? &*found : nullptr;
	}

	bool IsWellMade(const Rank& rank)
	{
		return rank.exact || rank.first || rank.health > 1.0f;
	}

	// Whether they carry an unworn copy that could go on and outranks `worn`, or, when `rule`
	// never wears `worn`, any unworn copy it wears. Equal ranks are no reason to swap, so a swap
	// settles: the copy it puts on is then the best one.
	bool HasBetterCopy(RE::Actor& actor, const RE::TESObjectARMO& armor, const RE::ExtraDataList& worn, const StorageRules::PieceRule* rule)
	{
		const auto rank = RankOf(armor, &worn, rule);
		return std::ranges::any_of(Copies(actor, &armor), [&](const Copy& copy) {
			if (copy.extra->GetWorn() || IsLocked(*copy.extra)) {
				return false;
			}
			const auto other = RankOf(armor, copy.extra, rule);
			return other && (!rank || *other > *rank);
		});
	}

	// The copy of `armor` with the values `exact` names (StorageRules::SameItem): the one they
	// wear, else an unworn one that could go on, else for plain values a copy with no extra list,
	// put on alone; nullopt when they carry none.
	std::optional<Instance> PickExact(RE::Actor& actor, RE::TESObjectARMO& armor, const StorageRules::Identity& exact)
	{
		RE::ExtraDataList* unworn = nullptr;
		std::int32_t       listed = 0;  // copies on extra lists
		for (const auto& copy : Copies(actor, &armor)) {
			listed += copy.extra->GetCount();
			if (!StorageRules::SameItem(Storage::IdentityOf(armor, copy.extra), exact)) {
				continue;
			}
			if (copy.extra->GetWorn()) {
				return Instance{ copy.extra };
			}
			if (!unworn && !IsLocked(*copy.extra)) {
				unworn = copy.extra;
			}
		}
		if (unworn) {
			return Instance{ unworn };
		}
		if (StorageRules::IsPlain(exact) && CountOf(actor, armor) > listed) {
			return Instance{ .alone = true };
		}
		return std::nullopt;
	}

	// Ranked as docs/design.md §2 says: enchanted, most tempered, worn, plain; any other copy
	// last; by `rule` as it ranks them, a copy it never wears skipped, and its exact item before
	// all (PickExact) while they carry it. The worn copy stays when no unworn one outranks it, or
	// when it is locked: Wear releases Livery's locks before it dresses, so a lock here is another
	// mod's. nullopt when they carry none. An unworn locked copy cannot be equipped and is skipped.
	std::optional<Instance> PickInstance(RE::Actor& actor, RE::TESObjectARMO& armor, const StorageRules::PieceRule* rule)
	{
		if (rule && rule->exact) {
			if (const auto exact = PickExact(actor, armor, *rule->exact)) {
				return exact;
			}
		}
		if (const auto worn = WornCopy(actor, armor);
			worn.extra && (IsLocked(*worn.extra) || (RankOf(armor, worn.extra, rule) && !HasBetterCopy(actor, armor, *worn.extra, rule)))) {
			return Instance{ worn.extra };
		}
		RE::ExtraDataList* best = nullptr;
		Rank               bestRank;
		std::int32_t       listed = 0;  // copies on extra lists, skipped ones included
		for (const auto& copy : Copies(actor, &armor)) {
			listed += copy.extra->GetCount();
			if (copy.extra->GetWorn() || IsLocked(*copy.extra)) {
				continue;
			}
			if (const auto rank = RankOf(armor, copy.extra, rule); rank && (!best || *rank > bestRank)) {
				best = copy.extra;
				bestRank = *rank;
			}
		}
		if (best && IsWellMade(bestRank)) {
			return Instance{ best };
		}
		if (CountOf(actor, armor) > listed) {
			return Instance{ .alone = rule != nullptr && listed > 0 };
		}
		if (best) {
			return Instance{ best };
		}
		return std::nullopt;
	}

	// The player's copy of `armor` to give away, ranked as PickInstance ranks the unworn ones
	// (enchanted, most tempered, plain); the worn copy only with `allowWorn` and no other.
	// An unworn locked copy is skipped: the NPC could not put it on. A copy of `copies` this
	// module added to the player is no item of theirs (Dressing::IsAddedCopy) and is skipped too.
	// nullopt for none.
	std::optional<Instance> PickCopyToGive(RE::Actor& player, RE::TESObjectARMO& armor, bool allowWorn, const std::vector<Dressing::InstanceKey>& copies)
	{
		RE::ExtraDataList* best = nullptr;
		RE::ExtraDataList* worn = nullptr;
		Rank               bestRank;
		std::int32_t       listed = 0;  // copies on extra lists, skipped ones included
		for (const auto& copy : Copies(player, &armor)) {
			listed += copy.extra->GetCount();
			if (Dressing::IsAddedCopy(armor, copy.extra, copies)) {
				continue;
			}
			if (copy.extra->GetWorn()) {
				worn = copy.extra;
				continue;
			}
			if (IsLocked(*copy.extra)) {
				continue;
			}
			if (const auto rank = RankOf(*copy.extra); !best || rank > bestRank) {
				best = copy.extra;
				bestRank = rank;
			}
		}
		if (best && IsWellMade(bestRank)) {
			return Instance{ best };
		}
		if (CountOf(player, armor) > listed) {
			return Instance{};  // a plain copy, which has no extra list
		}
		if (best) {
			return Instance{ best };
		}
		if (worn && allowWorn) {
			return Instance{ worn };
		}
		return std::nullopt;
	}

	// The player's item of `armor` with the values `item` names (StorageRules::SameItem) to give
	// away (the Dress page's ticked item, docs/wardrobe-storage.md §8.3): an unworn one, the worn
	// one only with `allowWorn`; for plain values one with no extra list first. Never one of
	// `copies` (Dressing::IsAddedCopy), nor an unworn locked one. nullopt for none.
	std::optional<Instance> PickItemToGive(RE::Actor& player, RE::TESObjectARMO& armor, const StorageRules::Identity& item, bool allowWorn,
		const std::vector<Dressing::InstanceKey>& copies)
	{
		RE::ExtraDataList* unworn = nullptr;
		RE::ExtraDataList* worn = nullptr;
		std::int32_t       listed = 0;  // copies on extra lists, skipped ones included
		for (const auto& copy : Copies(player, &armor)) {
			listed += copy.extra->GetCount();
			if (Dressing::IsAddedCopy(armor, copy.extra, copies) || !StorageRules::SameItem(Storage::IdentityOf(armor, copy.extra), item)) {
				continue;
			}
			if (copy.extra->GetWorn()) {
				worn = copy.extra;
			} else if (!unworn && !IsLocked(*copy.extra)) {
				unworn = copy.extra;
			}
		}
		if (StorageRules::IsPlain(item) && CountOf(player, armor) > listed) {
			return Instance{};
		}
		if (unworn) {
			return Instance{ unworn };
		}
		if (worn && allowWorn) {
			return Instance{ worn };
		}
		return std::nullopt;
	}

	enum class Outcome
	{
		kWorn,
		kNotCarried,
		kRefused
	};

	// Locks each unworn, unlocked copy of `armor` they carry, tagging it, and returns the keys;
	// Dressing::UnlockOutfitCopies takes those locks off again. An unworn locked copy cannot be
	// equipped (docs/design.md §2), so an equip given no extra list can then only put on a copy
	// with none.
	std::vector<Dressing::InstanceKey> LockOtherCopies(RE::Actor& actor, const RE::TESObjectARMO& armor)
	{
		std::vector<Dressing::InstanceKey> locked;
		for (const auto& copy : Copies(actor, &armor)) {
			if (copy.extra->GetWorn() || IsLocked(*copy.extra)) {
				continue;
			}
			locked.push_back(Tag(actor, copy));  // adds to the list only: `copy` stays valid
			Lock(actor, *copy.extra);
		}
		return locked;
	}

	// Puts the copy picked on; one that goes on alone (Instance::alone) while their other copies
	// of the armor are locked (LockOtherCopies), so the engine, given no extra list, cannot put
	// one of those on instead.
	void EquipPicked(RE::Actor& actor, RE::TESObjectARMO& armor, const Instance& instance, bool lock, RE::ActorEquipManager& equipManager)
	{
		const auto heldBack = instance.alone ? LockOtherCopies(actor, armor) : std::vector<Dressing::InstanceKey>{};
		// forceEquip is PreventRemoval: the engine puts ExtraCannotWear on the copy it equips.
		equipManager.EquipObject(&actor, &armor, instance.extra, 1, nullptr, false, lock, false, true);
		Dressing::UnlockOutfitCopies(actor, heldBack);  // takes the locks of any keys it is given
	}

	// Takes the worn copy off and puts the best copy on in its place; when that does not go on,
	// the worn copy goes back on. Taken off first so no equip call depends on what the engine
	// does with two copies of one armor; the pick is read again because the unequip can
	// rebuild the extra lists. Returns whether the better copy is on: WornCopy then finds it.
	// Contract: `worn` is unlocked, and HasBetterCopy said yes.
	bool SwapForBetter(RE::Actor& actor, RE::TESObjectARMO& armor, const Copy& worn, bool lock, RE::ActorEquipManager& equipManager,
		const StorageRules::PieceRule* rule)
	{
		const auto wornKey = Tag(actor, worn);
		equipManager.UnequipObject(&actor, &armor, worn.extra, 1, nullptr, false, false, false, true);
		if (WornCopy(actor, armor).extra) {
			return false;  // it would not come off
		}
		if (const auto better = PickInstance(actor, armor, rule)) {
			EquipPicked(actor, armor, *better, lock, equipManager);
			if (WornCopy(actor, armor).extra) {
				return true;
			}
		}
		if (const auto back = Find(actor, wornKey); back.extra) {
			equipManager.EquipObject(&actor, &armor, back.extra, 1, nullptr, false, lock, false, true);
		}
		return false;
	}

	// Takes the worn copy of `armor` off, its lock first.
	void TakeOff(RE::Actor& actor, RE::TESObjectARMO& armor, RE::ActorEquipManager& equipManager)
	{
		const auto worn = WornCopy(actor, armor);
		if (!worn.extra) {
			return;
		}
		if (IsLocked(*worn.extra)) {
			worn.extra->RemoveByType(RE::ExtraDataType::kCannotWear);  // PreventRemoval would keep it on
			actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
		}
		equipManager.UnequipObject(&actor, &armor, worn.extra, 1, nullptr, false, false, false, true);
	}

	// Diagnostic (docs/memo-wardrobe-storage.md, a copy no longer tracked): what they carry of
	// `armor` once a copy added for a piece is left with them, which nothing records as Livery's.
	void LogCopyLeft(RE::Actor& actor, RE::TESObjectARMO& armor)
	{
		std::int32_t listed = 0;
		for (const auto& copy : Copies(actor, &armor)) {
			listed += copy.extra->GetCount();
		}
		logger::warn("An added copy of armor {:08X} is left with {:08X} untracked: {} of the armor on them, {} on an extra list", armor.GetFormID(),
			actor.GetFormID(), CountOf(actor, armor), listed);
	}

	// Puts one piece on and fills `piece` when it is worn. By `rule`, a worn copy it never wears
	// comes off first, unless another mod locked it, and so does one the engine put on in its
	// place: an equip given no extra list (a plain copy) leaves the copy to the engine. A copy
	// added for the piece goes on while their other copies of the armor are locked
	// (LockOtherCopies), so the engine cannot pick one of those instead and leave the new copy
	// unrecorded. One the engine refuses goes straight back when they carry no other copy of the
	// armor; with one, it stays, logged: a removal given no extra list could take theirs.
	Outcome PutOn(RE::Actor& actor, RE::TESObjectARMO& armor, bool lock, bool addMissing, RE::ActorEquipManager& equipManager,
		Dressing::Piece& piece, const StorageRules::PieceRule* rule)
	{
		if (rule) {
			if (const auto worn = WornCopy(actor, armor); worn.extra && !IsLocked(*worn.extra) && !RankOf(armor, worn.extra, rule)) {
				equipManager.UnequipObject(&actor, &armor, worn.extra, 1, nullptr, false, false, false, true);
			}
		}
		auto                               instance = PickInstance(actor, armor, rule);
		bool                               added = false;
		bool                               carriesOthers = false;  // a copy of the armor besides the one added
		std::vector<Dressing::InstanceKey> heldBack;               // their copies locked for the new copy's equip
		if (!instance) {
			if (!addMissing) {
				return Outcome::kNotCarried;
			}
			// None of theirs may go on (none, locked ones, ones `rule` never wears), and each is on
			// an extra list, else PickInstance would pick it: the new copy is the only one with none.
			carriesOthers = CountOf(actor, armor) > 0;
			heldBack = LockOtherCopies(actor, armor);
			actor.AddObjectToContainer(&armor, nullptr, 1, nullptr);
			instance = Instance{};
			added = true;
		}
		if (auto* extra = instance->extra; extra && extra->GetWorn()) {
			const bool lockHere = lock && !IsLocked(*extra);  // a lock already there is another mod's
			if (lockHere) {
				Lock(actor, *extra);
			}
			piece = { Tag(actor, { &armor, extra }), false, lockHere };
			return Outcome::kWorn;
		}
		// A worn copy here was not picked, so a better one was: PickInstance keeps a locked one.
		if (const auto current = WornCopy(actor, armor); current.extra) {
			SwapForBetter(actor, armor, current, lock, equipManager, rule);
		} else {
			EquipPicked(actor, armor, *instance, lock, equipManager);
		}
		Dressing::UnlockOutfitCopies(actor, heldBack);  // takes the locks of any keys it is given
		if (const auto worn = WornCopy(actor, armor); rule && worn.extra && !RankOf(armor, worn.extra, rule)) {
			logger::warn("A copy of armor {:08X} that its outfit never wears went on {:08X}; it comes off again", armor.GetFormID(), actor.GetFormID());
			TakeOff(actor, armor, equipManager);
			// A copy added here stays with them: given no extra list, a removal could take the
			// copy just taken off instead.
			if (added) {
				LogCopyLeft(actor, armor);
			}
			added = false;
		}
		const auto worn = WornCopy(actor, armor);
		if (!worn.extra) {
			if (added && carriesOthers) {
				logger::warn("A copy of armor {:08X} added to {:08X} did not go on; it stays with them beside their own", armor.GetFormID(), actor.GetFormID());
				LogCopyLeft(actor, armor);
			} else if (added) {
				actor.RemoveItem(&armor, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
			}
			return Outcome::kRefused;
		}
		// The picked copy was unlocked (PickInstance skips locked ones), so a lock now is this equip's.
		piece = { Tag(actor, worn), added, lock && IsLocked(*worn.extra) };
		return Outcome::kWorn;
	}

	// Takes off worn armor outside the outfit. Non-playable armor stays unless it is an outfit
	// item (IsGear), and so does a piece another mod locked (a Tailor wig, say): only that mod
	// should release it.
	void TakeOffOthers(RE::Actor& actor, const std::vector<Dressing::Piece>& outfit, RE::ActorEquipManager& equipManager)
	{
		const auto stray = [&outfit](const Copy& copy) {
			if (!copy.extra->GetWorn() || !IsGear(copy) || IsLocked(*copy.extra)) {
				return false;
			}
			const auto key = KeyOf(copy);
			return !key || std::ranges::none_of(outfit, [&key](const Dressing::Piece& piece) { return piece.key == *key; });
		};
		ForEachCopy(actor, stray, [&](const Copy& copy) {
			equipManager.UnequipObject(&actor, copy.armor, copy.extra, 1, nullptr, false, false, false, true);
		});
	}

	// Whether armor that is none of the pieces and no outfit item may stay on in these body slots
	// (Dressing::TakeOffExtras): never over a worn piece (`worn`, their slots); in a slot no piece
	// has (`outfit`, the slots of every piece, worn or gone) as [General] UnusedSlots says; only in
	// the slots of pieces gone it stays, those slots being the engine's until the next dressing
	// (docs/design.md §2).
	bool MayStay(std::uint32_t slots, std::uint32_t worn, std::uint32_t outfit, Settings::UnusedSlots mode)
	{
		if ((slots & worn) != 0) {
			return false;
		}
		if ((slots & ~outfit) == 0) {
			return true;
		}
		const bool unusedOff = mode == Settings::UnusedSlots::kOutfitOnly ||
		                       (mode == Settings::UnusedSlots::kExceptHeadgear && (slots & kHeadgearSlots) != 0);
		return !unusedOff;
	}

	bool Contains(const std::vector<Dressing::InstanceKey>& keys, const Dressing::InstanceKey& key)
	{
		return std::ranges::find(keys, key) != keys.end();
	}

	bool IsPiece(const std::vector<Dressing::Piece>& pieces, const Dressing::InstanceKey& key)
	{
		return std::ranges::any_of(pieces, [&key](const Dressing::Piece& piece) { return piece.key == key; });
	}

	// The piece of `pieces` whose copy of `armor` they wear under this module's lock; none for
	// the player, whose pieces are not locked.
	Dressing::Piece* LockedWornPiece(RE::Actor& actor, const RE::TESObjectARMO& armor, std::vector<Dressing::Piece>& pieces)
	{
		const auto worn = WornCopy(actor, armor);
		const auto key = worn.extra ? KeyOf(worn) : std::nullopt;
		const auto piece = key ? std::ranges::find(pieces, *key, &Dressing::Piece::key) : pieces.end();
		return piece != pieces.end() && piece->locked && IsLocked(*worn.extra) ? &*piece : nullptr;
	}

	// Takes this module's lock off their outfit copies of `armor` in `lockedCopies` and drops them
	// from it, so PutOn can pick one: an unworn locked copy is never equipped.
	void UnlockOutfitCopiesOf(RE::Actor& actor, RE::FormID armor, std::vector<Dressing::InstanceKey>& lockedCopies)
	{
		std::erase_if(lockedCopies, [&actor, armor](const Dressing::InstanceKey& key) {
			if (key.armor != armor) {
				return false;
			}
			if (const auto copy = Find(actor, key); copy.extra && IsLocked(*copy.extra)) {
				copy.extra->RemoveByType(RE::ExtraDataType::kCannotWear);
				actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
			}
			return true;
		});
	}

	// Takes a shield piece just put on off again, locked, as UnequipHands leaves one for the
	// situation's Unequip weapons: the worn-gear pass never equips an unworn locked copy. Put on
	// first because a new plain copy has no extra list to tag and lock until it is worn.
	void KeepShieldOff(RE::Actor& actor, Dressing::Piece& piece, RE::ActorEquipManager& equipManager)
	{
		const auto worn = Find(actor, piece.key);
		if (!worn.extra || !worn.extra->GetWorn()) {
			return;
		}
		equipManager.UnequipObject(&actor, worn.armor, nullptr, 1, nullptr, false, false, false, true);
		// Read again: the unequip can rebuild the extra lists and clear the lock.
		if (const auto off = Find(actor, piece.key); off.extra) {
			if (!IsLocked(*off.extra)) {
				Lock(actor, *off.extra);
			}
			piece.locked = true;
		}
	}

	// --- Leftover 3D ----------------------------------------------------------

	// Engine behavior seen with [Debug] DumpBiped (2026-12-12, docs/design.md §6): an armor gets
	// 3D of its own for each body slot its ARMO lists. An armor put on over it that covers such a
	// slot only through its addon takes that slot's biped entry over at once, item = its addon,
	// and keeps the first armor's 3D in it; the actor update reuses it, and it stays after the
	// first armor comes off. An addon entry gets no 3D otherwise.

	// The body slots the ARMOs of the armor they wear list.
	std::uint32_t WornSlots(RE::Actor& actor)
	{
		std::uint32_t slots = 0;
		for (const auto& copy : Copies(actor)) {
			if (copy.extra->GetWorn()) {
				slots |= copy.armor->GetSlotMask().underlying();
			}
		}
		return slots;
	}

	// The body slots, as slot-mask bits, whose entry holds 3D under an addon while no armor they
	// wear lists the slot in its ARMO: 3D of an armor no longer worn.
	std::uint32_t LeftoverSlots(RE::Actor& actor)
	{
		const auto& biped = actor.GetBiped(false);
		if (!biped) {
			return 0;
		}
		std::uint32_t slots = 0;
		for (std::uint32_t i = 0; i < RE::BIPED_OBJECTS::kEditorTotal; ++i) {  // the body slots, slot 30 first
			const auto& object = biped->objects[i];
			if (object.partClone && object.item && object.item->Is(RE::FormType::Armature)) {
				slots |= 1u << i;
			}
		}
		return slots != 0 ? slots & ~WornSlots(actor) : 0;
	}

	// An unworn copy they carry that can go on, of an armor whose ARMO lists one of the slots and
	// none that armor they wear lists: the engine would take that armor off for it.
	Copy SpareListing(RE::Actor& actor, std::uint32_t slots)
	{
		const auto worn = WornSlots(actor);
		for (const auto& copy : Copies(actor)) {
			const auto mask = copy.armor->GetSlotMask().underlying();
			if ((mask & slots) != 0 && (mask & worn) == 0 && !copy.extra->GetWorn() && !IsLocked(*copy.extra) && IsGear(copy)) {
				return copy;
			}
		}
		return {};
	}

	// Clears the entries by putting on and taking off again, in one task, an armor whose ARMO lists
	// the slot: its claim on the slot takes the holder's 3D off at once (seen 2026-12-12), and an
	// unequip changes the entries only at the actor update, so it never shows. One armor is tried
	// per slot.
	// Contract: game thread; after the dressing's own equip calls.
	void ClearLeftovers(RE::Actor& actor, std::uint32_t slots, RE::ActorEquipManager& equipManager)
	{
		while (slots != 0) {
			const auto spare = SpareListing(actor, slots);
			if (!spare.armor) {
				logger::info("Armor 3D stays on {:08X} (slot mask {:08X}) until their 3D loads again: they carry no armor to clear it",
					actor.GetFormID(), slots);
				return;
			}
			const auto tried = slots & spare.armor->GetSlotMask().underlying();
			const auto key = Tag(actor, spare);
			equipManager.EquipObject(&actor, spare.armor, spare.extra, 1, nullptr, false, false, false, true);
			// Read again: the equip can rebuild the extra lists.
			if (const auto worn = Find(actor, key); worn.extra && worn.extra->GetWorn()) {
				equipManager.UnequipObject(&actor, worn.armor, worn.extra, 1, nullptr, false, false, false, true);
			}
			const auto stays = LeftoverSlots(actor) & tried;
			logger::info("{} armor 3D left on {:08X} (slot mask {:08X}) by putting {:08X} on and off", stays ? "Could not clear" : "Cleared",
				actor.GetFormID(), tried, spare.armor->GetFormID());
			slots &= ~tried;
		}
	}
}

namespace Dressing
{
	bool GameHalted()
	{
		auto* ui = RE::UI::GetSingleton();
		auto* main = RE::Main::GetSingleton();
		return (ui && ui->GameIsPaused()) || (main && main->GetRuntimeData().freezeTime);
	}

	// Tailor's RefreshPlayerModel, as in OutfitPreview.cpp.
	void RefreshModel(RE::Actor& actor)
	{
		auto* process = actor.Is3DLoaded() ? actor.GetActorRuntimeData().currentProcess : nullptr;
		if (!process) {
			return;
		}
		process->Set3DUpdateFlag(RE::RESET_3D_FLAGS::kModel);
		process->Update3DModel(&actor);
	}

	// Contract: only while the game is halted. A rebuild in a running game ends the player's
	// concentration spell (a situation on its effect then flips back at once), and the running
	// game shows the player's equip change without it.
	void RefreshPlayerIfHalted(RE::Actor& actor)
	{
		if (actor.IsPlayerRef() && GameHalted()) {
			RefreshModel(actor);
		}
	}

	// The player is left out: their model is rebuilt by another path, and their leftover was
	// never seen (docs/design.md §6).
	void ClearLeftover3D(RE::Actor& actor)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (actor.IsPlayerRef() || !equipManager) {
			return;
		}
		if (const auto slots = LeftoverSlots(actor); slots != 0) {
			ClearLeftovers(actor, slots, *equipManager);
		}
	}

	Result Dress(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& outfit, bool lock, bool addMissing, Others others, const Rules& rules)
	{
		Result result;
		auto*  equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return result;
		}
		// Contract: no InitInventoryIfRequired here. On an NPC who wears outfit items it took
		// ExtraWorn off every outfit copy (seen in game), and PickInstance and TakeOffOthers read it.
		const auto    before = WornKeys(actor);
		std::uint32_t taken = 0;  // the body slots of the pieces on so far
		for (auto* armor : outfit) {
			const auto wornAlready = [armor](const Piece& piece) { return piece.key.armor == armor->GetFormID(); };
			if (!armor || std::ranges::any_of(result.worn, wornAlready)) {
				continue;
			}
			// An outfit can hold two pieces on one slot: a piece of a plugin not loaded stays through
			// an update and comes back with its plugin. The earlier one stays on; the engine would
			// otherwise swap it out for the later one while it is still recorded as worn.
			const auto slots = armor->GetSlotMask().underlying();
			if ((slots & taken) != 0) {
				continue;
			}
			Piece piece;
			switch (PutOn(actor, *armor, lock, addMissing, *equipManager, piece, RuleFor(rules, *armor))) {
			case Outcome::kWorn:
				result.worn.push_back(piece);
				taken |= slots;
				break;
			case Outcome::kNotCarried:
				result.notCarried.push_back(armor);
				break;
			case Outcome::kRefused:
				result.refused.push_back(armor);
				break;
			}
		}
		// With no piece on, nothing is assigned: they keep what they wear, unless they wear Nothing.
		if (!result.worn.empty() || others == Others::kTakeOffAll) {
			if (others != Others::kKeep) {
				TakeOffOthers(actor, result.worn, *equipManager);
			}
			for (const auto& key : before) {
				const auto copy = Find(actor, key);
				// By armor: a copy a better one replaced is no piece of theirs to put back on. One
				// the outfit's rule never wears was taken off for it, not bettered: it goes back on.
				const bool  inOutfit = std::ranges::any_of(result.worn, [&key](const Piece& piece) { return piece.key.armor == key.armor; });
				const auto* armor = inOutfit && copy.extra ? RE::TESForm::LookupByID<RE::TESObjectARMO>(key.armor) : nullptr;
				const auto* rule = armor ? RuleFor(rules, *armor) : nullptr;
				const bool  neverWorn = rule && !RankOf(*armor, copy.extra, rule);
				if (copy.extra && !copy.extra->GetWorn() && (!inOutfit || neverWorn)) {
					result.takenOff.push_back(key);
				}
			}
		}
		ClearLeftover3D(actor);
		RefreshPlayerIfHalted(actor);
		return result;
	}

	std::size_t PutBackOn(RE::Actor& actor, std::vector<Piece>& pieces, bool shieldOff)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return 0;
		}
		std::size_t count = 0;
		for (auto& piece : pieces) {
			const auto copy = Find(actor, piece.key);
			if (!copy.extra) {
				continue;
			}
			if (copy.extra->GetWorn()) {
				// Still on but no longer locked (taken off and put back by another mod, or the
				// lock suspended for the preview): the lock goes on again.
				if (!IsLocked(*copy.extra)) {
					Lock(actor, *copy.extra);
					piece.locked = true;
					++count;
				}
				continue;
			}
			if (shieldOff && copy.armor->IsShield()) {
				// The situation's Unequip weapons took it off. It stays locked, so the worn-gear pass
				// does not put it on again: the lock goes on again when the preview took it off
				// (SuspendLocks); another mod's stays. Not counted: what they wear does not change.
				if (!IsLocked(*copy.extra)) {
					Lock(actor, *copy.extra);
					piece.locked = true;
				}
				continue;
			}
			// An unworn locked copy cannot be equipped: this module's lock comes off first (a give
			// in the trade menu after console killall left the pieces off so, 2026-12-08); another
			// mod's stays.
			if (IsLocked(*copy.extra)) {
				if (!piece.locked) {
					continue;
				}
				copy.extra->RemoveByType(RE::ExtraDataType::kCannotWear);
				actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
				piece.locked = false;
			}
			equipManager->EquipObject(&actor, copy.armor, copy.extra, 1, nullptr, false, true, false, true);
			if (const auto now = Find(actor, piece.key); now.extra && now.extra->GetWorn()) {
				piece.locked = IsLocked(*now.extra);
				++count;
			}
		}
		return count;
	}

	std::size_t TakeOffExtras(RE::Actor& actor, const std::vector<Piece>& pieces, const std::vector<InstanceKey>& lockedCopies, Others others)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager || (pieces.empty() && others != Others::kTakeOffAll)) {
			return 0;  // no pieces: they wear their own clothes, every slot the engine's
		}
		std::uint32_t worn = 0;    // the body slots of the pieces they wear
		std::uint32_t outfit = 0;  // the body slots of every piece, worn or gone
		for (const auto& piece : pieces) {
			if (const auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(piece.key.armor)) {
				outfit |= armor->GetSlotMask().underlying();
			}
			if (const auto copy = Find(actor, piece.key); copy.extra && copy.extra->GetWorn()) {
				worn |= copy.armor->GetSlotMask().underlying();
			}
		}
		const auto mode = Settings::UnusedSlotsMode();
		const auto extra = [&pieces, &lockedCopies, worn, outfit, mode, others](const Copy& copy) {
			if (!copy.extra->GetWorn() || !IsGear(copy)) {
				return false;
			}
			const auto key = KeyOf(copy);
			// A lock on a worn copy is another mod's, unless LockOutfitCopies set it on an outfit
			// copy the engine has marked worn since.
			if (IsLocked(*copy.extra) && !(key && Contains(lockedCopies, *key))) {
				return false;
			}
			const auto slots = copy.armor->GetSlotMask().underlying();
			if (others == Others::kKeep) {
				if ((slots & worn) == 0) {
					return false;  // their own clothes beside the layer
				}
			} else if (others == Others::kTakeOff && !copy.extra->HasType<RE::ExtraOutfitItem>() && MayStay(slots, worn, outfit, mode)) {
				// An outfit item (any ExtraOutfitItem: their own outfit, or another mod's distributed
				// one), which the trade menu hides, always comes off; other armor as MayStay says.
				return false;
			}
			return !key || !IsPiece(pieces, *key);
		};
		const auto countExtras = [&] { return std::ranges::count_if(Copies(actor), extra); };
		const auto before = countExtras();
		if (before == 0) {
			return 0;
		}
		ForEachCopy(actor, extra, [&](const Copy& copy) {
			if (IsLocked(*copy.extra)) {
				copy.extra->RemoveByType(RE::ExtraDataType::kCannotWear);  // PreventRemoval would keep it on
				actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
			}
			equipManager->UnequipObject(&actor, copy.armor, copy.extra, 1, nullptr, false, false, false, true);
		});
		const auto after = countExtras();
		return before > after ? static_cast<std::size_t>(before - after) : 0;
	}

	bool CarriesAny(RE::Actor& actor, const std::vector<Piece>& pieces)
	{
		return std::ranges::any_of(Copies(actor), [&pieces](const Copy& copy) {
			const auto key = KeyOf(copy);
			return key && IsPiece(pieces, *key);
		});
	}

	std::size_t LockOutfitCopies(RE::Actor& actor, const std::vector<Piece>& pieces, std::vector<InstanceKey>& lockedCopies)
	{
		std::vector<InstanceKey> kept;  // the copies of `lockedCopies` still carried and locked, then those locked here
		std::size_t              count = 0;
		for (const auto& copy : Copies(actor)) {
			if (!copy.extra->HasType<RE::ExtraOutfitItem>()) {
				continue;
			}
			const auto key = KeyOf(copy);
			if (IsLocked(*copy.extra)) {
				if (key && Contains(lockedCopies, *key) && !Contains(kept, *key)) {
					kept.push_back(*key);  // this module's lock; any other is another mod's
				}
				continue;
			}
			if (copy.extra->GetWorn() || (key && IsPiece(pieces, *key))) {
				continue;
			}
			const auto tagged = Tag(actor, copy);  // adds to the list only: `copy` stays valid
			Lock(actor, *copy.extra);
			kept.push_back(tagged);
			++count;
		}
		lockedCopies = std::move(kept);
		return count;
	}

	void UnlockOutfitCopies(RE::Actor& actor, const std::vector<InstanceKey>& lockedCopies)
	{
		for (const auto& key : lockedCopies) {
			if (const auto copy = Find(actor, key); copy.extra && IsLocked(*copy.extra)) {
				copy.extra->RemoveByType(RE::ExtraDataType::kCannotWear);
				actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
			}
		}
	}

	std::size_t UnlockUnwornCopies(RE::Actor& actor, const std::vector<RE::FormID>& armor)
	{
		std::size_t count = 0;
		for (const auto& copy : Copies(actor)) {
			if (copy.extra->GetWorn() || !IsLocked(*copy.extra) || std::ranges::find(armor, copy.armor->GetFormID()) == armor.end()) {
				continue;
			}
			copy.extra->RemoveByType(RE::ExtraDataType::kCannotWear);  // from the list only: `copy` stays valid
			actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
			++count;
		}
		return count;
	}

	std::size_t PutOnOutfitItems(RE::Actor& actor)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return 0;
		}
		std::uint32_t taken = 0;  // the body slots of the armor they wear, then of each outfit item tried
		for (const auto& copy : Copies(actor)) {
			if (copy.extra->GetWorn() && IsGear(copy)) {
				taken |= copy.armor->GetSlotMask().underlying();
			}
		}
		const auto fits = [&taken](const Copy& copy) {
			return copy.extra->HasType<RE::ExtraOutfitItem>() && !copy.extra->GetWorn() && !IsLocked(*copy.extra) &&
			       (copy.armor->GetSlotMask().underlying() & taken) == 0;
		};
		std::size_t count = 0;
		ForEachCopy(actor, fits, [&](const Copy& copy) {
			taken |= copy.armor->GetSlotMask().underlying();  // tried once, gone on or not
			equipManager->EquipObject(&actor, copy.armor, copy.extra, 1, nullptr, false, false, false, true);
			if (WornCopy(actor, *copy.armor).extra) {
				++count;
			}
		});
		return count;
	}

	Replenished Replenish(RE::Actor& actor, std::vector<Piece>& pieces, const std::vector<RE::FormID>& copyable, std::vector<InstanceKey>& lockedCopies,
		bool shieldOff, const Rules& rules)
	{
		Replenished replenished;
		auto*       equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return replenished;
		}
		for (auto it = pieces.begin(); it != pieces.end();) {
			auto&      piece = *it;
			const bool mayAdd = std::ranges::find(copyable, piece.key.armor) != copyable.end();
			const bool carried = Find(actor, piece.key).extra != nullptr;
			if (carried || (mayAdd && piece.added)) {
				if (!carried) {
					replenished.addedGone.push_back(piece.key.armor);
				}
				++it;
				continue;
			}
			UnlockOutfitCopiesOf(actor, piece.key.armor, lockedCopies);
			auto*      armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(piece.key.armor);
			const auto outcome = armor ? PutOn(actor, *armor, true, mayAdd, *equipManager, piece, RuleFor(rules, *armor)) : Outcome::kRefused;
			if (outcome == Outcome::kNotCarried) {
				replenished.gone.push_back(piece.key.armor);
				it = pieces.erase(it);
				continue;
			}
			if (outcome == Outcome::kWorn) {
				if (shieldOff && armor->IsShield()) {
					KeepShieldOff(actor, piece, *equipManager);
				}
				++replenished.count;
			}
			++it;
		}
		return replenished;
	}

	std::size_t Upgrade(RE::Actor& actor, std::vector<Piece>& pieces, const Rules& rules)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return 0;
		}
		std::size_t count = 0;
		for (auto& piece : pieces) {
			const auto worn = Find(actor, piece.key);
			// A piece not worn is PutBackOn's; a lock this module did not set is another mod's.
			if (!worn.extra || !worn.extra->GetWorn() || (IsLocked(*worn.extra) && !piece.locked) || !HasBetterCopy(actor, *worn.armor, *worn.extra, RuleFor(rules, *worn.armor))) {
				continue;
			}
			if (piece.locked) {
				worn.extra->RemoveByType(RE::ExtraDataType::kCannotWear);
				actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
			}
			const auto oldKey = piece.key;
			if (!SwapForBetter(actor, *worn.armor, worn, true, *equipManager, RuleFor(rules, *worn.armor))) {
				const auto old = Find(actor, oldKey);
				const bool oldWorn = old.extra && old.extra->GetWorn();
				if (oldWorn && !IsLocked(*old.extra)) {
					Lock(actor, *old.extra);
				}
				piece.locked = oldWorn;
				continue;
			}
			const auto now = WornCopy(actor, *worn.armor);
			const bool wasAdded = piece.added;
			piece = { Tag(actor, now), false, IsLocked(*now.extra) };  // a better copy is never one this module added
			if (const auto old = Find(actor, oldKey); wasAdded && old.extra && IsPlainCopy(old)) {
				actor.RemoveItem(old.armor, 1, RE::ITEM_REMOVE_REASON::kRemove, old.extra, nullptr);
			}
			++count;
		}
		return count;
	}

	bool StoreAndReplace(RE::Actor& actor, Piece& piece, const std::function<bool()>& store, const Rules& rules)
	{
		auto*      equipManager = RE::ActorEquipManager::GetSingleton();
		const auto worn = Find(actor, piece.key);
		// A lock this module did not set is another mod's: that mod keeps the item on.
		if (!equipManager || !worn.extra || !worn.extra->GetWorn() || (IsLocked(*worn.extra) && !piece.locked)) {
			return false;
		}
		auto& armor = *worn.armor;
		TakeOff(actor, armor, *equipManager);
		// Stored only once it is off: no copy goes on for an item still theirs.
		const bool stored = !WornCopy(actor, armor).extra && store();
		if (stored) {
			Piece copy;
			if (PutOn(actor, armor, true, true, *equipManager, copy, RuleFor(rules, armor)) == Outcome::kWorn) {
				piece = copy;
			} else {
				logger::warn("No copy of armor {:08X} went on {:08X} in place of the item stored", armor.GetFormID(), actor.GetFormID());
				// The item left them, and its tag's number goes to the next item that arrives
				// (InstanceKey): the piece names no item from here.
				piece = { { .armor = armor.GetFormID() }, false, false };
			}
		} else {
			std::vector<Piece> back{ piece };
			PutBackOn(actor, back, false);
			piece = back.front();
		}
		// The window froze the game, which skips the actor update that would show the swap.
		if (GameHalted()) {
			RefreshModel(actor);
		}
		return stored;
	}

	void Release(RE::Actor& actor, const std::vector<Piece>& pieces, bool removeCopies)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		for (const auto& piece : pieces) {
			if (const auto copy = Find(actor, piece.key); copy.extra && piece.locked) {
				copy.extra->RemoveByType(RE::ExtraDataType::kCannotWear);
				actor.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);
			}
			if (!removeCopies || !piece.added || !equipManager) {
				continue;
			}
			// One the player enchanted, tempered or renamed is theirs: it stays, worn or not.
			if (const auto copy = Find(actor, piece.key); copy.extra && !IsPlainCopy(copy)) {
				logger::info("The copy of armor {:08X} Livery added to {:08X} was changed by the player; it stays with them", piece.key.armor, actor.GetFormID());
				continue;
			}
			if (const auto copy = Find(actor, piece.key); copy.extra && copy.extra->GetWorn()) {
				equipManager->UnequipObject(&actor, copy.armor, copy.extra, 1, nullptr, false, false, false, true);
			}
			if (const auto copy = Find(actor, piece.key); copy.extra) {  // read again after the unequip
				actor.RemoveItem(copy.armor, 1, RE::ITEM_REMOVE_REASON::kRemove, copy.extra, nullptr);
			}
		}
		RefreshPlayerIfHalted(actor);
	}

	std::size_t PutBack(RE::Actor& actor, const std::vector<InstanceKey>& keys)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return 0;
		}
		std::size_t count = 0;
		for (const auto& key : keys) {
			const auto copy = Find(actor, key);
			if (!copy.extra || copy.extra->GetWorn() || IsLocked(*copy.extra)) {
				continue;
			}
			equipManager->EquipObject(&actor, copy.armor, copy.extra, 1, nullptr, false, false, false, true);
			if (const auto now = Find(actor, key); now.extra && now.extra->GetWorn()) {
				++count;
			}
		}
		RefreshPlayerIfHalted(actor);
		return count;
	}

	std::optional<StorageRules::Identity> IdentityOf(RE::Actor& actor, const InstanceKey& key)
	{
		const auto copy = Find(actor, key);
		return copy.extra ? std::optional{ Storage::IdentityOf(*copy.armor, copy.extra) } : std::nullopt;
	}

	bool Wears(RE::Actor& actor, const InstanceKey& key)
	{
		const auto copy = Find(actor, key);
		return copy.extra && copy.extra->GetWorn();
	}

	bool RuleNeverWears(RE::Actor& actor, const Rules& rules, const InstanceKey& key)
	{
		const auto  copy = Find(actor, key);
		const auto* armor = copy.extra ? RE::TESForm::LookupByID<RE::TESObjectARMO>(key.armor) : nullptr;
		const auto* rule = armor ? RuleFor(rules, *armor) : nullptr;
		return rule && !RankOf(*armor, copy.extra, rule);  // as Dress judges the copies it took off
	}

	std::vector<InstanceKey> CarriedKeys(RE::Actor& actor)
	{
		std::vector<InstanceKey> keys;
		for (const auto& copy : Copies(actor)) {
			if (const auto key = KeyOf(copy)) {
				keys.push_back(*key);
			}
		}
		return keys;
	}

	bool IsAddedCopy(const RE::TESObjectARMO& armor, const RE::ExtraDataList* extra, const std::vector<InstanceKey>& copies)
	{
		// A copy this module added is tagged (Tag), so an item with no extra list is none.
		const auto key = extra ? KeyOf(armor, *extra) : std::nullopt;
		return key && Contains(copies, *key) && StorageRules::IsPlain(Storage::IdentityOf(armor, extra));
	}

	std::size_t RemoveOwnCopies(RE::Actor& actor, const std::vector<InstanceKey>& keys)
	{
		std::size_t count = 0;
		for (const auto& key : keys) {
			const auto copy = Find(actor, key);  // read again after each removal
			if (!copy.extra || copy.extra->GetWorn() || KeptOnCorpse(copy)) {
				continue;
			}
			actor.RemoveItem(copy.armor, 1, RE::ITEM_REMOVE_REASON::kRemove, copy.extra, nullptr);
			++count;
		}
		return count;
	}

	std::vector<InstanceKey> MarkAsOutfitItems(RE::Actor& actor, const std::vector<Piece>& pieces, RE::FormID outfit)
	{
		std::vector<InstanceKey> marked;
		for (const auto& piece : pieces) {
			if (!piece.added) {
				continue;
			}
			const auto copy = Find(actor, piece.key);
			// One the player changed is theirs (IsAddedCopy): the menu shows it.
			if (!copy.extra || copy.extra->HasType<RE::ExtraOutfitItem>() || !IsPlainCopy(copy)) {
				continue;
			}
			if (auto* mark = MakeOutfitItemMark(outfit)) {
				copy.extra->Add(mark);
				marked.push_back(piece.key);
			}
		}
		return marked;
	}

	void UnmarkOutfitItems(RE::Actor& actor, const std::vector<InstanceKey>& keys)
	{
		for (const auto& key : keys) {
			if (const auto copy = Find(actor, key); copy.extra) {
				copy.extra->RemoveByType(RE::ExtraDataType::kOutfitItem);
			}
		}
	}

	std::vector<RE::TESObjectARMO*> WornArmor(RE::Actor& actor)
	{
		std::vector<RE::TESObjectARMO*> worn;
		for (const auto& copy : Copies(actor)) {
			if (copy.extra->GetWorn() && IsGear(copy) && std::ranges::find(worn, copy.armor) == worn.end()) {
				worn.push_back(copy.armor);
			}
		}
		return worn;
	}

	std::vector<RE::TESObjectARMO*> MoveFromPlayer(RE::Actor& player, RE::Actor& npc, const std::vector<RE::TESObjectARMO*>& armor, bool allowWorn,
		const std::vector<InstanceKey>& copies, std::span<const std::optional<StorageRules::Identity>> items)
	{
		std::vector<RE::TESObjectARMO*> notMoved;
		for (std::size_t i = 0; i < armor.size(); ++i) {
			auto* piece = armor[i];
			if (!piece) {
				continue;
			}
			const auto* item = i < items.size() && items[i] ? &*items[i] : nullptr;
			const auto  before = CountOf(npc, *piece);
			// The extra list is used at once: the move rebuilds the player's lists.
			if (const auto instance = item ? PickItemToGive(player, *piece, *item, allowWorn, copies) : PickCopyToGive(player, *piece, allowWorn, copies)) {
				// Off before the move: on the NPC it could not be told from an outfit item of theirs.
				if (instance->extra && instance->extra->RemoveByType(RE::ExtraDataType::kOutfitItem)) {
					player.AddChange(RE::TESObjectREFR::ChangeFlags::kInventory);  // the move may not take
					logger::info("Hand-over: took the outfit mark off armor {:08X}, from {:08X} to {:08X}", piece->GetFormID(), player.GetFormID(), npc.GetFormID());
				}
				player.RemoveItem(piece, 1, RE::ITEM_REMOVE_REASON::kStoreInContainer, instance->extra, &npc);
			}
			if (CountOf(npc, *piece) <= before) {
				notMoved.push_back(piece);
			}
		}
		return notMoved;
	}

	std::size_t UnequipHands(RE::Actor& actor, std::vector<Piece>& pieces)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		auto* defaults = RE::BGSDefaultObjectManager::GetSingleton();
		if (!equipManager || !defaults) {
			return 0;
		}
		std::size_t taken = 0;
		for (const bool leftHand : { false, true }) {
			auto* form = actor.GetEquippedObject(leftHand);  // read again: the right hand's unequip may have emptied both
			auto* object = form ? form->As<RE::TESBoundObject>() : nullptr;
			if (!object) {
				continue;  // empty, or a spell: there is no unequip call for one
			}
			const auto* shield = object->As<RE::TESObjectARMO>();
			auto*       shieldPiece = shield ? LockedWornPiece(actor, *shield, pieces) : nullptr;
			// The right hand's slot is left to the engine (a two-handed weapon takes both).
			const auto* slot = leftHand && !shield ? defaults->GetObject<RE::BGSEquipSlot>(RE::DEFAULT_OBJECT::kLeftHandEquip) : nullptr;
			equipManager->UnequipObject(&actor, object, nullptr, 1, slot, false, false, false, true);
			++taken;
			// The shield stays locked once off, put on again if the unequip cleared it, so the
			// worn-gear pass does not put it back on (an unworn locked copy is never equipped,
			// docs/design.md §6); the next dressing takes the lock off (Release).
			if (const auto copy = shieldPiece ? Find(actor, shieldPiece->key) : Copy{}; copy.extra && !copy.extra->GetWorn() && !IsLocked(*copy.extra)) {
				Lock(actor, *copy.extra);
			}
		}
		return taken;
	}

	std::vector<RE::FormID> ShieldsOff(RE::Actor& actor, const std::vector<Piece>& pieces)
	{
		std::vector<RE::FormID> off;
		for (const auto& piece : pieces) {
			if (const auto copy = Find(actor, piece.key); copy.extra && !copy.extra->GetWorn() && copy.armor->IsShield()) {
				off.push_back(piece.key.armor);
			}
		}
		return off;
	}

	void TakeOffAgain(RE::Actor& actor, std::vector<Piece>& pieces, std::span<const RE::FormID> armor)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return;
		}
		for (auto& piece : pieces) {
			if (std::ranges::find(armor, piece.key.armor) == armor.end()) {
				continue;
			}
			if (!actor.IsPlayerRef()) {
				KeepShieldOff(actor, piece, *equipManager);
			} else if (const auto worn = Find(actor, piece.key); worn.extra && worn.extra->GetWorn()) {
				equipManager->UnequipObject(&actor, worn.armor, nullptr, 1, nullptr, false, false, false, true);
			}
		}
		RefreshPlayerIfHalted(actor);
	}
}
