// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// What makes two stored items the same one, and which item may go into the Wardrobe's storage
// (docs/wardrobe-storage.md §3). The rules need no game, so the unit tests reach them;
// Storage.cpp reads the values off the inventory.
namespace StorageRules
{
	// An item by its values: no reference to the copy itself is kept, so the same item is found
	// again after it moved between inventories.
	struct Identity
	{
		std::uint32_t item = 0;         // the armor's FormID
		std::uint32_t enchantment = 0;  // the FormID of the enchantment the player gave it, 0 for none
		float         health = 1.0f;    // its tempering (ExtraHealth), 1 for none
		std::string   name;             // the name the player gave it, empty for none

		bool operator==(const Identity&) const = default;
	};

	// Tempering steps are 0.1 apart; the game's own arithmetic leaves less than this between
	// two readings of one item.
	inline bool SameHealth(float a_left, float a_right)
	{
		constexpr float kTolerance = 0.001f;
		return std::abs(a_left - a_right) < kTolerance;
	}

	inline bool SameItem(const Identity& a_left, const Identity& a_right)
	{
		return a_left.item == a_right.item && a_left.enchantment == a_right.enchantment && SameHealth(a_left.health, a_right.health) &&
		       a_left.name == a_right.name;
	}

	// An item as the game hands it out: nothing sets it apart from another of its armor.
	inline bool IsPlain(const Identity& a_item)
	{
		return a_item.enchantment == 0 && SameHealth(a_item.health, 1.0f) && a_item.name.empty();
	}

	// --- The order a piece of a Wardrobe outfit is picked by (§8) ---

	// Whether `a_item` is the item `a_designated` names: the same armor, player enchantment and
	// name. Its tempering is not compared, so an item tempered since stays the designated one.
	inline bool Designates(const Identity& a_designated, const Identity& a_item)
	{
		return a_designated.item == a_item.item && a_designated.enchantment == a_item.enchantment && a_designated.name == a_item.name;
	}

	// Where an item stands for a piece: the item a dressing was told to put on (PieceRule::exact)
	// first, then the designated item, then the more tempered.
	struct Rank
	{
		bool  designated = false;
		float health = 1.0f;
		bool  exact = false;
	};

	// Whether `a_left` comes before `a_right`. Equal ranks are no reason to change items.
	inline bool Outranks(const Rank& a_left, const Rank& a_right)
	{
		if (a_left.exact != a_right.exact) {
			return a_left.exact;
		}
		if (a_left.designated != a_right.designated) {
			return a_left.designated;
		}
		return a_left.health > a_right.health && !SameHealth(a_left.health, a_right.health);
	}

	// The item's rank for a piece whose designated item is `a_designated` (nullptr for none);
	// nullopt for an item never worn for it: one with a player enchantment the outfit does not
	// designate. An enchantment of the armor's own record is no player enchantment (Identity).
	inline std::optional<Rank> RankFor(const Identity& a_item, const Identity* a_designated)
	{
		if (a_designated && Designates(*a_designated, a_item)) {
			return Rank{ true, a_item.health };
		}
		if (a_item.enchantment != 0) {
			return std::nullopt;
		}
		return Rank{ false, a_item.health };
	}

	// Whether the storage may lend item `a_item` at all: a plain one only with `a_plainToo` (the
	// player). A plain item the Wardrobe manages is never lent to an NPC, not even the one a
	// dressing was told to put on: they wear one of their own of its armor, else a copy
	// (docs/wardrobe-storage.md §8.1).
	inline bool MayLend(const Identity& a_item, bool a_plainToo)
	{
		return a_plainToo || !IsPlain(a_item);
	}

	// Whether a dressing borrows an item ranked `a_stored` from the storage for someone whose best
	// item for the piece ranks `a_own` (nullopt: they carry none that may be worn): only one that
	// outranks theirs, and one neither designated nor tempered only with `a_plainToo` (the player;
	// an NPC wears a copy instead). The item the dressing was told to put on (exact) is lent, the
	// plain one only as MayLend allows, unless they carry one with its values.
	inline bool ShouldLend(const Rank& a_stored, const std::optional<Rank>& a_own, bool a_plainToo)
	{
		if (a_stored.exact) {
			return !a_own || !a_own->exact;
		}
		if (!a_plainToo && !a_stored.designated && !Outranks(a_stored, Rank{})) {
			return false;
		}
		return !a_own || Outranks(a_stored, *a_own);
	}

	// How one armor of a dressing is picked: by the order above, with the designated item when the
	// piece has one.
	struct PieceRule
	{
		std::uint32_t           armor = 0;
		std::optional<Identity> designated;
		// The item this dressing puts on for the piece, its tempering too: the one the Dress page
		// ticked (docs/wardrobe-storage.md §8.3), first whatever its enchantment; nullopt for none.
		std::optional<Identity> exact;
		// The other items go by the order above; false for armor of no library outfit, a rule only
		// for `exact`, whose other items keep the order of docs/design.md §2.
		bool wardrobeOrder = true;
	};

	// The item's rank for the piece `a_rule` picks: `exact` first, then as RankFor above with its
	// designated item.
	inline std::optional<Rank> RankFor(const Identity& a_item, const PieceRule& a_rule)
	{
		if (a_rule.exact && SameItem(*a_rule.exact, a_item)) {
			return Rank{ .designated = true, .health = a_item.health, .exact = true };
		}
		return RankFor(a_item, a_rule.designated ? &*a_rule.designated : nullptr);
	}

	// The item a piece is picked by (PieceRule::designated): the one the actor's row designates
	// (`a_row`, OutfitRows::DesignationOf) before the outfit's (`a_outfit`). A row's item with
	// neither a player enchantment nor a name designates none: the most tempered item without a
	// player enchantment is worn.
	inline std::optional<Identity> DesignatedFor(const std::optional<Identity>& a_row, const std::optional<Identity>& a_outfit)
	{
		if (!a_row) {
			return a_outfit;
		}
		if (a_row->enchantment == 0 && a_row->name.empty()) {
			return std::nullopt;
		}
		return a_row;
	}

	// Whether wearing `a_item` for a piece is what the outfit designates for it (`a_outfit`,
	// nullopt for none): the designated item, or with none an item with neither a player
	// enchantment nor a name. The tempering does not count (Designates).
	inline bool FollowsOutfit(const Identity& a_item, const std::optional<Identity>& a_outfit)
	{
		return a_outfit ? Designates(*a_outfit, a_item) : a_item.enchantment == 0 && a_item.name.empty();
	}

	// A piece of library outfit `outfit` that wears the item `item` designates (Designates); the
	// armor is `item.item`.
	struct Designation
	{
		std::uint32_t outfit = 0;
		Identity      item;

		friend bool operator==(const Designation&, const Designation&) = default;
	};

	// The designations the first dressing by this order in a save adds (§8): the player-enchanted
	// items `a_worn` worn then, each for the outfit it is worn for. None for a piece `a_existing`
	// already designates, and none for a piece two different items of `a_worn` would fit. A save of
	// an outfit (§4) adds its saved items so too.
	inline std::vector<Designation> FirstDesignations(std::span<const Designation> a_worn, std::span<const Designation> a_existing)
	{
		const auto samePiece = [](const Designation& a_left, const Designation& a_right) {
			return a_left.outfit == a_right.outfit && a_left.item.item == a_right.item.item;
		};
		std::vector<Designation> added;
		for (const auto& worn : a_worn) {
			if (worn.item.enchantment == 0 || std::ranges::any_of(a_existing, [&](const Designation& a_old) { return samePiece(a_old, worn); }) ||
				std::ranges::any_of(added, [&](const Designation& a_new) { return samePiece(a_new, worn); })) {
				continue;
			}
			const bool twoFit = std::ranges::any_of(a_worn, [&](const Designation& a_other) { return samePiece(a_other, worn) && !Designates(a_other.item, worn.item); });
			if (!twoFit) {
				added.push_back(worn);
			}
		}
		return added;
	}

	// --- The item dropdown (§8.7) ---

	// The kind item `a_item` is of: its armor, player enchantment and the name the player gave it,
	// its tempering left out (health 1). Two items are of one kind when one Designates the other.
	inline Identity KindOf(Identity a_item)
	{
		a_item.health = 1.0f;
		return a_item;
	}

	// Whether `a_kind` has neither a player enchantment nor a name: the dropdown's `No Player
	// Enchantment`, which a plain item and a tempered one are both of.
	inline bool IsPlainKind(const Identity& a_kind)
	{
		return a_kind.enchantment == 0 && a_kind.name.empty();
	}

	// The kinds of `a_items` (KindOf) each once, in the order first met, but the plain kind
	// (IsPlainKind), which the dropdown offers on its own entry.
	inline std::vector<Identity> KindsOf(std::span<const Identity> a_items)
	{
		std::vector<Identity> kinds;
		for (const auto& item : a_items) {
			if (!IsPlainKind(item) && std::ranges::none_of(kinds, [&item](const Identity& a_kind) { return Designates(a_kind, item); })) {
				kinds.push_back(KindOf(item));
			}
		}
		return kinds;
	}

	// The index of the most tempered of `a_items` of kind `a_kind` (Designates), the first met of
	// equals; nullopt for none.
	inline std::optional<std::size_t> BestOfKind(std::span<const Identity> a_items, const Identity& a_kind)
	{
		std::optional<std::size_t> best;
		for (std::size_t i = 0; i < a_items.size(); ++i) {
			if (Designates(a_kind, a_items[i]) && (!best || Outranks(Rank{ .health = a_items[i].health }, Rank{ .health = a_items[*best].health }))) {
				best = i;
			}
		}
		return best;
	}

	// The index of the one of `a_items` a dressing puts on for a piece whose designated item is
	// `a_designated` (as DesignatedFor gives it; nullopt for none): by RankFor, the first met of
	// equals; nullopt where none may be worn (a copy goes on, or nothing).
	inline std::optional<std::size_t> PickedFor(std::span<const Identity> a_items, const std::optional<Identity>& a_designated)
	{
		std::optional<std::size_t> best;
		std::optional<Rank>        bestRank;
		for (std::size_t i = 0; i < a_items.size(); ++i) {
			const auto rank = RankFor(a_items[i], a_designated ? &*a_designated : nullptr);
			if (rank && (!best || Outranks(*rank, *bestRank))) {
				best = i;
				bestRank = rank;
			}
		}
		return best;
	}

	// --- Items kept for the player's outfits (§8.9) ---

	// A piece of one of the player's outfits in use: its armor, and the item the outfit or their
	// row designates for it (as DesignatedFor gives it; nullopt for none).
	struct Wanted
	{
		std::uint32_t           armor = 0;
		std::optional<Identity> designated;
	};

	// What the player's outfits need of an armor: the designated kind (`kind`), or with none
	// designated, or none of it available, any item with no player enchantment (nullopt), which
	// their dressing wears in its place.
	struct Need
	{
		std::uint32_t           armor = 0;
		std::optional<Identity> kind;

		friend bool operator==(const Need&, const Need&) = default;
	};

	// Whether item `a_item` answers need `a_need`.
	inline bool Fits(const Need& a_need, const Identity& a_item)
	{
		return a_need.armor == a_item.item && (a_need.kind ? Designates(*a_need.kind, a_item) : a_item.enchantment == 0);
	}

	// The needs of `a_wanted`, each once: the designated kind while one of `a_available` (the
	// items the player may have: stored, on loan to them, theirs) is of it, else any item with no
	// player enchantment.
	inline std::vector<Need> NeedsOf(std::span<const Wanted> a_wanted, std::span<const Identity> a_available)
	{
		std::vector<Need> needs;
		for (const auto& wanted : a_wanted) {
			Need need{ .armor = wanted.armor };
			if (wanted.designated && !IsPlainKind(*wanted.designated)) {
				auto kind = KindOf(*wanted.designated);
				kind.item = wanted.armor;
				if (std::ranges::any_of(a_available, [&kind](const Identity& a_item) { return Designates(kind, a_item); })) {
					need.kind = std::move(kind);
				}
			}
			if (std::ranges::find(needs, need) == needs.end()) {
				needs.push_back(std::move(need));
			}
		}
		return needs;
	}

	// Whether item `a_item`, one of `a_available`, is the last of them a need of the player's fits:
	// a dressing of an NPC leaves it in the storage. The plain item counts as one, so a tempered
	// one may go while it is there.
	inline bool KeptForPlayer(const Identity& a_item, std::span<const Need> a_needs, std::span<const Identity> a_available)
	{
		return std::ranges::any_of(a_needs, [&](const Need& a_need) {
			return Fits(a_need, a_item) && std::ranges::count_if(a_available, [&a_need](const Identity& a_other) { return Fits(a_need, a_other); }) <= 1;
		});
	}

	// --- A save of a Wardrobe outfit (§4) ---

	// What a save does with the item a saved piece stands for.
	enum class SaveMove
	{
		kNone,        // nothing: it is the storage's already, or may not be stored
		kStore,       // it moves into the storage
		kKeepOnLoan,  // it stays on its wearer, on loan from the storage (never an NPC's plain one: Storage::KeepSaved)
		kReplace,     // it moves into the storage, and a copy of its armor goes on in its place
		kRefused,     // nothing: a plain one while the Wardrobe manages one of its armor (the plain limit)
	};

	// Whether `a_move` moves the item or keeps it on loan: neither kNone nor kRefused.
	inline bool Moves(SaveMove a_move)
	{
		return a_move != SaveMove::kNone && a_move != SaveMove::kRefused;
	}

	// For item `a_item` of its owner, worn or not: one not worn is stored and one worn stays on, on
	// loan, but a plain one worn that a copy may replace (`a_replaceable`: an NPC's own item Livery
	// put on them as a piece) is stored and replaced. Nothing for one already on loan to them
	// (`a_lent`), and a plain one is refused while the Wardrobe manages a plain item of its armor,
	// stored or on loan (`a_plainManaged`; docs/wardrobe-storage.md §3, the plain limit).
	inline SaveMove OnSave(const Identity& a_item, bool a_worn, bool a_replaceable, bool a_lent, bool a_plainManaged)
	{
		if (a_lent) {
			return SaveMove::kNone;
		}
		if (a_plainManaged && IsPlain(a_item)) {
			return SaveMove::kRefused;
		}
		if (!a_worn) {
			return SaveMove::kStore;
		}
		return a_replaceable && IsPlain(a_item) ? SaveMove::kReplace : SaveMove::kKeepOnLoan;
	}

	// Whether item `a_item`, whose move `a_move` was read before a save, goes into the storage at
	// it: what the window counts before a save (§4.1). One stored or replaced does; but a save
	// that dresses the outfit (`a_dresses`) reads the moves again after the dressing, which puts
	// the unworn items on, so one stored now stays on, on loan, unless it is a plain one on an
	// NPC (`a_npc`), which a copy replaces then; so is a plain one an NPC wears that was to stay
	// on loan, Livery's piece once the outfit is on. One the plain limit refuses stays with its
	// owner.
	inline bool GoesIntoStorage(const Identity& a_item, SaveMove a_move, bool a_dresses, bool a_npc)
	{
		if (a_move == SaveMove::kReplace) {
			return true;
		}
		if (a_dresses && a_npc && IsPlain(a_item)) {
			return Moves(a_move);
		}
		return a_move == SaveMove::kStore && !a_dresses;
	}

	// --- An NPC's release (§7) ---

	// An item of an NPC's own that a save stored or kept on loan: it is theirs again at their
	// release. `worn`: they wore it at the save, so it goes on again as it comes back from the
	// storage.
	struct Owned
	{
		Identity item;
		bool     worn = false;
	};

	// One actor's loans and the entries of their own items, paired: each entry answers at most
	// one loan with its values (SameItem), in order. An answered loan is an item of theirs on
	// loan to them; an entry no loan answers stands for an item in the storage's keeping.
	struct OwnedLoans
	{
		std::vector<bool> loans;  // one per loan: whether an entry answers it
		std::vector<bool> owned;  // one per entry: whether it answers a loan
	};

	inline OwnedLoans PairOwned(std::span<const Identity> a_loans, std::span<const Owned> a_owned)
	{
		OwnedLoans paired{ std::vector<bool>(a_loans.size(), false), std::vector<bool>(a_owned.size(), false) };
		for (std::size_t i = 0; i < a_loans.size(); ++i) {
			for (std::size_t j = 0; j < a_owned.size(); ++j) {
				if (!paired.owned[j] && SameItem(a_owned[j].item, a_loans[i])) {
					paired.loans[i] = true;
					paired.owned[j] = true;
					break;
				}
			}
		}
		return paired;
	}

	// --- The Dress page's marks (§8.3) ---

	// Items alike that one actor holds, listed once.
	struct Held
	{
		Identity    item;
		bool        worn = false;
		std::size_t count = 1;
	};

	// How many of each of `a_held`, one actor's items, stand for `a_loans`, their loans: one per
	// loan with their values (SameItem), the worn ones first, as the storage counts them
	// (LentUnworn in Storage.cpp). Items alike cannot be told apart, so the loans are counted out,
	// never marked on every item with their values.
	inline std::vector<std::size_t> LentCounts(std::span<const Held> a_held, std::span<const Identity> a_loans)
	{
		std::vector<std::size_t> lent(a_held.size(), 0);
		std::vector<bool>        used(a_loans.size(), false);
		for (const bool worn : { true, false }) {
			for (std::size_t i = 0; i < a_held.size(); ++i) {
				if (a_held[i].worn != worn) {
					continue;
				}
				for (std::size_t j = 0; j < a_loans.size() && lent[i] < a_held[i].count; ++j) {
					if (!used[j] && SameItem(a_loans[j], a_held[i].item)) {
						used[j] = true;
						++lent[i];
					}
				}
			}
		}
		return lent;
	}

	// --- The Dress page's Recently Saved (§8.5) ---

	// How many outfits Recently Saved lists.
	inline constexpr std::size_t kRecentOutfits = 3;

	// The outfits Recently Saved lists (library ids, newest first) after a save of outfit
	// `a_outfit`: it goes first, once, and those past kRecentOutfits leave.
	inline std::vector<std::uint32_t> NoteRecent(std::vector<std::uint32_t> a_recent, std::uint32_t a_outfit)
	{
		std::erase(a_recent, a_outfit);
		a_recent.insert(a_recent.begin(), a_outfit);
		if (a_recent.size() > kRecentOutfits) {
			a_recent.resize(kRecentOutfits);
		}
		return a_recent;
	}
}
