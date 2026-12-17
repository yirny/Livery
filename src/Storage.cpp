// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants - the co-save records, the container's base
//   State     - the container's reference, the loans, the NPCs' own items, the designated items
//   Items     - an inventory's armor one item at a time, each item's values, the one a row stands for
//   Container - found by the recorded reference, placed at the first Store or KeepSaved
//   Moves     - one item between two inventories, checked by the counts on both sides
//   Own items - the items of their own a save took: recorded, given up, taken back, given back;
//               a loan ended by moving the item away from its borrower
//   Co-save   - an item's values and the lists, written and read
//   API       - Stored / Candidates / RefusesPlain / Store / Take / ReturnAll / Lend / TakeBack / Settle /
//               EndLoansGone / Release / ForgetDead / IsLent / EndPlayerLoan / TakeLoan / Recall / Designated /
//               Designations / KeepDesignations / KeepHeldDesignations / Undesignate / AddFirstDesignations /
//               SavedItems / KeepSaved / StoreReplaced / Designate / Representatives / Represent /
//               KeepRepresentatives / KeepHeldRepresentatives / Save / Load / Revert
//
// Co-save record STOR, version 1: the container's reference FormID. What is stored is the
// container's contents, read from the game each time: no list is kept here. Record LOAN,
// version 1: the items on loan, each with whom it is on loan to. Record OWND, version 1: the
// items of their own a save stored or kept on loan (an NPC's, and those the player wore), each
// with whose it was and whether they wore it. Record DSGN, version 1: whether the first designations ran, then the designated items.
// Record CREP, version 1: the collections' representatives, each kind by its collection's id and
// its armor (docs/wardrobe-storage.md §8.8).
#include "PCH.h"

#include "Storage.h"

#include <algorithm>
#include <string_view>
#include <utility>

namespace
{
	using Storage::Identity;

	// --- Constants ------------------------------------------------------------

	constexpr std::uint32_t kRecord = 'STOR';
	constexpr std::uint32_t kVersion = 1;  // the only version read
	constexpr std::uint32_t kLoansRecord = 'LOAN';
	constexpr std::uint32_t kLoansVersion = 1;
	constexpr std::uint32_t kOwnedRecord = 'OWND';
	constexpr std::uint32_t kOwnedVersion = 1;
	constexpr std::uint32_t kDesignationsRecord = 'DSGN';
	constexpr std::uint32_t kDesignationsVersion = 1;
	constexpr std::uint32_t kRepresentativesRecord = 'CREP';
	constexpr std::uint32_t kRepresentativesVersion = 1;

	// The container's base: MS01CIldenesWardrobe, a wardrobe that holds nothing and does not
	// respawn. ContainerBase checks both at run time, as a plugin may have changed the record.
	constexpr RE::FormID kContainerBase = 0x00020FBB;
	constexpr auto       kContainerPlugin = "Skyrim.esm"sv;
	// The first FormID of a reference made in game, which no plugin resolves.
	constexpr RE::FormID kMadeInGame = 0xFF000000;

	// --- State ----------------------------------------------------------------

	// Contract: game thread only. The reference is kept as read even while the container is not
	// found, so a save never forgets where the items are, and no second container is made.
	RE::FormID g_containerID = 0;
	// Whether this loaded game was searched for a container no record names (AdoptContainer).
	bool g_adoptionTried = false;
	// Whether the co-save's STOR is of a version this build cannot read: the container it names is
	// out of reach, and none is adopted or placed in its stead, so nothing is stored.
	bool g_unreadable = false;

	// One item on loan: it left the container for `actor`'s inventory, or a save kept it on them
	// (Storage::KeepSaved), and goes back.
	struct Loan
	{
		RE::FormID actor = 0;
		Identity   item;
	};

	// One item of `actor`'s own that a save stored or kept on loan (Storage::TakeBack, Release):
	// the entry stands for the item on loan to them while one of their loans answers it
	// (StorageRules::PairOwned), else for the item in the storage. The player's are those they
	// wore at the save alone: the others a save stores are the storage's for good.
	struct OwnedEntry
	{
		RE::FormID          actor = 0;
		StorageRules::Owned owned;
	};

	// Contract: game thread only, all five.
	std::vector<Loan>                      g_loans;
	std::vector<OwnedEntry>                g_owned;
	std::vector<StorageRules::Designation> g_designations;  // one per outfit and armor
	bool                                   g_designatedOnce = false;
	// The collections' representatives, one per collection and armor: `outfit` names the
	// collection's id (Chests::Chest::id), `item` the kind (no tempering).
	std::vector<StorageRules::Designation> g_representatives;

	// --- Items ----------------------------------------------------------------

	// One item of an inventory.
	// Contract: `extra` goes stale at the next native call that changes the inventory, so the
	// items are read again after each move.
	struct Instance
	{
		RE::TESObjectARMO* armor = nullptr;
		RE::ExtraDataList* extra = nullptr;    // nullptr for an item with no extra data
		bool               questItem = false;  // its inventory entry holds a quest item
	};

	// The armor `a_ref` holds, one Instance for each item: an extra list stands for as many items
	// as its count, and the entry's remaining items have no extra data.
	std::vector<Instance> InstancesOf(RE::TESObjectREFR& a_ref)
	{
		std::vector<Instance> instances;
		const auto            inventory = a_ref.GetInventory([](RE::TESBoundObject& a_item) { return a_item.IsArmor(); });
		for (const auto& [object, itemData] : inventory) {
			const auto& [count, entry] = itemData;
			auto* armor = object->As<RE::TESObjectARMO>();
			if (!armor || count <= 0) {
				continue;
			}
			const bool questItem = entry && entry->IsQuestObject();
			auto       left = count;
			if (entry && entry->extraLists) {
				for (auto* extra : *entry->extraLists) {
					if (!extra) {
						continue;
					}
					for (auto copies = extra->GetCount(); copies > 0 && left > 0; --copies, --left) {
						instances.push_back({ armor, extra, questItem });
					}
				}
			}
			for (; left > 0; --left) {
				instances.push_back({ armor, nullptr, questItem });
			}
		}
		return instances;
	}

	// The name the player gave the item: the display name without the tempering the game adds
	// after it ("Dawn (Fine)"); empty for none.
	std::string CustomNameOf(const RE::ExtraDataList& a_extra)
	{
		const auto* text = a_extra.GetByType<RE::ExtraTextDisplayData>();
		if (!text || !text->IsPlayerSet()) {
			return {};
		}
		const char* const      name = text->displayName.c_str();
		const std::string_view shown = name ? name : "";
		return std::string(shown.substr(0, text->customNameLength));
	}

	Identity ReadIdentity(const RE::TESObjectARMO& a_armor, const RE::ExtraDataList* a_extra)
	{
		Identity identity{ .item = a_armor.GetFormID() };
		if (a_extra) {
			if (const auto* enchantment = a_extra->GetByType<RE::ExtraEnchantment>(); enchantment && enchantment->enchantment) {
				identity.enchantment = enchantment->enchantment->GetFormID();
			}
			if (const auto* health = a_extra->GetByType<RE::ExtraHealth>()) {
				identity.health = health->health;
			}
			identity.name = CustomNameOf(*a_extra);
		}
		return identity;
	}

	Identity IdentityOf(const Instance& a_instance)
	{
		return ReadIdentity(*a_instance.armor, a_instance.extra);
	}

	bool IsWorn(const Instance& a_instance)
	{
		return a_instance.extra && a_instance.extra->GetWorn();
	}

	Storage::Item ItemOf(const Instance& a_instance)
	{
		const auto* own = a_instance.extra ? a_instance.extra->GetByType<RE::ExtraEnchantment>() : nullptr;
		return { a_instance.armor, IdentityOf(a_instance), own && own->enchantment ? own->enchantment : a_instance.armor->formEnchanting };
	}

	// The rules on the item itself (Storage::Candidates). Armor made in game (FF......) has no
	// plugin to name it by, so no outfit holds it. With `a_worn`, the rules on one worn, which a
	// save keeps on loan (Storage::KeepSaved): a lock (ExtraCannotWear) is then no refusal, as a
	// dressing by Livery locks what an NPC wears.
	bool IsStorable(const Instance& a_instance, const Storage::Allowed& a_allowed, bool a_worn = false)
	{
		if (IsWorn(a_instance) != a_worn || a_instance.questItem || a_instance.armor->IsDynamicForm() || !a_allowed || !a_allowed(*a_instance.armor, a_instance.extra)) {
			return false;
		}
		auto* extra = a_instance.extra;
		return !extra || (!extra->HasType<RE::ExtraHotkey>() && !extra->HasType<RE::ExtraOutfitItem>() && (a_worn || !extra->HasType<RE::ExtraCannotWear>()) &&
							 !extra->HasQuestObjectAlias());
	}

	// Adds `a_item` to `a_items`, which list items with the same values once: to the count of the
	// one listed, if any.
	void AddItem(std::vector<Storage::Item>& a_items, Storage::Item&& a_item)
	{
		const auto same = std::ranges::find_if(a_items, [&a_item](const Storage::Item& a_listed) { return StorageRules::SameItem(a_listed.identity, a_item.identity); });
		if (same != a_items.end()) {
			++same->count;
		} else {
			a_items.push_back(std::move(a_item));
		}
	}

	// The best rank among `a_instances` of the piece's armor for `a_rule` (StorageRules::RankFor),
	// and which one has it; nullopt when none may be worn for it. An unworn locked copy is
	// skipped: no equip puts it on.
	struct Best
	{
		StorageRules::Rank rank;
		std::size_t        index = 0;
	};

	std::optional<Best> BestFor(const std::vector<Instance>& a_instances, const StorageRules::PieceRule& a_rule)
	{
		std::optional<Best> best;
		for (std::size_t i = 0; i < a_instances.size(); ++i) {
			const auto& instance = a_instances[i];
			if (instance.armor->GetFormID() != a_rule.armor || (instance.extra && !instance.extra->GetWorn() && instance.extra->HasType<RE::ExtraCannotWear>())) {
				continue;
			}
			if (const auto rank = StorageRules::RankFor(IdentityOf(a_instances[i]), a_rule); rank && (!best || StorageRules::Outranks(*rank, best->rank))) {
				best = Best{ *rank, i };
			}
		}
		return best;
	}

	// Whether `a_left` is the better of two items a window's row may stand for (Plugin.cpp's
	// CopyMarksOf): a player enchantment first, then the more tempered; of two alike, the one that
	// may be stored, so the save finds one when the row's marks fit it.
	bool BetterRowItem(const Instance& a_left, const Instance& a_right, const Storage::Allowed& a_allowed)
	{
		const auto left = IdentityOf(a_left);
		const auto right = IdentityOf(a_right);
		if ((left.enchantment != 0) != (right.enchantment != 0)) {
			return left.enchantment != 0;
		}
		if (!StorageRules::SameHealth(left.health, right.health)) {
			return left.health > right.health;
		}
		return IsStorable(a_left, a_allowed) && !IsStorable(a_right, a_allowed);
	}

	// The item of `a_armor` among `a_instances` a window's row stands for (Storage::SavedItems);
	// nullptr for none.
	const Instance* RowItem(const std::vector<Instance>& a_instances, const RE::TESObjectARMO& a_armor, bool a_giving, const Storage::Allowed& a_allowed)
	{
		const Instance* worn = nullptr;
		const Instance* best = nullptr;  // not worn
		for (const auto& instance : a_instances) {
			if (instance.armor != &a_armor) {
				continue;
			}
			if (IsWorn(instance)) {
				worn = &instance;
			} else if (!best || BetterRowItem(instance, *best, a_allowed)) {
				best = &instance;
			}
		}
		return worn && (!a_giving || !best) ? worn : best;
	}

	// The item of `a_armor` among `a_instances` with the values `a_item` names (SameItem), worn or
	// not as it says first; nullptr for none.
	const Instance* ItemWithValues(const std::vector<Instance>& a_instances, const RE::TESObjectARMO& a_armor, const Storage::WantedItem& a_item)
	{
		const Instance* found = nullptr;
		for (const auto& instance : a_instances) {
			if (instance.armor != &a_armor || !StorageRules::SameItem(IdentityOf(instance), a_item.item)) {
				continue;
			}
			if (IsWorn(instance) == a_item.worn) {
				return &instance;
			}
			found = found ? found : &instance;
		}
		return found;
	}

	// How many of `a_owner`'s unworn items with these values (among `a_instances`, theirs) stand
	// for loans to them: their loans with these values past the worn ones, which a loan stands
	// for first. Candidates and Store leave them out: such an item goes back by Settle, its loan
	// with it, and a Store would leave the loan with no item.
	std::ptrdiff_t LentUnworn(RE::FormID a_owner, const std::vector<Instance>& a_instances, const Identity& a_item)
	{
		const auto loans = std::ranges::count_if(g_loans, [&](const Loan& a_loan) { return a_loan.actor == a_owner && StorageRules::SameItem(a_loan.item, a_item); });
		if (loans == 0) {
			return 0;
		}
		const auto worn = std::ranges::count_if(a_instances, [&a_item](const Instance& a_instance) {
			return IsWorn(a_instance) && StorageRules::SameItem(IdentityOf(a_instance), a_item);
		});
		return (std::max)(loans - worn, std::ptrdiff_t{ 0 });
	}

	// The armor of which the Wardrobe manages a plain item, stored in `a_container` (nullptr for
	// none) or on loan to anyone: the plain limit (Storage::RefusesPlain).
	std::vector<RE::FormID> PlainArmorManaged(RE::TESObjectREFR* a_container)
	{
		std::vector<RE::FormID> armor;
		const auto              add = [&armor](const Identity& a_item) {
			if (StorageRules::IsPlain(a_item) && std::ranges::find(armor, a_item.item) == armor.end()) {
				armor.push_back(a_item.item);
			}
		};
		if (a_container) {
			for (const auto& instance : InstancesOf(*a_container)) {
				add(IdentityOf(instance));
			}
		}
		for (const auto& loan : g_loans) {
			add(loan.item);
		}
		return armor;
	}

	// --- Container ------------------------------------------------------------

	// The base to place, nullptr (logged) when it is not the empty, lasting container expected.
	RE::TESObjectCONT* ContainerBase()
	{
		auto* data = RE::TESDataHandler::GetSingleton();
		auto* base = data ? data->LookupForm<RE::TESObjectCONT>(kContainerBase, kContainerPlugin) : nullptr;
		if (!base) {
			logger::error("Storage: container base {:08X} was not found in {}", kContainerBase, kContainerPlugin);
			return nullptr;
		}
		if (base->numContainerObjects != 0 || base->data.flags.any(RE::CONT_DATA::Flag::kRespawn)) {
			logger::error("Storage: container base {:08X} holds items or respawns; nothing is stored", kContainerBase);
			return nullptr;
		}
		return base;
	}

	// The container, nullptr while none was placed or the one recorded is not there.
	RE::TESObjectREFR* Container()
	{
		if (g_containerID == 0) {
			return nullptr;
		}
		auto* container = RE::TESForm::LookupByID<RE::TESObjectREFR>(g_containerID);
		if (!container || container->IsDeleted()) {
			return nullptr;
		}
		// Skyrim.esm always loads at index 00, so the base's FormID is the record's.
		const auto* base = container->GetBaseObject();
		return base && base->GetFormID() == kContainerBase ? container : nullptr;
	}

	// The containers Livery placed that the save holds: references made in game with the
	// container's base, disabled as PlaceContainer leaves them, not deleted.
	std::vector<RE::FormID> PlacedContainers()
	{
		std::vector<RE::FormID> found;
		const auto& [map, lock] = RE::TESForm::GetAllForms();
		const RE::BSReadLockGuard guard{ lock };
		if (!map) {
			return found;
		}
		for (const auto& [id, form] : *map) {
			if (id < kMadeInGame || !form || form->GetFormType() != RE::FormType::Reference || form->IsDeleted()) {
				continue;
			}
			const auto* ref = form->As<RE::TESObjectREFR>();
			const auto* base = ref ? ref->GetBaseObject() : nullptr;
			if (base && base->GetFormID() == kContainerBase && ref->IsDisabled()) {
				found.push_back(id);
			}
		}
		return found;
	}

	// A save whose co-save lost STOR (the co-save gone, or written by a Livery without the
	// record) still holds the container: the only one found becomes the container again. Several
	// are told apart by nothing, so none is taken and the log names each.
	// Contract: g_containerID is 0. Walks every form once, so it runs once per loaded game.
	void AdoptContainer()
	{
		if (g_adoptionTried || g_unreadable) {
			return;
		}
		g_adoptionTried = true;
		const auto found = PlacedContainers();
		if (found.size() == 1) {
			g_containerID = found.front();
			auto* container = Container();
			logger::info("Storage: adopted container {:08X} holding {} item(s); no co-save record named it", g_containerID,
				container ? InstancesOf(*container).size() : 0);
			return;
		}
		for (const auto id : found) {
			auto* container = RE::TESForm::LookupByID<RE::TESObjectREFR>(id);
			logger::error("Storage: container {:08X} holding {} item(s) is one of {} no co-save record names; none is used", id,
				container ? InstancesOf(*container).size() : 0, found.size());
		}
	}

	// Places the container by the player and disables it: a reference made in game stays in the
	// save wherever the player goes, and a disabled one is never drawn or reached. One the save
	// holds already is taken instead (AdoptContainer).
	// Contract: g_containerID is 0. One recorded and not found is never replaced, nor is one a
	// record this build cannot read names (g_unreadable).
	RE::TESObjectREFR* PlaceContainer()
	{
		if (g_unreadable) {
			logger::error("Storage: the co-save's record of the container cannot be read by this version; nothing is stored");
			return nullptr;
		}
		AdoptContainer();
		if (auto* adopted = Container()) {
			return adopted;
		}
		auto* base = ContainerBase();
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!base || !player) {
			return nullptr;
		}
		const auto placed = player->PlaceObjectAtMe(base, true);
		if (!placed) {
			logger::error("Storage: could not place the container");
			return nullptr;
		}
		placed->Disable();
		g_containerID = placed->GetFormID();
		logger::info("Storage: created container {:08X} ({})", g_containerID, base->GetName());
		return placed.get();
	}

	void LogContainer()
	{
		if (g_containerID == 0) {
			return;
		}
		if (auto* container = Container()) {
			logger::info("Storage: container {:08X} holds {} item(s)", g_containerID, InstancesOf(*container).size());
		} else {
			logger::error("Storage: container {:08X} was not found; nothing can be stored or taken", g_containerID);
		}
	}

	// --- Moves ----------------------------------------------------------------

	std::int32_t CountOf(RE::TESObjectREFR& a_ref, RE::TESObjectARMO& a_armor)
	{
		const auto inventory = a_ref.GetInventory([&a_armor](RE::TESBoundObject& a_item) { return &a_item == &a_armor; });
		const auto found = inventory.find(&a_armor);
		return found != inventory.end() ? found->second.first : 0;
	}

	std::ptrdiff_t CountSame(RE::TESObjectREFR& a_ref, const Identity& a_item)
	{
		return std::ranges::count_if(InstancesOf(a_ref), [&a_item](const Instance& a_instance) { return StorageRules::SameItem(IdentityOf(a_instance), a_item); });
	}

	// The values of each item of `a_armor` in `a_ref`.
	std::vector<Identity> ItemsOfArmor(RE::TESObjectREFR& a_ref, const RE::TESObjectARMO& a_armor)
	{
		std::vector<Identity> items;
		for (const auto& instance : InstancesOf(a_ref)) {
			if (instance.armor == &a_armor) {
				items.push_back(IdentityOf(instance));
			}
		}
		return items;
	}

	// How many items of `a_armor` in `a_ref` are on an extra list.
	std::ptrdiff_t ListedOf(RE::TESObjectREFR& a_ref, const RE::TESObjectARMO& a_armor)
	{
		return std::ranges::count_if(InstancesOf(a_ref), [&a_armor](const Instance& a_instance) { return a_instance.armor == &a_armor && a_instance.extra; });
	}

	// Of an item of `a_armor` that went from one side to `a_to` (`a_before` its items there before),
	// the one there now whose values it holds more of; nullopt when none is found.
	std::optional<Instance> ArrivedItem(RE::TESObjectREFR& a_to, const RE::TESObjectARMO& a_armor, const std::vector<Identity>& a_before)
	{
		const auto instances = InstancesOf(a_to);
		for (const auto& instance : instances) {
			if (instance.armor != &a_armor) {
				continue;
			}
			const auto values = IdentityOf(instance);
			const auto same = [&values](const Identity& a_item) { return StorageRules::SameItem(a_item, values); };
			const auto now = std::ranges::count_if(instances, [&](const Instance& a_other) { return a_other.armor == &a_armor && same(IdentityOf(a_other)); });
			if (now > std::ranges::count_if(a_before, same)) {
				return instance;
			}
		}
		return std::nullopt;
	}

	// Moves one item and tells whether it took: one item less of the armor on one side, one more
	// on the other, and one more there with the item's values. Anything else is logged. An item
	// with no extra list names none to the engine, which may move another of the armor (one on an
	// extra list): that one goes back, by its own extra list, so a move that did not take changes
	// nothing the records do not say.
	// Contract: `a_instance` was read from `a_from` since its inventory last changed.
	bool Move(RE::TESObjectREFR& a_from, RE::TESObjectREFR& a_to, const Instance& a_instance, RE::ITEM_REMOVE_REASON a_reason)
	{
		auto&      armor = *a_instance.armor;
		const auto item = IdentityOf(a_instance);
		const auto fromBefore = CountOf(a_from, armor);
		const auto toBefore = CountOf(a_to, armor);
		const auto itemsBefore = ItemsOfArmor(a_to, armor);
		const auto sameBefore = std::ranges::count_if(itemsBefore, [&item](const Identity& a_item) { return StorageRules::SameItem(a_item, item); });
		// Diagnostic (docs/memo-wardrobe-storage.md, a copy no longer tracked): which item the engine
		// takes when none is named while others of the armor are on extra lists.
		const auto listedBefore = a_instance.extra ? 0 : ListedOf(a_from, armor);
		a_from.RemoveItem(&armor, 1, a_reason, a_instance.extra, &a_to);
		if (listedBefore > 0) {
			logger::info("Storage: armor {:08X} left {:08X} with no extra list named: {} on an extra list there before, {} after", armor.GetFormID(),
				a_from.GetFormID(), listedBefore, ListedOf(a_from, armor));
		}
		const auto fromAfter = CountOf(a_from, armor);
		const auto toAfter = CountOf(a_to, armor);
		const auto sameAfter = CountSame(a_to, item);
		const bool moved = fromAfter == fromBefore - 1 && toAfter == toBefore + 1;
		const bool took = moved && sameAfter == sameBefore + 1;
		if (!took) {
			logger::error("Storage: the move of armor {:08X} from {:08X} to {:08X} did not take: {} -> {} there, {} -> {} here, {} -> {} alike", armor.GetFormID(),
				a_from.GetFormID(), a_to.GetFormID(), fromBefore, fromAfter, toBefore, toAfter, sameBefore, sameAfter);
		}
		if (moved && !took) {
			if (const auto other = ArrivedItem(a_to, armor, itemsBefore); other && other->extra) {
				a_to.RemoveItem(&armor, 1, RE::ITEM_REMOVE_REASON::kRemove, other->extra, &a_from);
				logger::warn("Storage: the item of armor {:08X} that moved instead went back to {:08X}", armor.GetFormID(), a_from.GetFormID());
			}
		}
		return took;
	}

	void LogMove(std::string_view a_what, const Identity& a_item, const RE::TESObjectREFR& a_other)
	{
		logger::info("Storage: {} armor {:08X} (enchantment {:08X}, tempering {:.3f}, name \"{}\"), {:08X}", a_what, a_item.item, a_item.enchantment, a_item.health,
			a_item.name, a_other.GetFormID());
	}

	// Moves one item of `a_actor` with these values into the container: an unworn one, else, with
	// `a_worn` (a release), a worn one. nullopt when they carry no such item; false when it is
	// there but did not move.
	std::optional<bool> ReturnOne(RE::Actor& a_actor, const Identity& a_item, bool a_worn, RE::TESObjectREFR* a_container)
	{
		const auto instances = InstancesOf(a_actor);
		const auto same = [&a_item](const Instance& a_instance) { return StorageRules::SameItem(IdentityOf(a_instance), a_item); };
		auto       found = std::ranges::find_if(instances, [&same](const Instance& a_instance) { return !IsWorn(a_instance) && same(a_instance); });
		if (found == instances.end() && a_worn) {
			found = std::ranges::find_if(instances, same);
		}
		if (found == instances.end()) {
			return std::nullopt;
		}
		if (!a_container || !Move(a_actor, *a_container, *found, RE::ITEM_REMOVE_REASON::kStoreInContainer)) {
			return false;
		}
		LogMove("returned", a_item, a_actor);
		return true;
	}

	// --- Own items ------------------------------------------------------------

	std::vector<Identity> LoansOf(RE::FormID a_actor)
	{
		std::vector<Identity> items;
		for (const auto& loan : g_loans) {
			if (loan.actor == a_actor) {
				items.push_back(loan.item);
			}
		}
		return items;
	}

	// A save took `a_item` from `a_owner`: an NPC's, and one the player wore, is recorded as theirs.
	void AddOwned(const RE::Actor& a_owner, const Identity& a_item, bool a_worn)
	{
		if (a_owner.IsPlayerRef() && !a_worn) {
			return;
		}
		g_owned.push_back({ a_owner.GetFormID(), { a_item, a_worn } });
		LogMove(a_worn ? "recorded as their own, worn," : "recorded as their own", a_item, a_owner);
	}

	// The index in g_owned of `a_actor`'s first entry with these values that none of their loans
	// answers (an item of theirs in the storage); nullopt for none.
	std::optional<std::size_t> OwnedInStorage(RE::FormID a_actor, const Identity& a_item)
	{
		std::vector<std::size_t>         indices;
		std::vector<StorageRules::Owned> owned;
		for (std::size_t i = 0; i < g_owned.size(); ++i) {
			if (g_owned[i].actor == a_actor) {
				indices.push_back(i);
				owned.push_back(g_owned[i].owned);
			}
		}
		const auto paired = StorageRules::PairOwned(LoansOf(a_actor), owned);
		for (std::size_t j = 0; j < owned.size(); ++j) {
			if (!paired.owned[j] && StorageRules::SameItem(owned[j].item, a_item)) {
				return indices[j];
			}
		}
		return std::nullopt;
	}

	// An item with these values left the storage for someone else than the NPC it was taken from
	// (a Take, `a_borrower` 0, or a loan to `a_borrower`): the first such entry is theirs no more.
	// A loan to its own NPC answers their entry instead.
	// Contract: before the new loan is recorded.
	void DisownStored(const Identity& a_item, RE::FormID a_borrower)
	{
		if (a_borrower != 0 && OwnedInStorage(a_borrower, a_item)) {
			return;
		}
		for (const auto& entry : g_owned) {
			if (entry.actor == a_borrower) {
				continue;
			}
			if (const auto index = OwnedInStorage(entry.actor, a_item)) {
				logger::info("Storage: armor {:08X} of {:08X}'s own left the storage; it is no longer theirs to get back", a_item.item, entry.actor);
				g_owned.erase(g_owned.begin() + static_cast<std::ptrdiff_t>(*index));
				return;
			}
		}
	}

	// A loan to `a_actor` ended with the item gone from them: the entry it answered goes too.
	void DisownGone(RE::FormID a_actor, const Identity& a_item)
	{
		const auto found = std::ranges::find_if(g_owned, [&](const OwnedEntry& a_entry) {
			return a_entry.actor == a_actor && StorageRules::SameItem(a_entry.owned.item, a_item);
		});
		if (found != g_owned.end()) {
			g_owned.erase(found);
		}
	}

	// Moves one stored item with these values to `a_actor`. False when none is in the storage
	// (lent, taken, changed since) or the move did not take.
	bool MoveBack(RE::Actor& a_actor, const Identity& a_item, RE::TESObjectREFR& a_container)
	{
		const auto stored = InstancesOf(a_container);
		const auto found = std::ranges::find_if(stored, [&a_item](const Instance& a_instance) { return StorageRules::SameItem(IdentityOf(a_instance), a_item); });
		return found != stored.end() && Move(a_container, a_actor, *found, RE::ITEM_REMOVE_REASON::kRemove);
	}

	// Whether an item they wear covers a body slot of `a_armor`.
	bool SlotsCovered(RE::Actor& a_actor, const RE::TESObjectARMO& a_armor)
	{
		const auto slots = a_armor.GetSlotMask().underlying();
		return std::ranges::any_of(InstancesOf(a_actor), [slots](const Instance& a_instance) {
			return IsWorn(a_instance) && (a_instance.armor->GetSlotMask().underlying() & slots) != 0;
		});
	}

	// Puts on one item of theirs with these values they carry unworn, without a lock; with
	// `a_freeSlots`, only while nothing they wear covers its body slots.
	void PutOn(RE::Actor& a_actor, const Identity& a_item, bool a_freeSlots)
	{
		auto* equipManager = RE::ActorEquipManager::GetSingleton();
		if (!equipManager) {
			return;
		}
		const auto carried = InstancesOf(a_actor);
		const auto unworn = std::ranges::find_if(carried, [&a_item](const Instance& a_instance) {
			return !IsWorn(a_instance) && StorageRules::SameItem(IdentityOf(a_instance), a_item);
		});
		if (unworn != carried.end() && (!a_freeSlots || !SlotsCovered(a_actor, *unworn->armor))) {
			equipManager->EquipObject(&a_actor, unworn->armor, unworn->extra, 1, nullptr, false, false, false, true);
		}
	}

	// Moves the stored item `a_owned` names back to `a_actor` at their release, and one they wore
	// at the save goes on only where nothing they wear now covers it, so what they wear then
	// stays on (an NPC's own clothes PutBack put on). False when it is not in the storage or the
	// move did not take.
	bool GiveBack(RE::Actor& a_actor, const StorageRules::Owned& a_owned, RE::TESObjectREFR& a_container)
	{
		if (!MoveBack(a_actor, a_owned.item, a_container)) {
			return false;
		}
		LogMove("gave back", a_owned.item, a_actor);
		if (a_owned.worn) {
			PutOn(a_actor, a_owned.item, true);
		}
		return true;
	}

	// Storage::TakeLoan's and Recall's move: one loan to `a_borrower` with these values ends and one
	// such item they carry unworn, or with `a_worn` the one they wear, taken off first, moves to
	// `a_to`. False, with nothing changed, when no such loan or item is found or the move did not
	// take (a worn one goes on again).
	bool EndLoan(RE::Actor& a_borrower, const Identity& a_item, bool a_worn, RE::TESObjectREFR& a_to, RE::ITEM_REMOVE_REASON a_reason, std::string_view a_log)
	{
		auto*      equipManager = RE::ActorEquipManager::GetSingleton();
		const auto id = a_borrower.GetFormID();
		const auto lent = [&](const Loan& a_loan) { return a_loan.actor == id && StorageRules::SameItem(a_loan.item, a_item); };
		if (!equipManager || std::ranges::none_of(g_loans, lent)) {
			return false;
		}
		const auto same = [&a_item](const Instance& a_instance) { return StorageRules::SameItem(IdentityOf(a_instance), a_item); };
		const auto unworn = [&same](const Instance& a_instance) { return !IsWorn(a_instance) && same(a_instance); };
		auto       instances = InstancesOf(a_borrower);
		if (a_worn) {
			const auto worn = std::ranges::find_if(instances, [&same](const Instance& a_instance) { return IsWorn(a_instance) && same(a_instance); });
			if (worn == instances.end() || worn->extra->HasType<RE::ExtraCannotWear>()) {
				return false;
			}
			const auto before = std::ranges::count_if(instances, unworn);
			equipManager->UnequipObject(&a_borrower, worn->armor, worn->extra, 1, nullptr, false, false, false, true);
			instances = InstancesOf(a_borrower);  // read again after the unequip
			if (std::ranges::count_if(instances, unworn) != before + 1) {
				return false;  // it would not come off
			}
		}
		const auto found = std::ranges::find_if(instances, unworn);
		if (found == instances.end() || !Move(a_borrower, a_to, *found, a_reason)) {
			if (a_worn) {
				PutOn(a_borrower, a_item, false);
			}
			return false;
		}
		g_loans.erase(std::ranges::find_if(g_loans, lent));
		LogMove(a_log, a_item, a_borrower);
		return true;
	}

	// --- Co-save --------------------------------------------------------------
	//
	// Contract: SKSE calls Save, Load and Revert on the game thread. The items' values go through
	// Storage::WriteItem and ReadItem.

	using Storage::ReadItem;
	using Storage::WriteItem;

	void SaveLoans(SKSE::SerializationInterface& a_intfc)
	{
		bool written = a_intfc.OpenRecord(kLoansRecord, kLoansVersion) && a_intfc.WriteRecordData(static_cast<std::uint32_t>(g_loans.size()));
		for (const auto& loan : g_loans) {
			written = written && a_intfc.WriteRecordData(loan.actor) && WriteItem(a_intfc, loan.item, true);
		}
		if (!written) {
			logger::error("Could not write the co-save record of the items on loan from the Wardrobe's storage");
		}
	}

	// A loan whose actor or item is of a plugin not loaded now is dropped, with a log line: the
	// item stays with that actor.
	void LoadLoans(SKSE::SerializationInterface& a_intfc)
	{
		std::uint32_t count = 0;
		if (a_intfc.ReadRecordData(count) != sizeof(count)) {
			logger::error("Could not read the co-save record of the items on loan from the Wardrobe's storage");
			return;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			Loan loan;
			bool resolved = false;
			if (a_intfc.ReadRecordData(loan.actor) != sizeof(loan.actor) || !ReadItem(a_intfc, loan.item, true, resolved)) {
				logger::error("Co-save record LOAN ends early; {} of {} loan(s) read", i, count);
				return;
			}
			if (resolved && a_intfc.ResolveFormID(loan.actor, loan.actor)) {
				g_loans.push_back(std::move(loan));
			} else {
				logger::warn("Storage: a loan of armor {:08X} to {:08X} names a plugin not loaded; it is dropped", loan.item.item, loan.actor);
			}
		}
	}

	void SaveOwned(SKSE::SerializationInterface& a_intfc)
	{
		bool written = a_intfc.OpenRecord(kOwnedRecord, kOwnedVersion) && a_intfc.WriteRecordData(static_cast<std::uint32_t>(g_owned.size()));
		for (const auto& entry : g_owned) {
			written = written && a_intfc.WriteRecordData(entry.actor) && WriteItem(a_intfc, entry.owned.item, true) &&
			          a_intfc.WriteRecordData(static_cast<std::uint8_t>(entry.owned.worn));
		}
		if (!written) {
			logger::error("Could not write the co-save record of the own items in the Wardrobe's keeping");
		}
	}

	// An entry whose actor or item is of a plugin not loaded now is dropped, with a log line: the
	// item stays where it is.
	void LoadOwned(SKSE::SerializationInterface& a_intfc)
	{
		std::uint32_t count = 0;
		if (a_intfc.ReadRecordData(count) != sizeof(count)) {
			logger::error("Could not read the co-save record of the own items in the Wardrobe's keeping");
			return;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			OwnedEntry   entry;
			std::uint8_t worn = 0;
			bool         resolved = false;
			if (a_intfc.ReadRecordData(entry.actor) != sizeof(entry.actor) || !ReadItem(a_intfc, entry.owned.item, true, resolved) ||
				a_intfc.ReadRecordData(worn) != sizeof(worn)) {
				logger::error("Co-save record OWND ends early; {} of {} item(s) read", i, count);
				return;
			}
			entry.owned.worn = worn != 0;
			if (resolved && a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				g_owned.push_back(std::move(entry));
			} else {
				logger::warn("Storage: an item of armor {:08X} of {:08X}'s own names a plugin not loaded; it is dropped", entry.owned.item.item, entry.actor);
			}
		}
	}

	void SaveDesignations(SKSE::SerializationInterface& a_intfc)
	{
		bool written = a_intfc.OpenRecord(kDesignationsRecord, kDesignationsVersion) && a_intfc.WriteRecordData(static_cast<std::uint8_t>(g_designatedOnce)) &&
		               a_intfc.WriteRecordData(static_cast<std::uint32_t>(g_designations.size()));
		for (const auto& designation : g_designations) {
			written = written && a_intfc.WriteRecordData(designation.outfit) && WriteItem(a_intfc, designation.item, false);
		}
		if (!written) {
			logger::error("Could not write the co-save record of the outfits' designated items");
		}
	}

	void SaveRepresentatives(SKSE::SerializationInterface& a_intfc)
	{
		bool written = a_intfc.OpenRecord(kRepresentativesRecord, kRepresentativesVersion) && a_intfc.WriteRecordData(static_cast<std::uint32_t>(g_representatives.size()));
		for (const auto& entry : g_representatives) {
			written = written && a_intfc.WriteRecordData(entry.outfit) && WriteItem(a_intfc, entry.item, false);
		}
		if (!written) {
			logger::error("Could not write the co-save record of the collections' representatives");
		}
	}

	void LoadRepresentatives(SKSE::SerializationInterface& a_intfc)
	{
		std::uint32_t count = 0;
		if (a_intfc.ReadRecordData(count) != sizeof(count)) {
			logger::error("Could not read the co-save record of the collections' representatives");
			return;
		}
		for (std::uint32_t i = 0; i < count; ++i) {
			StorageRules::Designation entry;
			bool                      resolved = false;
			if (a_intfc.ReadRecordData(entry.outfit) != sizeof(entry.outfit) || !ReadItem(a_intfc, entry.item, false, resolved)) {
				logger::error("Co-save record CREP ends early; {} of {} representative(s) read", i, count);
				return;
			}
			if (resolved) {
				g_representatives.push_back(std::move(entry));
			}
		}
	}

	void LoadDesignations(SKSE::SerializationInterface& a_intfc)
	{
		std::uint8_t  once = 0;
		std::uint32_t count = 0;
		if (a_intfc.ReadRecordData(once) != sizeof(once) || a_intfc.ReadRecordData(count) != sizeof(count)) {
			logger::error("Could not read the co-save record of the outfits' designated items");
			return;
		}
		g_designatedOnce = once != 0;
		for (std::uint32_t i = 0; i < count; ++i) {
			StorageRules::Designation designation;
			bool                      resolved = false;
			if (a_intfc.ReadRecordData(designation.outfit) != sizeof(designation.outfit) || !ReadItem(a_intfc, designation.item, false, resolved)) {
				logger::error("Co-save record DSGN ends early; {} of {} designation(s) read", i, count);
				return;
			}
			if (resolved) {
				g_designations.push_back(std::move(designation));
			}
		}
	}
}

// --- API ----------------------------------------------------------------------

namespace Storage
{
	Identity IdentityOf(const RE::TESObjectARMO& a_armor, const RE::ExtraDataList* a_extra)
	{
		return ReadIdentity(a_armor, a_extra);
	}

	bool WriteItem(SKSE::SerializationInterface& a_intfc, const Identity& a_item, bool a_health)
	{
		const auto length = static_cast<std::uint16_t>(std::min<std::size_t>(a_item.name.size(), 0xFFFF));
		return a_intfc.WriteRecordData(a_item.item) && a_intfc.WriteRecordData(a_item.enchantment) && (!a_health || a_intfc.WriteRecordData(a_item.health)) &&
		       a_intfc.WriteRecordData(length) && (length == 0 || a_intfc.WriteRecordData(a_item.name.data(), length));
	}

	bool ReadItem(SKSE::SerializationInterface& a_intfc, Identity& a_item, bool a_health, bool& a_resolved)
	{
		std::uint16_t length = 0;
		if (a_intfc.ReadRecordData(a_item.item) != sizeof(a_item.item) || a_intfc.ReadRecordData(a_item.enchantment) != sizeof(a_item.enchantment) ||
			(a_health && a_intfc.ReadRecordData(a_item.health) != sizeof(a_item.health)) || a_intfc.ReadRecordData(length) != sizeof(length)) {
			return false;
		}
		a_item.name.resize(length);
		if (length != 0 && a_intfc.ReadRecordData(a_item.name.data(), length) != length) {
			return false;
		}
		a_resolved = a_intfc.ResolveFormID(a_item.item, a_item.item) && (a_item.enchantment == 0 || a_intfc.ResolveFormID(a_item.enchantment, a_item.enchantment));
		return true;
	}

	void FindLostContainer()
	{
		if (g_containerID == 0) {
			AdoptContainer();
		}
	}

	std::vector<Item> Stored()
	{
		std::vector<Item> items;
		if (auto* container = Container()) {
			for (const auto& instance : InstancesOf(*container)) {
				AddItem(items, ItemOf(instance));
			}
		}
		return items;
	}

	std::vector<Item> Candidates(RE::Actor& a_owner, const Allowed& a_allowed)
	{
		std::vector<Item>     items;
		std::vector<Identity> leftOut;  // one per item on loan left out (LentUnworn)
		const auto            owner = a_owner.GetFormID();
		const auto            instances = InstancesOf(a_owner);
		for (const auto& instance : instances) {
			if (!IsStorable(instance, a_allowed)) {
				continue;
			}
			auto       item = ItemOf(instance);
			const auto same = [&item](const Identity& a_left) { return StorageRules::SameItem(a_left, item.identity); };
			if (std::ranges::count_if(leftOut, same) < LentUnworn(owner, instances, item.identity)) {
				leftOut.push_back(item.identity);
				continue;
			}
			AddItem(items, std::move(item));
		}
		return items;
	}

	bool RefusesPlain(const Identity& a_item)
	{
		if (!StorageRules::IsPlain(a_item)) {
			return false;
		}
		const auto managed = PlainArmorManaged(Container());
		return std::ranges::find(managed, a_item.item) != managed.end();
	}

	bool Store(RE::Actor& a_owner, const Identity& a_item, const Allowed& a_allowed)
	{
		if (g_containerID != 0 && !Container()) {
			logger::error("Storage: container {:08X} was not found; nothing is stored", g_containerID);
			return false;
		}
		if (RefusesPlain(a_item)) {
			LogMove("left out by the plain limit", a_item, a_owner);
			return false;
		}
		// One that may be stored, while more of them may than are on loan to them unworn (LentUnworn).
		const auto find = [&](const std::vector<Instance>& a_instances) {
			const auto storable = [&](const Instance& a_instance) { return IsStorable(a_instance, a_allowed) && StorageRules::SameItem(IdentityOf(a_instance), a_item); };
			if (std::ranges::count_if(a_instances, storable) <= LentUnworn(a_owner.GetFormID(), a_instances, a_item)) {
				return a_instances.end();
			}
			return std::ranges::find_if(a_instances, storable);
		};
		// Every refusal is ruled out before the container is placed, so a refused request leaves
		// nothing in the save.
		if (const auto instances = InstancesOf(a_owner); find(instances) == instances.end()) {
			return false;
		}
		auto* container = Container();
		if (!container) {
			container = PlaceContainer();
		}
		if (!container) {
			return false;
		}
		const auto instances = InstancesOf(a_owner);  // read again: the container was placed since
		const auto found = find(instances);
		if (found == instances.end() || !Move(a_owner, *container, *found, RE::ITEM_REMOVE_REASON::kStoreInContainer)) {
			return false;
		}
		LogMove("stored", a_item, a_owner);
		return true;
	}

	bool Take(const Identity& a_item)
	{
		auto* container = Container();
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!container || !player) {
			return false;
		}
		const auto instances = InstancesOf(*container);
		const auto found = std::ranges::find_if(instances, [&a_item](const Instance& a_instance) { return StorageRules::SameItem(IdentityOf(a_instance), a_item); });
		if (found == instances.end() || !Move(*container, *player, *found, RE::ITEM_REMOVE_REASON::kRemove)) {
			return false;
		}
		LogMove("took", a_item, *player);
		DisownStored(a_item, 0);
		return true;
	}

	std::size_t ReturnAll()
	{
		if (g_containerID == 0) {
			return 0;
		}
		auto* container = Container();
		if (!container) {
			logger::error("Storage: container {:08X} was not found; its record is kept", g_containerID);
			return 0;
		}
		// The actors in memory with a loan or an item of their own first; ReleaseEveryone released
		// everyone it dressed.
		std::vector<RE::FormID> actors;
		for (const auto& loan : g_loans) {
			actors.push_back(loan.actor);
		}
		for (const auto& entry : g_owned) {
			actors.push_back(entry.actor);
		}
		std::ranges::sort(actors);
		const auto [last, end] = std::ranges::unique(actors);
		actors.erase(last, end);
		for (const auto id : actors) {
			if (auto* actor = RE::TESForm::LookupByID<RE::Actor>(id)) {
				Release(*actor);
			}
		}
		std::size_t moved = 0;
		for (const auto& item : Stored()) {
			for (std::size_t i = 0; i < item.count; ++i) {
				if (Take(item.identity)) {
					++moved;
				}
			}
		}
		// An item still on loan has to come back here, so the container and its record stay.
		if (!g_loans.empty()) {
			logger::error("Storage: {} item(s) are still on loan to actors not in memory after {} went back to the player; container {:08X} stays", g_loans.size(),
				moved, g_containerID);
			return moved;
		}
		// Whatever it still holds, armor or not, keeps the container and its record.
		const auto left = container->GetInventory();
		if (std::ranges::any_of(left, [](const auto& a_entry) { return a_entry.second.first > 0; })) {
			logger::error("Storage: container {:08X} still holds items after {} went back to the player; it stays", g_containerID, moved);
			return moved;
		}
		container->SetDelete(true);
		logger::info("Storage: returned {} item(s) to the player and deleted container {:08X}", moved, g_containerID);
		g_containerID = 0;
		g_owned.clear();  // nothing is left to give back
		return moved;
	}

	Keep KeepFor(std::span<const StorageRules::Wanted> a_wanted)
	{
		Keep  keep;
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || a_wanted.empty()) {
			return keep;
		}
		const auto wanted = [&a_wanted](const RE::TESObjectARMO* a_armor) {
			return std::ranges::any_of(a_wanted, [a_armor](const StorageRules::Wanted& a_piece) { return a_piece.armor == a_armor->GetFormID(); });
		};
		for (const auto& instance : InstancesOf(*player)) {
			if (wanted(instance.armor)) {
				keep.playerHas.push_back(IdentityOf(instance));
			}
		}
		std::vector<Identity> available = keep.playerHas;
		if (auto* container = Container()) {
			for (const auto& instance : InstancesOf(*container)) {
				if (wanted(instance.armor)) {
					available.push_back(IdentityOf(instance));
				}
			}
		}
		keep.needs = StorageRules::NeedsOf(a_wanted, available);
		return keep;
	}

	// The items the player may have for `a_keep`: theirs, and those of `a_stored` (the storage's now).
	std::vector<Identity> AvailableToPlayer(const Keep& a_keep, const std::vector<Instance>& a_stored)
	{
		auto available = a_keep.playerHas;
		for (const auto& instance : a_stored) {
			available.push_back(IdentityOf(instance));
		}
		return available;
	}

	bool KeptForPlayer(const Keep& a_keep, const Identity& a_item)
	{
		auto* container = Container();
		return container && !a_keep.needs.empty() && StorageRules::KeptForPlayer(a_item, a_keep.needs, AvailableToPlayer(a_keep, InstancesOf(*container)));
	}

	void Lend(RE::Actor& a_actor, std::span<const StorageRules::PieceRule> a_pieces, bool a_plainToo, const Keep* a_keep)
	{
		auto* container = Container();
		if (!container) {
			return;
		}
		for (const auto& piece : a_pieces) {
			auto offered = std::optional<Best>{};
			auto stored = InstancesOf(*container);  // read again after each move
			offered = BestFor(stored, piece);
			// The player's outfits keep the last item they need of a kind (docs/wardrobe-storage.md
			// §8.9): the best of the others, but the item the dressing was told to put on.
			if (offered && a_keep && !a_keep->needs.empty() && !offered->rank.exact) {
				const auto available = AvailableToPlayer(*a_keep, stored);
				const auto kept = [&](const Instance& a_instance) { return StorageRules::KeptForPlayer(IdentityOf(a_instance), a_keep->needs, available); };
				if (kept(stored[offered->index])) {
					logger::info("Storage: armor {:08X} stays in the storage for the player's outfits; not lent to {:08X}", piece.armor, a_actor.GetFormID());
					std::erase_if(stored, kept);
					offered = BestFor(stored, piece);
				}
			}
			// A rule only for the item the dressing was told to put on lends nothing else.
			if (!offered || (!piece.wardrobeOrder && !offered->rank.exact)) {
				continue;
			}
			const auto& instance = stored[offered->index];
			auto        item = IdentityOf(instance);
			// A plain one is never lent to an NPC, even when it is the item named: they wear their own,
			// else a copy.
			if (!StorageRules::MayLend(item, a_plainToo)) {
				continue;
			}
			const auto own = BestFor(InstancesOf(a_actor), piece);
			if (!StorageRules::ShouldLend(offered->rank, own ? std::optional{ own->rank } : std::nullopt, a_plainToo)) {
				continue;
			}
			if (!Move(*container, a_actor, instance, RE::ITEM_REMOVE_REASON::kRemove)) {
				continue;
			}
			LogMove("lent", item, a_actor);
			DisownStored(item, a_actor.GetFormID());
			g_loans.push_back({ a_actor.GetFormID(), std::move(item) });
		}
	}

	std::size_t TakeBack(RE::Actor& a_actor, const Back& a_back)
	{
		const auto id = a_actor.GetFormID();
		if (std::ranges::none_of(g_owned, [id](const OwnedEntry& a_entry) { return a_entry.actor == id; })) {
			return 0;
		}
		auto* container = Container();
		if (!container) {
			return 0;
		}
		// Their entries no loan answers stand for their items in the storage.
		std::vector<StorageRules::Owned> owned;
		for (const auto& entry : g_owned) {
			if (entry.actor == id) {
				owned.push_back(entry.owned);
			}
		}
		const auto  paired = StorageRules::PairOwned(LoansOf(id), owned);
		std::size_t count = 0;
		for (std::size_t j = 0; j < owned.size(); ++j) {
			if (paired.owned[j] || !a_back(owned[j]) || !MoveBack(a_actor, owned[j].item, *container)) {
				continue;
			}
			LogMove("took back", owned[j].item, a_actor);
			g_loans.push_back({ id, owned[j].item });  // answered by the entry again
			PutOn(a_actor, owned[j].item, false);
			++count;
		}
		return count;
	}

	void Settle(RE::Actor& a_actor)
	{
		const auto id = a_actor.GetFormID();
		if (std::ranges::none_of(g_loans, [id](const Loan& a_loan) { return a_loan.actor == id; })) {
			return;
		}
		// The loans they wear stay: each worn item answers one loan with its values.
		const auto        instances = InstancesOf(a_actor);
		std::vector<bool> claimed(instances.size(), false);
		std::vector<Loan> off;  // the loans they no longer wear
		std::erase_if(g_loans, [&](const Loan& a_loan) {
			if (a_loan.actor != id) {
				return false;
			}
			for (std::size_t i = 0; i < instances.size(); ++i) {
				if (!claimed[i] && IsWorn(instances[i]) && StorageRules::SameItem(IdentityOf(instances[i]), a_loan.item)) {
					claimed[i] = true;
					return false;
				}
			}
			off.push_back(a_loan);
			return true;
		});
		auto* container = Container();
		for (auto& loan : off) {
			const auto returned = ReturnOne(a_actor, loan.item, false, container);
			if (!returned) {
				logger::info("Storage: {:08X} no longer carries armor {:08X} lent to them; it is no longer on loan", id, loan.item.item);
				DisownGone(id, loan.item);
			} else if (!*returned) {
				g_loans.push_back(std::move(loan));  // tried again at the next dressing
			}
		}
	}

	std::size_t EndLoansGone(RE::Actor& a_actor)
	{
		const auto id = a_actor.GetFormID();
		if (std::ranges::none_of(g_loans, [id](const Loan& a_loan) { return a_loan.actor == id; })) {
			return 0;
		}
		// Each item they carry, worn or not, answers one loan with its values.
		const auto            instances = InstancesOf(a_actor);
		std::vector<bool>     claimed(instances.size(), false);
		std::vector<Identity> gone;
		std::erase_if(g_loans, [&](const Loan& a_loan) {
			if (a_loan.actor != id) {
				return false;
			}
			for (std::size_t i = 0; i < instances.size(); ++i) {
				if (!claimed[i] && StorageRules::SameItem(IdentityOf(instances[i]), a_loan.item)) {
					claimed[i] = true;
					return false;
				}
			}
			gone.push_back(a_loan.item);
			return true;
		});
		for (const auto& item : gone) {
			logger::info("Storage: {:08X} no longer carries armor {:08X} lent to them; it is no longer on loan", id, item.item);
			DisownGone(id, item);
		}
		return gone.size();
	}

	std::size_t Release(RE::Actor& a_actor)
	{
		const auto id = a_actor.GetFormID();
		if (a_actor.IsDead() && !a_actor.IsPlayerRef()) {
			ForgetDead(id);
			return 0;
		}
		std::vector<Loan> theirs;
		std::erase_if(g_loans, [&](const Loan& a_loan) {
			if (a_loan.actor != id) {
				return false;
			}
			theirs.push_back(a_loan);
			return true;
		});
		std::vector<StorageRules::Owned> owned;
		std::erase_if(g_owned, [&](const OwnedEntry& a_entry) {
			if (a_entry.actor != id) {
				return false;
			}
			owned.push_back(a_entry.owned);
			return true;
		});
		std::vector<Identity> lent;
		for (const auto& loan : theirs) {
			lent.push_back(loan.item);
		}
		const auto  paired = StorageRules::PairOwned(lent, owned);
		auto*       container = Container();
		std::size_t moved = 0;
		std::size_t kept = 0;  // the player's
		for (std::size_t i = 0; i < theirs.size(); ++i) {
			auto& loan = theirs[i];
			if (paired.loans[i]) {
				LogMove("left with its owner", loan.item, a_actor);
				continue;
			}
			// The player's items are theirs: what is on loan to them stays as it is.
			if (a_actor.IsPlayerRef()) {
				++kept;
				continue;
			}
			const auto returned = ReturnOne(a_actor, loan.item, true, container);
			if (!returned) {
				logger::info("Storage: {:08X} no longer carries armor {:08X} lent to them; it is no longer on loan", id, loan.item.item);
			} else if (*returned) {
				++moved;
			} else {
				g_loans.push_back(std::move(loan));
			}
		}
		if (kept > 0) {
			logger::info("Storage: {} item(s) on loan to the player stay with them and are no longer on loan", kept);
		}
		for (std::size_t j = 0; j < owned.size(); ++j) {
			if (paired.owned[j]) {
				continue;
			}
			// With the container out of reach the item is still in it: the entry is kept, so it is
			// theirs again once the container is.
			if (!container) {
				g_owned.push_back({ id, owned[j] });
				continue;
			}
			if (!GiveBack(a_actor, owned[j], *container)) {
				logger::info("Storage: armor {:08X} of {:08X}'s own is not in the storage as it was; it stays where it is", owned[j].item.item, id);
			}
		}
		return moved;
	}

	void ForgetDead(RE::FormID a_actor)
	{
		const auto count = std::erase_if(g_loans, [a_actor](const Loan& a_loan) { return a_loan.actor == a_actor; });
		if (count > 0) {
			logger::info("Storage: {} item(s) lent to {:08X}, who died, stay with them and are no longer on loan", count, a_actor);
		}
		std::erase_if(g_owned, [a_actor](const OwnedEntry& a_entry) { return a_entry.actor == a_actor; });
	}

	std::vector<LoanedItem> Loans()
	{
		std::vector<LoanedItem> loans;
		loans.reserve(g_loans.size());
		for (const auto& loan : g_loans) {
			loans.push_back({ .actor = loan.actor, .item = loan.item });
		}
		return loans;
	}

	bool IsLent(RE::FormID a_actor, const Identity& a_item)
	{
		return std::ranges::any_of(g_loans, [&](const Loan& a_loan) { return a_loan.actor == a_actor && StorageRules::SameItem(a_loan.item, a_item); });
	}

	bool EndPlayerLoan(const Identity& a_item)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return false;
		}
		const auto id = player->GetFormID();
		const auto found = std::ranges::find_if(g_loans, [&](const Loan& a_loan) { return a_loan.actor == id && StorageRules::SameItem(a_loan.item, a_item); });
		if (found == g_loans.end()) {
			return false;
		}
		g_loans.erase(found);
		LogMove("ended the loan of", a_item, *player);
		DisownGone(id, a_item);  // an item of their own on loan is theirs for good now
		return true;
	}

	bool TakeLoan(RE::Actor& a_borrower, const Identity& a_item, bool a_worn)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || !EndLoan(a_borrower, a_item, a_worn, *player, RE::ITEM_REMOVE_REASON::kRemove, "took from its borrower")) {
			return false;
		}
		DisownGone(a_borrower.GetFormID(), a_item);  // an item of their own is the player's now
		return true;
	}

	bool Recall(RE::Actor& a_borrower, const Identity& a_item, bool a_worn)
	{
		auto* container = Container();
		return container && EndLoan(a_borrower, a_item, a_worn, *container, RE::ITEM_REMOVE_REASON::kStoreInContainer, "recalled from its borrower");
	}

	std::optional<Identity> Designated(std::uint32_t a_outfit, RE::FormID a_armor)
	{
		const auto found = std::ranges::find_if(g_designations, [&](const StorageRules::Designation& a_designation) {
			return a_designation.outfit == a_outfit && a_designation.item.item == a_armor;
		});
		return found != g_designations.end() ? std::optional{ found->item } : std::nullopt;
	}

	std::vector<Identity> Designations(std::uint32_t a_outfit)
	{
		std::vector<Identity> items;
		for (const auto& designation : g_designations) {
			if (designation.outfit == a_outfit) {
				items.push_back(designation.item);
			}
		}
		return items;
	}

	void KeepDesignations(std::uint32_t a_outfit, std::span<RE::TESObjectARMO* const> a_pieces)
	{
		std::erase_if(g_designations, [&](const StorageRules::Designation& a_designation) {
			return a_designation.outfit == a_outfit &&
			       std::ranges::none_of(a_pieces, [&](const RE::TESObjectARMO* a_piece) { return a_piece && a_piece->GetFormID() == a_designation.item.item; });
		});
	}

	std::size_t KeepHeldDesignations(const std::function<bool(std::uint32_t, RE::FormID)>& a_holds)
	{
		return std::erase_if(g_designations, [&a_holds](const StorageRules::Designation& a_designation) { return !a_holds(a_designation.outfit, a_designation.item.item); });
	}

	std::vector<Identity> Representatives(std::uint32_t a_chest)
	{
		std::vector<Identity> kinds;
		for (const auto& entry : g_representatives) {
			if (entry.outfit == a_chest) {
				kinds.push_back(entry.item);
			}
		}
		return kinds;
	}

	bool Represent(std::uint32_t a_chest, RE::FormID a_armor, const std::optional<Identity>& a_kind)
	{
		const auto              same = [&](const StorageRules::Designation& a_entry) { return a_entry.outfit == a_chest && a_entry.item.item == a_armor; };
		const auto              found = std::ranges::find_if(g_representatives, same);
		const auto              before = found != g_representatives.end() ? std::optional{ found->item } : std::nullopt;
		std::optional<Identity> kind;
		if (a_kind) {
			kind = StorageRules::KindOf(*a_kind);
			kind->item = a_armor;
		}
		if (before == kind) {
			return false;
		}
		std::erase_if(g_representatives, same);
		if (kind) {
			g_representatives.push_back({ .outfit = a_chest, .item = *kind });
			logger::info("Storage: collection {} shows armor {:08X} with enchantment {:08X} (name \"{}\")", a_chest, a_armor, kind->enchantment, kind->name);
		} else {
			logger::info("Storage: collection {} shows armor {:08X} as its items come", a_chest, a_armor);
		}
		return true;
	}

	void KeepRepresentatives(std::uint32_t a_chest, std::span<RE::TESObjectARMO* const> a_pieces)
	{
		std::erase_if(g_representatives, [&](const StorageRules::Designation& a_entry) {
			return a_entry.outfit == a_chest && std::ranges::none_of(a_pieces, [&](const RE::TESObjectARMO* a_piece) { return a_piece && a_piece->GetFormID() == a_entry.item.item; });
		});
	}

	std::size_t KeepHeldRepresentatives(const std::function<bool(std::uint32_t, RE::FormID)>& a_holds)
	{
		return std::erase_if(g_representatives, [&a_holds](const StorageRules::Designation& a_entry) { return !a_holds(a_entry.outfit, a_entry.item.item); });
	}

	std::size_t Undesignate(std::uint32_t a_outfit, std::span<const RE::FormID> a_armors)
	{
		return std::erase_if(g_designations, [&](const StorageRules::Designation& a_designation) {
			if (a_designation.outfit != a_outfit || std::ranges::find(a_armors, a_designation.item.item) == a_armors.end()) {
				return false;
			}
			logger::info("Storage: outfit {} no longer wears armor {:08X} with enchantment {:08X} (name \"{}\") as designated, by the user's choice at an update",
				a_designation.outfit, a_designation.item.item, a_designation.item.enchantment, a_designation.item.name);
			return true;
		});
	}

	bool DesignatedOnce()
	{
		return g_designatedOnce;
	}

	void AddFirstDesignations(std::span<const StorageRules::Designation> a_worn)
	{
		const auto added = StorageRules::FirstDesignations(a_worn, g_designations);
		for (const auto& designation : added) {
			logger::info("Storage: outfit {} wears armor {:08X} with enchantment {:08X} (name \"{}\") as designated", designation.outfit, designation.item.item,
				designation.item.enchantment, designation.item.name);
		}
		g_designations.insert(g_designations.end(), added.begin(), added.end());
		g_designatedOnce = true;
		logger::info("Storage: the first designations of this save: {} of {} worn player-enchanted item(s)", added.size(), a_worn.size());
	}

	std::vector<std::optional<SavedItem>> SavedItems(RE::Actor& a_owner, std::span<RE::TESObjectARMO* const> a_armor, bool a_giving, const Allowed& a_allowed,
		const Allowed& a_replaceable, std::span<const std::optional<WantedItem>> a_items)
	{
		const auto                            instances = InstancesOf(a_owner);
		const auto                            owner = a_owner.GetFormID();
		const auto                            plainManaged = PlainArmorManaged(Container());
		std::vector<std::optional<SavedItem>> items;
		items.reserve(a_armor.size());
		for (std::size_t i = 0; i < a_armor.size(); ++i) {
			const auto* armor = a_armor[i];
			const auto* wanted = i < a_items.size() && a_items[i] ? &*a_items[i] : nullptr;
			const auto* instance = armor ? (wanted ? ItemWithValues(instances, *armor, *wanted) : RowItem(instances, *armor, a_giving, a_allowed)) : nullptr;
			if (!instance) {
				items.emplace_back();
				continue;
			}
			SavedItem  saved{ .item = IdentityOf(*instance) };
			const bool worn = IsWorn(*instance);
			if (IsStorable(*instance, a_allowed, worn)) {
				const bool replaceable = worn && a_replaceable && a_replaceable(*instance->armor, instance->extra);
				const bool limited = std::ranges::find(plainManaged, saved.item.item) != plainManaged.end();
				saved.move = StorageRules::OnSave(saved.item, worn, replaceable, IsLent(owner, saved.item), limited);
			}
			items.push_back(std::move(saved));
		}
		return items;
	}

	bool KeepSaved(RE::Actor& a_owner, const SavedItem& a_saved, const Allowed& a_allowed)
	{
		using StorageRules::SaveMove;
		if (a_saved.move == SaveMove::kStore) {
			if (!Store(a_owner, a_saved.item, a_allowed)) {
				return false;
			}
			AddOwned(a_owner, a_saved.item, false);
			return true;
		}
		if (a_saved.move != SaveMove::kKeepOnLoan) {
			return false;
		}
		// A plain item an NPC wears stays theirs, as none is lent to an NPC (StorageRules::MayLend),
		// and the player's is under the plain limit.
		if (StorageRules::IsPlain(a_saved.item) && (!a_owner.IsPlayerRef() || RefusesPlain(a_saved.item))) {
			return false;
		}
		if (g_containerID != 0 && !Container()) {
			logger::error("Storage: container {:08X} was not found; nothing is kept on loan", g_containerID);
			return false;
		}
		// Every refusal is ruled out before the container is placed, as in Store.
		const auto owner = a_owner.GetFormID();
		const auto instances = InstancesOf(a_owner);
		const bool wears = std::ranges::any_of(instances, [&](const Instance& a_instance) {
			return IsStorable(a_instance, a_allowed, true) && StorageRules::SameItem(IdentityOf(a_instance), a_saved.item);
		});
		// Not replaceable: the move asked for keeps it on, so no copy was to replace it.
		if (!wears || StorageRules::OnSave(a_saved.item, true, false, IsLent(owner, a_saved.item), false) != SaveMove::kKeepOnLoan) {
			return false;
		}
		const auto* container = Container();
		if (!container) {
			container = PlaceContainer();
		}
		if (!container) {
			return false;
		}
		g_loans.push_back({ owner, a_saved.item });
		LogMove("kept on loan", a_saved.item, a_owner);
		AddOwned(a_owner, a_saved.item, true);
		return true;
	}

	bool StoreReplaced(RE::Actor& a_owner, const Identity& a_item, const Allowed& a_allowed)
	{
		if (!Store(a_owner, a_item, a_allowed)) {
			return false;
		}
		AddOwned(a_owner, a_item, true);
		return true;
	}

	std::size_t Designate(std::span<const StorageRules::Designation> a_saved)
	{
		const auto added = StorageRules::FirstDesignations(a_saved, g_designations);
		for (const auto& designation : added) {
			logger::info("Storage: outfit {} wears armor {:08X} with enchantment {:08X} (name \"{}\") as designated by a save", designation.outfit,
				designation.item.item, designation.item.enchantment, designation.item.name);
		}
		g_designations.insert(g_designations.end(), added.begin(), added.end());
		return added.size();
	}

	void Save(SKSE::SerializationInterface& a_intfc)
	{
		if (g_containerID != 0 && (!a_intfc.OpenRecord(kRecord, kVersion) || !a_intfc.WriteRecordData(g_containerID))) {
			logger::error("Could not write the co-save record of the Wardrobe's storage");
		}
		if (!g_loans.empty()) {
			SaveLoans(a_intfc);
		}
		if (!g_owned.empty()) {
			SaveOwned(a_intfc);
		}
		// A save may designate an item before the first designations ran (Designate).
		if (g_designatedOnce || !g_designations.empty()) {
			SaveDesignations(a_intfc);
		}
		if (!g_representatives.empty()) {
			SaveRepresentatives(a_intfc);
		}
	}

	bool Load(SKSE::SerializationInterface& a_intfc, std::uint32_t a_type, std::uint32_t a_version)
	{
		if (a_type == kLoansRecord) {
			if (a_version != kLoansVersion) {
				logger::warn("Co-save record LOAN version {} is not {}; no item is on loan from the Wardrobe's storage", a_version, kLoansVersion);
				return true;
			}
			LoadLoans(a_intfc);
			return true;
		}
		if (a_type == kOwnedRecord) {
			if (a_version != kOwnedVersion) {
				logger::warn("Co-save record OWND version {} is not {}; nobody gets an item of their own back from the Wardrobe's storage", a_version,
					kOwnedVersion);
				return true;
			}
			LoadOwned(a_intfc);
			return true;
		}
		if (a_type == kDesignationsRecord) {
			if (a_version != kDesignationsVersion) {
				logger::warn("Co-save record DSGN version {} is not {}; no outfit has a designated item", a_version, kDesignationsVersion);
				return true;
			}
			LoadDesignations(a_intfc);
			return true;
		}
		if (a_type == kRepresentativesRecord) {
			if (a_version != kRepresentativesVersion) {
				logger::warn("Co-save record CREP version {} is not {}; no collection has a representative", a_version, kRepresentativesVersion);
				return true;
			}
			LoadRepresentatives(a_intfc);
			return true;
		}
		if (a_type != kRecord) {
			return false;
		}
		if (a_version != kVersion) {
			// The record itself cannot be kept: the next save writes this build's, naming no container.
			logger::warn("Co-save record STOR version {} is not {}; the stored items are out of reach and nothing is stored", a_version, kVersion);
			g_unreadable = true;
			return true;
		}
		RE::FormID id = 0;
		if (a_intfc.ReadRecordData(id) != sizeof(id)) {
			logger::error("Could not read the co-save record of the Wardrobe's storage");
			return true;
		}
		// The container is a reference made in game (FF......): its FormID is the save's own,
		// with no plugin to resolve it by.
		if (id < kMadeInGame) {
			logger::error("Storage: the recorded container {:08X} is not a reference made in game; it is not used", id);
			return true;
		}
		g_containerID = id;
		// Logged from a task: the references of the save are not all there yet.
		SKSE::GetTaskInterface()->AddTask(LogContainer);
		return true;
	}

	void Revert()
	{
		g_containerID = 0;
		g_adoptionTried = false;
		g_unreadable = false;
		g_loans.clear();
		g_owned.clear();
		g_designations.clear();
		g_designatedOnce = false;
		g_representatives.clear();
	}
}
