// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants   - the player's reference
//   State       - the hold, whether any group can dress, the NPCs the events queued (any
//                 thread) and those waiting for their turn (game thread)
//   Judging     - who can be a member, the groups they fit, their merged rows; dressing or
//                 releasing them
//   Tasks       - the queued NPCs' turn, and the reading anew after a load or a settings change
//   Event sinks - TESCellAttachDetachEvent, TESObjectLoadedEvent
//   API         - RegisterSinks / Hold / OnGameLoaded / OnSettingsChanged / Resume
#include "PCH.h"

#include "GroupMembers.h"

#include "Assignments.h"
#include "CaptureWindow.h"
#include "GroupMerge.h"
#include "GroupRules.h"
#include "GroupStore.h"
#include "GroupTable.h"
#include "Library.h"
#include "OutfitPreview.h"
#include "OutfitRows.h"
#include "Settings.h"
#include "SituationStore.h"
#include "Situations.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	// --- Constants ------------------------------------------------------------

	// Skyrim.esm always loads at index 00, so the player's reference is always 0x14.
	constexpr RE::FormID kPlayerRef = 0x14;

	// --- State ----------------------------------------------------------------

	// Contract: the thread that sends the two events is not documented, so the sinks read only
	// the atomics here (and Settings', Assignments::HasMembers) and touch g_pending under its
	// lock; everything else runs on the game thread, as SKSE tasks or from the situation poll.

	// Nobody is judged: no save is loaded yet, or everyone was released (GroupMembers::Hold).
	std::atomic<bool> g_held{ true };

	// Whether any group can dress (GroupTable::CanDress), as the last reading found (ReadGroups).
	std::atomic<bool> g_anyCanDress{ false };

	// Counts the holds and loads; the game thread forgets who waits when it moved (SyncEpoch).
	std::atomic<std::uint32_t> g_epoch{ 0 };

	std::mutex              g_pendingLock;
	std::vector<RE::FormID> g_pending;              // queued by the sinks, not yet taken by a task
	std::atomic<bool>       g_taskQueued{ false };  // a task that takes g_pending is on its way

	// Contract: game thread only.
	std::uint32_t           g_seenEpoch = 0;
	std::vector<RE::FormID> g_waiting;  // to judge, oldest first
	// The members whose rows were merged from the groups since the last reading: a member the
	// co-save brought is merged once more, since groups.json may have changed under them.
	std::vector<RE::FormID> g_merged;

	// Contract: game thread, before g_waiting or g_merged is read.
	void SyncEpoch()
	{
		if (const auto epoch = g_epoch.load(); epoch != g_seenEpoch) {
			g_seenEpoch = epoch;
			g_waiting.clear();
			g_merged.clear();
		}
	}

	// --- Judging --------------------------------------------------------------

	// Who a group may dress: an adult humanoid NPC, alive, in the loaded world with their 3D.
	bool IsCandidate(RE::Actor& a_actor)
	{
		if (a_actor.IsPlayerRef() || !a_actor.IsHumanoid() || a_actor.IsChild() || a_actor.IsDead() || !a_actor.Is3DLoaded()) {
			return false;
		}
		const auto* cell = a_actor.GetParentCell();
		return cell && cell->IsAttached();
	}

	// The keys of the groups that can dress and fit them, in the list's order; none for a member
	// of a hostile faction while the hostile setting is off, whatever else they fit.
	std::vector<std::string> FittingGroups(RE::Actor& a_actor)
	{
		const auto inFaction = [&a_actor](std::uint32_t a_faction) {
			const auto* faction = RE::TESForm::LookupByID<RE::TESFaction>(a_faction);
			return faction && a_actor.IsInFaction(faction);
		};
		std::vector<std::string> fitting;
		const bool               hostile = Settings::HostileGroups();
		if (!hostile && std::ranges::any_of(GroupStore::HostileFactions(), inFaction)) {
			return fitting;
		}
		const auto* base = a_actor.GetActorBase();
		const bool  female = base && base->GetSex() == RE::SEX::kFemale;
		const auto* race = a_actor.GetRace();
		const auto  raceID = race ? race->GetFormID() : 0;
		const auto& table = GroupStore::Table();
		for (const auto& entry : table.entries) {
			if (GroupTable::CanDress(table, entry, hostile) && GroupRules::Fits(entry.conditions, female, raceID, inFaction)) {
				fitting.push_back(entry.key);
			}
		}
		return fitting;
	}

	// The rows a member of `a_fitting` wears: the groups' rows for the situations this session
	// has and did not remove, the outfits gone from the library left out, and the picks their
	// random rows hold kept.
	OutfitRows::Rows MergedRows(RE::FormID a_actor, const std::vector<std::string>& a_fitting)
	{
		const auto choices = Assignments::ChoicesOf(a_actor);
		const auto rowOf = [](std::string_view a_key) -> std::optional<std::size_t> {
			const auto situation = Situations::FromKey(a_key);
			return situation && !SituationStore::IsRemoved(*situation) ? std::optional{ OutfitRows::RowOf(*situation) } : std::nullopt;
		};
		const auto isLayer = [](std::uint32_t a_outfit) {
			const auto* outfit = Library::Find(a_outfit);
			return outfit && outfit->layer;
		};
		const auto inLibrary = [](std::uint32_t a_outfit) { return Library::Find(a_outfit) != nullptr; };
		return GroupMerge::Merge(GroupStore::Table().rows, a_fitting, choices ? choices->rows : OutfitRows::Rows{}, rowOf, isLayer, inLibrary);
	}

	// Judges one NPC: dresses them as a member of the groups they fit, or releases a member who
	// fits none now. An NPC the user assigned by hand is the user's. Returns whether they were
	// dressed or released.
	// Contract: game thread; no preview is on and the window is closed (Process checks).
	bool Judge(RE::FormID a_id)
	{
		auto* actor = RE::TESForm::LookupByID<RE::Actor>(a_id);
		if (!actor || !IsCandidate(*actor)) {
			return false;
		}
		const auto member = Assignments::MemberGroups(a_id);
		if (member && member->empty()) {
			return false;
		}
		auto       fitting = FittingGroups(*actor);
		const auto merged = std::ranges::find(g_merged, a_id);
		if (member && *member == fitting && merged != g_merged.end()) {
			return false;
		}
		OutfitRows::Rows rows;
		if (!fitting.empty()) {
			rows = MergedRows(a_id, fitting);
			// The groups' outfits all left the library, or their situations this session.
			if (std::ranges::none_of(rows, [](const OutfitRows::Row& a_row) { return OutfitRows::HoldsAny(a_row); })) {
				fitting.clear();
			}
		}
		if (fitting.empty()) {
			if (merged != g_merged.end()) {
				g_merged.erase(merged);
			}
			return member && Assignments::ReleaseMember(*actor);
		}
		if (merged == g_merged.end()) {
			g_merged.push_back(a_id);
		}
		return Assignments::DressMember(*actor, std::move(fitting), rows);
	}

	// Judges who waits, oldest first, up to the first NPC dressed or released, so a camp that
	// loads at once is spread out; the rest wait for Resume. Nothing while the window is open or
	// a preview is on: the list waits too.
	// Contract: game thread.
	void Process()
	{
		SyncEpoch();
		if (g_waiting.empty()) {
			return;
		}
		if (!Settings::NpcGroups() || g_held) {
			g_waiting.clear();
			return;
		}
		if (CaptureWindow::IsOpen() || OutfitPreview::IsActive()) {
			return;
		}
		std::size_t judged = 0;
		while (judged < g_waiting.size()) {
			if (Judge(g_waiting[judged++])) {
				break;
			}
		}
		g_waiting.erase(g_waiting.begin(), g_waiting.begin() + static_cast<std::ptrdiff_t>(judged));
	}

	void Wait(RE::FormID a_id)
	{
		if (std::ranges::find(g_waiting, a_id) == g_waiting.end()) {
			g_waiting.push_back(a_id);
		}
	}

	// --- Tasks ----------------------------------------------------------------

	// Contract: game thread (SKSE task), queued by the sinks.
	void TakePending()
	{
		g_taskQueued = false;
		std::vector<RE::FormID> pending;
		{
			std::lock_guard lock{ g_pendingLock };
			pending.swap(g_pending);
		}
		SyncEpoch();
		for (const auto id : pending) {
			Wait(id);
		}
		Process();
	}

	// Reads which groups can dress, and has everyone loaded now judged again, members merged
	// anew. The judging itself is left to Resume: after a load the game is not running yet.
	// Contract: game thread (SKSE task), after GroupStore::Load.
	void ReadGroups()
	{
		SyncEpoch();
		const auto& table = GroupStore::Table();
		const bool  hostile = Settings::HostileGroups();
		const auto  able = std::ranges::count_if(table.entries, [&table, hostile](const GroupTable::Entry& a_entry) { return GroupTable::CanDress(table, a_entry, hostile); });
		g_anyCanDress = able > 0;
		g_merged.clear();
		if (!Settings::NpcGroups() || g_held) {
			return;
		}
		logger::info("NPC groups: {} group(s) can dress", able);
		auto* lists = RE::ProcessLists::GetSingleton();
		if (!lists || (able == 0 && !Assignments::HasMembers())) {
			return;
		}
		lists->ForEachHighActor([](RE::Actor* a_actor) {
			if (a_actor && !a_actor->IsPlayerRef()) {
				Wait(a_actor->GetFormID());
			}
			return RE::BSContainer::ForEachResult::kContinue;
		});
	}

	// --- Event sinks ----------------------------------------------------------

	// Whether the events have nothing to do. Any thread; no lock, allocation or log.
	bool IsIdle()
	{
		return !Settings::NpcGroups() || g_held || !(g_anyCanDress || Assignments::HasMembers());
	}

	// Any thread.
	void Queue(RE::FormID a_id)
	{
		{
			std::lock_guard lock{ g_pendingLock };
			if (std::ranges::find(g_pending, a_id) != g_pending.end()) {
				return;
			}
			g_pending.push_back(a_id);
		}
		if (!g_taskQueued.exchange(true)) {
			SKSE::GetTaskInterface()->AddTask(TakePending);
		}
	}

	class CellAttachSink final : public RE::BSTEventSink<RE::TESCellAttachDetachEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESCellAttachDetachEvent* a_event, RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
		{
			if (IsIdle() || !a_event || !a_event->attached || !a_event->reference) {
				return RE::BSEventNotifyControl::kContinue;
			}
			const auto& reference = *a_event->reference;
			if (reference.Is(RE::FormType::ActorCharacter) && reference.GetFormID() != kPlayerRef) {
				Queue(reference.GetFormID());
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static CellAttachSink& Get()
		{
			static CellAttachSink sink;
			return sink;
		}
	};

	// The event names any reference whose 3D loads; Judge drops what is not an NPC.
	class LoadedSink final : public RE::BSTEventSink<RE::TESObjectLoadedEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
		{
			if (IsIdle() || !a_event || !a_event->loaded || a_event->formID == kPlayerRef) {
				return RE::BSEventNotifyControl::kContinue;
			}
			Queue(a_event->formID);
			return RE::BSEventNotifyControl::kContinue;
		}

		static LoadedSink& Get()
		{
			static LoadedSink sink;
			return sink;
		}
	};
}

namespace GroupMembers
{
	void RegisterSinks()
	{
		auto* events = RE::ScriptEventSourceHolder::GetSingleton();
		if (!events) {
			logger::error("Script event source missing: NPC groups dress nobody");
			return;
		}
		events->AddEventSink<RE::TESCellAttachDetachEvent>(&CellAttachSink::Get());
		events->AddEventSink<RE::TESObjectLoadedEvent>(&LoadedSink::Get());
	}

	void Hold()
	{
		g_held = true;
		++g_epoch;
		std::lock_guard lock{ g_pendingLock };
		g_pending.clear();
	}

	void OnGameLoaded()
	{
		++g_epoch;
		g_held = false;
		SKSE::GetTaskInterface()->AddTask(ReadGroups);
	}

	void OnSettingsChanged()
	{
		SKSE::GetTaskInterface()->AddTask(ReadGroups);
	}

	void Resume()
	{
		Process();
	}
}
