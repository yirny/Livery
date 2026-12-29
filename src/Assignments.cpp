// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants   - the player's reference, co-save ids
//   Records     - one assignment per actor, with its rows (OutfitRows); g_managed mirrors the
//                 NPCs for the event sinks, g_dressed those dressed (Nothing too) for OwnOutfitGuard
//   Dressing    - which rows a situation resolves to for the base and the layer and the
//                 outfits they wear (a random row's pick), and putting them on in place of
//                 those worn
//   Release     - Livery's locks and copies off, the actor's own pieces back on
//   Load, death - pieces put back on, and armor worn over them taken off, when an assigned NPC
//                 loads, or their own clothes back on when every piece is gone; outfit copies
//                 that came since locked; locks released when one dies; armor put on one in a
//                 menu, or by the engine's worn-gear pass, taken off at once; pieces taken from
//                 one in a menu replaced as it closes; none of it at a load or after the pass
//                 while another mod has them in a scene or a bath (SceneMods)
//   Co-save     - save, load (version 6; the rows of situations removed in situations.json
//                 or unknown to this version dropped, but a user's situation's kept while
//                 situations.json cannot be read),
//                 the items the rows' outfits leave off, their selection chances, the layers, the
//                 NPC groups' members, the dressings that wait for an actor's 3D and the situations'
//                 items not in the Wardrobe and the Dress page's adjustments in records of their
//                 own, revert; the Wardrobe's storage (Storage.cpp) writes and reads its own
//                 records through the same callbacks; at a load the rows and the designated
//                 items forget armor their outfits no longer hold (ForgetArmorGone)
//   Event sinks - TESObjectLoadedEvent, TESDeathEvent, TESEquipEvent (while a menu lists an
//                 inventory), MenuOpenCloseEvent (also logs menus opening or closing while
//                 the window is open), TESContainerChangedEvent (armor leaving an actor Livery
//                 dresses: the keys of what is gone forgotten)
//   API         - RegisterCoSave / RegisterSinks / SetMayBorrow / DesignateWornOnce / ReleaseEveryone / Assign / Change / AssignAway / ChangeAway / MarkPending /
//                 SetAdjustmentAway / WearTicks / WearTicksAway / RulesNow / ForgetArmor / SetRows / Refresh / PickAnother /
//                 WearFor / UnequipWeaponsWornFor / ShieldsKeptOff / HasMembers / MemberGroups / CountMembers / DressMember / ReleaseMember / WouldRedress /
//                 SituationsNow / WouldPick / ArmorOf / ActorsWithSituations / ActorsAssignedByHand / UsesOf / HoldersOf / ForgetOutfit /
//                 ForgetSituation / Unassign / ChoicesOf / AddedCopiesOf / WearsOwnPiece / StoreWornPiece / AtDefaultOf /
//                 ForgetGoneItems / SuspendLocks / ResumeLocks / MarkAddedCopies / UnmarkAddedCopies / NoteShownInMenu / IsDressedNpc /
//                 TakeOffAfterPass
#include "PCH.h"

#include "Assignments.h"

#include "CaptureWindow.h"
#include "Dressing.h"
#include "Library.h"
#include "SceneMods.h"
#include "Settings.h"
#include "SituationStore.h"
#include "SituationTable.h"
#include "Storage.h"
#include "Strings.h"

#include <algorithm>
#include <atomic>
#include <format>
#include <iterator>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	using OutfitRows::RowOf;
	using Situations::Situation;

	// --- Constants ------------------------------------------------------------

	// Skyrim.esm always loads at index 00, so the player's reference is always 0x14.
	constexpr RE::FormID kPlayerRef = 0x14;

	constexpr std::uint32_t kCoSaveID = 'LVRY';
	constexpr std::uint32_t kAssignmentsRecord = 'ASGN';
	constexpr std::uint32_t kAssignmentsVersion = 6;  // the only version read
	constexpr std::uint32_t kExclusionsRecord = 'EXCL';
	constexpr std::uint32_t kExclusionsVersion = 2;  // the only version read
	constexpr std::uint32_t kChancesRecord = 'CHNC';
	constexpr std::uint32_t kChancesVersion = 1;  // the only version read
	constexpr std::uint32_t kLayersRecord = 'LAYR';
	constexpr std::uint32_t kLayersVersion = 1;  // the only version read
	constexpr std::uint32_t kMembersRecord = 'GRPM';
	constexpr std::uint32_t kMembersVersion = 1;  // the only version read
	constexpr std::uint32_t kPendingRecord = 'PEND';
	constexpr std::uint32_t kPendingVersion = 1;  // the only version read
	constexpr std::uint32_t kAdjustmentsRecord = 'ADJS';
	constexpr std::uint32_t kAdjustmentsVersion = 2;
	constexpr std::uint32_t kAdjustmentsVersionNoAllOff = 1;  // read too: 1.3.0 to 1.3.1, without `allOff`

	// --- Records --------------------------------------------------------------

	// A row stored under the key (Situations::Name) of a situation this session does not have.
	struct KeptRow
	{
		std::string     key;
		OutfitRows::Row row;
	};

	// An actor Livery dresses: the pieces it has on them, their own pieces it took off, and
	// their rows, the Default and the situations. NPCs wear the pieces locked, and their
	// outfit copies carry a lock while they wear pieces (Dressing::LockOutfitCopies); the
	// player does not, since a locked piece cannot be taken off in the inventory menu.
	struct Assignment
	{
		RE::FormID                         actor = 0;
		std::vector<Dressing::Piece>       pieces;                      // on them now, for `worn`
		std::vector<Dressing::InstanceKey> takenOff;                    // their own copies, put back on at release
		std::vector<Dressing::InstanceKey> lockedCopies;                // their outfit copies Livery locked unworn, unlocked at release
		OutfitRows::Rows                   rows;                        // the Default, with its pieces (OutfitRows::Row::pieces), then the situations
		Situation                          worn = Situation::kDefault;  // the row the base of `pieces` is for
		std::uint32_t                      wornOutfit = 0;              // the library outfit the base is from, or Nothing; 0 for none or the row's pieces
		// The row the layer of `pieces` is from (OutfitRows::ResolveLayer); nullopt while no row
		// has a layer for them. With `layer` 0 that row drew none, which it keeps while it stays
		// the layer row, as a random row keeps its pick.
		std::optional<Situation> layerRow;
		std::uint32_t            layer = 0;  // the layer worn over the base; 0 for none
		// The layer is on over their own clothes (no row has a base for them): their other armor
		// stays on (Dressing::Dress, TakeOffExtras's `keepOthers`).
		bool overOwn = false;
		// The rows of user's situations this session does not have, as the co-save held them
		// while situations.json could not be read (SituationTable::KeepsUnknownRow), written
		// back on save; never worn or shown. Each holds something (HoldsSomething).
		std::vector<KeptRow> kept;
		// The keys of the NPC groups (GroupTable::Entry::key) whose merged rows `rows` are, in the
		// list's order; empty for an actor the user assigned by hand. A member's rows change
		// only by DressMember, and the first edit by hand makes them the user's (LeaveGroups).
		std::vector<std::string> groups;
		// Their rows changed while their 3D was not loaded (AssignAway, ChangeAway, MarkPending):
		// the poll watches them (ActorsWithSituations), and their next dressing runs even in what
		// is due (WearFor). Any dressing clears it (Wear).
		bool pending = false;
		// The Dress page's temporary change to what the rows put on (WearTicks, WearTicksAway); none while it
		// names no item (HasAdjustment). A dressing of what it was made for puts it on again, any
		// other erases it (Wear, WithAdjustment), and so does an Apply on its row (Change). An
		// added item taken from them in a menu leaves it (ForgetTaken). It keeps no record alive
		// (IsEmpty), and the player has none, but one with none ticked (`allOff`): that one leaves
		// them with nothing on for now (UndressedForNow), the player too.
		OutfitRows::Adjustment adjustment;
	};

	// Contract: game thread only.
	std::vector<Assignment> g_assignments;

	// Contract: game thread only. Draws the random rows' picks.
	std::mt19937 g_random{ std::random_device{}() };

	// Contract: the assigned NPCs, for the event sinks, and those Livery dresses (IsDressed), for
	// OwnOutfitGuard. The thread that sends TESObjectLoadedEvent and TESDeathEvent is not
	// documented, nor is the worn-gear pass's, so the sinks and the hook read only these, under
	// their lock, and the sinks queue the work as SKSE tasks. Both are sorted (SyncManaged), for
	// the sinks' binary search: TESObjectLoadedEvent comes for every reference whose 3D loads.
	std::mutex              g_managedLock;
	std::vector<RE::FormID> g_managed;
	std::vector<RE::FormID> g_dressed;

	// Whether any assignment is a group's member. Contract: written on the game thread
	// (SyncManaged), read by GroupMembers' sinks, whose thread is not documented, hence atomic.
	std::atomic<bool> g_hasMembers{ false };

	// Whether the situation poll may have someone to watch (IsWatched). Contract: written on the
	// game thread (SyncManaged), read by the poll's thread, hence atomic.
	std::atomic<bool> g_anyWatched{ false };

	// Whether Livery dresses the player (IsDressed), whom g_managed leaves out, for ContainerSink.
	// Contract: written on the game thread (SyncManaged), read by the sink, hence atomic.
	std::atomic<bool> g_playerDressed{ false };

	// Contract: game thread only. The NPC whose locks are off for the preview, or 0.
	RE::FormID g_suspended = 0;

	// Whether the hotkey gives Full management on an NPC (SetMayBorrow); nullptr lends nobody but
	// the player. Contract: set once before the first dressing, read on the game thread.
	bool (*g_mayBorrow)(RE::Actor&) = nullptr;

	// The assigned NPC whose inventory the open trade, container or pickpocket menu lists, or
	// 0. Contract: written on the game thread (NoteShownInMenu), taken by MenuSink, whose
	// thread is not documented, hence atomic.
	std::atomic<RE::FormID> g_shownInMenu{ 0 };

	Assignment* FindAssignment(RE::FormID a_actor)
	{
		const auto found = std::ranges::find(g_assignments, a_actor, &Assignment::actor);
		return found != g_assignments.end() ? &*found : nullptr;
	}

	// Contract: the pointer goes stale at the next change of g_assignments.
	Assignment& FindOrAddAssignment(RE::FormID a_actor)
	{
		if (auto* found = FindAssignment(a_actor)) {
			return *found;
		}
		return g_assignments.emplace_back(Assignment{ .actor = a_actor });
	}

	bool HasSituations(const Assignment& a_assignment)
	{
		return std::ranges::any_of(Situations::Order(), [&a_assignment](Situation a_situation) { return OutfitRows::HoldsAny(a_assignment.rows[RowOf(a_situation)]); });
	}

	// A row keeps the record while it holds an outfit, even one that puts nothing on (none of
	// its items loaded), or is random with nothing on its list yet, so the window shows the row
	// as the user left it.
	bool HoldsSomething(const OutfitRows::Row& a_row)
	{
		return a_row.random || OutfitRows::HoldsAny(a_row);
	}

	// Whether their base is Nothing (OutfitRows::kNothing): Livery keeps every item off them, so
	// they are dressed with no piece on, or with a layer's pieces only.
	bool WearsNothing(const Assignment& a_assignment)
	{
		return a_assignment.wornOutfit == OutfitRows::kNothing;
	}

	// Whether the Dress page's ticks left them with nothing on for now (docs/realtime-dress.md):
	// a dressing of what they wear went on with none ticked (OutfitRows::LeavesAllOff), so no
	// piece is on and Livery keeps every item off them, as under Nothing, with their base still
	// the row's. It ends as their adjustment does.
	// Contract: never while their rows wait for a dressing (`pending`): an adjustment written for an
	// NPC whose 3D is not loaded (WearTicksAway) has put nothing on yet, and the take-offs at their
	// 3D load would run ahead of the dressing that notes what it takes off.
	bool UndressedForNow(const Assignment& a_assignment)
	{
		return a_assignment.pieces.empty() && !a_assignment.pending &&
		       OutfitRows::LeavesAllOff(a_assignment.adjustment, a_assignment.worn, a_assignment.wornOutfit, a_assignment.layerRow, a_assignment.layer);
	}

	// Whether Livery keeps every item off them but its pieces: Nothing as the base, or nothing on
	// for now.
	bool KeepsAllOff(const Assignment& a_assignment)
	{
		return WearsNothing(a_assignment) || UndressedForNow(a_assignment);
	}

	// Whether Livery dresses them: pieces on them, or every item kept off (KeepsAllOff).
	bool IsDressed(const Assignment& a_assignment)
	{
		return !a_assignment.pieces.empty() || KeepsAllOff(a_assignment);
	}

	// What their dressing does with the armor outside its pieces.
	Dressing::Others OthersOf(const Assignment& a_assignment)
	{
		if (a_assignment.overOwn) {
			return Dressing::Others::kKeep;
		}
		return KeepsAllOff(a_assignment) ? Dressing::Others::kTakeOffAll : Dressing::Others::kTakeOff;
	}

	// An assignment that does not dress the actor and with no row, kept ones included, holding
	// something is no assignment: they keep what they wear. One in Nothing, or with nothing on for
	// now, stays until a dressing puts their clothes back on and unlocks their outfit copies; so
	// does one whose adjustment with none ticked waits for its dressing (WearTicksAway), which may
	// have no row.
	// Contract: every record dropped as empty goes through this test (DropIfEmpty, the
	// co-save load, ForgetOutfit, ForgetSituation).
	bool IsEmpty(const Assignment& a_assignment)
	{
		return !IsDressed(a_assignment) && !a_assignment.adjustment.allOff && a_assignment.kept.empty() && std::ranges::none_of(a_assignment.rows, HoldsSomething);
	}

	void DropIfEmpty(RE::FormID a_actor)
	{
		std::erase_if(g_assignments, [a_actor](const Assignment& a_assignment) { return a_assignment.actor == a_actor && IsEmpty(a_assignment); });
	}

	// Whether the situation poll may have to dress them: everyone ActorsWithSituations lists,
	// and whoever holds an outfit on a row other than the Default, whatever the situations'
	// order is now, so no change of situations.json has to be followed here.
	// Contract: never false for an actor ActorsWithSituations lists; the poll sleeps on it.
	bool IsWatched(const Assignment& a_assignment)
	{
		const auto defaultRow = RowOf(Situation::kDefault);
		for (std::size_t row = 0; row < a_assignment.rows.size(); ++row) {
			if (row != defaultRow && OutfitRows::HoldsAny(a_assignment.rows[row])) {
				return true;
			}
		}
		const bool situationLayer = a_assignment.layerRow && *a_assignment.layerRow != Situation::kDefault;
		const bool layerGone = a_assignment.layer != 0 && !Library::Find(a_assignment.layer);
		return a_assignment.worn != Situation::kDefault || situationLayer || layerGone || a_assignment.pending;
	}

	// Contract: game thread, after every change of g_assignments, each dressing (Redress)
	// included, since it can leave an assignment with pieces or with none, or change whether
	// the poll watches them (IsWatched). The player is left out of the two lists: nothing is
	// put back on them when they load.
	void SyncManaged()
	{
		g_anyWatched = std::ranges::any_of(g_assignments, IsWatched);
		g_playerDressed = std::ranges::any_of(g_assignments, [](const Assignment& a_assignment) { return a_assignment.actor == kPlayerRef && IsDressed(a_assignment); });
		std::lock_guard lock{ g_managedLock };
		g_managed.clear();
		g_dressed.clear();
		g_hasMembers = std::ranges::any_of(g_assignments, [](const Assignment& a_assignment) { return !a_assignment.groups.empty(); });
		for (const auto& assignment : g_assignments) {
			if (assignment.actor == kPlayerRef) {
				continue;
			}
			g_managed.push_back(assignment.actor);
			if (IsDressed(assignment)) {
				g_dressed.push_back(assignment.actor);
			}
		}
		std::ranges::sort(g_managed);
		std::ranges::sort(g_dressed);
	}

	// The user edits a member's rows by hand: they are the user's from here, and no group
	// dresses or releases them again. Returns whether they were a member.
	// Contract: SyncManaged follows when this returns true.
	bool LeaveGroups(Assignment& a_assignment)
	{
		if (a_assignment.groups.empty()) {
			return false;
		}
		a_assignment.groups.clear();
		logger::info("{:08X} is no longer dressed by NPC groups: assigned by hand", a_assignment.actor);
		return true;
	}

	// A member whose reference was made during play is not written to the co-save: its FormID
	// may be another reference's in the next session, and its group dresses it again when it
	// loads.
	bool IsStored(const Assignment& a_assignment)
	{
		// A reference made during play (a leveled spawn) has a FormID from here up.
		constexpr RE::FormID kFirstDynamicForm = 0xFF000000;
		return a_assignment.groups.empty() || a_assignment.actor < kFirstDynamicForm;
	}

	bool IsManaged(RE::FormID a_actor)
	{
		std::lock_guard lock{ g_managedLock };
		return std::ranges::binary_search(g_managed, a_actor);
	}

	// NotifyAlways shows the message whatever Show notifications says: for Release everyone,
	// which opens no window, the HUD is the only answer.
	void NotifyAlways(const std::string& text)
	{
		RE::SendHUDMessage::ShowHUDMessage(text.c_str());
		logger::info("{}", text);
	}

	void Notify(const std::string& text)
	{
		if (Settings::ShowNotifications()) {
			RE::SendHUDMessage::ShowHUDMessage(text.c_str());
		}
		logger::info("{}", text);
	}

	std::string NameOf(RE::Actor& actor)
	{
		const auto* name = actor.GetDisplayFullName();
		return name && *name ? name : std::format("{:08X}", actor.GetFormID());
	}

	std::string JoinNames(const std::vector<RE::TESObjectARMO*>& armors)
	{
		std::string joined;
		for (const auto* armor : armors) {
			const auto* name = armor->GetName();
			joined += (joined.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + (name && *name ? std::string{ name } : std::format("{:08X}", armor->GetFormID()));
		}
		return joined;
	}

	// The HUD's sentences are built in the language's own order (LIVERY_STRINGS_HUD_DRESSING):
	// a main clause, the notes below, each taking the sentence so far, and EndOf.

	// `a_text` with what the HUD adds about a dressing: the pieces left out and those the engine
	// refused.
	std::string WithDressingNotes(std::string a_text, const Dressing::Result& a_result)
	{
		if (!a_result.notCarried.empty()) {
			a_text = Strings::Format(Strings::Text::kHudNoteNotCarried, a_text, JoinNames(a_result.notCarried));
		}
		if (!a_result.refused.empty()) {
			a_text = Strings::Format(Strings::Text::kHudNoteRefused, a_text, JoinNames(a_result.refused));
		}
		return a_text;
	}

	std::string EndOf(const std::string& a_text)
	{
		return Strings::Format(Strings::Text::kHudEnd, a_text);
	}

	std::string JoinSituations(const std::vector<Situation>& a_situations)
	{
		std::string joined;
		for (const auto situation : a_situations) {
			joined += (joined.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + SituationStore::Name(situation);
		}
		return joined;
	}

	// The outfit's name in the language's quotes; its words for one the Wardrobe no longer holds,
	// and Nothing's name, unquoted.
	std::string QuotedOutfitName(std::uint32_t a_outfit)
	{
		if (a_outfit == OutfitRows::kNothing) {
			return Strings::Get(Strings::Text::kNothing);
		}
		const auto* stored = Library::Find(a_outfit);
		return stored ? Strings::Format(Strings::Text::kQuotedName, stored->name) : Strings::Get(Strings::Text::kOutfitGone);
	}

	// The base they wear as the HUD names it: the outfit (QuotedOutfitName), or with none the
	// Default's items, the only row that has pieces.
	std::string BaseName(const Assignment& a_assignment)
	{
		return a_assignment.wornOutfit != 0 ? QuotedOutfitName(a_assignment.wornOutfit) : Strings::Get(Strings::Text::kHudDefaultItems);
	}

	// What they wear as the HUD names it while a layer is on, `"Cloak" over "Guard"`: the layer
	// over the base (BaseName), or over their own clothes. nullopt with no layer on.
	std::optional<std::string> LayeredText(RE::Actor& a_actor, const Assignment& a_assignment)
	{
		using Strings::Text;
		if (a_assignment.layer == 0 || a_assignment.pieces.empty()) {
			return std::nullopt;
		}
		const auto base = a_assignment.overOwn ? std::string{ Strings::Get(a_actor.IsPlayerRef() ? Text::kOwnClothesYour : Text::kOwnClothesTheir) } :
		                                         BaseName(a_assignment);
		return Strings::Format(Text::kOutfitOver, QuotedOutfitName(a_assignment.layer), base);
	}

	// The HUD line for a redress because a situation began or ended (WearFor): what they wear
	// now, and the situation it is for; with a layer on, both outfits, for the base's situation.
	std::string SituationChangeText(RE::Actor& a_actor, const Assignment& a_assignment)
	{
		using Strings::Text;
		const bool player = a_actor.IsPlayerRef();
		const auto name = NameOf(a_actor);
		if (a_assignment.pieces.empty() && WearsNothing(a_assignment)) {
			const auto nothing = QuotedOutfitName(OutfitRows::kNothing);
			if (a_assignment.worn == Situation::kDefault) {
				return Strings::Format(player ? Text::kHudYouWearNow : Text::kHudWearsNow, name, nothing);
			}
			return Strings::Format(player ? Text::kHudYouWearFor : Text::kHudWearsFor, name, nothing, SituationStore::Name(a_assignment.worn));
		}
		if (UndressedForNow(a_assignment)) {
			return EndOf(Strings::Format(Text::kHudUndressedForNow, name));
		}
		if (a_assignment.pieces.empty()) {
			return Strings::Format(player ? Text::kHudYouWearOwn : Text::kHudWearsOwn, name);
		}
		if (const auto layered = LayeredText(a_actor, a_assignment)) {
			if (a_assignment.worn == Situation::kDefault || a_assignment.overOwn) {
				return Strings::Format(player ? Text::kHudYouWearNow : Text::kHudWearsNow, name, *layered);
			}
			return Strings::Format(player ? Text::kHudYouWearFor : Text::kHudWearsFor, name, *layered, SituationStore::Name(a_assignment.worn));
		}
		if (a_assignment.worn == Situation::kDefault) {
			return Strings::Format(player ? Text::kHudYouWearDefault : Text::kHudWearsDefault, name);
		}
		return Strings::Format(player ? Text::kHudYouWearFor : Text::kHudWearsFor, name, BaseName(a_assignment), SituationStore::Name(a_assignment.worn));
	}

	std::vector<RE::FormID> FormIDsOf(const std::vector<RE::TESObjectARMO*>& a_armor)
	{
		std::vector<RE::FormID> ids;
		for (const auto* armor : a_armor) {
			ids.push_back(armor->GetFormID());
		}
		return ids;
	}

	// --- Dressing -------------------------------------------------------------
	//
	// Contract: game thread, all.

	// A number below `a_count`, for OutfitRows::Pick's draw.
	// Contract: `a_count` is above 0.
	std::size_t RandomBelow(std::size_t a_count)
	{
		return std::uniform_int_distribution<std::size_t>{ 0, a_count - 1 }(g_random);
	}

	// Forgets the keys of the items no longer on them (taken in a menu, sold, stored, removed by
	// another mod): the next item tagged on them or arriving can get such an item's number
	// (Dressing::InstanceKey), which would make it the piece, its own copy taken off or outfit copy
	// the key stood for, and a copy Livery added would be taken from them as such. Their own copies
	// taken off and their outfit copies locked leave the lists; a piece keeps its place, its armor
	// and its flags with a key that names no item, so it still counts as a piece gone (its slots,
	// a copy taken that stays gone: Dressing::Replenish). A log line when it forgot any.
	// Contract: game thread; before anything that tags an item of theirs or takes a copy back.
	void ForgetGoneItems(Assignment& a_assignment, RE::Actor& a_actor)
	{
		const auto  carried = Dressing::CarriedKeys(a_actor);
		const auto  gone = [&carried](const Dressing::InstanceKey& a_key) { return a_key.baseID != 0 && std::ranges::find(carried, a_key) == carried.end(); };
		std::size_t count = 0;
		for (auto& piece : a_assignment.pieces) {
			if (gone(piece.key)) {
				piece.key = { .armor = piece.key.armor };
				++count;
			}
		}
		count += std::erase_if(a_assignment.takenOff, gone);
		count += std::erase_if(a_assignment.lockedCopies, gone);
		if (count > 0) {
			logger::info("Forgot the keys of {} item(s) no longer on {:08X}", count, a_actor.GetFormID());
		}
	}

	// Locks the outfit copies of an NPC Livery dresses (IsDressed) that are not locked yet: after
	// a dressing, and those that came since (another mod's outfit change, the copies a take-off
	// just took off). A log line when it locked any.
	// Contract: none under a layer over their own clothes (`overOwn`): their outfit items are
	// those clothes, which PutOwnClothesOn puts on again, and a locked unworn copy cannot go on.
	void LockNewOutfitCopies(Assignment& a_assignment, RE::Actor& a_actor)
	{
		if (!IsDressed(a_assignment) || a_actor.IsPlayerRef() || a_assignment.overOwn) {
			return;
		}
		ForgetGoneItems(a_assignment, a_actor);  // the lock tags the outfit copies that came since
		if (const auto count = Dressing::LockOutfitCopies(a_actor, a_assignment.pieces, a_assignment.lockedCopies); count > 0) {
			logger::info("Locked {} of their outfit item(s) on {:08X}", count, a_actor.GetFormID());
		}
	}

	// Unlocks, in the player's inventory, the locked copies the player took from them in a menu:
	// their outfit copies (an item of another NPC's outfit given to them, which the menu shows)
	// and the pieces Livery locked (a shield their situation's Unequip weapons took off stays
	// locked unworn): a locked unworn copy cannot be equipped. Found by armor
	// (Dressing::UnlockUnwornCopies). A log line when it unlocked any.
	// Contract: before what forgets the copies and the pieces they no longer carry
	// (ForgetGoneItems, LockNewOutfitCopies, ReturnToOwnClothes, Dressing::Replenish).
	void UnlockTakenCopies(const Assignment& a_assignment, RE::FormID a_actor)
	{
		std::vector<RE::FormID> armor;
		for (const auto& key : a_assignment.lockedCopies) {
			armor.push_back(key.armor);
		}
		for (const auto& piece : a_assignment.pieces) {
			if (piece.locked) {
				armor.push_back(piece.key.armor);
			}
		}
		auto* player = armor.empty() ? nullptr : RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}
		if (const auto count = Dressing::UnlockUnwornCopies(*player, armor); count > 0) {
			logger::info("Unlocked {} item(s) the player took from {:08X}", count, a_actor);
		}
	}

	// Under a layer over their own clothes (`overOwn`), puts their outfit items on again in the
	// slots no worn armor takes, as the worn-gear pass's first call would, which OwnOutfitGuard
	// leaves out for them: their 3D load takes those items off (seen in game, 2026-11-24). The
	// copies locked before (a dressing ahead of the overOwn rule, an older build) are unlocked
	// first. The layer's pieces keep their slots. Returns how many went on.
	std::size_t PutOwnClothesOn(Assignment& a_assignment, RE::Actor& a_actor)
	{
		if (!a_assignment.overOwn || a_assignment.pieces.empty() || a_actor.IsPlayerRef()) {
			return 0;
		}
		Dressing::UnlockOutfitCopies(a_actor, a_assignment.lockedCopies);
		a_assignment.lockedCopies.clear();
		const auto count = Dressing::PutOnOutfitItems(a_actor);
		if (count > 0) {
			logger::info("Put {} of their own outfit item(s) back on beside the layer on {:08X}", count, a_actor.GetFormID());
		}
		return count;
	}

	// How Redress dresses them, besides the situations they are in.
	struct RedressOptions
	{
		bool                            force = false;  // dress them even when they wear what is due
		std::vector<RE::TESObjectARMO*> leaveOut;       // stays out of this dressing only
		// The items this dressing puts on before any other of their armor, their tempering too (the
		// Dress page's ticks, docs/wardrobe-storage.md §8.3; PieceRule::exact): this dressing only.
		std::vector<StorageRules::Identity> items;
		// The shields Livery keeps off them (KeptOffShields) that this dressing puts on all the
		// same: those ticked by hand on the Dress page.
		std::vector<RE::FormID> shieldsOn;
		// Outfits just given (Assign, Change), or picked (Refresh): a random one of `givenRows`
		// worn now wears `givenBase` as its base, and one of `givenLayerRows` `givenLayer` as its
		// layer (0 for a draw of none).
		std::uint32_t                givenBase = 0;
		std::optional<std::uint32_t> givenLayer;
		std::vector<Situation>       givenRows;
		std::vector<Situation>       givenLayerRows;
	};

	// A row's outfit dressing sees: one in the library, or Nothing.
	bool InLibrary(std::uint32_t a_outfit)
	{
		return Library::IsKnown(a_outfit);
	}

	// Whether outfit `a_outfit` has an item loaded (OutfitRows' `a_wearable`): a layer with none
	// is passed over, so another can be worn in its place.
	bool WearableLayer(std::uint32_t a_outfit)
	{
		const auto* outfit = Library::Find(a_outfit);
		return outfit && Library::HasLoadedPiece(*outfit);
	}

	std::uint32_t SlotsOf(const RE::TESObjectARMO* a_armor)
	{
		return a_armor->GetSlotMask().underlying();
	}

	// Whether layer `a_outfit` keeps the items beneath (Library::Outfit::keepBeneath).
	bool KeepsBeneath(std::uint32_t a_outfit)
	{
		const auto* outfit = Library::Find(a_outfit);
		return outfit && outfit->keepBeneath;
	}

	// The layer's pieces kept over `a_beneath` (OutfitRows::LayerOver), what they wear beneath it:
	// the base's pieces, or their own clothes.
	OutfitRows::Layered<RE::TESObjectARMO*> LayerOver(const std::vector<RE::TESObjectARMO*>& a_beneath, const std::vector<RE::TESObjectARMO*>& a_layer, std::uint32_t a_outfit)
	{
		constexpr auto kBody = std::to_underlying(RE::BIPED_MODEL::BipedObjectSlot::kBody);
		return OutfitRows::LayerOver(a_beneath, a_layer, KeepsBeneath(a_outfit), kBody, SlotsOf);
	}

	// Their own clothes beneath what Livery has on them: the armor they wear that is none of the
	// pieces of `a_assignment` (all they wear without one), and their own copies it took off,
	// which a dressing puts back on first.
	std::vector<RE::TESObjectARMO*> OwnClothes(RE::Actor& a_actor, const Assignment* a_assignment)
	{
		auto own = Dressing::WornArmor(a_actor);
		if (!a_assignment) {
			return own;
		}
		std::erase_if(own, [a_assignment](const RE::TESObjectARMO* a_armor) {
			const auto id = a_armor->GetFormID();
			return std::ranges::any_of(a_assignment->pieces, [id](const Dressing::Piece& a_piece) { return a_piece.key.armor == id; });
		});
		for (const auto& key : a_assignment->takenOff) {
			auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(key.armor);
			if (armor && std::ranges::find(own, armor) == own.end()) {
				own.push_back(armor);
			}
		}
		return own;
	}

	// What stays on them of `a_base` under layer `a_layer` (library outfit `a_layerOutfit`), and of
	// the layer (LayerOver): with no base the layer goes over their own clothes `a_own`; with no
	// layer, `base` is the base, or `a_own` with neither.
	OutfitRows::Layered<RE::TESObjectARMO*> WornOver(const std::vector<RE::TESObjectARMO*>& a_base, const std::vector<RE::TESObjectARMO*>& a_layer, std::uint32_t a_layerOutfit,
		const std::vector<RE::TESObjectARMO*>& a_own)
	{
		const auto& beneath = a_base.empty() ? a_own : a_base;
		if (a_layer.empty()) {
			return { .base = beneath };
		}
		return LayerOver(beneath, a_layer, a_layerOutfit);
	}

	// Notes in `a_options` outfit `a_outfit` just given to `a_rows`: as their base, or as their
	// layer when it is one.
	void NoteGiven(RedressOptions& a_options, std::uint32_t a_outfit, std::vector<Situation> a_rows)
	{
		if (Library::IsLayer(a_outfit)) {
			a_options.givenLayer = a_outfit;
			a_options.givenLayerRows = std::move(a_rows);
		} else {
			a_options.givenBase = a_outfit;
			a_options.givenRows = std::move(a_rows);
		}
	}

	RedressOptions GivenTo(std::uint32_t a_outfit, std::vector<Situation> a_rows)
	{
		RedressOptions options;
		NoteGiven(options, a_outfit, std::move(a_rows));
		return options;
	}

	// Their rows as dressing sees them (OutfitRows::WithoutGone): an outfit another save's row
	// names after it left the library is never picked, and a situation row with only such
	// outfits is passed over. The record keeps them.
	OutfitRows::Rows LiveRows(const Assignment& a_assignment)
	{
		auto rows = a_assignment.rows;
		for (auto& row : rows) {
			row = OutfitRows::WithoutGone(std::move(row), InLibrary);
		}
		return rows;
	}

	bool IsGivenTo(const std::vector<Situation>& a_rows, Situation a_row)
	{
		return std::ranges::find(a_rows, a_row) != a_rows.end();
	}

	// The base row `a_row` of `a_rows` (LiveRows) wears now, 0 for none (OutfitRows::Wears): a
	// random row keeps the base they wear for it while it is on the list, or wears the one just
	// given.
	std::uint32_t OutfitFor(const Assignment& a_assignment, const OutfitRows::Rows& a_rows, Situation a_row, const RedressOptions& a_options)
	{
		const bool given = a_options.givenBase != 0 && IsGivenTo(a_options.givenRows, a_row);
		const auto kept = given ? a_options.givenBase : (a_assignment.worn == a_row ? a_assignment.wornOutfit : 0);
		return OutfitRows::Wears(a_rows[RowOf(a_row)], kept, RandomBelow, Library::IsLayer);
	}

	// The layer row `a_row` of `a_rows` (LiveRows) wears now, 0 for none (OutfitRows::WearsLayer):
	// a random row keeps what it drew while it stays the layer row (none included), or wears the
	// one just given when it is on that row's list: one given to another of `givenLayerRows`
	// leaves this row's draw as it is.
	std::uint32_t LayerFor(const Assignment& a_assignment, const OutfitRows::Rows& a_rows, Situation a_row, const RedressOptions& a_options)
	{
		const auto&                  outfits = a_rows[RowOf(a_row)].outfits;
		const bool                   onRow = a_options.givenLayer && (*a_options.givenLayer == 0 || std::ranges::find(outfits, *a_options.givenLayer) != outfits.end());
		std::optional<std::uint32_t> kept;
		if (onRow && IsGivenTo(a_options.givenLayerRows, a_row)) {
			kept = a_options.givenLayer;
		} else if (a_assignment.layerRow == a_row) {
			kept = a_assignment.layer;
		}
		return OutfitRows::WearsLayer(a_rows[RowOf(a_row)], kept, RandomBelow, Library::IsLayer, WearableLayer);
	}

	// What a dressing puts on: the base from row `row` (`outfit`, 0 for none or the Default's
	// pieces) and, with `layerRow`, the layer from that row over it (`layer`, 0 for a draw of
	// none).
	struct Due
	{
		Situation                row = Situation::kDefault;
		std::uint32_t            outfit = 0;
		std::optional<Situation> layerRow;
		std::uint32_t            layer = 0;
	};

	// What is due for `a_now`, the rows as LiveRows sees them.
	Due DueFor(const Assignment& a_assignment, const OutfitRows::Rows& a_rows, const Situations::Applicable& a_now, const RedressOptions& a_options)
	{
		Due due{ .row = OutfitRows::Resolve(a_rows, a_now, Library::IsLayer) };
		due.outfit = OutfitFor(a_assignment, a_rows, due.row, a_options);
		due.layerRow = OutfitRows::ResolveLayer(a_rows, a_now, Library::IsLayer, WearableLayer);
		if (due.layerRow) {
			due.layer = LayerFor(a_assignment, a_rows, *due.layerRow, a_options);
		}
		return due;
	}

	bool IsWorn(const Assignment& a_assignment, const Due& a_due)
	{
		return a_due.row == a_assignment.worn && a_due.outfit == a_assignment.wornOutfit && a_due.layerRow == a_assignment.layerRow &&
		       a_due.layer == a_assignment.layer;
	}

	// The armor row `a_row` wears as `a_outfit`: the library outfit's loaded pieces less those
	// it leaves off on the row (OutfitRows::WornPieces), or with none the row's pieces that are
	// loaded. Empty for an outfit gone from the library or nothing to wear.
	std::vector<RE::TESObjectARMO*> ArmorFor(const Assignment& a_assignment, Situation a_row, std::uint32_t a_outfit)
	{
		const auto& row = a_assignment.rows[RowOf(a_row)];
		if (a_outfit != 0) {
			const auto* outfit = Library::Find(a_outfit);
			if (!outfit) {
				return {};
			}
			const auto excluded = OutfitRows::ExcludedOf(row, a_outfit);
			return OutfitRows::WornPieces(Library::LoadedPieces(*outfit), excluded, [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); });
		}
		std::vector<RE::TESObjectARMO*> armor;
		for (const auto id : row.pieces) {
			if (auto* loaded = RE::TESForm::LookupByID<RE::TESObjectARMO>(id)) {
				armor.push_back(loaded);
			}
		}
		return armor;
	}

	bool HasAdjustment(const OutfitRows::Adjustment& a_adjustment)
	{
		return a_adjustment.allOff || !a_adjustment.added.empty() || !a_adjustment.leftOff.empty();
	}

	// `a_armor` adjusted by `a_adjustment` (OutfitRows::Adjusted): its added items that are loaded
	// and not in `a_leaveOut` first, since Dressing::Dress leaves off a piece whose slot an earlier
	// one holds. None with none ticked (`allOff`).
	std::vector<RE::TESObjectARMO*> AdjustedArmor(const OutfitRows::Adjustment& a_adjustment, const std::vector<RE::TESObjectARMO*>& a_armor,
		const std::vector<RE::TESObjectARMO*>& a_leaveOut = {})
	{
		if (a_adjustment.allOff) {
			return {};
		}
		std::vector<RE::TESObjectARMO*> added;
		for (const auto id : a_adjustment.added) {
			auto* loaded = RE::TESForm::LookupByID<RE::TESObjectARMO>(id);
			if (loaded && std::ranges::find(a_leaveOut, loaded) == a_leaveOut.end()) {
				added.push_back(loaded);
			}
		}
		return OutfitRows::Adjusted(a_armor, added, a_adjustment.leftOff, [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); }, SlotsOf);
	}

	// `a_armor`, what the rows put on for `a_due`, with their adjustment when it was made for that
	// (OutfitRows::IsFor, AdjustedArmor). An adjustment made for anything else is erased, and so
	// is one whose items leave nothing of `a_armor` on (an added item that did not move, or is no
	// longer loaded or theirs): it would leave them in their own clothes with the outfit still on
	// its row. Only one with none ticked (`allOff`) puts nothing on and stays: Wear then takes
	// everything else off.
	std::vector<RE::TESObjectARMO*> WithAdjustment(Assignment& a_assignment, const Due& a_due, std::vector<RE::TESObjectARMO*> a_armor,
		const std::vector<RE::TESObjectARMO*>& a_leaveOut)
	{
		auto& adjustment = a_assignment.adjustment;
		if (!HasAdjustment(adjustment)) {
			return a_armor;
		}
		if (!OutfitRows::IsFor(adjustment, a_due.row, a_due.outfit, a_due.layerRow, a_due.layer)) {
			adjustment = {};
			return a_armor;
		}
		auto adjusted = AdjustedArmor(adjustment, a_armor, a_leaveOut);
		if (adjusted.empty() && !a_armor.empty() && !adjustment.allOff) {
			adjustment = {};
			return a_armor;
		}
		return adjusted;
	}

	// The library outfit of the layer or the base they wear that holds `a_armor`, the layer's
	// first (it covers the base); 0 for none.
	std::uint32_t OutfitWornFor(const Assignment& a_assignment, RE::FormID a_armor)
	{
		for (const auto id : { a_assignment.layer, a_assignment.wornOutfit }) {
			const auto* outfit = id != 0 ? Library::Find(id) : nullptr;  // Nothing is in no file
			if (!outfit) {
				continue;
			}
			const auto pieces = Library::LoadedPieces(*outfit);
			if (std::ranges::any_of(pieces, [a_armor](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID() == a_armor; })) {
				return id;
			}
		}
		return 0;
	}

	// Once per save, before the first dressing by the Wardrobe storage's order
	// (docs/wardrobe-storage.md §8): the player-enchanted items worn then as pieces of a Wardrobe
	// outfit become that outfit's designated items (Storage::AddFirstDesignations), so the order
	// keeps them on. The actors not in memory are not read.
	void DesignateWornFirst()
	{
		if (Storage::DesignatedOnce()) {
			return;
		}
		std::vector<StorageRules::Designation> worn;
		for (const auto& assignment : g_assignments) {
			auto* actor = RE::TESForm::LookupByID<RE::Actor>(assignment.actor);
			if (!actor) {
				continue;
			}
			for (const auto& piece : assignment.pieces) {
				const auto item = Dressing::IdentityOf(*actor, piece.key);
				if (!item || item->enchantment == 0) {
					continue;
				}
				if (const auto outfit = OutfitWornFor(assignment, piece.key.armor); outfit != 0) {
					worn.push_back({ outfit, *item });
				}
			}
		}
		Storage::AddFirstDesignations(worn);
	}

	// How a dressing of `a_due` picks each copy: every loaded piece of its base and layer by the
	// storage's order, with the item the outfit designates for it (Storage::Designated), the
	// layer's for armor both hold. Other armor (the Default's items, an adjustment's added ones) keeps the order of docs/design.md §2.
	// `a_items` (RedressOptions::items) go first for their armor, by a rule of their own for armor
	// of neither outfit.
	Dressing::Rules RulesFor(const Due& a_due, std::span<const StorageRules::Identity> a_items = {})
	{
		Dressing::Rules rules;
		DesignateWornFirst();
		const std::array<std::uint32_t, 2> worn{ a_due.layerRow ? a_due.layer : 0, a_due.outfit };
		for (const auto id : worn) {
			const auto* outfit = id != 0 ? Library::Find(id) : nullptr;
			if (!outfit) {
				continue;
			}
			for (const auto* piece : Library::LoadedPieces(*outfit)) {
				const auto armor = piece->GetFormID();
				if (std::ranges::find(rules, armor, &StorageRules::PieceRule::armor) == rules.end()) {
					rules.push_back({ .armor = armor, .designated = Storage::Designated(id, armor) });
				}
			}
		}
		for (const auto& item : a_items) {
			if (const auto found = std::ranges::find(rules, item.item, &StorageRules::PieceRule::armor); found != rules.end()) {
				found->exact = item;
			} else {
				rules.push_back({ .armor = item.item, .exact = item, .wardrobeOrder = false });
			}
		}
		return rules;
	}

	// What they wear now as a dressing names it, for the rules of a menu's replenish or a save's
	// replacement (RulesFor).
	Due WornDue(const Assignment& a_assignment)
	{
		return { .row = a_assignment.worn, .outfit = a_assignment.wornOutfit, .layerRow = a_assignment.layerRow, .layer = a_assignment.layer };
	}

	// Whether the base or the layer they wear has left the library since it went on (another
	// save's co-save, a file removed): no dressing wears it again (LiveRows).
	bool WearsGoneOutfit(const Assignment& a_assignment)
	{
		const auto gone = [](std::uint32_t a_outfit) { return a_outfit != 0 && !InLibrary(a_outfit); };
		return gone(a_assignment.wornOutfit) || gone(a_assignment.layer);
	}

	// Whether a dressing may borrow items from the storage for them: the player unless they dress
	// from their inventory only (Settings::PlayerEquipment), or a follower now (the teammate flag)
	// assigned by hand on whom the hotkey gives Full management; never a group's member, whose
	// corpse would keep them, nor an NPC who is no follower (docs/wardrobe-storage.md §8.1). Losing
	// the status recalls nothing: a loan they wear stays on until a dressing takes it off.
	bool MayBorrow(const Assignment& a_assignment, RE::Actor& a_actor)
	{
		if (!a_assignment.groups.empty()) {
			return false;
		}
		if (a_actor.IsPlayerRef()) {
			return Settings::PlayerEquipmentMode() != Settings::PlayerEquipment::kInventoryOnly;
		}
		return a_actor.IsPlayerTeammate() && g_mayBorrow && g_mayBorrow(a_actor);
	}

	// A dressing's result, and how its base fared: Redress falls back to the Default's base
	// when a situation's base put nothing on.
	struct Worn
	{
		Dressing::Result result;
		bool             baseOn = false;      // a piece of the base went on, the layer or the adjustment leaves none of them, or the base is Nothing
		std::size_t      baseNotCarried = 0;  // the base's pieces left out: not carried and adding was off
		std::size_t      baseRefused = 0;     // the base's pieces the engine would not put on
	};

	// Whether they carry an item of `a_armor` besides the copy `a_copy` that a dressing could put
	// on in its place, as Dressing picks one: unworn, not locked and one `a_rule` wears (nullptr:
	// any), or one with no extra list.
	bool CarriesAnother(RE::Actor& a_actor, RE::TESObjectARMO& a_armor, const Dressing::InstanceKey& a_copy, const StorageRules::PieceRule* a_rule)
	{
		const auto inventory = a_actor.GetInventory([&a_armor](RE::TESBoundObject& a_item) { return &a_item == &a_armor; });
		const auto found = inventory.find(&a_armor);
		if (found == inventory.end()) {
			return false;
		}
		const auto& [count, entry] = found->second;
		auto bare = count;  // the items with no extra list
		if (entry && entry->extraLists) {
			for (const auto* extra : *entry->extraLists) {
				if (!extra) {
					continue;
				}
				bare -= extra->GetCount();
				const auto* id = extra->GetByType<RE::ExtraUniqueID>();
				const bool  itself = id && id->baseID == a_copy.baseID && id->uniqueID == a_copy.uniqueID;
				if (itself || extra->GetWorn() || extra->HasType<RE::ExtraCannotWear>()) {
					continue;
				}
				if (!a_rule || !a_rule->wardrobeOrder || StorageRules::RankFor(Storage::IdentityOf(a_armor, extra), *a_rule)) {
					return true;
				}
			}
		}
		return bare > 0;
	}

	// Whether Storage::Lend would lend an item for `a_rule` to someone who carries none that may
	// be worn for it, by the rules Lend goes by: the best of `a_stored` (Storage::Stored) for the
	// piece, a plain one only with `a_plainToo`; with `a_keep` (an NPC's), the best of the others
	// when that one is kept for the player's outfits, but the item the rule names (`exact`).
	bool WouldBeLent(const std::vector<Storage::Item>& a_stored, const StorageRules::PieceRule& a_rule, bool a_plainToo, const Storage::Keep* a_keep)
	{
		struct Best
		{
			std::optional<StorageRules::Rank> rank;
			const Storage::Item*              item = nullptr;
		};
		const auto bestOf = [&](bool a_leaveKept) {
			Best best;
			for (const auto& item : a_stored) {
				if (item.identity.item != a_rule.armor || (a_leaveKept && Storage::KeptForPlayer(*a_keep, item.identity))) {
					continue;
				}
				if (const auto rank = StorageRules::RankFor(item.identity, a_rule); rank && (!best.rank || StorageRules::Outranks(*rank, *best.rank))) {
					best = { rank, &item };
				}
			}
			return best;
		};
		auto best = bestOf(false);
		if (best.rank && a_keep && !best.rank->exact && Storage::KeptForPlayer(*a_keep, best.item->identity)) {
			best = bestOf(true);
		}
		const auto& offered = best.rank;
		return offered && (a_rule.wardrobeOrder || offered->exact) && StorageRules::MayLend(best.item->identity, a_plainToo) &&
		       StorageRules::ShouldLend(*offered, std::nullopt, a_plainToo);
	}

	// The copies Livery added that a dressing of what they wear already gives up before it (Wear):
	// each of `a_pieces` still plain, of armor the dressing puts on (`a_armor`), in whose place
	// another item goes on once it is gone: one they carry (CarriesAnother), or with `a_borrows`
	// one the storage lends for its rule (WouldBeLent, `a_keep` as Lend's). Every other copy stays
	// on through the dressing.
	std::vector<Dressing::Piece> CopiesToGiveUp(RE::Actor& a_actor, const std::vector<Dressing::Piece>& a_pieces, const std::vector<RE::TESObjectARMO*>& a_armor,
		const Dressing::Rules& a_rules, bool a_borrows, const Storage::Keep* a_keep)
	{
		std::vector<Dressing::Piece>              given;
		std::optional<std::vector<Storage::Item>> stored;  // read once, for the first piece that asks
		for (const auto& piece : a_pieces) {
			const auto armor = std::ranges::find_if(a_armor, [&piece](const RE::TESObjectARMO* a_worn) { return a_worn->GetFormID() == piece.key.armor; });
			const auto item = piece.added && armor != a_armor.end() ? Dressing::IdentityOf(a_actor, piece.key) : std::nullopt;
			if (!item || !StorageRules::IsPlain(*item)) {
				continue;
			}
			const auto rule = std::ranges::find(a_rules, piece.key.armor, &StorageRules::PieceRule::armor);
			bool       replaced = CarriesAnother(a_actor, **armor, piece.key, rule != a_rules.end() ? &*rule : nullptr);
			if (!replaced && a_borrows && rule != a_rules.end()) {
				if (!stored) {
					stored = Storage::Stored();
				}
				replaced = WouldBeLent(*stored, *rule, a_actor.IsPlayerRef(), a_keep);
			}
			if (replaced) {
				given.push_back({ .key = piece.key, .added = true });  // its lock is off already
			}
		}
		return given;
	}

	// After the Dress of a dressing of what they wear already (Wear), which left their pieces
	// until then (`a_before`) on but the copies it gave up ahead of it (`a_givenUp`, gone from
	// them): the copies Livery added among the pieces Dress reports, which it read as carried, are
	// named added again while still plain; those of `a_before` that are pieces no more leave them,
	// as at a release; and their own pieces earlier dressings took off (`a_takenOff`) stay noted
	// beside those this one took off, while they carry them unworn and wear no item of that armor,
	// or one the outfit's rule (`a_rules`) never wears (Dressing::RuleNeverWears, as Dress notes it).
	// With no piece on though something is due (not `a_nothing`), they end as a dressing from
	// their own clothes leaves them: the copies gone, their own pieces on.
	// Contract: before Storage::Settle, which returns an unworn item on loan by its values, so a
	// copy alike still with them could go into the storage in its place.
	// Contract: `a_before` is read without the copies of `a_givenUp`: an item that went on after
	// one (the item lent in its place) can carry its key, and would be named added and taken from
	// them as a copy at their next dressing.
	void KeepFromBefore(RE::Actor& a_actor, Dressing::Result& a_result, std::vector<Dressing::Piece> a_before,
		const std::vector<Dressing::InstanceKey>& a_givenUp, const std::vector<Dressing::InstanceKey>& a_takenOff, const Dressing::Rules& a_rules, bool a_nothing)
	{
		const auto givenUp = [&a_givenUp](const Dressing::Piece& a_piece) { return std::ranges::find(a_givenUp, a_piece.key) != a_givenUp.end(); };
		std::erase_if(a_before, givenUp);
		for (const auto& piece : a_result.worn) {
			if (givenUp(piece)) {
				logger::info("Armor {:08X} on {:08X} carries the ExtraUniqueID ({:08X}, {}) of the copy Livery gave up before it went on; it is not that copy",
					piece.key.armor, a_actor.GetFormID(), piece.key.baseID, piece.key.uniqueID);
			}
		}
		if (a_result.worn.empty() && !a_nothing) {
			Dressing::Release(a_actor, a_before, true);
			Dressing::PutBack(a_actor, a_takenOff);
			a_result.takenOff.clear();
			return;
		}
		std::vector<Dressing::Piece> gone;
		for (const auto& piece : a_before) {
			if (!piece.added) {
				continue;
			}
			if (const auto worn = std::ranges::find(a_result.worn, piece.key, &Dressing::Piece::key); worn == a_result.worn.end()) {
				gone.push_back({ .key = piece.key, .added = true });  // its lock is off already
			} else if (const auto item = Dressing::IdentityOf(a_actor, piece.key); item && StorageRules::IsPlain(*item)) {
				worn->added = true;
			}
		}
		if (!gone.empty()) {
			Dressing::Release(a_actor, gone, true);
		}
		auto& takenOff = a_result.takenOff;
		for (const auto& key : a_takenOff) {
			if (std::ranges::find(takenOff, key) == takenOff.end()) {
				takenOff.push_back(key);
			}
		}
		std::erase_if(takenOff, [&](const Dressing::InstanceKey& a_key) {
			return !Dressing::IdentityOf(a_actor, a_key) || Dressing::Wears(a_actor, a_key) ||
			       (std::ranges::any_of(a_result.worn, [&a_key](const Dressing::Piece& a_piece) { return a_piece.key.armor == a_key.armor; }) &&
					   !Dressing::RuleNeverWears(a_actor, a_rules, a_key));
		});
	}

	// Puts `a_due` on them in place of what Livery has on them, less `a_leaveOut`: the base's
	// pieces and the layer's that LayerOver keeps, the base's first. With no base but a layer, the
	// layer goes over their own clothes, which stay on, and LayerOver reads them as the base, so
	// a layer that keeps the items beneath leaves out its pieces in the slots of their clothes.
	// Their own pieces from before go back on first, then under such a layer their outfit items
	// in the slots left free, so they are what this dressing takes off and notes. A dressing of
	// what they wear already (IsWorn; a rows save, the Dress page's ticks, an Apply of the same
	// outfit) leaves on the pieces it wears again instead, so nothing of them is seen to come off:
	// their own pieces stay off, and the copies Livery added stay but those another item takes the
	// place of (CopiesToGiveUp, KeepFromBefore).
	// With no armor for the rows they end up in their own clothes; with Nothing as the base, in
	// nothing but the layer. An NPC's outfit copies are locked again once they are dressed
	// (LockNewOutfitCopies). A random row's picks are recorded as its `chosen` and
	// `chosenLayer`, which turning random off keeps on (OutfitRows::SetRandom). Their adjustment
	// changes what goes on when it was made for `a_due`, and is erased otherwise (WithAdjustment).
	// The pieces of library outfits are picked by the Wardrobe storage's order (RulesFor), with
	// the storage's items it lends them (MayBorrow, Storage::Lend); those off afterwards go back
	// (Storage::Settle). Their own items the storage keeps come back first for their own clothes
	// and the Default's items (Storage::TakeBack). `a_items` (RedressOptions::items) go on first
	// for their armor, lent from the storage when they carry none.
	Worn Wear(Assignment& a_assignment, RE::Actor& a_actor, const Due& a_due, const std::vector<RE::TESObjectARMO*>& a_leaveOut,
		std::span<const StorageRules::Identity> a_items = {})
	{
		ForgetGoneItems(a_assignment, a_actor);  // before Release takes the copies back and Dress tags
		const auto without = [&a_leaveOut](std::vector<RE::TESObjectARMO*> a_armor) {
			std::erase_if(a_armor, [&a_leaveOut](const RE::TESObjectARMO* a_piece) { return std::ranges::find(a_leaveOut, a_piece) != a_leaveOut.end(); });
			return a_armor;
		};
		const auto base = without(ArmorFor(a_assignment, a_due.row, a_due.outfit));
		auto       layer = a_due.layerRow && a_due.layer != 0 ? without(ArmorFor(a_assignment, *a_due.layerRow, a_due.layer)) : std::vector<RE::TESObjectARMO*>{};
		// Nothing is a base with no armor: everything else comes off, a layer's pieces stay.
		const bool nothing = a_due.outfit == OutfitRows::kNothing;
		// Contract: their adjustment made for `a_due` with none ticked (docs/realtime-dress.md) puts
		// nothing on, WithAdjustment below, and everything else comes off, their own clothes under a
		// layer too. Read here, ahead of what would put their own items on first.
		const bool allOff = OutfitRows::LeavesAllOff(a_assignment.adjustment, a_due.row, a_due.outfit, a_due.layerRow, a_due.layer);
		const bool overOwn = !nothing && !allOff && base.empty() && !layer.empty();
		// Contract: with `again`, what is due is what they wear, and its pieces stay on through this
		// dressing: Dress makes no equip call for a picked copy already worn, where taking the copies
		// back and putting their own pieces on first shows them undressed for a moment while the
		// game runs. The locks come off all the same, since Dress reads a lock as another mod's.
		// Never under or over a layer on their own clothes, which are read off them once Livery's
		// pieces are off, nor with no armor due, which ends in their own clothes, unless none is
		// ticked: their own pieces then stay off as they are.
		const bool again = IsWorn(a_assignment, a_due) && !a_assignment.overOwn && !overOwn && (nothing || allOff || !base.empty());
		Dressing::Release(a_actor, a_assignment.pieces, !again);
		// Before PutBack and Dress, which skip a locked unworn copy: their outfit items can be
		// among the copies taken off, or a piece of the new outfit.
		Dressing::UnlockOutfitCopies(a_actor, a_assignment.lockedCopies);
		a_assignment.lockedCopies.clear();
		if (!again) {
			Dressing::PutBack(a_actor, a_assignment.takenOff);
		}
		// First, so PutOnOutfitItems and Dress find them on (docs/wardrobe-storage.md §8.1): with
		// their own clothes, those they wore when a save took them; with the Default's items, those
		// of that armor, which an NPC would otherwise get a copy of.
		if (!nothing && !allOff && (base.empty() || a_due.outfit == 0)) {
			Storage::TakeBack(a_actor, [&base](const StorageRules::Owned& a_owned) {
				return base.empty() ? a_owned.worn : std::ranges::any_of(base, [&a_owned](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID() == a_owned.item.item; });
			});
		}
		auto uncovered = base;
		if (overOwn) {
			// Their outfit items first, in the slots Release and PutBack left free, as their 3D
			// load's PutOwnClothesOn would: a dressing that runs ahead of that task (the poll right
			// after a 3D load) would read them as not worn otherwise.
			if (!a_actor.IsPlayerRef()) {
				Dressing::PutOnOutfitItems(a_actor);
			}
			// Their clothes as that left them: what Livery had on them and the layer's own armor
			// are no clothes of theirs beneath it.
			auto own = Dressing::WornArmor(a_actor);
			std::erase_if(own, [&](const RE::TESObjectARMO* a_piece) {
				const auto id = a_piece->GetFormID();
				return std::ranges::find(layer, a_piece) != layer.end() ||
				       std::ranges::any_of(a_assignment.pieces, [id](const Dressing::Piece& a_worn) { return a_worn.key.armor == id; });
			});
			layer = LayerOver(own, layer, a_due.layer).layer;
		} else if (!layer.empty()) {
			auto layered = LayerOver(base, layer, a_due.layer);
			uncovered = std::move(layered.base);
			layer = std::move(layered.layer);
		}
		auto armor = uncovered;
		armor.insert(armor.end(), layer.begin(), layer.end());
		armor = WithAdjustment(a_assignment, a_due, std::move(armor), a_leaveOut);
		// The base's pieces the adjustment takes out count as covered, as those under a layer do: a
		// situation's base it leaves nothing of is on (`baseOn`), so Redress does not fall back to
		// the Default's, which would erase the adjustment.
		std::erase_if(uncovered, [&armor](const RE::TESObjectARMO* a_piece) { return std::ranges::find(armor, a_piece) == armor.end(); });
		const bool isPlayer = a_actor.IsPlayerRef();
		const auto others = overOwn ? Dressing::Others::kKeep : (nothing || allOff ? Dressing::Others::kTakeOffAll : Dressing::Others::kTakeOff);
		const auto rules = RulesFor(a_due, a_items);
		const bool borrows = !rules.empty() && MayBorrow(a_assignment, a_actor);
		// An NPC's leaves the player the last item their outfits need (docs/wardrobe-storage.md §8.8).
		const auto  keep = borrows && !isPlayer ? Assignments::KeepForPlayer() : Storage::Keep{};
		const auto* keepFor = isPlayer ? nullptr : &keep;

		std::vector<Dressing::InstanceKey> givenUp;  // the copies given up that left them
		if (again) {
			// Ahead of Lend, which counts a copy still on them as an item they carry for the piece.
			if (const auto given = CopiesToGiveUp(a_actor, a_assignment.pieces, armor, rules, borrows, keepFor); !given.empty()) {
				Dressing::Release(a_actor, given, true);
				for (const auto& piece : given) {
					if (!Dressing::IdentityOf(a_actor, piece.key)) {
						givenUp.push_back(piece.key);
					}
				}
			}
		}
		// The storage's items go to them for the pieces this dressing puts on, and those that do
		// not go on come back right after it (Storage::Settle), as do the loans of their last one.
		if (borrows) {
			auto lent = rules;
			std::erase_if(lent, [&armor](const StorageRules::PieceRule& a_rule) {
				return std::ranges::none_of(armor, [&a_rule](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID() == a_rule.armor; });
			});
			Storage::Lend(a_actor, lent, isPlayer, keepFor);
		}
		Worn worn{ .result = Dressing::Dress(a_actor, armor, !isPlayer, !isPlayer || Settings::PlayerAddsMissingPieces(), others, rules) };
		if (again) {
			KeepFromBefore(a_actor, worn.result, a_assignment.pieces, givenUp, a_assignment.takenOff, rules, nothing || allOff);
		}
		Storage::Settle(a_actor);
		const auto inBase = [&uncovered](const RE::TESObjectARMO* a_piece) { return std::ranges::find(uncovered, a_piece) != uncovered.end(); };
		const auto baseWorn = [&uncovered](const Dressing::Piece& a_piece) {
			return std::ranges::any_of(uncovered, [&a_piece](const RE::TESObjectARMO* a_armor) { return a_armor->GetFormID() == a_piece.key.armor; });
		};
		worn.baseOn = nothing || (uncovered.empty() ? !base.empty() : std::ranges::any_of(worn.result.worn, baseWorn));
		worn.baseNotCarried = static_cast<std::size_t>(std::ranges::count_if(worn.result.notCarried, inBase));
		worn.baseRefused = static_cast<std::size_t>(std::ranges::count_if(worn.result.refused, inBase));
		a_assignment.pieces = worn.result.worn;
		a_assignment.takenOff = worn.result.takenOff;
		a_assignment.worn = a_due.row;
		a_assignment.wornOutfit = a_due.outfit;
		a_assignment.layerRow = a_due.layerRow;
		a_assignment.layer = a_due.layer;
		a_assignment.overOwn = overOwn && !worn.result.worn.empty();
		a_assignment.pending = false;  // dressed for their rows as they are now
		LockNewOutfitCopies(a_assignment, a_actor);
		// Only a pick that went on: one that put nothing on is not what random off keeps.
		if (auto& row = a_assignment.rows[RowOf(a_due.row)]; row.random && a_due.outfit != 0 && worn.baseOn) {
			row.chosen = a_due.outfit;  // on the list: OutfitRows::Wears picks from it
		}
		if (a_due.layerRow && a_due.layer != 0) {
			if (auto& row = a_assignment.rows[RowOf(*a_due.layerRow)]; row.random) {
				row.chosenLayer = a_due.layer;  // a draw of none leaves the last one
			}
		}
		return worn;
	}

	// What the rows put on for `a_due`, as Wear puts it together, without their adjustment: the
	// base's armor and the layer's that LayerOver keeps. Under a layer over their own clothes their
	// clothes count as the base, as the Dress page ticks them (docs/realtime-dress.md): `overOwn`
	// for what they wear, else as Wear decides it (no base armor, a layer's).
	// Contract: game thread; no preview is on, so what they wear is what Livery left on them.
	std::vector<RE::TESObjectARMO*> RowsArmor(const Assignment& a_assignment, RE::Actor& a_actor, const Due& a_due)
	{
		auto base = ArmorFor(a_assignment, a_due.row, a_due.outfit);
		if (!a_due.layerRow || a_due.layer == 0) {
			return base;
		}
		const auto layer = ArmorFor(a_assignment, *a_due.layerRow, a_due.layer);
		const bool overOwn = IsWorn(a_assignment, a_due) ? a_assignment.overOwn : a_due.outfit != OutfitRows::kNothing && base.empty() && !layer.empty();
		auto       layered = LayerOver(overOwn ? OwnClothes(a_actor, &a_assignment) : base, layer, a_due.layer);
		auto       armor = std::move(layered.base);
		armor.insert(armor.end(), layered.layer.begin(), layered.layer.end());
		return armor;
	}

	// RowsArmor for what they wear now (`worn`, `wornOutfit`, `layerRow`, `layer`).
	std::vector<RE::TESObjectARMO*> WornRowsArmor(const Assignment& a_assignment, RE::Actor& a_actor)
	{
		return RowsArmor(a_assignment, a_actor, WornDue(a_assignment));
	}

	// `a_ticked` with the items of what the rows put on that the player does not carry: with no
	// copies made for them (Settings::PlayerAddsMissingPieces off) they cannot tick those,
	// which leaves nothing off for good (CaptureWindow::Request::carriedOnly). One of the outfit
	// or the layer whose stored item a dressing borrows (Storage::HoldsFor) is none of those: the
	// Dress page lists it under its heading, so its missing tick is the user's.
	// Contract: game thread; `a_actor` is the player.
	std::vector<RE::TESObjectARMO*> WithNotCarried(const Assignment& a_assignment, RE::Actor& a_actor, std::vector<RE::TESObjectARMO*> a_ticked)
	{
		const auto base = ArmorFor(a_assignment, a_assignment.worn, a_assignment.wornOutfit);
		const bool layered = a_assignment.layerRow && a_assignment.layer != 0;
		const auto layer = layered ? ArmorFor(a_assignment, *a_assignment.layerRow, a_assignment.layer) : std::vector<RE::TESObjectARMO*>{};
		const bool borrows = MayBorrow(a_assignment, a_actor);
		const auto borrowed = [&](const std::vector<RE::TESObjectARMO*>& a_armor, std::uint32_t a_outfit, const RE::TESObjectARMO* a_piece) {
			return borrows && a_outfit != 0 && std::ranges::find(a_armor, a_piece) != a_armor.end() && Storage::HoldsFor(a_outfit, a_piece->GetFormID());
		};
		const auto counts = a_actor.GetInventoryCounts([](RE::TESBoundObject& a_object) { return a_object.IsArmor(); });
		for (const auto* due : { &base, &layer }) {
			for (auto* armor : *due) {
				const auto found = counts.find(armor);
				const bool carried = found != counts.end() && found->second > 0;
				if (!carried && !borrowed(layer, a_assignment.layer, armor) && !borrowed(base, a_assignment.wornOutfit, armor) &&
					std::ranges::find(a_ticked, armor) == a_ticked.end()) {
					a_ticked.push_back(armor);
				}
			}
		}
		return a_ticked;
	}

	// Leaves off on row `a_row` the items of library outfit `a_outfit` the Dress page's ticks
	// `a_ticked` leave unticked (OutfitRows::ExcludedByTicks), when the row holds the outfit.
	// Nobody is dressed here.
	void ExcludeUnticked(Assignment& a_assignment, Situation a_row, std::uint32_t a_outfit, const std::vector<RE::TESObjectARMO*>& a_ticked)
	{
		const auto* outfit = Library::Find(a_outfit);
		auto&       row = a_assignment.rows[RowOf(a_row)];
		if (!outfit || std::ranges::find(row.outfits, a_outfit) == row.outfits.end()) {
			return;  // SetExcluded's contract: the outfit is on the row
		}
		const auto armorOf = [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); };
		if (auto excluded = OutfitRows::ExcludedByTicks(Library::LoadedPieces(*outfit), OutfitRows::ExcludedOf(row, a_outfit), a_ticked, armorOf, SlotsOf)) {
			OutfitRows::SetExcluded(row, a_outfit, std::move(*excluded));
		}
	}

	// Whether their Default's list holds a base (Nothing too), worn or not: one none of whose
	// items is loaded or carried leaves them undressed with it still on the row. The Dress page's
	// ticks never become the Default's items over it, which would take it off (GivePieces).
	bool DefaultHoldsBase(const Assignment& a_assignment)
	{
		const auto& outfits = a_assignment.rows[RowOf(Situation::kDefault)].outfits;
		return std::ranges::any_of(outfits, [](std::uint32_t a_outfit) { return !Library::IsLayer(a_outfit); });
	}

	// An Apply's rows `a_rows` wear the outfit as the Wardrobe page shows it: the Dress page's
	// adjustment made for one of them (its base's row or its layer's) goes.
	void DropAdjustmentFor(Assignment& a_assignment, const std::vector<Situation>& a_rows)
	{
		const auto& adjustment = a_assignment.adjustment;
		const auto  given = [&a_rows](Situation a_row) { return std::ranges::find(a_rows, a_row) != a_rows.end(); };
		if (given(adjustment.row) || (adjustment.layerRow && given(*adjustment.layerRow))) {
			a_assignment.adjustment = {};
		}
	}

	// What the adjustment of the Dress page's ticks is made for (WearTicks), and the picks its
	// dressing takes: what they wear, which the ticks were read against. When another situation is
	// due by now (the poll waits while the window is open) the dressing erases it (WithAdjustment)
	// and wears that one's outfit as it is. Only for one who wears an outfit gone from the library
	// is it made for what that dressing wears in its place, which would erase one made for the gone
	// outfit; its picks then go to that dressing, so the row they wear, when random, is not drawn
	// twice.
	struct TicksDue
	{
		Due                due;
		Assignments::Picks picks;
	};

	TicksDue TicksDueOf(const Assignment& a_assignment, RE::Actor& a_actor)
	{
		if (!WearsGoneOutfit(a_assignment)) {
			return { .due = WornDue(a_assignment) };
		}
		const auto due = DueFor(a_assignment, LiveRows(a_assignment), Situations::Evaluate(a_actor, a_assignment.rows), {});
		return { .due = due, .picks = { .base = due.outfit, .layer = due.layerRow ? std::optional{ due.layer } : std::nullopt } };
	}

	// What a dressing for the Default alone would put on them (AtDefaultOf), without their
	// adjustment: what it is for, the armor Livery would put on (`livery`) and all they would wear
	// (`worn`: with their own clothes beside a layer over them, as the Dress page ticks them). A
	// random row wears what they wear for it, else its last pick, else the first on its list.
	struct DefaultDue
	{
		std::uint32_t                   outfit = 0;
		std::optional<Situation>        layerRow;
		std::uint32_t                   layer = 0;
		bool                            nothing = false;  // the base is Nothing: nothing beneath the layer, not their own clothes
		bool                            overOwn = false;  // a layer over their own clothes
		std::vector<RE::TESObjectARMO*> livery;
		std::vector<RE::TESObjectARMO*> worn;
	};

	// Contract: game thread.
	DefaultDue DefaultDueOf(const Assignment& a_assignment, RE::Actor& a_actor)
	{
		const auto  rows = LiveRows(a_assignment);
		const auto& row = rows[RowOf(Situation::kDefault)];
		const auto  first = [](std::size_t) -> std::size_t { return 0; };  // nothing is drawn
		DefaultDue  due{ .outfit = OutfitRows::Wears(row, row.chosen, first, Library::IsLayer),
			.layerRow = OutfitRows::ResolveLayer(rows, Situations::Applicable{}, Library::IsLayer, WearableLayer) };
		if (due.layerRow) {
			// What they wear for it, a draw of none too, else its last pick.
			const auto kept = a_assignment.layerRow == due.layerRow ? std::optional{ a_assignment.layer } :
			                  row.chosenLayer != 0                  ? std::optional{ row.chosenLayer } :
			                                                          std::nullopt;
			due.layer = OutfitRows::WearsLayer(row, kept, first, Library::IsLayer, WearableLayer);
		}
		const auto base = ArmorFor(a_assignment, Situation::kDefault, due.outfit);
		const auto layerArmor = due.layer != 0 ? ArmorFor(a_assignment, Situation::kDefault, due.layer) : std::vector<RE::TESObjectARMO*>{};
		due.nothing = due.outfit == OutfitRows::kNothing;
		const auto layered = WornOver(base, layerArmor, due.layer, due.nothing ? std::vector<RE::TESObjectARMO*>{} : OwnClothes(a_actor, &a_assignment));
		if (!base.empty()) {
			due.livery = layered.base;
		}
		due.livery.insert(due.livery.end(), layered.layer.begin(), layered.layer.end());
		due.overOwn = !due.nothing && base.empty() && !due.livery.empty();
		due.worn = layered.base;
		due.worn.insert(due.worn.end(), layered.layer.begin(), layered.layer.end());
		return due;
	}

	// Why a situation outfit put nothing on, so the Default went on instead (Redress).
	struct Fallback
	{
		Situation     row = Situation::kDefault;
		std::uint32_t outfit = 0;
		std::size_t   notCarried = 0;  // its pieces left out: not carried and adding was off
		std::size_t   refused = 0;     // its pieces the engine would not put on
		bool          loaded = false;  // any of its pieces is loaded
	};

	struct Redressed
	{
		Dressing::Result        result;    // the last dressing's: the Default's after a fallback
		std::optional<Fallback> fallback;  // set when the situation outfit put nothing on
	};

	// The HUD's clause for a fallback, without "Livery: " or the full stop: "you carry none of
	// the items of "Noble Robes" for Castle", or for the row's pieces (no outfit) "you carry none
	// of the items for Castle".
	std::string FallbackText(RE::Actor& a_actor, const Fallback& a_fallback)
	{
		using Strings::Text;
		const bool pieces = a_fallback.outfit == 0;
		auto       text = pieces ? Text::kHudFallbackItemsRefused : Text::kHudFallbackRefused;
		if (!a_fallback.loaded) {
			text = pieces ? Text::kHudFallbackItemsNotLoaded : Text::kHudFallbackNotLoaded;
		} else if (a_actor.IsPlayerRef()) {
			const bool notCarried = a_fallback.notCarried > 0 && a_fallback.refused == 0;
			if (pieces) {
				text = notCarried ? Text::kHudFallbackItemsNotCarried : Text::kHudFallbackItemsRefusedYou;
			} else {
				text = notCarried ? Text::kHudFallbackNotCarried : Text::kHudFallbackRefusedYou;
			}
		}
		return Strings::Format(text, QuotedOutfitName(a_fallback.outfit), SituationStore::Name(a_fallback.row), NameOf(a_actor));
	}

	// `a_text` with the notes of the last dressing (WithDressingNotes), then why the situation
	// outfit gave way, if it did.
	std::string WithRedressNotes(std::string a_text, RE::Actor& a_actor, const Redressed& a_redressed)
	{
		a_text = WithDressingNotes(std::move(a_text), a_redressed.result);
		if (a_redressed.fallback) {
			a_text = Strings::Format(Strings::Text::kHudNoteJoin, a_text, FallbackText(a_actor, *a_redressed.fallback));
		}
		return a_text;
	}

	// Dresses them for `a_now` unless they already wear what it is due (DueFor; `force` dresses
	// them anyway), the rows as LiveRows sees them. A situation's base that puts nothing on falls
	// back to the Default's, under the same layer, with a log line that says why. Returns the
	// dressing's result, or nullopt when nothing changed; the assignment's `worn`, `wornOutfit`,
	// `layerRow` and `layer` tell what went on.
	bool KeepsShieldOff(const Assignment& a_assignment, const RE::Actor& a_actor);

	// The armor of the shields among their pieces Livery keeps off them now (KeepsShieldOff, below):
	// none for one whose shield is on, put on in a fight or ticked by hand.
	std::vector<RE::FormID> KeptOffShields(const Assignment& a_assignment, RE::Actor& a_actor)
	{
		return KeepsShieldOff(a_assignment, a_actor) ? Dressing::ShieldsOff(a_actor, a_assignment.pieces) : std::vector<RE::FormID>{};
	}

	std::optional<Redressed> Redress(Assignment& a_assignment, RE::Actor& a_actor, const Situations::Applicable& a_now, const RedressOptions& a_options = {})
	{
		const auto rows = LiveRows(a_assignment);
		auto       due = DueFor(a_assignment, rows, a_now, a_options);
		if (!a_options.force && IsWorn(a_assignment, due)) {
			return std::nullopt;
		}
		// Contract: a dressing that keeps `worn` leaves a shield kept off before it off. Dress puts
		// every piece on, so it comes off again below, locked (docs/design.md §7 Switching); one
		// that moves `worn` is UnequipsWeaponsAfter's. Read before Wear, which puts it on.
		const auto before = a_assignment.worn;
		auto       keptOff = KeptOffShields(a_assignment, a_actor);
		std::erase_if(keptOff, [&a_options](RE::FormID a_shield) { return std::ranges::find(a_options.shieldsOn, a_shield) != a_options.shieldsOn.end(); });
		// Read before Wear, which changes what they wear and so a random Default's kept pick.
		const auto defaultOutfit = due.row != Situation::kDefault ? OutfitFor(a_assignment, rows, Situation::kDefault, a_options) : due.outfit;
		auto       worn = Wear(a_assignment, a_actor, due, a_options.leaveOut, a_options.items);
		Redressed  redressed{ .result = std::move(worn.result) };
		if (!worn.baseOn && due.row != Situation::kDefault) {
			// With no outfit the row's pieces were the base (ArmorFor).
			const bool  pieces = due.outfit == 0;
			const auto* stored = Library::Find(due.outfit);
			redressed.fallback = Fallback{ .row = due.row,
				.outfit = due.outfit,
				.notCarried = worn.baseNotCarried,
				.refused = worn.baseRefused,
				.loaded = pieces ? !ArmorFor(a_assignment, due.row, 0).empty() : stored && Library::HasLoadedPiece(*stored) };
			logger::info("No piece of the {} outfit \"{}\" went on {:08X}: {} not carried, {} could not be put on; the default outfit instead", Situations::Name(due.row),
				pieces ? "items not in the Wardrobe" : (stored ? stored->name : "no longer in the Wardrobe"), a_actor.GetFormID(), worn.baseNotCarried, worn.baseRefused);
			due.row = Situation::kDefault;
			due.outfit = defaultOutfit;
			redressed.result = Wear(a_assignment, a_actor, due, a_options.leaveOut, a_options.items).result;
		}
		if (!keptOff.empty() && a_assignment.worn == before && KeepsShieldOff(a_assignment, a_actor)) {
			Dressing::TakeOffAgain(a_actor, a_assignment.pieces, keptOff);
		}
		return redressed;
	}

	// Whether what their hands hold comes off after a dressing that began on row `a_before`, with
	// Nothing as the base then or not (`a_wasNothing`): never in combat, where they would take the
	// weapon out again at once. Nothing does on any row, the Default included, when the dressing
	// put it on (another row, or another base on the same row), so one who already wore it there
	// keeps what they drew since. Otherwise they wear another situation now, one that says so
	// (SituationRules::Rules::unequipWeapons); the Default, a fallback to it included, never does.
	// Contract: read before DropIfEmpty, which may end the record.
	bool UnequipsWeaponsAfter(const Assignment& a_assignment, RE::Actor& a_actor, Situation a_before, bool a_wasNothing)
	{
		if (a_actor.IsInCombat()) {
			return false;
		}
		const bool moved = a_assignment.worn != a_before;
		if (WearsNothing(a_assignment)) {
			return moved || !a_wasNothing;
		}
		if (!moved || a_assignment.worn == Situation::kDefault) {
			return false;
		}
		const auto* rules = SituationStore::RulesOf(a_assignment.worn);
		return rules && rules->unequipWeapons;
	}

	// Whether a put-back leaves a shield of theirs off (Dressing::PutBackOn): while they wear what
	// UnequipsWeaponsAfter empties their hands for, Nothing as the base or a situation that says
	// so, as long as they are out of combat: in a fight a put-back takes Livery's lock off it and
	// puts it on (Dressing::UnequipHands leaves the lock on), and then it stays on until the next
	// dressing.
	bool KeepsShieldOff(const Assignment& a_assignment, const RE::Actor& a_actor)
	{
		if (a_actor.IsInCombat()) {
			return false;
		}
		if (WearsNothing(a_assignment)) {
			return true;
		}
		if (a_assignment.worn == Situation::kDefault) {
			return false;
		}
		const auto* rules = SituationStore::RulesOf(a_assignment.worn);
		return rules && rules->unequipWeapons;
	}

	void UnequipWeapons(RE::Actor& a_actor, Situation a_row)
	{
		// Found again: the callers' DropIfEmpty may have ended the record, which then had no piece.
		auto*                        assignment = FindAssignment(a_actor.GetFormID());
		std::vector<Dressing::Piece> none;
		const auto                   taken = Dressing::UnequipHands(a_actor, assignment ? assignment->pieces : none);
		logger::info("Unequipped {} item(s) in {:08X}'s hands for {}", taken, a_actor.GetFormID(), Situations::Name(a_row));
	}

	// Children and the dead are never dressed; a HUD message says why.
	bool CanBeDressed(RE::Actor& a_actor)
	{
		if (a_actor.IsChild()) {
			Notify(Strings::Get(Strings::Text::kHudChildrenNotDressed));
			return false;
		}
		if (a_actor.IsDead()) {
			Notify(Strings::Format(Strings::Text::kHudDead, NameOf(a_actor)));
			return false;
		}
		return true;
	}

	// Row `a_row` gets library outfit `a_outfit`, leaving `a_excluded` off (OutfitRows::Give; a
	// base drops the row's pieces, a layer goes over them). Nobody is dressed here.
	void GiveRow(Assignment& a_assignment, Situation a_row, std::uint32_t a_outfit, const std::vector<RE::FormID>& a_excluded = {})
	{
		OutfitRows::Give(a_assignment.rows[RowOf(a_row)], a_outfit, a_excluded, Library::IsLayer);
	}

	// The row Assign gives the Default: library outfit `a_outfit` with all its items (GiveRow),
	// or with `a_outfit` 0 `a_armor` as its pieces (OutfitRows::GivePieces). Nobody is dressed
	// here.
	void GiveAssigned(Assignment& a_assignment, const std::vector<RE::TESObjectARMO*>& a_armor, std::uint32_t a_outfit)
	{
		if (a_outfit != 0) {
			GiveRow(a_assignment, Situation::kDefault, a_outfit);
			return;
		}
		OutfitRows::GivePieces(a_assignment.rows[RowOf(Situation::kDefault)], FormIDsOf(a_armor), Library::IsLayer);
	}

	// The rows Change makes: the removed ones lose the outfit, the assigned ones get it.
	// Nobody is dressed here.
	// Contract: no row is in both lists.
	void ApplyChanges(Assignment& a_assignment, const Assignments::Changes& a_changes)
	{
		for (const auto row : a_changes.remove) {
			OutfitRows::Take(a_assignment.rows[RowOf(row)], a_changes.outfit);
		}
		for (const auto row : a_changes.assign) {
			GiveRow(a_assignment, row, a_changes.outfit, a_changes.excluded);
		}
	}

	// The HUD's head for the rows Change made: `Livery: Lydia: "Guard" for Town; no outfit for
	// Castle any more`, each change's parts in turn, without what they wear after it.
	// Contract: right after ApplyChanges; every caller assigns each outfit to a row, so there is
	// always a part to name.
	std::string ChangeHeadText(RE::Actor& a_actor, const Assignment& a_assignment, std::span<const Assignments::Changes> a_changes)
	{
		using Strings::Text;
		std::string parts;
		const auto  add = [&parts](const std::string& a_part) {
			parts = parts.empty() ? a_part : Strings::Format(Text::kHudNoteJoin, parts, a_part);
		};
		for (const auto& change : a_changes) {
			// A removed row that still holds an outfit is a random one with others on its list.
			std::vector<Situation> emptied;
			std::vector<Situation> kept;
			for (const auto row : change.remove) {
				(OutfitRows::HoldsAny(a_assignment.rows[RowOf(row)]) ? kept : emptied).push_back(row);
			}
			if (!change.assign.empty()) {
				add(Strings::Format(Text::kHudPartFor, QuotedOutfitName(change.outfit), JoinSituations(change.assign)));
			}
			if (!emptied.empty()) {
				add(Strings::Format(Text::kHudPartNoOutfit, JoinSituations(emptied)));
			}
			if (!kept.empty()) {
				add(Strings::Format(Text::kHudPartNoLonger, QuotedOutfitName(change.outfit), JoinSituations(kept)));
			}
		}
		return Strings::Format(Text::kHudChangeHead, NameOf(a_actor), parts);
	}

	// The outfit of one kind (a layer with `a_layer`, else a base) row `a_row` gains first in
	// `a_rows` while it is random; 0 for none.
	std::uint32_t Gained(const Assignment& a_assignment, const OutfitRows::Rows& a_rows, Situation a_row, bool a_layer)
	{
		const auto& before = a_assignment.rows[RowOf(a_row)].outfits;
		const auto& after = a_rows[RowOf(a_row)];
		if (!after.random) {
			return 0;
		}
		const auto gained = std::ranges::find_if(after.outfits, [&before, a_layer](std::uint32_t a_outfit) {
			return Library::IsLayer(a_outfit) == a_layer && std::ranges::find(before, a_outfit) == before.end();
		});
		return gained != after.outfits.end() ? *gained : 0;
	}

	// The outfits the random rows they wear now gain first in `a_rows`, which their next
	// dressing wears as the picks (docs/situation-management-ui.md §1): the base the row of
	// their base gains, and the layer that row gains, else the row of their layer; none while
	// nothing is on them.
	Assignments::Picks GainedPicks(const Assignment& a_assignment, const OutfitRows::Rows& a_rows)
	{
		Assignments::Picks picks;
		if (!IsDressed(a_assignment)) {
			return picks;
		}
		picks.base = Gained(a_assignment, a_rows, a_assignment.worn, false);
		auto layer = Gained(a_assignment, a_rows, a_assignment.worn, true);
		if (layer == 0 && a_assignment.layerRow) {
			layer = Gained(a_assignment, a_rows, *a_assignment.layerRow, true);
		}
		if (layer != 0) {
			picks.layer = layer;
		}
		return picks;
	}

	// The library outfit's loaded pieces not in `a_armor`.
	std::vector<RE::TESObjectARMO*> PiecesNotIn(std::uint32_t a_outfit, const std::vector<RE::TESObjectARMO*>& a_armor)
	{
		const auto* outfit = Library::Find(a_outfit);
		auto        pieces = outfit ? Library::LoadedPieces(*outfit) : std::vector<RE::TESObjectARMO*>{};
		std::erase_if(pieces, [&a_armor](const RE::TESObjectARMO* a_piece) { return std::ranges::find(a_armor, a_piece) != a_armor.end(); });
		return pieces;
	}

	// --- Release --------------------------------------------------------------

	// Whether a release or a redress takes the copy of `a_piece` back (Dressing::Release): a copy
	// Livery added, unless the player enchanted, tempered or renamed it since.
	// Contract: game thread.
	bool TakesBack(RE::Actor& a_actor, const Dressing::Piece& a_piece)
	{
		if (!a_piece.added) {
			return false;
		}
		const auto item = Dressing::IdentityOf(a_actor, a_piece.key);
		return !item || StorageRules::IsPlain(*item);
	}

	// Takes off what Livery did to them and forgets them. `removeCopies` also takes back
	// the copies it added; `putBack` puts their own pieces it took off on again. A corpse
	// gets both only with [General] CorpseLoot = Original (ReleaseDead). The Wardrobe's storage
	// releases them too (Storage::Release): what it lent them goes back to it, an NPC's own items
	// come back to them. Returns how many went back on.
	// Contract: game thread.
	std::size_t ReleaseActor(RE::Actor& actor, bool removeCopies, bool putBack)
	{
		const auto found = std::ranges::find(g_assignments, actor.GetFormID(), &Assignment::actor);
		if (found == g_assignments.end()) {
			return 0;
		}
		ForgetGoneItems(*found, actor);  // before Release takes the copies back and PutBack puts theirs on
		const auto assignment = std::move(*found);
		g_assignments.erase(found);
		SyncManaged();
		Dressing::Release(actor, assignment.pieces, removeCopies);
		Dressing::UnlockOutfitCopies(actor, assignment.lockedCopies);  // before PutBack, which skips a locked copy
		const auto putBackCount = putBack ? Dressing::PutBack(actor, assignment.takenOff) : 0;
		// After Release, whose locks would keep a worn one on, and PutBack, so an item of theirs
		// from the storage goes on only in the slots their own pieces leave free. ReleaseDead
		// forgot a corpse's first.
		if (const auto returned = Storage::Release(actor); returned > 0) {
			logger::info("Returned {} item(s) lent to {:08X} to the Wardrobe's storage", returned, actor.GetFormID());
		}
		return putBackCount;
	}

	// --- Load, death ----------------------------------------------------------
	//
	// Contract: game thread (SKSE tasks from the event sinks), all.

	// None of the pieces Livery put on them is in their inventory any more (an outfit change,
	// an inventory reset, a script that took their items): the guard would keep their outfit
	// items off and leave them naked, so their own clothes go back on, as Restore leaves them.
	// The record keeps their rows: a situation row dresses them again at their next change of
	// situation; with no row holding an outfit or random it ends (DropIfEmpty), and the window
	// dresses them next.
	// Contract: `a_assignment` is stale after this.
	void ReturnToOwnClothes(Assignment& a_assignment, RE::Actor& a_actor)
	{
		const auto id = a_actor.GetFormID();
		Dressing::UnlockOutfitCopies(a_actor, a_assignment.lockedCopies);  // before PutBack, which skips a locked copy
		const auto putBack = Dressing::PutBack(a_actor, a_assignment.takenOff);
		// Their own items the storage keeps that they wore go on with their own clothes, as Wear's.
		Storage::TakeBack(a_actor, [](const StorageRules::Owned& a_owned) { return a_owned.worn; });
		const auto outfitItems = Dressing::PutOnOutfitItems(a_actor);
		Storage::Settle(a_actor);  // an item lent to them that they still carry is no piece of theirs
		a_assignment.pieces.clear();
		a_assignment.takenOff.clear();
		a_assignment.lockedCopies.clear();
		a_assignment.overOwn = false;
		logger::info("None of Livery's pieces on {:08X} is in their inventory any more; {} of their own piece(s) and {} outfit item(s) went back on", id,
			putBack, outfitItems);
		DropIfEmpty(id);
		SyncManaged();
	}

	// When they carry none of the pieces Livery put on them any more, their own clothes go back
	// on (ReturnToOwnClothes). A follower going through a door with the player, or an item
	// taken from them, need not reload their 3D (docs/design.md §6), so this runs at their 3D
	// load, at a menu's close after the replenish, and at each take-off check after the
	// worn-gear pass. Returns whether it did; `a_assignment` is stale then. One in Nothing stays
	// in it when the layer's pieces are gone: nothing of their own was due on them.
	bool ReturnIfPiecesGone(Assignment& a_assignment, RE::Actor& a_actor)
	{
		if (a_assignment.pieces.empty() || WearsNothing(a_assignment) || Dressing::CarriesAny(a_actor, a_assignment.pieces)) {
			return false;
		}
		ReturnToOwnClothes(a_assignment, a_actor);
		return true;
	}

	// Settings::CorpseLootMode (read here, once per death event) decides what their corpse
	// holds. Both: the locks go, the copies stay lootable, and their own pieces stay in the
	// inventory, as in vanilla. Livery: the same, but their own pieces Livery took off are
	// removed (Dressing::RemoveOwnCopies keeps the enchanted, quest items and listed armor),
	// unless they are unique; what they still wear (beneath a layer) stays. Original: they are
	// released as Unassign does, so the corpse's loot is what it would be without Livery: the
	// copies Livery added go, the instances the player gave stay, and their own pieces go back
	// on. The player's death is as with Both.
	// `a_dead` is the TESDeathEvent's flag: false as they start to die, true once they are
	// dead. Original's change of clothes waits for the second, so that it does not show during
	// a kill move; the record stays until then. An event that never comes (a save or a cell
	// left in between) is made up for at their next 3D load (PutPiecesBackOn).
	void ReleaseDead(RE::FormID a_actor, bool a_dead)
	{
		auto* assignment = FindAssignment(a_actor);
		auto* actor = assignment ? RE::TESForm::LookupByID<RE::Actor>(a_actor) : nullptr;
		if (!actor) {
			return;
		}
		ForgetGoneItems(*assignment, *actor);  // before RemoveOwnCopies reads their own copies taken off
		using Settings::CorpseLoot;
		const auto mode = actor->IsPlayerRef() ? CorpseLoot::kBoth : Settings::CorpseLootMode();
		if (mode == CorpseLoot::kOriginal) {
			if (!a_dead) {
				return;
			}
			Storage::ForgetDead(a_actor);  // the items lent to them stay on the corpse
			const auto putBack = ReleaseActor(*actor, true, true);
			logger::info("Released {:08X}, who died; took Livery's copies back and put {} of their own piece(s) back on", a_actor, putBack);
			return;
		}
		const auto* base = actor->GetActorBase();
		const bool  removeOwn = mode == CorpseLoot::kLivery && base && !base->IsUnique();
		auto        takenOff = removeOwn ? assignment->takenOff : std::vector<Dressing::InstanceKey>{};
		// An item the storage lent them is the player's, never their own: one whose return did not
		// take can be among the copies taken off.
		std::erase_if(takenOff, [&](const Dressing::InstanceKey& a_key) {
			const auto item = Dressing::IdentityOf(*actor, a_key);
			return item && Storage::IsLent(a_actor, *item);
		});
		// They stay on the corpse. The player's are theirs still: Storage::Release, in ReleaseActor,
		// gives back what the storage holds of their own.
		if (!actor->IsPlayerRef()) {
			Storage::ForgetDead(a_actor);
		}
		ReleaseActor(*actor, false, false);  // `assignment` is stale from here
		if (takenOff.empty()) {
			logger::info("Released {:08X}, who died", a_actor);
			return;
		}
		const auto removed = Dressing::RemoveOwnCopies(*actor, takenOff);
		logger::info("Released {:08X}, who died; removed {} of the {} own piece(s) Livery had taken off", a_actor, removed, takenOff.size());
	}

	void PutPiecesBackOn(RE::FormID a_actor)
	{
		if (a_actor == g_suspended) {
			return;  // the preview has them off on purpose
		}
		auto* assignment = FindAssignment(a_actor);
		auto* actor = assignment ? RE::TESForm::LookupByID<RE::Actor>(a_actor) : nullptr;
		if (!actor) {
			return;
		}
		if (actor->IsDead()) {
			ReleaseDead(a_actor, true);  // the death event with `dead` set never came
			return;
		}
		if (ReturnIfPiecesGone(*assignment, *actor)) {
			return;
		}
		if (const auto count = Dressing::PutBackOn(*actor, assignment->pieces, KeepsShieldOff(*assignment, *actor)); count > 0) {
			logger::info("Put {} piece(s) back on or locked again on {:08X}", count, a_actor);
		}
		// After PutBackOn, so their clothes fill only the slots the layer leaves free.
		PutOwnClothesOn(*assignment, *actor);
		// After PutBackOn, so the pieces it put on again count as worn.
		if (const auto count = Dressing::TakeOffExtras(*actor, assignment->pieces, assignment->lockedCopies, OthersOf(*assignment)); count > 0) {
			logger::info("Took off {} item(s) worn outside Livery's pieces on {:08X}", count, a_actor);
		}
		LockNewOutfitCopies(*assignment, *actor);
	}

	// At their 3D load: PutPiecesBackOn, unless another mod has them in a scene or a bath
	// (SceneMods), which dresses them again itself; the next 3D load or worn-gear pass after it
	// puts on and locks again what it left off.
	void PutPiecesBackOnLoaded(RE::FormID a_actor)
	{
		const auto* actor = RE::TESForm::LookupByID<RE::Actor>(a_actor);
		if (const auto mod = actor ? SceneMods::FindHoldingMod(*actor) : std::string_view{}; !mod.empty()) {
			logger::info("Left {:08X} as they are at their 3D load: {} has them in a scene or a bath", a_actor, mod);
			return;
		}
		PutPiecesBackOn(a_actor);
	}

	// The armor of the Wardrobe outfits they wear, the base's and the layer's: the items taken in
	// a menu that a replenish may add a copy of (Dressing::Replenish).
	std::vector<RE::FormID> WardrobeArmorWorn(const Assignment& a_assignment)
	{
		std::vector<RE::FormID> armor;
		for (const auto id : { a_assignment.wornOutfit, a_assignment.layer }) {
			if (const auto* outfit = id != 0 ? Library::Find(id) : nullptr) {
				for (const auto* piece : Library::LoadedPieces(*outfit)) {
					armor.push_back(piece->GetFormID());
				}
			}
		}
		return armor;
	}

	// Takes `a_gone`, items not in the Wardrobe taken from them in a menu, out of what their rows
	// put on, so no later dressing adds a copy of them: out of their adjustment's added items, and
	// out of the Default's items while they wear those. A group's member keeps their rows, which
	// change only by DressMember; their adjustment is theirs.
	void ForgetTaken(Assignment& a_assignment, const std::vector<RE::FormID>& a_gone)
	{
		const auto gone = [&a_gone](std::uint32_t a_armor) { return std::ranges::find(a_gone, a_armor) != a_gone.end(); };
		std::erase_if(a_assignment.adjustment.added, gone);
		if (a_assignment.groups.empty() && a_assignment.worn == Situation::kDefault && a_assignment.wornOutfit == 0) {
			std::erase_if(a_assignment.rows[RowOf(Situation::kDefault)].pieces, gone);
		}
	}

	// Whether a menu left none of the Default's items on their row (ForgetTaken) while the layer
	// stays on them: the layer now goes over their own clothes, a change IsWorn does not see,
	// since their rows' outfits and layer are the same.
	bool WearsLayerAlone(const Assignment& a_assignment)
	{
		return IsDressed(a_assignment) && !a_assignment.overOwn && a_assignment.layer != 0 && a_assignment.worn == Situation::kDefault &&
		       a_assignment.wornOutfit == 0 && a_assignment.rows[RowOf(Situation::kDefault)].pieces.empty();
	}

	// Dresses them again after a menu left the layer alone on them (WearsLayerAlone): the layer
	// over their own clothes, less `a_addedGone`, the copies Livery added that the player took
	// there, which stay gone (Dressing::Replenish). Synced as after every dressing (SyncManaged):
	// one that leaves nothing of Livery's on them (a layer that keeps the items beneath, dropped
	// over their own helmet; the layer's situation over) leaves the own-outfit guard's list, or
	// their outfit would stay off after their next 3D load.
	void RedressOverOwnClothes(Assignment& a_assignment, RE::Actor& a_actor, const std::vector<RE::FormID>& a_addedGone)
	{
		const auto     id = a_actor.GetFormID();
		RedressOptions options{ .force = true };
		for (const auto armor : a_addedGone) {
			if (auto* form = RE::TESForm::LookupByID<RE::TESObjectARMO>(armor)) {
				options.leaveOut.push_back(form);
			}
		}
		Redress(a_assignment, a_actor, Situations::Evaluate(a_actor, a_assignment.rows), options);
		logger::info("Dressed {:08X} again for {}, the default's items taken in a menu: {} piece(s) on", id, Situations::Name(a_assignment.worn),
			a_assignment.pieces.size());
		// WearsLayerAlone ruled Nothing out as the base they wore, on the Default's row.
		const bool unequip = UnequipsWeaponsAfter(a_assignment, a_actor, Situation::kDefault, false);
		const auto worn = a_assignment.worn;  // read before DropIfEmpty, which may end the record
		DropIfEmpty(id);
		SyncManaged();
		if (unequip) {
			UnequipWeapons(a_actor, worn);
		}
	}

	// The pieces the player took from them in the menu that just closed go on again, so the
	// outfit does not change by itself: items of the Wardrobe outfits they wear as copies when
	// they carry none; other items only from a copy they carry, else they stay off and leave
	// their rows (ForgetTaken); a shield their situation's Unequip weapons keeps off goes off
	// again at once, locked (KeepsShieldOff). With none of the pieces left after that (only
	// Livery's copies were taken, which are not replaced, or items not in the Wardrobe), their
	// own clothes go back on; with only the layer's left after the Default's items, they are
	// dressed again, the layer over their own clothes (RedressOverOwnClothes). Then a better copy
	// the player gave them goes on in place of a worn piece, and armor the engine put on them
	// outside the pieces (a helmet given for a slot the outfit leaves empty) comes off. First, a
	// locked outfit copy the player took there is unlocked (UnlockTakenCopies), and an item on
	// loan to them the player took there is on loan no more (Storage::EndLoansGone). This runs while
	// another mod has them in a scene or a bath too: held off, a layer left alone would stay so
	// after that mod dresses them.
	void ReplenishTaken(RE::FormID a_actor)
	{
		if (a_actor == g_suspended) {
			return;  // the preview has them off on purpose
		}
		auto* assignment = FindAssignment(a_actor);
		auto* actor = assignment ? RE::TESForm::LookupByID<RE::Actor>(a_actor) : nullptr;
		if (!actor || actor->IsDead()) {
			return;
		}
		UnlockTakenCopies(*assignment, a_actor);
		ForgetGoneItems(*assignment, *actor);  // what the player took there; Replenish and Upgrade tag
		// An item on loan to them the player took there is the player's now: its loan ends here,
		// not at their next dressing (Storage::Settle), so no list shows it as theirs meanwhile.
		// Before Replenish, whose copy would answer the loan of a plain item.
		Storage::EndLoansGone(*actor);
		// By the storage's order, as their dressing picked them; nothing is lent here.
		const auto rules = RulesFor(WornDue(*assignment));
		const auto replenished = Dressing::Replenish(*actor, assignment->pieces, WardrobeArmorWorn(*assignment), assignment->lockedCopies,
			KeepsShieldOff(*assignment, *actor), rules);
		if (replenished.count > 0) {
			logger::info("Replenished {} piece(s) on {:08X} taken in a menu", replenished.count, a_actor);
		}
		bool layerAlone = false;
		if (!replenished.gone.empty()) {
			ForgetTaken(*assignment, replenished.gone);
			logger::info("Left {} item(s) taken in a menu off {:08X}", replenished.gone.size(), a_actor);
			// ReturnIfPiecesGone below sees no pieces as their own clothes already.
			if (!IsDressed(*assignment)) {
				ReturnToOwnClothes(*assignment, *actor);
				return;
			}
			layerAlone = WearsLayerAlone(*assignment);
		}
		// Before the layer's redress: with the layer's copies taken too, none is left to dress.
		if (ReturnIfPiecesGone(*assignment, *actor)) {
			return;
		}
		if (layerAlone) {
			RedressOverOwnClothes(*assignment, *actor, replenished.addedGone);
			return;
		}
		if (const auto count = Dressing::Upgrade(*actor, assignment->pieces, rules); count > 0) {
			logger::info("Upgraded {} piece(s) on {:08X} to a better copy", count, a_actor);
		}
		// After Upgrade, so a better copy it put on counts as a piece.
		if (const auto count = Dressing::TakeOffExtras(*actor, assignment->pieces, assignment->lockedCopies, OthersOf(*assignment)); count > 0) {
			logger::info("Took off {} item(s) worn outside Livery's pieces on {:08X}", count, a_actor);
		}
		LockNewOutfitCopies(*assignment, *actor);
	}

	// An armor item left them (ContainerSink): the keys of what is gone are forgotten
	// (ForgetGoneItems) before an item that reaches them next can get one's number, which the
	// event does not carry (it holds the number the destination gave). While a trade or container
	// menu lists them, the outfit copies the player took there are unlocked first, as at its close:
	// UnlockTakenCopies finds them by the keys ForgetGoneItems drops.
	void ForgetLeftItems(RE::FormID a_actor)
	{
		auto* assignment = FindAssignment(a_actor);
		auto* actor = assignment ? RE::TESForm::LookupByID<RE::Actor>(a_actor) : nullptr;
		if (!actor) {
			return;
		}
		if (g_shownInMenu.load() == a_actor) {
			UnlockTakenCopies(*assignment, a_actor);
		}
		ForgetGoneItems(*assignment, *actor);
	}

	// Armor the engine put on them that Livery keeps off comes off at once: given while the
	// trade, container or pickpocket menu is open (a helmet for a slot the outfit leaves empty),
	// not as it closes, or put on by the worn-gear pass's best-armor step (their outfit items or
	// a hat after a dressing took them off). With none of the pieces left, their own clothes go
	// back on instead (ReturnIfPiecesGone), except while a trade or container menu lists them:
	// the pieces the player took there go on again as it closes (ReplenishTaken). The pieces they
	// carry that came off go on again first, while such a menu lists them (a give there after
	// console killall took every piece off, 2026-12-08) and with `a_afterPass`, in place of the
	// pass's call OwnOutfitGuard left out, which would put their own outfit on again: after a
	// script's UnequipAll the best-armor step alone chose what they wore (2026-12-08). A mod that
	// undresses them is so left alone until the next pass, as the game leaves it. `a_when` ends
	// the log line. With `a_afterPass`, under a layer over their own clothes, their clothes go on
	// again too (PutOwnClothesOn), in place of that call; not from the equip sink, which each
	// item put on would bring back here. A pass while another mod has them in a scene or a bath
	// (SceneMods) changes nothing here: that mod dresses them again itself. Returns whether what
	// they wear changed.
	bool TakeOffGiven(RE::FormID a_actor, std::string_view a_when, bool a_afterPass)
	{
		if (a_actor == g_suspended) {
			return false;  // the preview has them off on purpose
		}
		auto* assignment = FindAssignment(a_actor);
		auto* actor = assignment ? RE::TESForm::LookupByID<RE::Actor>(a_actor) : nullptr;
		if (!actor || actor->IsDead()) {
			return false;
		}
		if (a_afterPass) {
			if (const auto mod = SceneMods::FindHoldingMod(*actor); !mod.empty()) {
				logger::info("Left {:08X} as they are {}: {} has them in a scene or a bath", a_actor, a_when, mod);
				return false;
			}
		}
		// Only a halted game needs the rebuild: it costs, and its NiNodeUpdate event makes
		// body-morph mods refit, for a change a running game's actor update shows anyway.
		const auto refreshIfHalted = [actor] {
			if (Dressing::GameHalted()) {
				Dressing::RefreshModel(*actor);
			}
		};
		const bool inMenu = g_shownInMenu.load() == a_actor;
		if (!inMenu && ReturnIfPiecesGone(*assignment, *actor)) {
			refreshIfHalted();
			return true;
		}
		const auto putBack = (inMenu || a_afterPass) ? Dressing::PutBackOn(*actor, assignment->pieces, KeepsShieldOff(*assignment, *actor)) : 0;
		if (putBack > 0) {
			logger::info("Put {} piece(s) back on or locked again on {:08X} {}", putBack, a_actor, a_when);
		}
		// After PutBackOn, so their clothes fill only the slots the layer leaves free.
		const auto putOn = a_afterPass ? PutOwnClothesOn(*assignment, *actor) : 0;
		const auto count = Dressing::TakeOffExtras(*actor, assignment->pieces, assignment->lockedCopies, OthersOf(*assignment));
		if (count > 0) {
			logger::info("Took off {} item(s) worn outside Livery's pieces on {:08X} {}", count, a_actor, a_when);
			if (inMenu) {
				UnlockTakenCopies(*assignment, a_actor);  // the lock pass forgets a copy the player took
			}
			LockNewOutfitCopies(*assignment, *actor);
		}
		if (putBack == 0 && putOn == 0 && count == 0) {
			return false;  // nothing changed: no lock pass either, this runs after every worn-gear pass
		}
		refreshIfHalted();
		return true;
	}

	// --- Co-save --------------------------------------------------------------
	//
	// Record ASGN v6: assignment count; per assignment the actor FormID, the library outfit
	// worn (wornOutfit), the piece count, per piece its instance key (armor FormID, the
	// ExtraUniqueID's baseID and uniqueID; both 0 for a piece whose item left them), added and
	// locked; the count of their own copies
	// taken off and their instance keys; the count of their outfit copies Livery locked and
	// their instance keys; the Default's piece count (Row::pieces) and their armor FormIDs;
	// the situation of the row worn; the row count (one byte), per row its situation, random
	// (one byte), chosen, the outfit count and the outfit ids. A situation is stored by its key
	// (Situations::Name): its length (one byte) and its characters, so situations can be
	// added and removed without a new version. A record of another version is not read.
	// Contract: SKSE calls the three callbacks from the game's save, load and revert, on
	// the game thread.

	template <class T>
	bool Write(const SKSE::SerializationInterface& a_intfc, const T& a_value)
	{
		return a_intfc.WriteRecordData(a_value);
	}

	template <class T>
	bool Read(const SKSE::SerializationInterface& a_intfc, T& a_value)
	{
		return a_intfc.ReadRecordData(a_value) == sizeof(T);
	}

	bool WriteKey(const SKSE::SerializationInterface& a_intfc, const Dressing::InstanceKey& a_key)
	{
		return Write(a_intfc, a_key.armor) && Write(a_intfc, a_key.baseID) && Write(a_intfc, a_key.uniqueID);
	}

	// Reads one instance key; its FormIDs are fixed for the current load order. Returns
	// false when the record ends early; `resolved` is false when a form's plugin is gone. A
	// baseID 0 (a piece whose item left them, ForgetGoneItems) stays 0.
	bool ReadKey(const SKSE::SerializationInterface& a_intfc, Dressing::InstanceKey& a_key, bool& a_resolved)
	{
		if (!Read(a_intfc, a_key.armor) || !Read(a_intfc, a_key.baseID) || !Read(a_intfc, a_key.uniqueID)) {
			return false;
		}
		a_resolved = a_intfc.ResolveFormID(a_key.armor, a_key.armor) && (a_key.baseID == 0 || a_intfc.ResolveFormID(a_key.baseID, a_key.baseID));
		return true;
	}

	// A key count and the keys.
	bool WriteKeys(const SKSE::SerializationInterface& a_intfc, const std::vector<Dressing::InstanceKey>& a_keys)
	{
		bool written = Write(a_intfc, static_cast<std::uint32_t>(a_keys.size()));
		for (const auto& key : a_keys) {
			written = written && WriteKey(a_intfc, key);
		}
		return written;
	}

	// Reads what WriteKeys wrote. A key whose plugin is gone is dropped. Returns false when the
	// record ends early.
	bool ReadKeys(const SKSE::SerializationInterface& a_intfc, std::vector<Dressing::InstanceKey>& a_keys)
	{
		std::uint32_t count = 0;
		if (!Read(a_intfc, count)) {
			return false;
		}
		for (; count > 0; --count) {
			Dressing::InstanceKey key;
			bool                  resolved = false;
			if (!ReadKey(a_intfc, key, resolved)) {
				return false;
			}
			if (resolved) {
				a_keys.push_back(key);
			}
		}
		return true;
	}

	bool WriteSituationKey(const SKSE::SerializationInterface& a_intfc, std::string_view a_key)
	{
		return Write(a_intfc, static_cast<std::uint8_t>(a_key.size())) && a_intfc.WriteRecordData(a_key.data(), static_cast<std::uint32_t>(a_key.size()));
	}

	bool WriteSituation(const SKSE::SerializationInterface& a_intfc, Situation a_situation)
	{
		return WriteSituationKey(a_intfc, Situations::Name(a_situation));
	}

	bool WriteRow(const SKSE::SerializationInterface& a_intfc, std::string_view a_key, const OutfitRows::Row& a_row)
	{
		bool written = WriteSituationKey(a_intfc, a_key) && Write(a_intfc, static_cast<std::uint8_t>(a_row.random)) &&
		               Write(a_intfc, a_row.chosen) && Write(a_intfc, static_cast<std::uint32_t>(a_row.outfits.size()));
		for (const auto outfit : a_row.outfits) {
			written = written && Write(a_intfc, outfit);
		}
		return written;
	}

	bool WriteAssignment(const SKSE::SerializationInterface& a_intfc, const Assignment& a_assignment)
	{
		bool written = Write(a_intfc, a_assignment.actor) && Write(a_intfc, a_assignment.wornOutfit) &&
		               Write(a_intfc, static_cast<std::uint32_t>(a_assignment.pieces.size()));
		for (const auto& [key, added, locked] : a_assignment.pieces) {
			written = written && WriteKey(a_intfc, key) && Write(a_intfc, static_cast<std::uint8_t>(added)) && Write(a_intfc, static_cast<std::uint8_t>(locked));
		}
		written = written && WriteKeys(a_intfc, a_assignment.takenOff) && WriteKeys(a_intfc, a_assignment.lockedCopies);
		// The Default's pieces: no other row has any.
		const auto& defaultPieces = a_assignment.rows[RowOf(Situation::kDefault)].pieces;
		written = written && Write(a_intfc, static_cast<std::uint32_t>(defaultPieces.size()));
		for (const auto armor : defaultPieces) {
			written = written && Write(a_intfc, armor);
		}
		// Every situation's row, an empty one for a row never stored (OutfitRows::Rows), then the
		// kept rows.
		// Contract: rows are kept only while situations.json cannot be read, when Count() is the
		// presets alone; the record they were read from held the presets' rows too, so the
		// count still fits in a byte.
		const auto rows = Situations::Count();
		written = written && WriteSituation(a_intfc, a_assignment.worn) && Write(a_intfc, static_cast<std::uint8_t>(rows + a_assignment.kept.size()));
		for (std::size_t i = 0; i < rows; ++i) {
			written = written && WriteRow(a_intfc, Situations::Name(static_cast<Situation>(i)), a_assignment.rows[i]);
		}
		for (const auto& [key, row] : a_assignment.kept) {
			written = written && WriteRow(a_intfc, key, row);
		}
		return written;
	}

	// Calls `a_call(actor, key, row)` for every row stored, kept rows included, as the records
	// of a row's outfits (EXCL, CHNC, LAYR) name them: by the actor and the situation's key.
	template <class Call>
	void ForEachStoredRow(Call&& a_call)
	{
		for (const auto& assignment : g_assignments) {
			if (!IsStored(assignment)) {
				continue;
			}
			for (std::size_t i = 0; i < assignment.rows.size(); ++i) {
				a_call(assignment.actor, Situations::Name(static_cast<Situation>(i)), assignment.rows[i]);
			}
			for (const auto& [key, row] : assignment.kept) {
				a_call(assignment.actor, std::string_view{ key }, row);
			}
		}
	}

	// The entries of every stored row's `a_list` (Row::excluded, Row::chances).
	template <class Entry>
	std::uint32_t CountRowEntries(std::vector<Entry> OutfitRows::Row::* a_list)
	{
		std::uint32_t count = 0;
		ForEachStoredRow([&count, a_list](RE::FormID, std::string_view, const OutfitRows::Row& a_row) { count += static_cast<std::uint32_t>((a_row.*a_list).size()); });
		return count;
	}

	// Record EXCL v2, written after ASGN while a row's outfit leaves items off
	// (OutfitRows::Exclusion): entry count; per entry the actor FormID, the row's situation (by
	// its key, as in ASGN), the outfit id, the armor count and the armor FormIDs. A record
	// of its own, so a Livery that does not know EXCL skips it and dresses every item.

	void SaveExclusions(SKSE::SerializationInterface* a_intfc)
	{
		const auto count = CountRowEntries(&OutfitRows::Row::excluded);
		if (count == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kExclusionsRecord, kExclusionsVersion)) {
			logger::error("Could not open the co-save record of the items left off");
			return;
		}
		bool written = Write(*a_intfc, count);
		ForEachStoredRow([&written, a_intfc](RE::FormID a_actor, std::string_view a_key, const OutfitRows::Row& a_row) {
			for (const auto& [outfit, armor] : a_row.excluded) {
				written = written && Write(*a_intfc, a_actor) && WriteSituationKey(*a_intfc, a_key) && Write(*a_intfc, outfit) &&
				          Write(*a_intfc, static_cast<std::uint32_t>(armor.size()));
				for (const auto id : armor) {
					written = written && Write(*a_intfc, id);
				}
			}
		});
		if (!written) {
			logger::error("Could not write the co-save record of the items left off");
		}
	}

	// Record CHNC v1, written after ASGN while a row's outfit has a selection chance other than
	// the default (OutfitRows::Chance): entry count; per entry the actor FormID, the row's
	// situation (by its key, as in ASGN), the outfit id and the chance (one byte). A record of
	// its own, so a Livery that does not know CHNC skips it and every outfit has the default.

	void SaveChances(SKSE::SerializationInterface* a_intfc)
	{
		const auto count = CountRowEntries(&OutfitRows::Row::chances);
		if (count == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kChancesRecord, kChancesVersion)) {
			logger::error("Could not open the co-save record of the selection chances");
			return;
		}
		bool written = Write(*a_intfc, count);
		ForEachStoredRow([&written, a_intfc](RE::FormID a_actor, std::string_view a_key, const OutfitRows::Row& a_row) {
			for (const auto& [outfit, value] : a_row.chances) {
				written = written && Write(*a_intfc, a_actor) && WriteSituationKey(*a_intfc, a_key) && Write(*a_intfc, outfit) && Write(*a_intfc, value);
			}
		});
		if (!written) {
			logger::error("Could not write the co-save record of the selection chances");
		}
	}

	// Record LAYR v1, written after ASGN while an assignment has a layer row or wears a layer
	// over their own clothes (HasLayerState), or a row has a layer chosen (Row::chosenLayer):
	// the count of those assignments; per assignment the actor FormID, whether `layerRow` is
	// set (one byte), `overOwn` (one byte), and with `layerRow` its situation (by its key, as in
	// ASGN) and `layer`; then the count of rows with a layer chosen; per row the actor FormID,
	// the row's situation and `chosenLayer`. A record of its own, so a Livery that does not know
	// LAYR skips it: no layer is worn, and the layers wait on their rows' lists.

	bool HasLayerState(const Assignment& a_assignment)
	{
		return IsStored(a_assignment) && (a_assignment.layerRow.has_value() || a_assignment.overOwn);
	}

	void SaveLayers(SKSE::SerializationInterface* a_intfc)
	{
		const auto    states = static_cast<std::uint32_t>(std::ranges::count_if(g_assignments, HasLayerState));
		std::uint32_t chosen = 0;
		ForEachStoredRow([&chosen](RE::FormID, std::string_view, const OutfitRows::Row& a_row) { chosen += a_row.chosenLayer != 0 ? 1u : 0u; });
		if (states == 0 && chosen == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kLayersRecord, kLayersVersion)) {
			logger::error("Could not open the co-save record of the layers");
			return;
		}
		bool written = Write(*a_intfc, states);
		for (const auto& assignment : g_assignments) {
			if (!HasLayerState(assignment)) {
				continue;
			}
			const auto& row = assignment.layerRow;
			written = written && Write(*a_intfc, assignment.actor) && Write(*a_intfc, static_cast<std::uint8_t>(row.has_value())) &&
			          Write(*a_intfc, static_cast<std::uint8_t>(assignment.overOwn));
			if (row) {
				written = written && WriteSituation(*a_intfc, *row) && Write(*a_intfc, assignment.layer);
			}
		}
		written = written && Write(*a_intfc, chosen);
		ForEachStoredRow([&written, a_intfc](RE::FormID a_actor, std::string_view a_key, const OutfitRows::Row& a_row) {
			if (a_row.chosenLayer != 0) {
				written = written && Write(*a_intfc, a_actor) && WriteSituationKey(*a_intfc, a_key) && Write(*a_intfc, a_row.chosenLayer);
			}
		});
		if (!written) {
			logger::error("Could not write the co-save record of the layers");
		}
	}

	// Record GRPM v1, written after ASGN while an assignment is an NPC group's member
	// (Assignment::groups): the count of those assignments; per assignment the actor FormID, the
	// count of its groups and their keys (each as a situation's key in ASGN), in the list's
	// order. A record of its own, so a Livery that does not know GRPM skips it and reads the
	// members as assigned by hand.

	bool IsStoredMember(const Assignment& a_assignment)
	{
		return IsStored(a_assignment) && !a_assignment.groups.empty();
	}

	void SaveMembers(SKSE::SerializationInterface* a_intfc)
	{
		const auto count = static_cast<std::uint32_t>(std::ranges::count_if(g_assignments, IsStoredMember));
		if (count == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kMembersRecord, kMembersVersion)) {
			logger::error("Could not open the co-save record of the NPC groups' members");
			return;
		}
		bool written = Write(*a_intfc, count);
		for (const auto& assignment : g_assignments) {
			if (!IsStoredMember(assignment)) {
				continue;
			}
			written = written && Write(*a_intfc, assignment.actor) && Write(*a_intfc, static_cast<std::uint32_t>(assignment.groups.size()));
			for (const auto& key : assignment.groups) {
				written = written && WriteSituationKey(*a_intfc, key);
			}
		}
		if (!written) {
			logger::error("Could not write the co-save record of the NPC groups' members");
		}
	}

	// Record PEND v1, written after ASGN while an assignment waits for a dressing
	// (Assignment::pending): the count of those assignments and their actor FormIDs. A record of
	// its own, so a Livery that does not know PEND skips it: they keep what they wear until their
	// next change of situation.

	bool IsStoredPending(const Assignment& a_assignment)
	{
		return IsStored(a_assignment) && a_assignment.pending;
	}

	void SavePending(SKSE::SerializationInterface* a_intfc)
	{
		const auto count = static_cast<std::uint32_t>(std::ranges::count_if(g_assignments, IsStoredPending));
		if (count == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kPendingRecord, kPendingVersion)) {
			logger::error("Could not open the co-save record of the dressings waiting for 3D");
			return;
		}
		bool written = Write(*a_intfc, count);
		for (const auto& assignment : g_assignments) {
			written = written && (!IsStoredPending(assignment) || Write(*a_intfc, assignment.actor));
		}
		if (!written) {
			logger::error("Could not write the co-save record of the dressings waiting for 3D");
		}
	}

	// Record ADJS v2, written after ASGN while an assignment has an adjustment
	// (Assignment::adjustment): the count of those assignments; per assignment the actor FormID,
	// the base's row (by its key, as in ASGN) and outfit id, whether it has a layer row (one byte)
	// and with one that row's key, the layer's outfit id, then the added items and the items left
	// off, each an armor count and the armor FormIDs, then whether none was ticked (`allOff`, one
	// byte; v1 ends before it and is read as false). A record of its own, so a Livery that does
	// not know ADJS, or this version of it, skips it and dresses them as their rows say.

	bool IsStoredAdjusted(const Assignment& a_assignment)
	{
		return IsStored(a_assignment) && HasAdjustment(a_assignment.adjustment);
	}

	bool WriteArmorForms(const SKSE::SerializationInterface& a_intfc, const std::vector<std::uint32_t>& a_forms)
	{
		bool written = Write(a_intfc, static_cast<std::uint32_t>(a_forms.size()));
		for (const auto armor : a_forms) {
			written = written && Write(a_intfc, armor);
		}
		return written;
	}

	void SaveAdjustments(SKSE::SerializationInterface* a_intfc)
	{
		const auto count = static_cast<std::uint32_t>(std::ranges::count_if(g_assignments, IsStoredAdjusted));
		if (count == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kAdjustmentsRecord, kAdjustmentsVersion)) {
			logger::error("Could not open the co-save record of the Dress page's adjustments");
			return;
		}
		bool written = Write(*a_intfc, count);
		for (const auto& assignment : g_assignments) {
			if (!IsStoredAdjusted(assignment)) {
				continue;
			}
			const auto& adjustment = assignment.adjustment;
			written = written && Write(*a_intfc, assignment.actor) && WriteSituation(*a_intfc, adjustment.row) && Write(*a_intfc, adjustment.outfit) &&
			          Write(*a_intfc, static_cast<std::uint8_t>(adjustment.layerRow.has_value()));
			if (adjustment.layerRow) {
				written = written && WriteSituation(*a_intfc, *adjustment.layerRow);
			}
			written = written && Write(*a_intfc, adjustment.layer) && WriteArmorForms(*a_intfc, adjustment.added) && WriteArmorForms(*a_intfc, adjustment.leftOff) &&
			          Write(*a_intfc, static_cast<std::uint8_t>(adjustment.allOff));
		}
		if (!written) {
			logger::error("Could not write the co-save record of the Dress page's adjustments");
		}
	}

	void OnSave(SKSE::SerializationInterface* a_intfc)
	{
		Storage::Save(*a_intfc);  // before the early return: stored items need no assignment
		const auto stored = static_cast<std::uint32_t>(std::ranges::count_if(g_assignments, IsStored));
		if (stored == 0) {
			return;
		}
		if (!a_intfc->OpenRecord(kAssignmentsRecord, kAssignmentsVersion)) {
			logger::error("Could not open the co-save record");
			return;
		}
		bool written = Write(*a_intfc, stored);
		for (const auto& assignment : g_assignments) {
			written = written && (!IsStored(assignment) || WriteAssignment(*a_intfc, assignment));
		}
		if (!written) {
			logger::error("Could not write the co-save record");
		}
		SaveExclusions(a_intfc);
		SaveChances(a_intfc);
		SaveLayers(a_intfc);
		SaveMembers(a_intfc);
		SavePending(a_intfc);
		SaveAdjustments(a_intfc);
	}

	bool ReadPiece(const SKSE::SerializationInterface& a_intfc, Dressing::Piece& a_piece, bool& a_resolved)
	{
		std::uint8_t added = 0;
		std::uint8_t locked = 0;
		if (!ReadKey(a_intfc, a_piece.key, a_resolved) || !Read(a_intfc, added) || !Read(a_intfc, locked)) {
			return false;
		}
		a_piece.added = added != 0;
		a_piece.locked = locked != 0;
		return true;
	}

	// Reads the pieces, the copies taken off and the outfit copies locked. Returns false when
	// the record ends early. A piece or copy whose plugin is gone is dropped.
	bool ReadWorn(const SKSE::SerializationInterface& a_intfc, Assignment& a_assignment)
	{
		std::uint32_t pieces = 0;
		if (!Read(a_intfc, pieces)) {
			return false;
		}
		for (; pieces > 0; --pieces) {
			Dressing::Piece piece;
			bool            resolved = false;
			if (!ReadPiece(a_intfc, piece, resolved)) {
				return false;
			}
			if (resolved) {
				a_assignment.pieces.push_back(piece);
			}
		}
		return ReadKeys(a_intfc, a_assignment.takenOff) && ReadKeys(a_intfc, a_assignment.lockedCopies);
	}

	// Reads an armor count and the FormIDs. A form whose plugin is gone is dropped. Returns
	// false when the record ends early.
	bool ReadArmorForms(const SKSE::SerializationInterface& a_intfc, std::vector<RE::FormID>& a_forms)
	{
		std::uint32_t armors = 0;
		if (!Read(a_intfc, armors)) {
			return false;
		}
		for (; armors > 0; --armors) {
			RE::FormID armor = 0;
			if (!Read(a_intfc, armor)) {
				return false;
			}
			if (a_intfc.ResolveFormID(armor, armor)) {
				a_forms.push_back(armor);
			}
		}
		return true;
	}

	// Reads a situation's key as written (WriteSituation). Returns false when the record ends
	// early.
	bool ReadSituationKey(const SKSE::SerializationInterface& a_intfc, std::string& a_key)
	{
		std::uint8_t length = 0;
		if (!Read(a_intfc, length)) {
			return false;
		}
		a_key.resize(length);
		return length == 0 || a_intfc.ReadRecordData(a_key.data(), length) == length;
	}

	// Reads the situation of the row worn. One this version does not have (Situations::FromKey)
	// reads as the Default, with a log line. Returns false when the record ends early.
	bool ReadWornRow(const SKSE::SerializationInterface& a_intfc, Assignment& a_assignment)
	{
		std::string key;
		if (!ReadSituationKey(a_intfc, key)) {
			return false;
		}
		const auto situation = Situations::FromKey(key);
		if (!situation) {
			logger::warn("{:08X} wore the co-save row of situation {}, which this version does not have; read as the Default", a_assignment.actor, key);
		}
		a_assignment.worn = situation.value_or(Situation::kDefault);
		return true;
	}

	// One row of the record, after its situation.
	bool ReadRow(const SKSE::SerializationInterface& a_intfc, OutfitRows::Row& a_row)
	{
		std::uint8_t  random = 0;
		std::uint32_t outfits = 0;
		if (!Read(a_intfc, random) || !Read(a_intfc, a_row.chosen) || !Read(a_intfc, outfits)) {
			return false;
		}
		a_row.random = random != 0;
		for (; outfits > 0; --outfits) {
			std::uint32_t outfit = 0;
			if (!Read(a_intfc, outfit)) {
				return false;
			}
			a_row.outfits.push_back(outfit);
		}
		return true;
	}

	// Reads the Default's pieces, the row worn and the rows. A row for a situation this session
	// does not have is kept for a user's situation while situations.json cannot be read
	// (SituationTable::KeepsUnknownRow), dropped otherwise, with a log line either way. Returns
	// false when the record ends early.
	// Contract: SituationStore is loaded (kDataLoaded, before any co-save load).
	bool ReadRows(const SKSE::SerializationInterface& a_intfc, Assignment& a_assignment)
	{
		std::vector<RE::FormID> defaultPieces;
		std::uint8_t            rows = 0;
		if (!ReadArmorForms(a_intfc, defaultPieces) || !ReadWornRow(a_intfc, a_assignment) || !Read(a_intfc, rows)) {
			return false;
		}
		for (; rows > 0; --rows) {
			std::string     key;
			OutfitRows::Row row;
			if (!ReadSituationKey(a_intfc, key) || !ReadRow(a_intfc, row)) {
				return false;
			}
			const auto situation = Situations::FromKey(key);
			if (!situation) {
				// One with outfits on its list may hold a layer LAYR names: OnLoad drops a kept row
				// that holds nothing once they are attached.
				const bool empty = !HoldsSomething(row) && row.outfits.empty();
				if (SituationTable::KeepsUnknownRow(key, SituationStore::WasLoaded())) {
					if (!empty) {
						logger::warn("Kept the co-save row of situation {} for {:08X}: situations.json could not be read", key, a_assignment.actor);
					}
					a_assignment.kept.push_back({ .key = std::move(key), .row = std::move(row) });
				} else if (!empty) {
					logger::warn("Dropped the co-save row of situation {}, which this version does not have, for {:08X}", key, a_assignment.actor);
				}
				continue;
			}
			a_assignment.rows[RowOf(*situation)] = std::move(row);
		}
		a_assignment.rows[RowOf(Situation::kDefault)].pieces = std::move(defaultPieces);
		return true;
	}

	// Reads one assignment. Returns false when the record ends early.
	bool ReadAssignment(const SKSE::SerializationInterface& a_intfc, Assignment& a_assignment, bool& a_actorResolved)
	{
		if (!Read(a_intfc, a_assignment.actor) || !Read(a_intfc, a_assignment.wornOutfit)) {
			return false;
		}
		a_actorResolved = a_intfc.ResolveFormID(a_assignment.actor, a_assignment.actor);
		return ReadWorn(a_intfc, a_assignment) && ReadRows(a_intfc, a_assignment);
	}

	// The rows of situations removed in situations.json since this save was made, each with
	// a log line. Pieces worn for one stay on until the poll's next dressing
	// (ActorsWithSituations), as after ForgetSituation.
	// Contract: SituationStore is loaded (kDataLoaded, before any co-save load).
	void DropRemovedRows(Assignment& a_assignment)
	{
		for (const auto situation : Situations::Order()) {
			auto& row = a_assignment.rows[RowOf(situation)];
			if (SituationStore::IsRemoved(situation) && row != OutfitRows::Row{}) {
				logger::info("Dropped the {} row of {:08X}: the situation is removed in situations.json", Situations::Name(situation), a_assignment.actor);
				row = {};
			}
		}
	}

	// An assignment whose actor's plugin is gone is dropped; one with nothing on the actor and
	// no situation row holding an outfit is, once the other records are attached (OnLoad).
	std::vector<Assignment> ReadAssignments(const SKSE::SerializationInterface& a_intfc)
	{
		std::vector<Assignment> assignments;
		std::uint32_t           count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record is cut short");
			return assignments;
		}
		for (; count > 0; --count) {
			Assignment assignment;
			bool       actorResolved = false;
			if (!ReadAssignment(a_intfc, assignment, actorResolved)) {
				logger::error("The co-save record is cut short");
				return assignments;
			}
			DropRemovedRows(assignment);
			if (actorResolved) {
				assignments.push_back(std::move(assignment));
			}
		}
		return assignments;
	}

	// An EXCL entry as read, its FormIDs fixed for the current load order.
	struct StoredExclusion
	{
		RE::FormID               actor = 0;
		std::optional<Situation> row;  // nullopt for a situation this session does not have
		std::string              key;  // the row's situation as stored, for a kept row (Assignment::kept)
		std::uint32_t            outfit = 0;
		std::vector<RE::FormID>  armor;
	};

	// Reads the EXCL record. An entry whose actor's plugin is gone is dropped, and so is an
	// armor form whose plugin is gone (ReadArmorForms).
	std::vector<StoredExclusion> ReadExclusions(const SKSE::SerializationInterface& a_intfc)
	{
		std::vector<StoredExclusion> entries;
		std::uint32_t                count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the items left off is cut short");
			return entries;
		}
		for (; count > 0; --count) {
			StoredExclusion entry;
			if (!Read(a_intfc, entry.actor) || !ReadSituationKey(a_intfc, entry.key) || !Read(a_intfc, entry.outfit) || !ReadArmorForms(a_intfc, entry.armor)) {
				logger::error("The co-save record of the items left off is cut short");
				return entries;
			}
			entry.row = Situations::FromKey(entry.key);
			if (a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				entries.push_back(std::move(entry));
			}
		}
		return entries;
	}

	// A CHNC entry as read, its actor's FormID fixed for the current load order.
	struct StoredChance
	{
		RE::FormID               actor = 0;
		std::optional<Situation> row;  // nullopt for a situation this session does not have
		std::string              key;  // the row's situation as stored, for a kept row (Assignment::kept)
		std::uint32_t            outfit = 0;
		std::uint8_t             value = OutfitRows::kDefaultChance;
	};

	// Reads the CHNC record. An entry whose actor's plugin is gone is dropped.
	std::vector<StoredChance> ReadChances(const SKSE::SerializationInterface& a_intfc)
	{
		std::vector<StoredChance> entries;
		std::uint32_t             count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the selection chances is cut short");
			return entries;
		}
		for (; count > 0; --count) {
			StoredChance entry;
			if (!Read(a_intfc, entry.actor) || !ReadSituationKey(a_intfc, entry.key) || !Read(a_intfc, entry.outfit) || !Read(a_intfc, entry.value)) {
				logger::error("The co-save record of the selection chances is cut short");
				return entries;
			}
			entry.row = Situations::FromKey(entry.key);
			if (a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				entries.push_back(std::move(entry));
			}
		}
		return entries;
	}

	// A LAYR assignment entry as read, its actor's FormID fixed for the current load order.
	struct StoredLayerState
	{
		RE::FormID    actor = 0;
		bool          hasRow = false;
		bool          overOwn = false;
		std::string   key;  // the layer row's situation as stored, with `hasRow`
		std::uint32_t layer = 0;
	};

	// A LAYR row entry as read, as an EXCL entry is.
	struct StoredChosenLayer
	{
		RE::FormID               actor = 0;
		std::optional<Situation> row;  // nullopt for a situation this session does not have
		std::string              key;  // the row's situation as stored, for a kept row (Assignment::kept)
		std::uint32_t            outfit = 0;
	};

	struct StoredLayers
	{
		std::vector<StoredLayerState>  states;
		std::vector<StoredChosenLayer> chosen;
	};

	bool ReadLayerState(const SKSE::SerializationInterface& a_intfc, StoredLayerState& a_entry)
	{
		std::uint8_t hasRow = 0;
		std::uint8_t overOwn = 0;
		if (!Read(a_intfc, a_entry.actor) || !Read(a_intfc, hasRow) || !Read(a_intfc, overOwn)) {
			return false;
		}
		a_entry.hasRow = hasRow != 0;
		a_entry.overOwn = overOwn != 0;
		return !a_entry.hasRow || (ReadSituationKey(a_intfc, a_entry.key) && Read(a_intfc, a_entry.layer));
	}

	// Reads the LAYR record. An entry whose actor's plugin is gone is dropped.
	StoredLayers ReadLayers(const SKSE::SerializationInterface& a_intfc)
	{
		StoredLayers  layers;
		std::uint32_t count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the layers is cut short");
			return layers;
		}
		for (; count > 0; --count) {
			StoredLayerState entry;
			if (!ReadLayerState(a_intfc, entry)) {
				logger::error("The co-save record of the layers is cut short");
				return layers;
			}
			if (a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				layers.states.push_back(std::move(entry));
			}
		}
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the layers is cut short");
			return layers;
		}
		for (; count > 0; --count) {
			StoredChosenLayer entry;
			if (!Read(a_intfc, entry.actor) || !ReadSituationKey(a_intfc, entry.key) || !Read(a_intfc, entry.outfit)) {
				logger::error("The co-save record of the layers is cut short");
				return layers;
			}
			entry.row = Situations::FromKey(entry.key);
			if (a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				layers.chosen.push_back(std::move(entry));
			}
		}
		return layers;
	}

	// The row an EXCL, CHNC or LAYR entry belongs to: a situation's, or a kept row stored under
	// its key; nullptr for neither.
	template <class Entry>
	OutfitRows::Row* EntryRow(Assignment& a_assignment, const Entry& a_entry)
	{
		if (a_entry.row) {
			return &a_assignment.rows[RowOf(*a_entry.row)];
		}
		const auto kept = std::ranges::find(a_assignment.kept, a_entry.key, &KeptRow::key);
		return kept != a_assignment.kept.end() ? &kept->row : nullptr;
	}

	// Gives the assignments read the items their rows' outfits leave off, kept rows included.
	// An entry for an actor without an assignment, a row this session neither has nor kept, or
	// an outfit no longer on the row (its situation removed in situations.json,
	// DropRemovedRows) is dropped.
	// Contract: after the ASGN record was read, in whichever order the records came.
	void AttachExclusions(const std::vector<StoredExclusion>& a_entries)
	{
		for (const auto& entry : a_entries) {
			auto* assignment = FindAssignment(entry.actor);
			auto* row = assignment ? EntryRow(*assignment, entry) : nullptr;
			if (!row) {
				continue;
			}
			if (std::ranges::find(row->outfits, entry.outfit) != row->outfits.end()) {
				OutfitRows::SetExcluded(*row, entry.outfit, entry.armor);
			}
		}
	}

	// Gives the assignments read their rows' outfits' selection chances, kept rows included,
	// dropping the entries AttachExclusions would.
	// Contract: after the ASGN record was read, in whichever order the records came.
	void AttachChances(const std::vector<StoredChance>& a_entries)
	{
		for (const auto& entry : a_entries) {
			auto* assignment = FindAssignment(entry.actor);
			auto* row = assignment ? EntryRow(*assignment, entry) : nullptr;
			if (row && std::ranges::find(row->outfits, entry.outfit) != row->outfits.end()) {
				OutfitRows::SetChance(*row, entry.outfit, entry.value);
			}
		}
	}

	// Gives the assignments read the rows their layer is from and the layers their rows have
	// chosen, kept rows included. An entry for an actor without an assignment is dropped, and so
	// is a layer row this session does not have (the next dressing draws anew) and a row entry
	// AttachExclusions would drop.
	// Contract: after the ASGN record was read, in whichever order the records came.
	void AttachLayers(const StoredLayers& a_layers)
	{
		for (const auto& entry : a_layers.states) {
			auto* assignment = FindAssignment(entry.actor);
			if (!assignment) {
				continue;
			}
			assignment->overOwn = entry.overOwn && !assignment->pieces.empty();
			if (const auto row = entry.hasRow ? Situations::FromKey(entry.key) : std::optional<Situation>{}) {
				assignment->layerRow = row;
				assignment->layer = entry.layer;
			}
		}
		for (const auto& entry : a_layers.chosen) {
			auto* assignment = FindAssignment(entry.actor);
			auto* row = assignment ? EntryRow(*assignment, entry) : nullptr;
			if (row && std::ranges::find(row->outfits, entry.outfit) != row->outfits.end()) {
				row->chosenLayer = entry.outfit;
			}
		}
	}

	// A GRPM entry as read, its actor's FormID fixed for the current load order.
	struct StoredMember
	{
		RE::FormID               actor = 0;
		std::vector<std::string> groups;
	};

	// Reads the GRPM record. An entry whose actor's plugin is gone is dropped.
	std::vector<StoredMember> ReadMembers(const SKSE::SerializationInterface& a_intfc)
	{
		std::vector<StoredMember> entries;
		std::uint32_t             count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the NPC groups' members is cut short");
			return entries;
		}
		for (; count > 0; --count) {
			StoredMember  entry;
			std::uint32_t keys = 0;
			bool          read = Read(a_intfc, entry.actor) && Read(a_intfc, keys);
			for (; read && keys > 0; --keys) {
				read = ReadSituationKey(a_intfc, entry.groups.emplace_back());
			}
			if (!read) {
				logger::error("The co-save record of the NPC groups' members is cut short");
				return entries;
			}
			if (a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				entries.push_back(std::move(entry));
			}
		}
		return entries;
	}

	// Makes the assignments read the members of their groups. An entry for an actor without an
	// assignment is dropped.
	// Contract: after the ASGN record was read, in whichever order the records came.
	void AttachMembers(std::vector<StoredMember>& a_entries)
	{
		for (auto& entry : a_entries) {
			if (auto* assignment = FindAssignment(entry.actor)) {
				assignment->groups = std::move(entry.groups);
			}
		}
	}

	// Reads the PEND record. An actor whose plugin is gone is dropped.
	std::vector<RE::FormID> ReadPending(const SKSE::SerializationInterface& a_intfc)
	{
		std::vector<RE::FormID> actors;
		std::uint32_t           count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the dressings waiting for 3D is cut short");
			return actors;
		}
		for (; count > 0; --count) {
			RE::FormID actor = 0;
			if (!Read(a_intfc, actor)) {
				logger::error("The co-save record of the dressings waiting for 3D is cut short");
				return actors;
			}
			if (a_intfc.ResolveFormID(actor, actor)) {
				actors.push_back(actor);
			}
		}
		return actors;
	}

	// Marks the assignments read that wait for a dressing. An actor without an assignment is
	// dropped.
	// Contract: after the ASGN record was read, in whichever order the records came.
	void AttachPending(const std::vector<RE::FormID>& a_actors)
	{
		for (const auto actor : a_actors) {
			if (auto* assignment = FindAssignment(actor)) {
				assignment->pending = true;
			}
		}
	}

	// An ADJS entry as read, its actor's FormID fixed for the current load order.
	struct StoredAdjustment
	{
		RE::FormID             actor = 0;
		std::string            key;  // the base's row as stored
		bool                   hasLayerRow = false;
		std::string            layerKey;    // the layer's row as stored, with `hasLayerRow`
		OutfitRows::Adjustment adjustment;  // its rows set by AttachAdjustments
	};

	bool ReadAdjustment(const SKSE::SerializationInterface& a_intfc, std::uint32_t a_version, StoredAdjustment& a_entry)
	{
		std::uint8_t hasLayerRow = 0;
		if (!Read(a_intfc, a_entry.actor) || !ReadSituationKey(a_intfc, a_entry.key) || !Read(a_intfc, a_entry.adjustment.outfit) || !Read(a_intfc, hasLayerRow)) {
			return false;
		}
		a_entry.hasLayerRow = hasLayerRow != 0;
		if (a_entry.hasLayerRow && !ReadSituationKey(a_intfc, a_entry.layerKey)) {
			return false;
		}
		if (!Read(a_intfc, a_entry.adjustment.layer) || !ReadArmorForms(a_intfc, a_entry.adjustment.added) || !ReadArmorForms(a_intfc, a_entry.adjustment.leftOff)) {
			return false;
		}
		if (a_version == kAdjustmentsVersionNoAllOff) {
			return true;
		}
		std::uint8_t allOff = 0;
		if (!Read(a_intfc, allOff)) {
			return false;
		}
		a_entry.adjustment.allOff = allOff != 0;
		return true;
	}

	// Reads the ADJS record of version `a_version`. An entry whose actor's plugin is gone is
	// dropped, and so is an armor form whose plugin is gone (ReadArmorForms).
	std::vector<StoredAdjustment> ReadAdjustments(const SKSE::SerializationInterface& a_intfc, std::uint32_t a_version)
	{
		std::vector<StoredAdjustment> entries;
		std::uint32_t                 count = 0;
		if (!Read(a_intfc, count)) {
			logger::error("The co-save record of the Dress page's adjustments is cut short");
			return entries;
		}
		for (; count > 0; --count) {
			StoredAdjustment entry;
			if (!ReadAdjustment(a_intfc, a_version, entry)) {
				logger::error("The co-save record of the Dress page's adjustments is cut short");
				return entries;
			}
			if (a_intfc.ResolveFormID(entry.actor, entry.actor)) {
				entries.push_back(std::move(entry));
			}
		}
		return entries;
	}

	// Gives the assignments read their adjustments. An entry for an actor without an assignment,
	// or made for a row this session does not have, is dropped: no dressing of that row can come.
	// Contract: after the ASGN record was read, in whichever order the records came.
	void AttachAdjustments(std::vector<StoredAdjustment>& a_entries)
	{
		for (auto& entry : a_entries) {
			auto*      assignment = FindAssignment(entry.actor);
			const auto row = Situations::FromKey(entry.key);
			const auto layerRow = entry.hasLayerRow ? Situations::FromKey(entry.layerKey) : std::optional<Situation>{};
			if (!assignment || !row || (entry.hasLayerRow && !layerRow)) {
				continue;
			}
			entry.adjustment.row = *row;
			entry.adjustment.layerRow = layerRow;
			assignment->adjustment = std::move(entry.adjustment);
		}
	}

	// At a co-save load (docs/wardrobe-edit.md §5): the rows read, kept rows included, and the
	// outfits' designated items (Storage) forget the armor their outfits no longer hold as the
	// library has them now, changed in another game save or since this one was made: the items
	// they leave off, the designated ones. An outfit the library does not have keeps its entries. Armor of a plugin not loaded is gone already, as
	// the records are read.
	// Contract: after every record was read; the library is loaded (kDataLoaded comes first).
	void ForgetArmorGone()
	{
		// Each outfit's loaded armor, read once; nullopt for one the library does not have.
		std::vector<std::pair<std::uint32_t, std::optional<std::vector<RE::FormID>>>> held;
		const auto                                                                    holds = [&held](std::uint32_t a_outfit, RE::FormID a_armor) {
			auto found = std::ranges::find(held, a_outfit, &decltype(held)::value_type::first);
			if (found == held.end()) {
				std::optional<std::vector<RE::FormID>> armor;
				if (const auto* outfit = Library::Find(a_outfit)) {
					armor.emplace();
					for (const auto* piece : Library::LoadedPieces(*outfit)) {
						armor->push_back(piece->GetFormID());
					}
				}
				held.emplace_back(a_outfit, std::move(armor));
				found = held.end() - 1;
			}
			return !found->second || std::ranges::find(*found->second, a_armor) != found->second->end();
		};
		std::size_t rows = 0;
		for (auto& assignment : g_assignments) {
			for (auto& row : assignment.rows) {
				rows += OutfitRows::KeepHeldArmor(row, holds);
			}
			for (auto& kept : assignment.kept) {
				rows += OutfitRows::KeepHeldArmor(kept.row, holds);
			}
		}
		const auto designations = Storage::KeepHeldDesignations(holds);
		if (rows > 0 || designations > 0) {
			logger::info("Dropped {} row entr(ies) and {} designated item(s) for armor their outfits no longer hold", rows, designations);
		}
	}

	void OnLoad(SKSE::SerializationInterface* a_intfc)
	{
		std::uint32_t                     type = 0;
		std::uint32_t                     version = 0;
		std::uint32_t                     length = 0;
		std::vector<StoredExclusion>      exclusions;
		std::vector<StoredChance>         chances;
		StoredLayers                      layers;
		std::vector<StoredMember>         members;
		std::vector<RE::FormID>           pending;
		std::vector<StoredAdjustment>     adjustments;
		while (a_intfc->GetNextRecordInfo(type, version, length)) {
			if (Storage::Load(*a_intfc, type, version)) {
				continue;
			}
			if (type == kAdjustmentsRecord) {
				if (version != kAdjustmentsVersion && version != kAdjustmentsVersionNoAllOff) {
					logger::warn("Co-save record ADJS version {} is not {} or {}; nobody has an adjustment from the Dress page", version, kAdjustmentsVersionNoAllOff,
						kAdjustmentsVersion);
					continue;
				}
				adjustments = ReadAdjustments(*a_intfc, version);
				continue;
			}
			if (type == kPendingRecord) {
				if (version != kPendingVersion) {
					logger::warn("Co-save record PEND version {} is not {}; nobody waits for a dressing at their 3D", version, kPendingVersion);
					continue;
				}
				pending = ReadPending(*a_intfc);
				continue;
			}
			if (type == kMembersRecord) {
				if (version != kMembersVersion) {
					logger::warn("Co-save record GRPM version {} is not {}; the NPC groups' members are read as assigned by hand", version, kMembersVersion);
					continue;
				}
				members = ReadMembers(*a_intfc);
				continue;
			}
			if (type == kLayersRecord) {
				if (version != kLayersVersion) {
					logger::warn("Co-save record LAYR version {} is not {}; no layer is worn until the next dressing", version, kLayersVersion);
					continue;
				}
				layers = ReadLayers(*a_intfc);
				continue;
			}
			if (type == kChancesRecord) {
				if (version != kChancesVersion) {
					logger::warn("Co-save record CHNC version {} is not {}; every outfit has the default selection chance", version, kChancesVersion);
					continue;
				}
				chances = ReadChances(*a_intfc);
				continue;
			}
			if (type == kExclusionsRecord) {
				if (version != kExclusionsVersion) {
					logger::warn("Co-save record EXCL version {} is not {}; every outfit wears all its items", version, kExclusionsVersion);
					continue;
				}
				exclusions = ReadExclusions(*a_intfc);
				continue;
			}
			if (type != kAssignmentsRecord) {
				continue;
			}
			if (version != kAssignmentsVersion) {
				logger::warn("Co-save record version {} is not {}; no assignments loaded", version, kAssignmentsVersion);
				continue;
			}
			g_assignments = ReadAssignments(*a_intfc);
			logger::info("Read co-save record version {}", version);
		}
		AttachExclusions(exclusions);
		AttachChances(chances);
		AttachLayers(layers);
		AttachMembers(members);
		AttachPending(pending);
		AttachAdjustments(adjustments);
		ForgetArmorGone();
		for (auto& assignment : g_assignments) {
			std::erase_if(assignment.kept, [](const KeptRow& a_kept) { return !HoldsSomething(a_kept.row); });
		}
		std::erase_if(g_assignments, IsEmpty);
		SyncManaged();
		logger::info("Loaded {} assignment(s) from the co-save", g_assignments.size());
	}

	void OnRevert(SKSE::SerializationInterface*)
	{
		g_assignments.clear();
		g_suspended = 0;
		SyncManaged();
		Storage::Revert();
	}

	// --- Event sinks ----------------------------------------------------------

	class LoadedSink final : public RE::BSTEventSink<RE::TESObjectLoadedEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
		{
			if (a_event && a_event->loaded && IsManaged(a_event->formID)) {
				const auto id = a_event->formID;
				SKSE::GetTaskInterface()->AddTask([id] { PutPiecesBackOnLoaded(id); });
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static LoadedSink& Get()
		{
			static LoadedSink sink;
			return sink;
		}
	};

	class DeathSink final : public RE::BSTEventSink<RE::TESDeathEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESDeathEvent* a_event, RE::BSTEventSource<RE::TESDeathEvent>*) override
		{
			const auto* dying = a_event ? a_event->actorDying.get() : nullptr;
			if (dying && IsManaged(dying->GetFormID())) {
				const auto id = dying->GetFormID();
				const auto dead = a_event->dead;
				SKSE::GetTaskInterface()->AddTask([id, dead] { ReleaseDead(id, dead); });
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static DeathSink& Get()
		{
			static DeathSink sink;
			return sink;
		}
	};

	// Registered only while the trade, container or pickpocket menu is open (MenuSink), so
	// normal play sends it nothing. Equips by anyone but an assigned NPC return after the check.
	class EquipSink final : public RE::BSTEventSink<RE::TESEquipEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event, RE::BSTEventSource<RE::TESEquipEvent>*) override
		{
			if (!a_event || !a_event->equipped || !a_event->actor || !IsManaged(a_event->actor->GetFormID())) {
				return RE::BSEventNotifyControl::kContinue;
			}
			const auto* item = RE::TESForm::LookupByID(a_event->baseObject);
			if (item && item->IsArmor()) {
				const auto id = a_event->actor->GetFormID();
				SKSE::GetTaskInterface()->AddTask([id] { TakeOffGiven(id, "in a menu", false); });
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static EquipSink& Get()
		{
			static EquipSink sink;
			return sink;
		}
	};

	// Every other menu returns after the name compares. The note is not cleared as a menu
	// opens: whether its list fills before or after that event is not documented. Only these
	// two menus list an NPC's inventory, so the note is theirs.
	class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
		{
			// Diagnostics: what opens and closes while the window is open tells what took the
			// Cursor Menu away (CaptureWindow's "Cursor at close" line).
			if (a_event && CaptureWindow::IsOpen()) {
				logger::info("While the window is open: {} {}", a_event->menuName.c_str(), a_event->opening ? "opened" : "closed");
			}
			if (!a_event || (a_event->menuName != RE::ContainerMenu::MENU_NAME && a_event->menuName != RE::BarterMenu::MENU_NAME)) {
				return RE::BSEventNotifyControl::kContinue;
			}
			// Contract: this event's thread is not documented. BSTEventSource's Add/RemoveEventSink
			// take its lock, defer while it notifies, and never add a sink twice
			// (CommonLib's BSTEvent.h), so they are safe from here.
			if (auto* events = RE::ScriptEventSourceHolder::GetSingleton()) {
				if (a_event->opening) {
					events->AddEventSink<RE::TESEquipEvent>(&EquipSink::Get());
				} else {
					events->RemoveEventSink<RE::TESEquipEvent>(&EquipSink::Get());
				}
			}
			if (a_event->opening) {
				return RE::BSEventNotifyControl::kContinue;
			}
			if (const auto id = g_shownInMenu.exchange(0); id != 0) {
				SKSE::GetTaskInterface()->AddTask([id] { ReplenishTaken(id); });
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static MenuSink& Get()
		{
			static MenuSink sink;
			return sink;
		}
	};

	// An armor item leaving the player Livery dresses or an NPC Livery manages makes their keys of
	// what is gone be forgotten next frame (ForgetLeftItems), ahead of anything a player hands them
	// in the same menu (docs/design.md §2 Contracts). Every other move returns after the compare of
	// where it came from (the same check as the other sinks'); the ID the event carries is not
	// read: a drop may carry none. The event is sent inside the move (seen in game, 2026-12-17),
	// from Livery's own moves too: the task runs after Livery is done with the records.
	class ContainerSink final : public RE::BSTEventSink<RE::TESContainerChangedEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* a_event, RE::BSTEventSource<RE::TESContainerChangedEvent>*) override
		{
			const auto from = a_event ? a_event->oldContainer : 0;
			if (from == 0 || (from == kPlayerRef ? !g_playerDressed : !IsManaged(from))) {
				return RE::BSEventNotifyControl::kContinue;
			}
			const auto* item = RE::TESForm::LookupByID(a_event->baseObj);
			if (item && item->IsArmor()) {
				SKSE::GetTaskInterface()->AddTask([from] { ForgetLeftItems(from); });
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static ContainerSink& Get()
		{
			static ContainerSink sink;
			return sink;
		}
	};

	// --- A group's member's Wardrobe ticks (docs/npc-groups.md §6) ---------------

	// What a group's member wears now as the Dress page's ticks would list it, before the body
	// slots are settled: what the rows put on (WornRowsArmor; with `a_away` the Default's,
	// DefaultDueOf) less what their adjustment made for that dressing leaves off, then what it
	// adds. nullopt for one who is no member, or does not wear library outfit `a_outfit` as the
	// base or the layer.
	// Contract: game thread.
	std::optional<std::vector<RE::TESObjectARMO*>> MemberWornNow(const Assignment& a_assignment, RE::Actor& a_actor, std::uint32_t a_outfit, bool a_away)
	{
		if (a_assignment.groups.empty() || a_outfit == 0) {
			return std::nullopt;
		}
		std::vector<RE::TESObjectARMO*> worn;
		bool                            adjusted = false;
		const auto&                     adjustment = a_assignment.adjustment;
		if (a_away) {
			auto due = DefaultDueOf(a_assignment, a_actor);
			if (due.outfit != a_outfit && due.layer != a_outfit) {
				return std::nullopt;
			}
			adjusted = OutfitRows::IsFor(adjustment, Situation::kDefault, due.outfit, due.layerRow, due.layer);
			worn = std::move(due.worn);
		} else {
			if (!IsDressed(a_assignment) || (a_assignment.wornOutfit != a_outfit && a_assignment.layer != a_outfit)) {
				return std::nullopt;
			}
			adjusted = OutfitRows::IsFor(adjustment, a_assignment.worn, a_assignment.wornOutfit, a_assignment.layerRow, a_assignment.layer);
			worn = WornRowsArmor(a_assignment, a_actor);
		}
		if (!adjusted) {
			return worn;
		}
		if (adjustment.allOff) {
			return std::vector<RE::TESObjectARMO*>{};  // none ticked: nothing on for now
		}
		std::erase_if(worn, [&adjustment](const RE::TESObjectARMO* a_armor) { return std::ranges::find(adjustment.leftOff, a_armor->GetFormID()) != adjustment.leftOff.end(); });
		for (const auto id : adjustment.added) {
			auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(id);
			if (armor && std::ranges::find(worn, armor) == worn.end()) {
				worn.push_back(armor);
			}
		}
		return worn;
	}
}

namespace Assignments
{
	void RegisterCoSave()
	{
		const auto* serialization = SKSE::GetSerializationInterface();
		if (!serialization) {
			logger::error("SKSE serialization interface missing: assignments are not saved");
			return;
		}
		serialization->SetUniqueID(kCoSaveID);
		serialization->SetSaveCallback(OnSave);
		serialization->SetLoadCallback(OnLoad);
		serialization->SetRevertCallback(OnRevert);
	}

	void RegisterSinks()
	{
		auto* events = RE::ScriptEventSourceHolder::GetSingleton();
		if (!events) {
			logger::error("Script event source missing: assigned outfits are not kept on");
			return;
		}
		events->AddEventSink<RE::TESObjectLoadedEvent>(&LoadedSink::Get());
		events->AddEventSink<RE::TESDeathEvent>(&DeathSink::Get());
		events->AddEventSink<RE::TESContainerChangedEvent>(&ContainerSink::Get());
		if (auto* ui = RE::UI::GetSingleton()) {
			ui->AddEventSink<RE::MenuOpenCloseEvent>(&MenuSink::Get());
		} else {
			logger::error("UI missing: items taken back in the trade menu are not replaced");
		}
	}

	void SetMayBorrow(bool (*a_check)(RE::Actor&))
	{
		g_mayBorrow = a_check;
	}

	void DesignateWornOnce()
	{
		DesignateWornFirst();
	}

	// An actor not in memory (a non-persistent NPC whose cell is not loaded) cannot be
	// reached: their locks and copies stay, which never breaks a save.
	void ReleaseEveryone()
	{
		const auto  total = g_assignments.size();
		std::size_t released = 0;
		for (const auto& assignment : std::exchange(g_assignments, {})) {
			if (auto* actor = RE::TESForm::LookupByID<RE::Actor>(assignment.actor)) {
				Dressing::Release(*actor, assignment.pieces, true);
				Dressing::UnlockOutfitCopies(*actor, assignment.lockedCopies);  // before PutBack, which skips a locked copy
				// As Unassign: the player keeps what they wear.
				if (assignment.actor != kPlayerRef) {
					Dressing::PutBack(*actor, assignment.takenOff);
				}
				Storage::Release(*actor);  // Storage::ReturnAll gives the stored items to the player
				++released;
			}
		}
		SyncManaged();
		const auto text = released != total ? Strings::Text::kHudReleasedSome : released == 1 ? Strings::Text::kHudReleasedOne :
		                                                                                        Strings::Text::kHudReleased;
		NotifyAlways(Strings::Format(text, released, total));
	}

	bool Assign(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_armor, std::uint32_t a_outfit, const std::vector<StorageRules::Identity>& a_items)
	{
		if (!CanBeDressed(a_actor) || a_armor.empty()) {
			return false;
		}

		const auto id = a_actor.GetFormID();
		auto&      assignment = FindOrAddAssignment(id);
		LeaveGroups(assignment);
		GiveAssigned(assignment, a_armor, a_outfit);
		RedressOptions options;
		if (a_outfit != 0) {
			options = GivenTo(a_outfit, { Situation::kDefault });
			options.leaveOut = PiecesNotIn(a_outfit, a_armor);
		}
		options.items = a_items;
		// The new row goes on even when they already wore it, as their base or their layer; a
		// situation outfit they wear over a new Default stays on and the Default waits for its turn.
		const auto now = Situations::Evaluate(a_actor, assignment.rows);
		const auto rows = LiveRows(assignment);
		options.force = OutfitRows::Resolve(rows, now, Library::IsLayer) == Situation::kDefault ||
		                OutfitRows::ResolveLayer(rows, now, Library::IsLayer, WearableLayer) == Situation::kDefault;
		const auto result = Redress(assignment, a_actor, now, options);
		const auto wornFor = assignment.worn;  // read before DropIfEmpty, which may end the record
		DropIfEmpty(id);
		SyncManaged();
		if (!result) {
			using Strings::Text;
			const bool situational = wornFor != Situation::kDefault;
			Notify(Strings::Format(situational ? Text::kHudWillWearDefaultFor : Text::kHudWillWearDefault, NameOf(a_actor), SituationStore::Name(wornFor)));
			return false;
		}
		// Nothing on the HUD for a dressing that took: the Dress page shows what they wear.
		const auto& dressing = result->result;
		logger::info("Dressed {:08X} for {} in their new Default: {} piece(s) on ({} added), {} not carried, {} could not be put on", id, Situations::Name(wornFor),
			dressing.worn.size(), std::ranges::count_if(dressing.worn, &Dressing::Piece::added), dressing.notCarried.size(), dressing.refused.size());
		return true;
	}

	void Change(RE::Actor& a_actor, const Changes& a_changes)
	{
		Change(a_actor, std::span{ &a_changes, 1 });
	}

	void Change(RE::Actor& a_actor, std::span<const Changes> a_changes)
	{
		if (!CanBeDressed(a_actor)) {
			return;
		}
		const auto id = a_actor.GetFormID();
		auto&      assignment = FindOrAddAssignment(id);
		const auto before = assignment.worn;  // a new record's: the Default
		const bool wasNothing = WearsNothing(assignment);
		LeaveGroups(assignment);
		RedressOptions options{ .force = true };
		for (const auto& change : a_changes) {
			ApplyChanges(assignment, change);
			DropAdjustmentFor(assignment, change.assign);
			NoteGiven(options, change.outfit, change.assign);
			options.leaveOut.insert(options.leaveOut.end(), change.leaveOut.begin(), change.leaveOut.end());
			options.items.insert(options.items.end(), change.items.begin(), change.items.end());
		}
		auto       text = ChangeHeadText(a_actor, assignment, a_changes);
		const auto result = Redress(assignment, a_actor, Situations::Evaluate(a_actor, assignment.rows), options);
		const auto worn = assignment.worn;  // read before DropIfEmpty, which may end the record
		const auto pieces = assignment.pieces.size();
		const bool nothing = KeepsAllOff(assignment);  // Nothing, or nothing on for now on a row no change gave an outfit
		const bool unequip = result && UnequipsWeaponsAfter(assignment, a_actor, before, wasNothing);
		DropIfEmpty(id);
		SyncManaged();
		if (unequip) {
			UnequipWeapons(a_actor, worn);
		}

		using Strings::Text;
		if (pieces == 0 && nothing) {
			text = worn == Situation::kDefault ? Strings::Format(Text::kHudUndressedNow, text) :
			                                     Strings::Format(Text::kHudUndressedNowFor, text, SituationStore::Name(worn));
		} else if (pieces == 0) {
			text = Strings::Format(Text::kHudOwnClothesNow, text);
		} else if (worn == Situation::kDefault) {
			text = Strings::Format(Text::kHudDressedNow, text);
		} else {
			text = Strings::Format(Text::kHudDressedNowFor, text, SituationStore::Name(worn));
		}
		Notify(EndOf(result ? WithRedressNotes(std::move(text), a_actor, *result) : text));
	}

	void AssignAway(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_armor, std::uint32_t a_outfit)
	{
		if (!CanBeDressed(a_actor) || a_armor.empty()) {
			return;
		}
		auto& assignment = FindOrAddAssignment(a_actor.GetFormID());
		LeaveGroups(assignment);
		GiveAssigned(assignment, a_armor, a_outfit);
		assignment.pending = true;
		Situations::SeeAnew(assignment.actor);
		SyncManaged();
		Notify(Strings::Format(Strings::Text::kHudWillWearDefaultAway, NameOf(a_actor)));
	}

	void ChangeAway(RE::Actor& a_actor, const Changes& a_changes)
	{
		ChangeAway(a_actor, std::span{ &a_changes, 1 });
	}

	void ChangeAway(RE::Actor& a_actor, std::span<const Changes> a_changes)
	{
		if (!CanBeDressed(a_actor)) {
			return;
		}
		const auto id = a_actor.GetFormID();
		auto&      assignment = FindOrAddAssignment(id);
		LeaveGroups(assignment);
		for (const auto& change : a_changes) {
			ApplyChanges(assignment, change);
			DropAdjustmentFor(assignment, change.assign);
		}
		const auto text = ChangeHeadText(a_actor, assignment, a_changes);
		assignment.pending = true;
		Situations::SeeAnew(id);
		DropIfEmpty(id);
		SyncManaged();
		Notify(EndOf(Strings::Format(Strings::Text::kHudDressedLater, text)));
	}

	void MarkPending(RE::FormID a_actor)
	{
		DropIfEmpty(a_actor);  // nothing on them and nothing to put on: no dressing to wait for
		if (auto* assignment = FindAssignment(a_actor)) {
			assignment->pending = true;
			Situations::SeeAnew(a_actor);
		}
		SyncManaged();
	}

	bool SetAdjustmentAway(RE::FormID a_actor, const OutfitRows::Adjustment& a_adjustment)
	{
		auto* assignment = FindAssignment(a_actor);
		if (!assignment || a_actor == kPlayerRef) {
			return false;
		}
		assignment->adjustment = a_adjustment;
		assignment->pending = true;
		Situations::SeeAnew(a_actor);
		SyncManaged();
		return true;
	}

	void WearTicks(RE::Actor& a_actor, std::vector<RE::TESObjectARMO*> a_ticked, const std::vector<RE::TESObjectARMO*>& a_leaveOut, std::vector<StorageRules::Identity> a_items,
		bool a_asWorn)
	{
		if (!CanBeDressed(a_actor)) {
			return;
		}
		const bool noneTicked = a_ticked.empty();  // read before the items that did not move leave
		std::erase_if(a_ticked, [&a_leaveOut](const RE::TESObjectARMO* a_piece) { return std::ranges::find(a_leaveOut, a_piece) != a_leaveOut.end(); });
		std::erase_if(a_items, [&a_ticked](const StorageRules::Identity& a_item) {
			return std::ranges::none_of(a_ticked, [&a_item](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID() == a_item.item; });
		});
		const auto id = a_actor.GetFormID();
		auto*      assignment = FindAssignment(id);
		const bool member = assignment && !assignment->groups.empty();
		const bool dressed = assignment && IsDressed(*assignment);
		// Contract: none ticked wears nothing for now (docs/realtime-dress.md): an adjustment made
		// for what they wear (TicksDueOf) that puts nothing on, for anyone, one Livery had no record
		// of too. No row, no item left off and no Default's item is written; their own clothes come
		// back only by Restore Outfit. The player keeps this one adjustment.
		if (noneTicked) {
			auto&      undressed = FindOrAddAssignment(id);  // `assignment` is stale from here
			const auto made = TicksDueOf(undressed, a_actor);
			undressed.adjustment = { .row = made.due.row, .outfit = made.due.outfit, .layerRow = made.due.layerRow, .layer = made.due.layer, .allOff = true };
			Refresh(a_actor, a_leaveOut, made.picks, a_items);
			return;
		}
		// Every ticked item stayed with the player (`a_leaveOut`): nothing is written, and they wear
		// again what they wore, their last adjustment included.
		if (a_ticked.empty()) {
			if (dressed || (assignment && HasAdjustment(assignment->adjustment))) {
				Refresh(a_actor, a_leaveOut);
			}
			return;
		}
		// Their own clothes or the Default's items: the ticks become the Default's items.
		const bool ownDefault = !(assignment && DefaultHoldsBase(*assignment)) &&
		                        (!dressed || (assignment->worn == Situation::kDefault && assignment->wornOutfit == 0 && assignment->layer == 0));
		if (ownDefault && !member) {
			if (assignment) {
				assignment->adjustment = {};  // the ticks are the Default's items whole
			}
			Assign(a_actor, a_ticked, 0, a_items);
			return;
		}
		if (!assignment) {
			return;  // a member always has a record
		}
		const bool player = a_actor.IsPlayerRef();
		auto       ticked = player && !Settings::PlayerAddsMissingPieces() ? WithNotCarried(*assignment, a_actor, a_ticked) : a_ticked;
		// A shield Livery keeps off them is unticked on the Dress page with no act of the user's:
		// it counts as ticked unless a ticked item has its slot, so no row leaves it off and the
		// adjustment does not either, and the dressing below leaves it off. One ticked by hand
		// goes on.
		std::vector<RE::FormID> shieldsOn;
		if (a_asWorn) {
			std::vector<RE::TESObjectARMO*> keptOff;
			for (const auto id : KeptOffShields(*assignment, a_actor)) {
				auto* shield = RE::TESForm::LookupByID<RE::TESObjectARMO>(id);
				if (shield && std::ranges::find(a_ticked, shield) != a_ticked.end()) {
					shieldsOn.push_back(id);
				} else if (shield) {
					keptOff.push_back(shield);
				}
			}
			ticked = OutfitRows::WithKeptOff(std::move(ticked), keptOff, SlotsOf);
		}
		// The real items ticked go on for this dressing alone: no tick designates an item
		// (docs/wardrobe-storage.md §8.3).
		if (!member) {
			ExcludeUnticked(*assignment, assignment->worn, assignment->wornOutfit, ticked);
			if (assignment->layerRow) {
				ExcludeUnticked(*assignment, *assignment->layerRow, assignment->layer, ticked);
			}
		}
		const auto             made = TicksDueOf(*assignment, a_actor);
		const auto&            due = made.due;
		OutfitRows::Adjustment adjustment{ .row = due.row, .outfit = due.outfit, .layerRow = due.layerRow, .layer = due.layer };
		OutfitRows::SetTicks(adjustment, RowsArmor(*assignment, a_actor, due), ticked, [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); });
		assignment->adjustment = std::move(adjustment);
		Refresh(a_actor, a_leaveOut, made.picks, a_items, shieldsOn);
		// Contract: the player keeps no adjustment (SetAdjustmentAway refuses them too): theirs dressed them once, and
		// their next dressing wears what the rows put on. Only one with none ticked stays, above.
		if (auto* again = player ? FindAssignment(id) : nullptr) {
			again->adjustment = {};
		}
	}

	void WearTicksAway(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_ticked)
	{
		if (!CanBeDressed(a_actor)) {
			return;
		}
		const auto id = a_actor.GetFormID();
		// Contract: none ticked wears nothing for now, as WearTicks: an adjustment made for the
		// Default the window shows, which their next dressing wears if that Default is due. Their
		// record, a new one too, waits for it (IsEmpty).
		if (a_ticked.empty()) {
			if (id == kPlayerRef) {
				return;  // never away; SetAdjustmentAway refuses them, and no record is made for it
			}
			const auto due = DefaultDueOf(FindOrAddAssignment(id), a_actor);
			if (SetAdjustmentAway(id, { .row = Situation::kDefault, .outfit = due.outfit, .layerRow = due.layerRow, .layer = due.layer, .allOff = true })) {
				Notify(EndOf(Strings::Format(Strings::Text::kHudUndressedAway, NameOf(a_actor))));
			}
			return;
		}
		auto*      assignment = FindAssignment(id);
		const auto shown = assignment ? std::optional{ DefaultDueOf(*assignment, a_actor) } : std::nullopt;
		const bool member = assignment && !assignment->groups.empty();
		const bool dressed = shown && (!shown->livery.empty() || shown->nothing);
		const bool ownDefault = !(assignment && DefaultHoldsBase(*assignment)) && (!dressed || (shown->outfit == 0 && shown->layer == 0));
		if (ownDefault && !member) {
			if (assignment) {
				assignment->adjustment = {};  // the ticks are the Default's items whole
			}
			AssignAway(a_actor, a_ticked, 0);
			return;
		}
		if (!assignment) {
			return;  // a member always has a record
		}
		if (!member) {
			ExcludeUnticked(*assignment, Situation::kDefault, shown->outfit, a_ticked);
			if (shown->layerRow) {
				ExcludeUnticked(*assignment, *shown->layerRow, shown->layer, a_ticked);
			}
		}
		// Against what the Default puts on now that the rows leave those items off, as WearTicks.
		const auto             due = DefaultDueOf(*assignment, a_actor);
		OutfitRows::Adjustment adjustment{ .row = Situation::kDefault, .outfit = due.outfit, .layerRow = due.layerRow, .layer = due.layer };
		OutfitRows::SetTicks(adjustment, due.worn, a_ticked, [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); });
		SetAdjustmentAway(id, adjustment);
		Notify(Strings::Format(Strings::Text::kHudWillWearDefaultAway, NameOf(a_actor)));
	}

	std::optional<std::vector<RE::FormID>> MemberLeavesOff(RE::Actor& a_actor, std::uint32_t a_outfit, bool a_away)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		const auto* outfit = Library::Find(a_outfit);
		const auto  worn = assignment && outfit ? MemberWornNow(*assignment, a_actor, a_outfit, a_away) : std::nullopt;
		if (!worn) {
			return std::nullopt;
		}
		std::vector<RE::FormID> leftOff;
		for (const auto* armor : Library::LoadedPieces(*outfit)) {
			if (std::ranges::find(*worn, armor) == worn->end()) {
				leftOff.push_back(armor->GetFormID());
			}
		}
		return leftOff;
	}

	void WearMemberTicks(RE::Actor& a_actor, std::uint32_t a_outfit, const std::vector<RE::FormID>& a_excluded, bool a_away)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		const auto* outfit = Library::Find(a_outfit);
		auto        ticked = assignment && outfit ? MemberWornNow(*assignment, a_actor, a_outfit, a_away) : std::nullopt;
		if (!ticked) {
			return;
		}
		const auto excluded = [&a_excluded](const RE::TESObjectARMO* a_armor) { return std::ranges::find(a_excluded, a_armor->GetFormID()) != a_excluded.end(); };
		std::erase_if(*ticked, excluded);
		for (auto* armor : Library::LoadedPieces(*outfit)) {
			if (!excluded(armor) && std::ranges::find(*ticked, armor) == ticked->end()) {
				ticked->push_back(armor);
			}
		}
		// Contract: the Wardrobe page's ticks never leave them with nothing on (WearTicks with none
		// ticked is the Dress page's): with none left nothing is written, and one whose 3D is loaded
		// wears again what they wore.
		if (ticked->empty()) {
			if (!a_away) {
				Refresh(a_actor, {});
			}
			return;
		}
		if (a_away) {
			WearTicksAway(a_actor, *ticked);
		} else {
			WearTicks(a_actor, std::move(*ticked), {}, {}, false);  // their intent, not what they wear
		}
	}

	Dressing::Rules RulesNow(RE::FormID a_actor)
	{
		const auto* assignment = FindAssignment(a_actor);
		return assignment ? RulesFor(WornDue(*assignment)) : Dressing::Rules{};
	}

	std::size_t ForgetArmor(std::uint32_t a_outfit, std::span<const RE::FormID> a_armor)
	{
		if (a_outfit == 0 || a_armor.empty()) {
			return 0;
		}
		std::size_t rows = 0;
		for (auto& assignment : g_assignments) {
			for (auto& row : assignment.rows) {
				rows += OutfitRows::ForgetArmor(row, a_outfit, a_armor) ? 1 : 0;
			}
			for (auto& kept : assignment.kept) {
				rows += OutfitRows::ForgetArmor(kept.row, a_outfit, a_armor) ? 1 : 0;
			}
		}
		if (rows > 0) {
			logger::info("Outfit {} no longer holds {} item(s): {} row(s) no longer leave them off", a_outfit, a_armor.size(), rows);
		}
		return rows;
	}

	std::vector<StorageRules::Wanted> PlayerOutfitPieces()
	{
		std::vector<StorageRules::Wanted> wanted;
		auto*                             player = RE::PlayerCharacter::GetSingleton();
		const auto*                       assignment = player ? FindAssignment(player->GetFormID()) : nullptr;
		if (!assignment) {
			return wanted;
		}
		// The outfits a row puts on: with random, each with a chance; else its base and its layer.
		const auto addRow = [&wanted](const OutfitRows::Row& a_row) {
			std::vector<std::uint32_t> outfits;
			if (a_row.random) {
				std::ranges::copy_if(a_row.outfits, std::back_inserter(outfits), [&a_row](std::uint32_t a_id) { return OutfitRows::ChanceOf(a_row, a_id) > 0; });
			} else {
				outfits = { a_row.chosen, a_row.chosenLayer };
			}
			for (const auto id : outfits) {
				const auto* outfit = id != 0 ? Library::Find(id) : nullptr;
				if (!outfit) {
					continue;
				}
				const auto excluded = OutfitRows::ExcludedOf(a_row, id);
				for (const auto* piece : Library::LoadedPieces(*outfit)) {
					const auto armor = piece->GetFormID();
					if (std::ranges::find(excluded, armor) == excluded.end()) {
						wanted.push_back({ .armor = armor, .designated = Storage::Designated(id, armor) });
					}
				}
			}
		};
		addRow(std::as_const(assignment->rows)[OutfitRows::RowOf(Situation::kDefault)]);
		if (Settings::SituationsEnabled()) {
			for (const auto situation : Situations::Order()) {
				if (!SituationStore::IsRemoved(situation)) {
					addRow(std::as_const(assignment->rows)[OutfitRows::RowOf(situation)]);
				}
			}
		}
		return wanted;
	}

	Storage::Keep KeepForPlayer()
	{
		auto*       player = RE::PlayerCharacter::GetSingleton();
		const auto* assignment = player ? FindAssignment(player->GetFormID()) : nullptr;
		if (!assignment || !MayBorrow(*assignment, *player)) {
			return {};
		}
		const auto copies = AddedCopiesOf(player->GetFormID());
		return Storage::KeepFor(PlayerOutfitPieces(),
			[&copies](const RE::TESObjectARMO& a_armor, const RE::ExtraDataList* a_extra) { return Dressing::IsAddedCopy(a_armor, a_extra, copies); });
	}

	std::optional<Picks> SetRows(RE::Actor& a_actor, const OutfitRows::Rows& a_rows)
	{
		if (!CanBeDressed(a_actor)) {
			return std::nullopt;
		}
		const auto id = a_actor.GetFormID();
		auto&      assignment = FindOrAddAssignment(id);
		LeaveGroups(assignment);
		const auto picks = GainedPicks(assignment, a_rows);
		assignment.rows = a_rows;
		for (const auto situation : Situations::Order()) {
			if (SituationStore::IsRemoved(situation)) {
				assignment.rows[RowOf(situation)] = {};
			}
		}
		// Contract: no DropIfEmpty here. The record of someone Livery has nothing on yet would
		// end before the Refresh that dresses them; that dressing ends it if nothing goes on.
		SyncManaged();
		return picks;
	}

	void Refresh(RE::Actor& a_actor, const std::vector<RE::TESObjectARMO*>& a_leaveOut, const Picks& a_picks, const std::vector<StorageRules::Identity>& a_items,
		const std::vector<RE::FormID>& a_shieldsOn)
	{
		const auto id = a_actor.GetFormID();
		auto*      assignment = FindAssignment(id);
		if (!assignment) {
			return;
		}
		if (a_actor.IsDead()) {
			Notify(Strings::Format(Strings::Text::kHudDead, NameOf(a_actor)));
			return;
		}
		const auto     before = assignment->worn;
		const bool     wasNothing = WearsNothing(*assignment);
		RedressOptions options{
			.force = true,
			.leaveOut = a_leaveOut,
			.items = a_items,
			.shieldsOn = a_shieldsOn,
			.givenBase = a_picks.base,
			.givenLayer = a_picks.layer,
			.givenRows = { assignment->worn }
		};
		if (assignment->layerRow) {
			options.givenRows.push_back(*assignment->layerRow);
		}
		options.givenLayerRows = options.givenRows;  // either pick for either of the rows they wear
		const auto result = Redress(*assignment, a_actor, Situations::Evaluate(a_actor, assignment->rows), options);
		const auto worn = assignment->worn;  // read before DropIfEmpty, which may end the record
		const auto outfit = assignment->wornOutfit;
		const auto pieces = assignment->pieces.size();
		const auto layered = LayeredText(a_actor, *assignment);
		const auto base = BaseName(*assignment);
		const bool undressed = UndressedForNow(*assignment);
		const bool unequip = result && UnequipsWeaponsAfter(*assignment, a_actor, before, wasNothing);
		DropIfEmpty(id);
		SyncManaged();
		if (unequip) {
			UnequipWeapons(a_actor, worn);
		}
		using Strings::Text;
		const auto  name = NameOf(a_actor);
		std::string text;
		if (undressed) {
			text = Strings::Format(Text::kHudUndressedForNow, name);
		} else if (pieces == 0 && outfit != OutfitRows::kNothing) {
			text = Strings::Format(Text::kHudOwnClothes, name);
		} else {
			const auto wears = layered ? *layered : base;
			text = Strings::Format(worn == Situation::kDefault ? Text::kHudWearsOutfit : Text::kHudWearsOutfitFor, name, wears, SituationStore::Name(worn));
		}
		Notify(EndOf(result ? WithRedressNotes(std::move(text), a_actor, *result) : text));
	}

	Picks PickAnother(RE::FormID a_actor, Situations::Situation a_row)
	{
		Picks       picks;
		const auto* assignment = FindAssignment(a_actor);
		if (!assignment || !IsDressed(*assignment)) {
			return picks;
		}
		const auto  rows = LiveRows(*assignment);
		const auto& row = rows[RowOf(a_row)];
		if (!row.random) {
			return picks;
		}
		if (assignment->worn == a_row) {
			picks.base = OutfitRows::Pick(row, RandomBelow, [](std::uint32_t a_outfit) { return !Library::IsLayer(a_outfit); });
		}
		if (assignment->layerRow == a_row) {
			picks.layer = OutfitRows::DrawLayer(row, RandomBelow, [](std::uint32_t a_outfit) { return Library::IsLayer(a_outfit) && WearableLayer(a_outfit); });
		}
		return picks;
	}

	bool WearFor(RE::Actor& a_actor, const Situations::Applicable& a_now)
	{
		const auto id = a_actor.GetFormID();
		auto*      assignment = FindAssignment(id);
		if (!assignment) {
			return false;
		}
		const bool pending = assignment->pending;  // Wear clears it
		const auto before = assignment->worn;
		const bool wasNothing = WearsNothing(*assignment);
		const auto redressed = Redress(*assignment, a_actor, a_now, { .force = pending });
		if (!redressed) {
			return false;
		}
		logger::info("Dressed {:08X} for {}{}: {} piece(s) on", id, Situations::Name(assignment->worn), pending ? ", their rows changed while away" : "",
			assignment->pieces.size());
		// Read before DropIfEmpty: a situation outfit gone from their rows (ForgetOutfit) may
		// leave nothing, which ends the record. After a fallback, why it gave way alone.
		const auto text = redressed->fallback ? EndOf(Strings::Format(Strings::Text::kHudFallbackAlone, FallbackText(a_actor, *redressed->fallback))) :
		                                        SituationChangeText(a_actor, *assignment);
		const bool member = !assignment->groups.empty();  // a group's member changes without a message
		const bool unequip = UnequipsWeaponsAfter(*assignment, a_actor, before, wasNothing);
		const auto worn = assignment->worn;
		DropIfEmpty(id);
		SyncManaged();
		if (unequip) {
			UnequipWeapons(a_actor, worn);
		}
		if (!member && Settings::NotifySituationChanges()) {
			Notify(text);
		}
		return true;
	}

	void UnequipWeaponsWornFor(std::span<const Situations::Situation> a_situations, RE::FormID a_only, RE::FormID a_except)
	{
		// Read first: an unequip runs the engine's equip code, which must not meet the list mid-walk.
		std::vector<std::pair<RE::FormID, Situation>> wearers;
		for (const auto& assignment : g_assignments) {
			if ((a_only != 0 && assignment.actor != a_only) || assignment.actor == a_except) {
				continue;
			}
			// The rules read again: Restore Presets may have turned it off since.
			const auto* rules = std::ranges::find(a_situations, assignment.worn) != a_situations.end() ? SituationStore::RulesOf(assignment.worn) : nullptr;
			if (rules && rules->unequipWeapons) {
				wearers.emplace_back(assignment.actor, assignment.worn);
			}
		}
		for (const auto& [id, worn] : wearers) {
			auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!actor || !actor->Is3DLoaded() || actor->IsDead() || actor->IsInCombat() || Situations::IsPlayerInBeastForm(*actor)) {
				continue;
			}
			UnequipWeapons(*actor, worn);
		}
	}

	std::vector<RE::FormID> ShieldsKeptOff(RE::Actor& a_actor)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		return assignment ? KeptOffShields(*assignment, a_actor) : std::vector<RE::FormID>{};
	}

	bool HasMembers()
	{
		return g_hasMembers;
	}

	std::optional<std::vector<std::string>> MemberGroups(RE::FormID a_actor)
	{
		const auto* assignment = FindAssignment(a_actor);
		return assignment ? std::optional{ assignment->groups } : std::nullopt;
	}

	std::size_t CountMembers(std::string_view a_group)
	{
		return static_cast<std::size_t>(std::ranges::count_if(g_assignments, [a_group](const Assignment& a_assignment) {
			return std::ranges::find(a_assignment.groups, a_group) != a_assignment.groups.end();
		}));
	}

	bool DressMember(RE::Actor& a_actor, std::vector<std::string> a_groups, const OutfitRows::Rows& a_rows)
	{
		const auto id = a_actor.GetFormID();
		if (const auto* existing = FindAssignment(id); existing && existing->groups.empty()) {
			return false;  // assigned by hand: the user's
		}
		if (a_groups.empty()) {
			return false;
		}
		auto& assignment = FindOrAddAssignment(id);
		assignment.groups = std::move(a_groups);
		// The base or the layer they wear leaving other items off on its row now (a group's row
		// edited) goes on again, as it leaves them off now.
		const auto leftOff = [&assignment](const OutfitRows::Rows& a_from) {
			const auto layer = assignment.layerRow ? OutfitRows::ExcludedOf(a_from[RowOf(*assignment.layerRow)], assignment.layer) : std::vector<std::uint32_t>{};
			return std::pair{ OutfitRows::ExcludedOf(a_from[RowOf(assignment.worn)], assignment.wornOutfit), layer };
		};
		const bool relaid = leftOff(assignment.rows) != leftOff(a_rows);
		assignment.rows = a_rows;
		const auto before = assignment.worn;  // a new record's: the Default
		const bool wasNothing = WearsNothing(assignment);
		const auto redressed = Redress(assignment, a_actor, Situations::Evaluate(a_actor, assignment.rows), { .force = relaid });
		if (redressed) {
			logger::info("Dressed {:08X} as a member of {} NPC group(s) for {}: {} piece(s) on", id, assignment.groups.size(), Situations::Name(assignment.worn),
				assignment.pieces.size());
		}
		const bool unequip = redressed && UnequipsWeaponsAfter(assignment, a_actor, before, wasNothing);
		const auto worn = assignment.worn;
		DropIfEmpty(id);
		SyncManaged();
		if (unequip) {
			UnequipWeapons(a_actor, worn);
		}
		return redressed.has_value();
	}

	bool ReleaseMember(RE::Actor& a_actor)
	{
		const auto  id = a_actor.GetFormID();
		const auto* assignment = FindAssignment(id);
		if (!assignment || assignment->groups.empty()) {
			return false;
		}
		ReleaseActor(a_actor, true, true);
		return true;
	}

	// Redress's test without the dressing: on the rows they wear, OutfitFor and LayerFor keep
	// what is worn while the rows still have it, so no random pick is drawn for nothing.
	bool WouldRedress(RE::Actor& a_actor, const Situations::Applicable& a_now)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		if (!assignment) {
			return false;
		}
		return !IsWorn(*assignment, DueFor(*assignment, LiveRows(*assignment), a_now, {}));
	}

	Situations::Applicable SituationsNow(RE::Actor& a_actor)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		return assignment ? Situations::Evaluate(a_actor, assignment->rows) : Situations::Applicable{};
	}

	namespace
	{
		// The loaded pieces of library outfit `a_outfit`; none for 0, Nothing or one gone.
		std::vector<RE::TESObjectARMO*> LoadedPiecesOf(std::uint32_t a_outfit)
		{
			const auto* stored = a_outfit != 0 ? Library::Find(a_outfit) : nullptr;
			return stored ? Library::LoadedPieces(*stored) : std::vector<RE::TESObjectARMO*>{};
		}
	}

	Wearing WouldPick(RE::Actor& a_actor, const OutfitRows::Rows& a_rows, const Wearing* a_kept)
	{
		const auto now = Situations::Evaluate(a_actor, a_rows);
		const auto keptBase = [a_kept](Situation a_row) { return a_kept && a_kept->row == a_row ? a_kept->outfit : 0; };
		Wearing    wearing{ .row = OutfitRows::Resolve(a_rows, now, Library::IsLayer) };
		wearing.outfit = OutfitRows::Wears(a_rows[RowOf(wearing.row)], keptBase(wearing.row), RandomBelow, Library::IsLayer);
		if (wearing.outfit != OutfitRows::kNothing && wearing.row != Situation::kDefault && LoadedPiecesOf(wearing.outfit).empty()) {
			wearing.row = Situation::kDefault;  // as Redress falls back
			wearing.outfit = OutfitRows::Wears(a_rows[RowOf(Situation::kDefault)], keptBase(Situation::kDefault), RandomBelow, Library::IsLayer);
		}
		wearing.layerRow = OutfitRows::ResolveLayer(a_rows, now, Library::IsLayer, WearableLayer);
		if (wearing.layerRow) {
			const auto kept = a_kept && a_kept->layerRow == wearing.layerRow ? std::optional{ a_kept->layer } : std::nullopt;
			wearing.layer = OutfitRows::WearsLayer(a_rows[RowOf(*wearing.layerRow)], kept, RandomBelow, Library::IsLayer, WearableLayer);
		}
		return wearing;
	}

	std::vector<RE::TESObjectARMO*> ArmorOf(RE::Actor& a_actor, const Wearing& a_wearing, const OutfitRows::Rows& a_rows)
	{
		// Each outfit's loaded pieces less those it leaves off on its row, as ArmorFor reads them.
		const auto worn = [&a_rows](std::uint32_t a_outfit, Situation a_row) {
			return OutfitRows::WornPieces(LoadedPiecesOf(a_outfit), OutfitRows::ExcludedOf(a_rows[RowOf(a_row)], a_outfit),
				[](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); });
		};
		const auto base = worn(a_wearing.outfit, a_wearing.row);
		const auto layer = a_wearing.layerRow ? worn(a_wearing.layer, *a_wearing.layerRow) : std::vector<RE::TESObjectARMO*>{};
		if (base.empty() && layer.empty()) {
			return {};
		}
		const bool nothing = a_wearing.outfit == OutfitRows::kNothing;  // nothing beneath the layer, not their own clothes
		const auto layered = WornOver(base, layer, a_wearing.layer, nothing ? std::vector<RE::TESObjectARMO*>{} : OwnClothes(a_actor, FindAssignment(a_actor.GetFormID())));
		auto       armor = layered.base;
		armor.insert(armor.end(), layered.layer.begin(), layered.layer.end());
		return armor;
	}

	std::optional<std::vector<RE::TESObjectARMO*>> OwnClothesOf(RE::Actor& a_actor)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		if (!assignment) {
			return std::nullopt;
		}
		// What a release leaves on them (ReleaseActor): the copies Livery added go (TakesBack), their
		// own items it put on stay (unlike OwnClothes, which leaves out every piece), and what it
		// took off goes back on after them, so a worn item keeps its slot (the preview puts on the
		// first).
		auto own = Dressing::WornArmor(a_actor);
		std::erase_if(own, [&a_actor, assignment](const RE::TESObjectARMO* a_armor) {
			const auto id = a_armor->GetFormID();
			return std::ranges::any_of(assignment->pieces,
				[&a_actor, id](const Dressing::Piece& a_piece) { return a_piece.key.armor == id && TakesBack(a_actor, a_piece); });
		});
		for (const auto& key : assignment->takenOff) {
			auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(key.armor);
			if (armor && std::ranges::find(own, armor) == own.end()) {
				own.push_back(armor);
			}
		}
		return own;
	}

	bool AnyWatched()
	{
		return g_anyWatched;
	}

	// Contract: whoever is listed here passes IsWatched, which the poll's thread sleeps on.
	std::vector<RE::FormID> ActorsWithSituations()
	{
		std::vector<RE::FormID> actors;
		for (const auto& assignment : g_assignments) {
			const bool situationLayer = assignment.layerRow && *assignment.layerRow != Situation::kDefault;
			const bool layerGone = assignment.layer != 0 && !InLibrary(assignment.layer);  // a Default's layer ForgetOutfit took
			if (HasSituations(assignment) || assignment.worn != Situation::kDefault || situationLayer || layerGone || assignment.pending) {
				actors.push_back(assignment.actor);
			}
		}
		return actors;
	}

	std::vector<RE::FormID> ActorsAssignedByHand()
	{
		std::vector<RE::FormID> actors;
		for (const auto& assignment : g_assignments) {
			if (assignment.groups.empty()) {
				actors.push_back(assignment.actor);
			}
		}
		return actors;
	}

	std::vector<Use> UsesOf(std::uint32_t a_outfit)
	{
		std::vector<Use> uses;
		if (a_outfit == 0) {
			return uses;
		}
		for (const auto& assignment : g_assignments) {
			Use        use{ .actor = assignment.actor };
			const auto add = [&](Situation a_situation) {
				if (OutfitRows::Holds(assignment.rows[RowOf(a_situation)], a_outfit)) {
					use.rows.push_back(a_situation);
				}
			};
			add(Situation::kDefault);
			for (const auto situation : Situations::Order()) {
				add(situation);
			}
			if (!use.rows.empty()) {
				uses.push_back(std::move(use));
			}
		}
		return uses;
	}

	std::vector<Holder> HoldersOf(Situations::Situation a_situation)
	{
		std::vector<Holder> holders;
		for (const auto& assignment : g_assignments) {
			const auto& outfits = assignment.rows[RowOf(a_situation)].outfits;
			if (const auto count = static_cast<std::size_t>(std::ranges::count_if(outfits, InLibrary)); count > 0) {
				holders.push_back({ .actor = assignment.actor, .outfits = count });
			}
		}
		return holders;
	}

	// The pieces worn for a cleared situation row, or as a layer, stay on until the next
	// dressing (WearFor), which ActorsWithSituations keeps the poll watching for. A Default's
	// base worn from the outfit is no longer worn from a library outfit (wornOutfit 0), except
	// a member's: it keeps the id, so their next dressing sees the base as changed and takes it
	// off.
	std::vector<RE::FormID> ForgetOutfit(std::uint32_t a_outfit, const std::vector<RE::TESObjectARMO*>& a_pieces, bool a_layer)
	{
		std::vector<RE::FormID> wearing;
		if (a_outfit == 0) {
			return wearing;
		}
		for (auto& assignment : g_assignments) {
			const bool member = !assignment.groups.empty();  // a member's Default with no outfit is their own clothes
			const bool baseTaken = (assignment.worn != Situation::kDefault || member) && assignment.wornOutfit == a_outfit;
			if ((baseTaken || assignment.layer == a_outfit) && IsDressed(assignment)) {
				wearing.push_back(assignment.actor);
			}
			const auto& defaultRow = assignment.rows[RowOf(Situation::kDefault)];
			const bool  heldByDefault = OutfitRows::Holds(defaultRow, a_outfit);
			for (auto& row : assignment.rows) {
				OutfitRows::Take(row, a_outfit);
			}
			for (auto& kept : assignment.kept) {
				OutfitRows::Take(kept.row, a_outfit);
			}
			std::erase_if(assignment.kept, [](const KeptRow& a_kept) { return !HoldsSomething(a_kept.row); });
			if (!a_layer && !member && heldByDefault && !OutfitRows::HoldsAny(defaultRow)) {
				assignment.rows[RowOf(Situation::kDefault)].pieces = FormIDsOf(a_pieces);
			}
			if (!member && assignment.worn == Situation::kDefault && assignment.wornOutfit == a_outfit) {
				assignment.wornOutfit = 0;
				// One with nothing on for now stays so, as the pieces worn stay on: their adjustment
				// with none ticked follows the base to the Default's items.
				if (auto& adjustment = assignment.adjustment; adjustment.allOff && adjustment.row == Situation::kDefault && adjustment.outfit == a_outfit) {
					adjustment.outfit = 0;
				}
			}
		}
		std::erase_if(g_assignments, IsEmpty);
		SyncManaged();
		return wearing;
	}

	// As ForgetOutfit: the pieces worn for the cleared row stay on until the next dressing.
	std::vector<RE::FormID> ForgetSituation(Situations::Situation a_situation)
	{
		std::vector<RE::FormID> wearing;
		if (a_situation == Situation::kDefault) {
			return wearing;
		}
		for (auto& assignment : g_assignments) {
			if ((assignment.worn == a_situation || assignment.layerRow == a_situation) && IsDressed(assignment)) {
				wearing.push_back(assignment.actor);
			}
			assignment.rows[RowOf(a_situation)] = {};
		}
		std::erase_if(g_assignments, IsEmpty);
		SyncManaged();
		return wearing;
	}

	void Unassign(RE::Actor& a_actor)
	{
		if (!FindAssignment(a_actor.GetFormID())) {
			return;
		}
		// The player keeps what they wear, less the copies Livery added: unlike an NPC's fixed
		// outfit, what they wore before Livery is no look they would know to expect back. Their
		// own items a save kept from them still come back (Storage::Release).
		if (a_actor.IsPlayerRef()) {
			ReleaseActor(a_actor, true, false);
			Notify(Strings::Get(Strings::Text::kHudNoLongerDressingYou));
			return;
		}
		const auto putBack = ReleaseActor(a_actor, true, true);
		logger::info("Put {} of their own piece(s) back on {:08X}", putBack, a_actor.GetFormID());
		Notify(Strings::Format(Strings::Text::kHudRestored, NameOf(a_actor)));
	}

	std::optional<Choices> ChoicesOf(RE::FormID a_actor)
	{
		const auto* assignment = FindAssignment(a_actor);
		if (!assignment) {
			return std::nullopt;
		}
		std::vector<RE::FormID> wornArmor;
		for (const auto& piece : assignment->pieces) {
			wornArmor.push_back(piece.key.armor);
		}
		return Choices{
			.dressed = IsDressed(*assignment),
			.wornArmor = std::move(wornArmor),
			.rows = assignment->rows,
			.worn = assignment->worn,
			.wornOutfit = assignment->wornOutfit,
			.layerRow = assignment->layerRow,
			.layer = assignment->layer,
			.overOwn = assignment->overOwn,
			.pending = assignment->pending,
			.undressedForNow = UndressedForNow(*assignment),
		};
	}

	std::vector<Dressing::InstanceKey> AddedCopiesOf(RE::FormID a_actor)
	{
		std::vector<Dressing::InstanceKey> copies;
		if (const auto* assignment = FindAssignment(a_actor)) {
			for (const auto& piece : assignment->pieces) {
				if (piece.added) {
					copies.push_back(piece.key);
				}
			}
		}
		return copies;
	}

	bool WearsOwnPiece(RE::Actor& a_actor, RE::FormID a_armor)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		return assignment && std::ranges::any_of(assignment->pieces, [&](const Dressing::Piece& a_piece) {
			return a_piece.key.armor == a_armor && !a_piece.added && Dressing::Wears(a_actor, a_piece.key);
		});
	}

	bool StoreWornPiece(RE::Actor& a_actor, RE::FormID a_armor, const std::function<bool()>& a_store)
	{
		const auto id = a_actor.GetFormID();
		auto*      assignment = id != g_suspended && !a_actor.IsPlayerRef() ? FindAssignment(id) : nullptr;
		if (!assignment) {
			return false;
		}
		ForgetGoneItems(*assignment, a_actor);  // the copy that takes the item's place is tagged
		const auto piece = std::ranges::find_if(assignment->pieces, [a_armor](const Dressing::Piece& a_piece) { return a_piece.key.armor == a_armor && !a_piece.added; });
		if (piece == assignment->pieces.end()) {
			return false;
		}
		const bool stored = Dressing::StoreAndReplace(a_actor, *piece, a_store, RulesFor(WornDue(*assignment)));
		if (stored) {
			logger::info("Replaced the item of armor {:08X} moved from {:08X} with a {} copy", a_armor, id, piece->added ? "new" : "carried");
		}
		return stored;
	}

	std::optional<AtDefault> AtDefaultOf(RE::Actor& a_actor)
	{
		const auto* assignment = FindAssignment(a_actor.GetFormID());
		if (!assignment) {
			return std::nullopt;
		}
		auto        due = DefaultDueOf(*assignment, a_actor);
		const auto& adjustment = assignment->adjustment;
		// As WithAdjustment: one whose items leave nothing of Livery's armor on is not worn, and one
		// with none ticked leaves nothing on at all, their own clothes under a layer too (Wear).
		const bool undressed = OutfitRows::LeavesAllOff(adjustment, Situation::kDefault, due.outfit, due.layerRow, due.layer);
		if (undressed) {
			due.livery.clear();
			due.worn.clear();
			due.overOwn = false;
		} else if (HasAdjustment(adjustment) && OutfitRows::IsFor(adjustment, Situation::kDefault, due.outfit, due.layerRow, due.layer)) {
			if (auto livery = AdjustedArmor(adjustment, due.livery); !livery.empty() || due.livery.empty()) {
				due.livery = std::move(livery);
				due.worn = AdjustedArmor(adjustment, due.worn);
			}
		}
		AtDefault at{ .choices = {
						  .dressed = !due.livery.empty() || due.nothing || undressed,
						  .wornArmor = FormIDsOf(due.livery),
						  .rows = assignment->rows,
						  .worn = Situation::kDefault,
						  .wornOutfit = due.outfit,
						  .layerRow = due.layerRow,
						  .layer = due.layer,
						  .overOwn = due.overOwn,
						  .pending = assignment->pending,
						  .undressedForNow = undressed,
					  } };
		at.worn = FormIDsOf(due.worn);
		for (const auto& piece : assignment->pieces) {
			if (std::ranges::find(at.worn, piece.key.armor) == at.worn.end() && TakesBack(a_actor, piece)) {
				at.takenBack.push_back(piece.key.armor);
			}
		}
		return at;
	}

	void ForgetGoneItems(RE::Actor& a_actor)
	{
		if (auto* assignment = FindAssignment(a_actor.GetFormID())) {
			::ForgetGoneItems(*assignment, a_actor);  // the record's, above
		}
	}

	// Release without removing copies takes exactly Livery's locks off (another mod's stay);
	// the pieces then read as unlocked, which PutBackOn sets right again at ResumeLocks. Their
	// outfit copies are unlocked too, so the preview can show one; ResumeLocks locks them again.
	void SuspendLocks(RE::Actor& a_actor)
	{
		const auto id = a_actor.GetFormID();
		auto*      assignment = id == kPlayerRef ? nullptr : FindAssignment(id);
		if (!assignment) {
			return;
		}
		g_suspended = id;
		Dressing::Release(a_actor, assignment->pieces, false);
		for (auto& piece : assignment->pieces) {
			piece.locked = false;
		}
		Dressing::UnlockOutfitCopies(a_actor, assignment->lockedCopies);
		assignment->lockedCopies.clear();
	}

	void ResumeLocks(RE::FormID a_actor)
	{
		if (std::exchange(g_suspended, 0) != a_actor) {
			return;
		}
		PutPiecesBackOn(a_actor);
	}

	// The player's own list is never filtered: the menus show the player the copies added to them.
	std::vector<Dressing::InstanceKey> MarkAddedCopies(RE::Actor& a_actor)
	{
		const auto  id = a_actor.GetFormID();
		const auto* assignment = id == kPlayerRef ? nullptr : FindAssignment(id);
		const auto* base = assignment ? a_actor.GetActorBase() : nullptr;
		if (!base || !base->defaultOutfit) {
			return {};
		}
		return Dressing::MarkAsOutfitItems(a_actor, assignment->pieces, base->defaultOutfit->GetFormID());
	}

	void UnmarkAddedCopies(RE::Actor& a_actor, const std::vector<Dressing::InstanceKey>& a_keys)
	{
		Dressing::UnmarkOutfitItems(a_actor, a_keys);
	}

	void NoteShownInMenu(RE::Actor& a_actor)
	{
		const auto id = a_actor.GetFormID();
		if (id != kPlayerRef && FindAssignment(id)) {
			g_shownInMenu.store(id);
		}
	}

	bool IsDressedNpc(RE::FormID a_actor)
	{
		std::lock_guard lock{ g_managedLock };
		return std::ranges::binary_search(g_dressed, a_actor);
	}

	bool TakeOffAfterPass(RE::FormID a_actor)
	{
		return TakeOffGiven(a_actor, "after the game's worn-gear pass", true);
	}
}
