// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants - the co-save record, the container's base
//   State     - the container's reference
//   Items     - an inventory's armor one item at a time, each item's values
//   Container - found by the recorded reference, placed at the first Store
//   Moves     - one item between two inventories, checked by the counts on both sides
//   API       - Stored / Candidates / Store / Take / ReturnAll / Save / Load / Revert
//
// Co-save record STOR, version 1: the container's reference FormID. What is stored is the
// container's contents, read from the game each time: no list is kept here.
#include "PCH.h"

#include "Storage.h"

#include <algorithm>
#include <string_view>

namespace
{
	using Storage::Identity;

	// --- Constants ------------------------------------------------------------

	constexpr std::uint32_t kRecord = 'STOR';
	constexpr std::uint32_t kVersion = 1;  // the only version read

	// The container's base: MS01CIldenesWardrobe, a wardrobe that holds nothing and does not
	// respawn. ContainerBase checks both at run time, as a plugin may have changed the record.
	constexpr RE::FormID kContainerBase = 0x00020FBB;
	constexpr auto       kContainerPlugin = "Skyrim.esm"sv;

	// --- State ----------------------------------------------------------------

	// Contract: game thread only. The reference is kept as read even while the container is not
	// found, so a save never forgets where the items are, and no second container is made.
	RE::FormID g_containerID = 0;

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

	Identity IdentityOf(const Instance& a_instance)
	{
		Identity identity{ .item = a_instance.armor->GetFormID() };
		if (const auto* extra = a_instance.extra) {
			if (const auto* enchantment = extra->GetByType<RE::ExtraEnchantment>(); enchantment && enchantment->enchantment) {
				identity.enchantment = enchantment->enchantment->GetFormID();
			}
			if (const auto* health = extra->GetByType<RE::ExtraHealth>()) {
				identity.health = health->health;
			}
			identity.name = CustomNameOf(*extra);
		}
		return identity;
	}

	Storage::Item ItemOf(const Instance& a_instance)
	{
		const auto* own = a_instance.extra ? a_instance.extra->GetByType<RE::ExtraEnchantment>() : nullptr;
		return { a_instance.armor, IdentityOf(a_instance), own && own->enchantment ? own->enchantment : a_instance.armor->formEnchanting };
	}

	// The rules on the item itself (Storage::Candidates). Armor made in game (FF......) has no
	// plugin to name it by, so no outfit holds it.
	bool IsStorable(const Instance& a_instance, const Storage::Allowed& a_allowed)
	{
		if (a_instance.questItem || a_instance.armor->IsDynamicForm() || !a_allowed || !a_allowed(*a_instance.armor)) {
			return false;
		}
		auto* extra = a_instance.extra;
		return !extra || (!extra->GetWorn() && !extra->HasType<RE::ExtraHotkey>() && !extra->HasType<RE::ExtraOutfitItem>() &&
							 !extra->HasType<RE::ExtraCannotWear>() && !extra->HasQuestObjectAlias());
	}

	std::vector<Identity> IdentitiesOf(const std::vector<Storage::Item>& a_items)
	{
		std::vector<Identity> identities;
		identities.reserve(a_items.size());
		for (const auto& item : a_items) {
			identities.push_back(item.identity);
		}
		return identities;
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

	// Places the container by the player and disables it: a reference made in game stays in the
	// save wherever the player goes, and a disabled one is never drawn or reached.
	// Contract: g_containerID is 0. One recorded and not found is never replaced.
	RE::TESObjectREFR* PlaceContainer()
	{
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

	// Moves one item and tells whether it took: one item less of the armor on one side, one more
	// on the other, and one more there with the item's values. Anything else is logged.
	// Contract: `a_instance` was read from `a_from` since its inventory last changed.
	bool Move(RE::TESObjectREFR& a_from, RE::TESObjectREFR& a_to, const Instance& a_instance, RE::ITEM_REMOVE_REASON a_reason)
	{
		auto&      armor = *a_instance.armor;
		const auto item = IdentityOf(a_instance);
		const auto fromBefore = CountOf(a_from, armor);
		const auto toBefore = CountOf(a_to, armor);
		const auto sameBefore = CountSame(a_to, item);
		a_from.RemoveItem(&armor, 1, a_reason, a_instance.extra, &a_to);
		const auto fromAfter = CountOf(a_from, armor);
		const auto toAfter = CountOf(a_to, armor);
		const auto sameAfter = CountSame(a_to, item);
		const bool took = fromAfter == fromBefore - 1 && toAfter == toBefore + 1 && sameAfter == sameBefore + 1;
		if (!took) {
			logger::error("Storage: the move of armor {:08X} from {:08X} to {:08X} did not take: {} -> {} there, {} -> {} here, {} -> {} alike", armor.GetFormID(),
				a_from.GetFormID(), a_to.GetFormID(), fromBefore, fromAfter, toBefore, toAfter, sameBefore, sameAfter);
		}
		return took;
	}

	void LogMove(std::string_view a_what, const Identity& a_item, const RE::TESObjectREFR& a_other)
	{
		logger::info("Storage: {} armor {:08X} (enchantment {:08X}, tempering {:.3f}, name \"{}\"), {:08X}", a_what, a_item.item, a_item.enchantment, a_item.health,
			a_item.name, a_other.GetFormID());
	}
}

// --- API ----------------------------------------------------------------------

namespace Storage
{
	std::vector<Item> Stored()
	{
		std::vector<Item> items;
		if (auto* container = Container()) {
			for (const auto& instance : InstancesOf(*container)) {
				items.push_back(ItemOf(instance));
			}
		}
		return items;
	}

	std::vector<Item> Candidates(RE::Actor& a_owner, const Allowed& a_allowed)
	{
		const auto        stored = IdentitiesOf(Stored());
		std::vector<Item> items;
		for (const auto& instance : InstancesOf(a_owner)) {
			if (!IsStorable(instance, a_allowed)) {
				continue;
			}
			auto item = ItemOf(instance);
			if (StorageRules::IsPlain(item.identity)) {
				const bool listed = std::ranges::any_of(items, [&item](const Item& a_listed) { return StorageRules::SameItem(a_listed.identity, item.identity); });
				if (listed || !StorageRules::MayStore(item.identity, stored)) {
					continue;
				}
			}
			items.push_back(std::move(item));
		}
		return items;
	}

	bool Store(RE::Actor& a_owner, const Identity& a_item, const Allowed& a_allowed)
	{
		if (g_containerID != 0 && !Container()) {
			logger::error("Storage: container {:08X} was not found; nothing is stored", g_containerID);
			return false;
		}
		const auto find = [&](const std::vector<Instance>& a_instances) {
			return std::ranges::find_if(a_instances,
				[&](const Instance& a_instance) { return IsStorable(a_instance, a_allowed) && StorageRules::SameItem(IdentityOf(a_instance), a_item); });
		};
		// Every refusal is ruled out before the container is placed, so a refused request leaves
		// nothing in the save.
		if (!StorageRules::MayStore(a_item, IdentitiesOf(Stored()))) {
			return false;
		}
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
		std::size_t moved = 0;
		for (const auto& item : Stored()) {
			if (Take(item.identity)) {
				++moved;
			}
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
		return moved;
	}

	void Save(SKSE::SerializationInterface& a_intfc)
	{
		if (g_containerID == 0) {
			return;
		}
		if (!a_intfc.OpenRecord(kRecord, kVersion) || !a_intfc.WriteRecordData(g_containerID)) {
			logger::error("Could not write the co-save record of the Wardrobe's storage");
		}
	}

	bool Load(SKSE::SerializationInterface& a_intfc, std::uint32_t a_type, std::uint32_t a_version)
	{
		if (a_type != kRecord) {
			return false;
		}
		if (a_version != kVersion) {
			logger::warn("Co-save record STOR version {} is not {}; the stored items are out of reach", a_version, kVersion);
			return true;
		}
		RE::FormID id = 0;
		if (a_intfc.ReadRecordData(id) != sizeof(id)) {
			logger::error("Could not read the co-save record of the Wardrobe's storage");
			return true;
		}
		// The container is a reference made in game (FF......): its FormID is the save's own,
		// with no plugin to resolve it by.
		if (id < 0xFF000000) {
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
	}
}
