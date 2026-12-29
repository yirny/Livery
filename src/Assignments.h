// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Dressing.h"
#include "OutfitRows.h"
#include "Situations.h"
#include "Storage.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Who Livery dresses in what (docs/design.md §2, §5, §7): kept in the SKSE co-save, put
// back on when another mod took a piece off, released when an NPC dies. The capture
// window assigns and releases; F8 releases everyone (the uninstall step); the trade-menu
// filter (TradeFilter) asks which copies to hide; the situation poll (Situations) asks
// who has situation outfits and redresses them.
namespace Assignments
{
	// Contract: call once from SKSEPluginLoad.
	void RegisterCoSave();

	// Contract: call once at kDataLoaded.
	void RegisterSinks();

	// Whether the hotkey gives Full management on an NPC, asked at each dressing of one assigned
	// by hand: only then does it borrow items from the Wardrobe's storage
	// (docs/wardrobe-storage.md §8), as the player may unless they dress from their inventory only.
	// Contract: call once at kDataLoaded, before any dressing; `a_check` runs on the game thread.
	void SetMayBorrow(bool (*a_check)(RE::Actor&));

	// Before the first dressing by the Wardrobe storage's order in this save, once: the
	// player-enchanted items Livery has on actors in memory as pieces of a Wardrobe outfit become
	// that outfit's designated items (Storage::AddFirstDesignations). Nothing once it ran for the
	// save. Every such dressing asks for it first; the load asks too.
	// Contract: game thread.
	void DesignateWornOnce();

	// The uninstall step: ends every assignment, as Unassign does for one actor, Livery's
	// copies deleted, the items the Wardrobe's storage lent them returned to it. Actors not in
	// memory keep their locks and copies. Shows a HUD message.
	// Contract: game thread; a save is loaded and no preview is on (the capture window is closed).
	void ReleaseEveryone();

	// Gives their Default, worn wherever no situation applies, library outfit `a_outfit` with
	// all its items (OutfitRows::Give; a base drops the Default's pieces), or with `a_outfit` 0
	// makes `a_armor` the Default's pieces (OutfitRows::GivePieces: every base leaves the
	// Default). Then dresses them for their situations now: in that row, kept on and an NPC
	// locked, or in a situation outfit they have. A library outfit is read from the library; its
	// pieces not in `a_armor` stay out of this dressing only (pieces that could not be moved to
	// them). NPCs get the pieces they lack, the player only when the settings allow it. Their own
	// pieces that come off are noted and go back on at release. The log has the result; the HUD
	// has a message only when they were not dressed.
	// Returns whether they were dressed: false while the Default waits under a situation outfit.
	// `a_items` go on first for their armor in this dressing only (the Dress page's ticked items,
	// docs/wardrobe-storage.md §8.3).
	// Contract: game thread; no preview is on (OutfitPreview::End ran).
	bool Assign(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_armor, std::uint32_t a_outfit, const std::vector<StorageRules::Identity>& a_items = {});

	// What the capture window changes for one actor (docs/situation-management-ui.md §1): the
	// rows that get library outfit `outfit` (OutfitRows::Give) and those that lose it
	// (OutfitRows::Take), each a situation or kDefault. Every row reads its outfit from the
	// library each time it goes on.
	struct Changes
	{
		std::uint32_t                      outfit = 0;
		std::vector<Situations::Situation> assign;
		std::vector<Situations::Situation> remove;
		std::vector<RE::TESObjectARMO*>    leaveOut;  // stays out of this dressing only (pieces that could not be moved to them)
		// The armor `outfit` leaves off on the rows in `assign` from now on
		// (OutfitRows::Exclusion); empty wears all its items.
		std::vector<RE::FormID> excluded;
		// The items that go on first for their armor in this dressing only, their tempering too
		// (the Dress page's ticked items, docs/wardrobe-storage.md §8.3).
		std::vector<StorageRules::Identity> items;
	};

	// Makes every change, then dresses them once, anew, for their situations now, so an
	// outfit whose pieces changed goes on even for the situation they already wear; a random
	// row in `assign` worn now wears `outfit` as its pick. The Dress page's adjustment made for
	// a row in `assign` goes. Into another situation, its Unequip weapons as WearFor's. Shows
	// one HUD message. Several changes (a base and a layer the Wardrobe page's Wear Now gives
	// together) are made in turn before that one dressing, the message naming each.
	// Contract: game thread; no preview is on (OutfitPreview::End ran); no row is in both lists of
	// one change; at most one change gives a base and one a layer.
	void Change(RE::Actor& a_actor, const Changes& a_changes);
	void Change(RE::Actor& a_actor, std::span<const Changes> a_changes);

	// --- An NPC whose 3D is not loaded (docs/target-switching.md §7) ---
	// The window's writes for them change their rows only: nothing is put on them and nothing
	// moves to them. The record waits for a dressing (MarkPending): once their 3D is loaded and
	// the window closed, the situation poll dresses them anew for their situations then, even in
	// what they wore (WearFor), the pieces they lack added as copies.

	// Assign's rows without the dressing, with a HUD message that says when it comes.
	// Contract: game thread; their 3D is not loaded.
	void AssignAway(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_armor, std::uint32_t a_outfit);

	// Change's rows without the dressing (`leaveOut` unused), its adjustment dropped as Change
	// drops it, with one HUD message that says when it comes.
	// Contract: game thread; their 3D is not loaded; as Change's.
	void ChangeAway(RE::Actor& a_actor, const Changes& a_changes);
	void ChangeAway(RE::Actor& a_actor, std::span<const Changes> a_changes);

	// Their next dressing runs even in what they wear: after SetRows for them, or after the
	// library outfit they wear changed. A record with nothing on them and nothing to put on ends
	// instead. Nothing for an actor Livery does not dress.
	// Contract: game thread.
	void MarkPending(RE::FormID a_actor);

	// The Dress page's temporary change to what their rows put on (docs/realtime-dress.md)
	// for an NPC whose 3D is not loaded, made for what AtDefaultOf shows, not for what they wear
	// now: from their next dressing, when that is what is due then, it wears its added items, those
	// that are loaded, over the rows' and leaves its left-off items and whatever shares a body slot
	// with an added one off; a dressing of another base, layer or row erases it. One naming no
	// item ends theirs. Kept in the co-save (record ADJS). The record waits for a dressing
	// (MarkPending); nobody is dressed here, and a group's member stays a member. Returns whether
	// it was set: false for the player, who has none, or an actor Livery does not dress.
	// Contract: game thread; their 3D is not loaded.
	bool SetAdjustmentAway(RE::FormID a_actor, const OutfitRows::Adjustment& a_adjustment);

	// The Dress page's ticks `a_ticked`, as the window leaves the actor or a save dresses them
	// (docs/realtime-dress.md), less `a_leaveOut` (the player's items that did not move to
	// them), then one dressing in what they make: their own clothes or the Default's items
	// become the Default's items, never while a base is on the Default's list; otherwise the
	// items of the outfit and the layer they wear left unticked are left off on the rows they
	// are worn for (OutfitRows::ExcludedByTicks; the player's items they cannot carry count as
	// ticked), and the rest is their adjustment (SetTicks against what the rows put on). With
	// none ticked they wear nothing for now, whatever they wore, one Livery did not dress too: an
	// adjustment made for what they wear that puts nothing on and takes everything else off
	// (OutfitRows::Adjustment::allOff), with no row, item left off or Default's item written;
	// with every ticked item in `a_leaveOut` nothing is written, and they are dressed again in
	// what they wore. A group's member keeps the rows as they are, every change in the
	// adjustment, and stays a member; the player is dressed in theirs once and keeps none but one
	// with none ticked. With `a_asWorn` (the Dress page's ticks, read off what they wear) a shield
	// Livery keeps off them (ShieldsKeptOff), unticked there with no act of the user's, counts as
	// ticked unless a ticked item has its slot (OutfitRows::WithKeptOff), and stays off; one
	// ticked by hand goes on. Without it (a member's Wardrobe ticks) the ticks are read as they are.
	// `a_items`, the real items ticked (docs/wardrobe-storage.md §8.3), go on first for their
	// armor in that dressing alone, their tempering too: a tick designates nothing, and their
	// next dressing picks by the order again.
	// Contract: game thread; no preview is on; their 3D is loaded.
	void WearTicks(RE::Actor& a_actor, std::vector<RE::TESObjectARMO*> a_ticked, const std::vector<RE::TESObjectARMO*>& a_leaveOut,
		std::vector<StorageRules::Identity> a_items = {}, bool a_asWorn = true);

	// WearTicks for an NPC whose 3D is not loaded, read against what a dressing for the Default
	// alone would put on them (AtDefaultOf; docs/target-switching.md §7): their own clothes or the
	// Default's items become the Default's items (AssignAway), never while a base is on the
	// Default's list; otherwise the unticked items of the Default's outfit and layer are left off
	// on the Default (OutfitRows::ExcludedByTicks), and the rest is their adjustment, made for
	// that dressing (SetAdjustmentAway). With none ticked that adjustment puts nothing on, as
	// WearTicks's, for one Livery did not dress too. A group's member
	// keeps the rows as they are and every change in the adjustment. Nothing moves and nobody is
	// dressed: their next dressing wears it when the Default is due with that outfit and layer.
	// Contract: game thread; their 3D is not loaded.
	void WearTicksAway(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_ticked);

	// A group's member's items of library outfit `a_outfit`, one they wear now as the base or the
	// layer, that their rows and their adjustment leave off now, as armor FormIDs (the Wardrobe
	// page's ticks of it, docs/npc-groups.md §6); with `a_away` (their 3D not loaded) of the
	// Default as a dressing for it alone would leave them (AtDefaultOf). nullopt for one who is no
	// member or does not wear it.
	// Contract: game thread.
	std::optional<std::vector<RE::FormID>> MemberLeavesOff(RE::Actor& a_actor, std::uint32_t a_outfit, bool a_away);

	// The Wardrobe page's ticks of a group's member (MemberLeavesOff's outfit): they wear it less
	// `a_excluded` for now, the rest of what they wear as it is, by WearTicks (`a_away`:
	// WearTicksAway) as the Dress page's ticks would dress them: their adjustment, their rows kept,
	// a member still. With none left to wear nothing is written (one whose 3D is loaded is dressed
	// again in what they wore): these ticks never leave them with nothing on. Nothing for one who
	// is no member or does not wear it.
	// Contract: game thread; no preview is on; `a_away` as their 3D is loaded or not.
	void WearMemberTicks(RE::Actor& a_actor, std::uint32_t a_outfit, const std::vector<RE::FormID>& a_excluded, bool a_away);

	// What a dressing wears as the picks of the random rows they wear now (Refresh): `base` for
	// the row their base is from, `layer` for the row their layer is from (0 there for a draw
	// of none). 0 and nullopt leave a row's pick as it is, or drawn as the row goes on.
	struct Picks
	{
		std::uint32_t                base = 0;
		std::optional<std::uint32_t> layer;
	};

	// the Situations page's save: their rows become `a_rows`, the Default's pieces included (the rows of
	// situations removed in situations.json stay empty). Nobody is dressed here: Refresh with the
	// returned picks dresses them for the new
	// rows, and ends the record when that leaves nothing on them and no situation row holding
	// an outfit. Returns the base the random row of their base gained first, and the layer that
	// row or the random row of their layer gained first, which that dressing wears as the rows'
	// picks; nullopt when they cannot be dressed (a HUD message says why), with nothing changed.
	// Contract: game thread.
	std::optional<Picks> SetRows(RE::Actor& a_actor, const OutfitRows::Rows& a_rows);

	// Dresses them anew for their situations now, even in the outfit they already wear, so a
	// library outfit whose pieces just changed goes on at once; a random row keeps its pick
	// while it is on the list, or with `a_picks` (SetRows, PickAnother) the rows they wear wear
	// those while they are on their lists. `a_leaveOut` stays out of this dressing only (pieces
	// that could not be moved to them); `a_items` go on first for their armor in it (Assign).
	// Into another situation, its Unequip weapons as WearFor's. Nothing for an actor Livery does
	// not dress. Shows a HUD message.
	// Contract: game thread; no preview is on (OutfitPreview::End ran).
	void Refresh(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_leaveOut, const Picks& a_picks = {}, const std::vector<StorageRules::Identity>& a_items = {},
		const std::vector<RE::FormID>& a_shieldsOn = {});

	// Library outfit `a_outfit` no longer holds armor `a_armor` (the Edit page's session ended,
	// docs/wardrobe-edit.md §5): on every actor's rows, kept rows included, it goes from the items
	// the outfit leaves off (OutfitRows::ForgetArmor). Nobody is dressed here; returns how many
	// rows changed.
	// Contract: game thread.
	std::size_t ForgetArmor(std::uint32_t a_outfit, std::span<const RE::FormID> a_armor);

	// The pieces of the player's outfits in use (docs/wardrobe-storage.md §8.8): the Default's,
	// with situations on those of the situations not removed, each random row's outfits with a
	// chance, else each row's base and layer; less the items a row leaves off (`EXCL`); each with
	// the item the outfit designates for it. Empty while they have no rows (never
	// assigned, or released); rows kept after their items left them still count.
	// Contract: game thread.
	std::vector<StorageRules::Wanted> PlayerOutfitPieces();

	// What an NPC's dressing leaves in the storage for the player's outfits in use
	// (Storage::KeepFor of PlayerOutfitPieces): the copies Livery added to the player are no items
	// of theirs, and nothing is kept while the player never borrows (Inventory only).
	// Contract: game thread; no preview on the player.
	Storage::Keep KeepForPlayer();

	// New picks for random row `a_row` while they wear for it (its outfits gone from the library
	// left out), for Refresh: when their base is from it a new pick among the bases, by the
	// selection chances (OutfitRows::Pick), the one they wear included, never one with chance 0
	// (0 when there is none); when their layer is from it a new draw (OutfitRows::DrawLayer),
	// none or the same one included. Nothing while Livery has nothing on them or the row is not random.
	// Contract: game thread.
	Picks PickAnother(RE::FormID a_actor, Situations::Situation a_row);

	// Dresses them for `a_now` when that means another base or layer than they wear: the base of
	// the first situation whose row has one to wear, else the Default's (OutfitRows::Resolve),
	// and over it the layer of the first such row that has one, else the Default's, if any
	// (OutfitRows::ResolveLayer). A random row picks as it goes on, by the outfits' selection
	// chances, and keeps the pick (a layer row a draw of none too) while it stays worn and on
	// the list. A situation's base that puts nothing on falls back to the Default's; a layer
	// with nothing loaded is passed over. An outfit that left the library (another save's row)
	// counts as not on its row (OutfitRows::WithoutGone). An assignment left with nothing on
	// them and no situation row holding an outfit ends. A record that waits for a dressing
	// (MarkPending) is dressed even in what it wears. A dressing into another situation whose
	// rules say Unequip weapons takes off what their hands hold, out of combat.
	// Returns whether they were redressed.
	// Contract: game thread; no preview is on (the poll checks).
	bool WearFor(RE::Actor& a_actor, const Situations::Applicable& a_now);

	// --- NPC groups' members (docs/npc-groups.md §6) ---
	// A member is an NPC dressed by the groups they fit, not by the user: their rows are the
	// groups' merged rows (GroupMerge), no HUD message tells of their dressings, and the first
	// change the user makes to them by hand (Assign, Change, SetRows) makes the record the
	// user's, which no group touches again.

	// Whether anyone is a member. Any thread.
	bool HasMembers();

	// The keys of the groups they are a member of, in the list's order; empty for an actor
	// assigned by hand, nullopt for one Livery does not dress. Contract: game thread.
	std::optional<std::vector<std::string>> MemberGroups(RE::FormID a_actor);

	// How many members the group with key `a_group` has among the records, for the Groups page's
	// Remove popup. Contract: game thread.
	std::size_t CountMembers(std::string_view a_group);

	// Takes off what the hands hold of everyone who wears one of `a_situations` now, while their
	// 3D is loaded and they are alive and out of combat (the player not in beast form): Unequip
	// weapons was turned on for those situations while they wore them. With `a_only`, of that
	// actor alone; with `a_except`, of everyone but that actor.
	// Contract: game thread; no preview is on.
	void UnequipWeaponsWornFor(std::span<const Situations::Situation> a_situations, RE::FormID a_only = 0, RE::FormID a_except = 0);

	// The armor of the shields among their pieces Livery keeps off them now: their situation's
	// Unequip weapons, or Nothing, took them off, and they are out of combat (docs/design.md §7
	// Switching). A dressing that keeps the situation leaves them off, and the Dress page lists
	// them unticked with no act of the user's. None for one whose shield is on.
	// Contract: game thread; no preview is on (it reads what they wear).
	std::vector<RE::FormID> ShieldsKeptOff(RE::Actor& a_actor);

	// Makes them a member of `a_groups` (not empty) with `a_rows`, the groups' merged rows with
	// the random rows' picks kept (ChoicesOf, GroupMerge::Merge), and dresses them for their
	// situations now when that means another base or layer than they wear, or one they wear
	// leaving other items off on its row now, as WearFor does (its Unequip weapons too, a new
	// member's dressing from the Default); a Default with no outfit leaves a new member in their
	// own clothes. Nothing for an actor assigned by hand. Returns whether they were redressed.
	// Contract: game thread; no preview is on; the caller checked they can be dressed (an adult
	// humanoid NPC, alive, their 3D loaded).
	bool DressMember(RE::Actor& a_actor, std::vector<std::string> a_groups, const OutfitRows::Rows& a_rows);

	// Ends a member's assignment as Unassign does, without a HUD message. Nothing, and false,
	// for an actor assigned by hand or not dressed by Livery.
	// Contract: game thread; no preview is on.
	bool ReleaseMember(RE::Actor& a_actor);

	// Whether WearFor would redress them for `a_now`: the rows it resolves to, or the base or
	// layer those rows wear, are not what they wear. Changes nothing.
	// Contract: game thread.
	bool WouldRedress(RE::Actor& a_actor, const Situations::Applicable& a_now);

	// The situations they are in now among those their rows have an outfit to wear for
	// (Situations::Evaluate); empty for an actor Livery does not dress.
	// Contract: game thread.
	Situations::Applicable SituationsNow(RE::Actor& a_actor);

	// What WearFor would put on someone with rows `a_rows` for the situations that apply to them
	// now (Situations::Evaluate): the base's row and outfit, and the layer's. A random row draws
	// here and the draw is recorded nowhere; a situation's base with no item loaded gives way to
	// the Default's. Nothing is dressed or written: Live Preview on the actor in view as a group's
	// member (docs/target-switching.md §6).
	struct Wearing
	{
		Situations::Situation                row = Situations::Situation::kDefault;  // the base's row
		std::uint32_t                        outfit = 0;                             // the base; 0 for none
		std::optional<Situations::Situation> layerRow;                               // nullopt while no row has a layer
		std::uint32_t                        layer = 0;                              // 0 for none

		bool operator==(const Wearing&) const = default;
	};
	// `a_kept`: what the preview shows now, whose random picks stay while their rows do (the base's
	// while it is a base on its row, the layer's, a draw of none too, while its row is the layer's
	// row: OutfitRows::Wears, WearsLayer); nullptr draws anew.
	// Contract: game thread. Reads no inventory, so it may run with the preview on.
	Wearing WouldPick(RE::Actor& a_actor, const OutfitRows::Rows& a_rows, const Wearing* a_kept);

	// The armor `a_wearing` puts on them: the base's items the layer leaves uncovered and the
	// layer's, or the layer over their own clothes, or over nothing for Nothing
	// (OutfitRows::kNothing); empty for their own clothes alone, or for Nothing with no layer.
	// Each outfit leaves off the items it leaves off on its row of `a_rows`, the rows WouldPick
	// read.
	// Contract: game thread; with no preview on them, which their own clothes are read without.
	std::vector<RE::TESObjectARMO*> ArmorOf(RE::Actor& a_actor, const Wearing& a_wearing, const OutfitRows::Rows& a_rows);

	// Their own clothes while Livery dresses them, what a release would leave on them: the armor
	// they wear less the copies Livery added, then their own copies it took off; nullopt for one
	// Livery does not dress, whose own clothes are what they wear. Nothing is dressed or written: a group's window lists and previews them
	// (docs/target-switching.md §6).
	// Contract: game thread; with no preview on them.
	std::optional<std::vector<RE::TESObjectARMO*>> OwnClothesOf(RE::Actor& a_actor);

	// The actors the situation poll watches: those with a situation row holding an outfit,
	// those still wearing one whose row ForgetOutfit cleared, whom their next dressing takes
	// out of it, and those waiting for a dressing (MarkPending). Contract: game thread.
	std::vector<RE::FormID> ActorsWithSituations();

	// False only while ActorsWithSituations would list nobody: the poll's thread queues no task
	// then. Any thread; no lock, allocation or log.
	bool AnyWatched();

	// The actors assigned by hand (no group's members), the player's record included, for the
	// window's target dropdown (docs/target-switching.md §3). Contract: game thread.
	std::vector<RE::FormID> ActorsAssignedByHand();

	// Who has library outfit `a_outfit`, for the capture window's Remove: each actor with
	// the rows that hold it (OutfitRows::Holds), Default first, then the situations in
	// Situations::Order(). Contract: game thread.
	struct Use
	{
		RE::FormID                         actor = 0;
		std::vector<Situations::Situation> rows;
	};
	std::vector<Use> UsesOf(std::uint32_t a_outfit);

	// Who has library outfits on situation `a_situation`'s list, for the capture window's
	// Remove Situation: each actor with how many. Contract: game thread.
	struct Holder
	{
		RE::FormID  actor = 0;
		std::size_t outfits = 0;
	};
	std::vector<Holder> HoldersOf(Situations::Situation a_situation);

	// The outfit has left the library: it leaves every row (OutfitRows::Take), so an outfit
	// hidden behind a `chosen` that was it is not worn. A Default this leaves wearing nothing
	// gets `a_pieces`, the outfit's loaded pieces read before Library::Remove, as its pieces,
	// unless it was a layer (`a_layer`, read before Library::Remove too); a Default's base worn
	// from it stays on. An NPC group's member gets no pieces: their Default with no outfit is
	// their own clothes, and a Default's base worn from it goes. An assignment left with nothing
	// on them and no situation row holding an outfit ends. Nobody is redressed here; returns the
	// actors wearing it for a situation now or as a layer, and the members wearing it as their
	// Default, whom WearFor takes out of it (the actors not in memory at their next situation
	// change, or as they load).
	// Contract: game thread.
	std::vector<RE::FormID> ForgetOutfit(std::uint32_t a_outfit, const std::vector<RE::TESObjectARMO*>& a_pieces, bool a_layer);

	// The situation has left situations.json (SituationStore::Remove): every actor's row for
	// it is cleared, so a restore brings it back empty. An assignment left with nothing on
	// them and no situation row holding an outfit ends. Nobody is redressed here; returns the
	// actors wearing it now, whom WearFor takes out of it (the actors not in memory at their
	// next situation change).
	// Contract: game thread; not kDefault.
	std::vector<RE::FormID> ForgetSituation(Situations::Situation a_situation);

	// Ends their assignment, situation choices included: Livery's locks and copies go,
	// their own pieces it took off go back on. Nothing for an actor Livery does not dress.
	// Shows a HUD message.
	// Contract: game thread; no preview is on.
	void Unassign(RE::Actor& a_actor);

	// What Livery has chosen for them, for the window's rows, summary line and piece headings.
	struct Choices
	{
		bool                    dressed = false;                         // Livery has pieces on them now, or keeps every item off them (Nothing, `undressedForNow`)
		std::vector<RE::FormID> wornArmor;                               // the armor of those pieces
		OutfitRows::Rows        rows;                                    // the Default with its pieces, then the situations; gone outfits included (OutfitRows::WithoutGone)
		Situations::Situation   worn = Situations::Situation::kDefault;  // the row the base they wear is for
		std::uint32_t           wornOutfit = 0;                          // the library outfit the base is from, or Nothing; 0 for none or the row's pieces
		// The row the layer over the base is from; nullopt while no row has a layer for them.
		std::optional<Situations::Situation> layerRow;
		std::uint32_t                        layer = 0;  // the layer they wear; 0 for none
		// The layer is on over their own clothes, which stay on (no row has a base for them).
		bool overOwn = false;
		// Their rows changed while their 3D was not loaded: they are dressed anew once it loads
		// (MarkPending), and until then wear what this says.
		bool pending = false;
		// The Dress page's ticks went on with none ticked (docs/realtime-dress.md): no piece is on
		// and every item is kept off for now, with `wornOutfit` and `layer` still what their rows
		// put on.
		bool undressedForNow = false;
	};

	// nullopt when Livery does not dress them. Contract: game thread.
	std::optional<Choices> ChoicesOf(RE::FormID a_actor);

	// How a dressing in what they wear now would pick each item of its library outfits
	// (docs/wardrobe-storage.md §8): the item the Dress page's row of such a piece stands for. Empty for one Livery does not dress in a library outfit.
	// Contract: game thread.
	Dressing::Rules RulesNow(RE::FormID a_actor);

	// The copies Livery added to them for what they wear now (Dressing::Piece::added): such a copy
	// is not the player's item while it is plain (Dressing::IsAddedCopy), so the Wardrobe's storage
	// never takes one and none moves to an NPC (docs/wardrobe-storage.md §3).
	// Contract: game thread.
	std::vector<Dressing::InstanceKey> AddedCopiesOf(RE::FormID a_actor);

	// Whether the item of `a_armor` they wear is a piece Livery put on them that was theirs, not
	// a copy it added: one a copy may replace at a save (docs/wardrobe-storage.md §4.1) or at
	// Manage Stored Items' Take of an item on loan to them (§6).
	// Contract: game thread.
	bool WearsOwnPiece(RE::Actor& a_actor, RE::FormID a_armor);

	// That piece (WearsOwnPiece) goes to `a_store`, which moves it away (into the storage, or to
	// the player), and a copy of its armor takes its place, picked by their outfits' order
	// (Dressing::StoreAndReplace). False, with the item still on them, for none, for the player,
	// while the preview has their locks off, or when `a_store` did not take.
	// Contract: game thread, no preview on.
	bool StoreWornPiece(RE::Actor& a_actor, RE::FormID a_armor, const std::function<bool()>& a_store);

	// What a dressing for the Default alone would leave on them, worked out without dressing
	// them: how the window shows an NPC whose 3D is not loaded (docs/target-switching.md §7). A
	// random row wears what they wear for it, else its last pick, else the first on its list;
	// nothing is drawn or recorded. Their own armor in the slots no piece of the Default takes is
	// not read: under a base they wear its pieces alone. Their adjustment made for that dressing
	// (OutfitRows::IsFor) is in it, as their next dressing would wear it (WearTicksAway).
	struct AtDefault
	{
		// ChoicesOf as that dressing would leave it: `worn` the Default, `wornArmor` the pieces it
		// puts on, `pending` as now.
		Choices choices;
		// The armor they would wear: `choices.wornArmor`, and their own clothes beside a layer over
		// them or with nothing of Livery's on them (those Livery took off back on).
		std::vector<RE::FormID> worn;
		// The copies Livery added that are none of `worn` and still plain: that dressing takes
		// them back (Dressing::Release).
		std::vector<RE::FormID> takenBack;
	};
	// nullopt when Livery does not dress them. Contract: game thread.
	std::optional<AtDefault> AtDefaultOf(RE::Actor& a_actor);

	// Forgets the keys Livery holds of items no longer on them (Dressing::InstanceKey): the preview
	// tags what they wear as it begins, which could give such a key's number to another item.
	// Nothing for an actor Livery does not dress.
	// Contract: game thread; before anything that tags an item of theirs.
	void ForgetGoneItems(RE::Actor& a_actor);

	// Takes Livery's locks off the pieces it put on an assigned NPC and off their outfit
	// copies, and holds off putting them back on, so the preview can dress them freely; the
	// assignment stays. Nothing
	// for the player, whose pieces are never locked, or for an actor without an assignment.
	// Contract: game thread; one actor at a time, ended by ResumeLocks or by a revert.
	void SuspendLocks(RE::Actor& a_actor);

	// Ends the suspension: the assigned pieces they still carry go back on, locked
	// (Dressing::PutBackOn), and their outfit copies are locked again. The actor may be gone
	// by then; the suspension ends either way.
	// Contract: game thread.
	void ResumeLocks(RE::FormID a_actor);

	// Marks the copies Livery added to an assigned NPC as items of their default outfit, so the
	// engine's trade-menu filter leaves them out (docs/design.md §3), and returns what
	// UnmarkAddedCopies takes. Nothing for the player, an actor Livery does not dress, or an NPC
	// without a default outfit.
	// Contract: game thread; UnmarkAddedCopies follows in the same call, before anything else
	// touches the inventory.
	std::vector<Dressing::InstanceKey> MarkAddedCopies(RE::Actor& a_actor);
	void                               UnmarkAddedCopies(RE::Actor& a_actor, const std::vector<Dressing::InstanceKey>& a_keys);

	// Notes that a trade, container or pickpocket menu lists this NPC's inventory. When that
	// menu closes, the pieces of their outfit the player took go on them again, items of the
	// Wardrobe outfits they wear as Livery's copies when they carry none (Dressing::Replenish);
	// other items with no copy left stay off and leave their rows. Nothing for the player or an
	// actor Livery does not dress.
	// Contract: game thread (the trade-menu filter's list fills).
	void NoteShownInMenu(RE::Actor& a_actor);

	// Whether Livery has pieces on this NPC now; false for the player, and for an NPC in their
	// own clothes whose situation rows wait for their turn. Contract: any thread.
	bool IsDressedNpc(RE::FormID a_actor);

	// Takes off the armor the engine's worn-gear pass put on this NPC that Livery keeps off
	// (Dressing::TakeOffExtras: outfit items that are none of the pieces, armor in slots the
	// outfit leaves empty as [General] UnusedSlots says); when it took any, locks their outfit
	// copies that came since (Dressing::LockOutfitCopies). When they carry none of the pieces
	// any more, their own clothes go back on instead, unless a trade or container menu lists
	// them. First, the pieces they carry but no longer wear go on again, locked
	// (Dressing::PutBackOn; a script's UnequipAll took them off), and under a layer over their
	// own clothes their outfit items go on again in the slots the layer leaves free: both as
	// the pass's call OwnOutfitGuard leaves out would put their own outfit on.
	// After any change, while the game is paused or frozen, rebuilds their model,
	// which a running game's actor update does itself. Nothing while the preview has their
	// locks off (OutfitPreview::Reapply's turn), or while another mod has them in a scene or a
	// bath (SceneMods), which dresses them again itself. Returns whether what they wear changed.
	// Contract: game thread, in the SKSE task OwnOutfitGuard queues as the pass begins.
	bool TakeOffAfterPass(RE::FormID a_actor);
}
