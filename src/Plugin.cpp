// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Library writes - SaveOutfit adds the outfit to Livery's library (Library); UpdateOutfit
//                    replaces a confirmed existing outfit's pieces and name;
//                    UpdateWornPieces only its pieces (the Dress page's Update)
//   Preview        - the captured actor wears the ticked pieces, or the outfit selected on the
//                    outfit pages, through OutfitPreview, while the window's Live Preview tick
//                    is on; FreeCamera shows them, saving is off and an NPC is held where they
//                    stand (MovementHold) while the window is open, and turns to the player with a
//                    greeting (NpcReaction) as it opens with the preview on; every close of the window
//                    ends them all, and a fight or a death closes it (WatchForCombat)
//   Capture        - hotkey handler: check the target (the player when nothing is aimed at; never a corpse or
//                    during a fight, BusyRefusal) and what its access tier
//                    allows (Settings::AccessOf; Save only opens a window that only saves what they wear), collect inventory
//                    armor (and for an NPC the player's, per the settings), each piece with its group,
//                    SkyUI's Type and Class (ArmorInfo), its icon (PieceIcons), its enchantment and its tempering, detect the class, list the library's outfits (adding
//                    their pieces nobody carries), then open the window with the worn pieces ticked; the window's Save
//                    writes the library, then Create and Apply (and Update with Apply Now) gives the
//                    outfit a row (Assignments::Change) and Update dresses the actor again when they
//                    wear it, with the window open (DressCaptured), which shows the rebuilt list; the
//                    Dress page's ticks, as they go on (the close, a switch, such a save), move the
//                    ticked pieces from the player's inventory to an NPC
//                    (Dressing::MoveFromPlayer) and dress them (Assignments::WearTicks);
//                    Restore goes to Assignments;
//                    the Wardrobe page's Save writes the library and redresses the actor when they
//                    wear the outfit; its Duplicate writes the library only; its Remove writes the library, clears the outfit from the
//                    assignments (Assignments::ForgetOutfit) and takes those wearing it for a
//                    situation out of it: the captured actor at once, the others at the
//                    window's close or, out of reach, when they load; both hand the window the
//                    rebuilt list (CaptureWindow::SetOutfits), with the captured actor's pieces
//                    as they are after a redress, and again after the worn-gear pass that
//                    follows changed them (RefreshAfterPass);
//                    the Situations page's Save Changes writes the situations' names
//                    (SituationStore), then the captured actor's rows
//                    (Assignments::SetRows) and redresses them as Update does; Remove
//                    Situation writes situations.json, clears the situation's rows
//                    (Assignments::ForgetSituation) and takes those wearing it out of it as
//                    Remove does; Restore Presets, New Situation and Duplicate write
//                    situations.json; the Groups page's New Group..., Duplicate, order, Remove and
//                    Restore Presets write groups.json, Duplicate and Remove group-rows.json too
//                    (GroupStore), and have the NPCs loaded judged again (GroupMembers); the
//                    Wardrobe page's storage popups list the player's real items and move the
//                    ticked ones, one at a time, with no preview on (Storage, RunStorageRequest);
//                    the Save page's saves and the Dress page's Update designate the saved
//                    items, after the user's choice where one differs from a piece's designated
//                    item, and store them, or keep those worn on loan, or replace an NPC's
//                    plain piece with a copy (StoreAtSave), those that went into the storage
//                    becoming the window's log, which Retrieve takes back (StoreLogNow,
//                    RetrieveRows);
//                    the settings page's Release everyone goes to Assignments, then gives the
//                    stored items back (ReturnStoredItems)
//   Switching      - the target dropdown (docs/target-switching.md): the actors it offers in
//                    TargetOrder's order, near ones and far ones Livery dresses, then the NPC
//                    groups, and the switch, which leaves the target as the close does
//                    (LeaveTarget) and builds the window for the new one, the camera carried over
//                    to a near actor; a group's window (OpenGroupWindow) edits its rows in
//                    group-rows.json and lists the actor in view's items
//   Event sinks    - crosshair target, the capture hotkey
//   Messaging      - situation data, outfit library and piece icon rules, other mods' scene and bath
//                    forms (SceneMods), settings page, sink and menu registration,
//                    the own-outfit guard's hook, ready state, the situation poll (Situations) around loads
//   Entry          - log, settings, co-save, trampoline, hooks (overlay, trade-menu filter)
#include "PCH.h"

#include "ArmorInfo.h"
#include "Assignments.h"
#include "BuildInfo.h"  // generated in the build directory (cmake/BuildInfo.cmake)
#include "CaptureWindow.h"
#include "Chests.h"
#include "CorpseLootList.h"
#include "Dressing.h"
#include "GroupFactions.h"
#include "GroupMembers.h"
#include "GroupMerge.h"
#include "GroupStore.h"
#include "Library.h"
#include "MovementHold.h"
#include "NpcReaction.h"
#include "OutfitPreview.h"
#include "OwnOutfitGuard.h"
#include "PieceFile.h"
#include "PieceIcons.h"
#include "SceneMods.h"
#include "Settings.h"
#include "SituationStore.h"
#include "Situations.h"
#include "Storage.h"
#include "Strings.h"
#include "TargetOrder.h"
#include "TradeFilter.h"
#include "Utils.h"
#include "VariationTest.h"
#include "VariationWords.h"
#include "sarrai/FreeCamera.h"
#include "sarrai/Overlay.h"
#include "sarrai/Theme.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
	RE::ObjectRefHandle g_target{};
	bool                g_ready = false;

	// NotifyAlways shows the message whatever Show notifications says: for an action that opens
	// no window (the hotkey refused, Release everyone), the HUD is the only answer.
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

	// --- Library writes -------------------------------------------------------

	// The Dress page's Recently Saved (docs/wardrobe-storage.md §8.5): the outfits saved last and
	// the items a leave of the collection editor stored, newest first, for the window
	// (Request::recentSaves). Kept until the game closes, whatever save is loaded; never written
	// to a file.
	// Contract: game thread.
	std::vector<StorageRules::RecentSave> g_recentSaves;
	// Whether a save went into the history since the window opened or got its last list
	// (OutfitList::savedRecent): one of the save first there already leaves the history as it was.
	bool g_recentNoted = false;

	void NoteRecentOutfit(std::uint32_t id)
	{
		g_recentSaves = StorageRules::NoteRecent(std::move(g_recentSaves), { .outfit = id });
		g_recentNoted = true;
	}

	// The items one leave of the collection editor put into the storage (StoreCollectionItems).
	void NoteRecentItems(std::vector<StorageRules::Identity> items)
	{
		g_recentSaves = StorageRules::NoteRecent(std::move(g_recentSaves), { .items = std::move(items) });
		g_recentNoted = true;
	}

	// The history as the window opens, and its Clear.
	void AttachRecent(CaptureWindow::Request& request)
	{
		g_recentNoted = false;
		request.recentSaves = g_recentSaves;
		request.onClearRecent = [] { g_recentSaves.clear(); };
	}

	// First "New Outfit NNN" the library does not have yet, or "" when it
	// has all of them.
	std::string NextAutomaticName()
	{
		for (int index = 1; index <= 99999; ++index) {
			auto name = Strings::Format(Strings::Text::kNewOutfitName, std::format("{:03}", index));
			if (!Library::FindByName(name)) {
				return name;
			}
		}
		return {};
	}

	// Request::categories: Default and the situations not removed (SituationStore::Offered)
	// by their names, one per row of Request::assigned (AttachSave).
	std::vector<CaptureWindow::CategoryOption> CategoryOptions()
	{
		std::vector<CaptureWindow::CategoryOption> categories;
		categories.push_back({ CaptureWindow::kSituationGroup, SituationStore::Name(Situations::Situation::kDefault) });
		for (const auto situation : SituationStore::Offered()) {
			categories.push_back({ CaptureWindow::kSituationGroup, SituationStore::Name(situation) });
		}
		return categories;
	}

	// Contract: game thread. Library::Create checks every refusal before it changes
	// anything, so a refusal never leaves an empty outfit.
	// Returns an error message, or nullopt on success (HUD message shown).
	std::optional<std::string> SaveOutfit(const std::string& name, const std::vector<RE::TESObjectARMO*>& armors, const OutfitIcons::Icon& icon, bool layer,
		bool keepBeneath)
	{
		if (auto error = Library::Create(name, armors, icon, layer, keepBeneath)) {
			return error;
		}
		Notify(Strings::Format(Strings::Text::kHudSaved, name, armors.size()));
		return std::nullopt;
	}

	std::vector<RE::TESObjectARMO*> PickPieces(const std::vector<RE::TESObjectARMO*>& armors, const std::vector<std::size_t>& indices)
	{
		std::vector<RE::TESObjectARMO*> picked;
		picked.reserve(indices.size());
		for (const auto index : indices) {
			picked.push_back(armors[index]);
		}
		return picked;
	}

	bool WearsOutfit(const std::optional<Assignments::Choices>& choices, std::uint32_t id);

	// The settings for the armor library outfit `before.id` held as `before` and holds no more
	// are dropped (docs/wardrobe-edit.md §5): its designated items (Storage::KeepDesignations),
	// every actor's rows (Assignments::ForgetArmor: EXCL) and every group's
	// (GroupStore::ForgetPieces, by plugin and FormID, a plugin not loaded's included; a failed
	// write there is only logged), so that armor added back later starts ticked. With loaded armor
	// gained or lost, those but the window's actor `windowActor` (its caller's to dress) who wear
	// it now, as the base or the layer, are dressed in it as written by the poll once the window is
	// closed, or as their 3D loads (MarkPending); nobody is dressed here. Returns the loaded armor
	// it gained and the loaded armor it lost.
	// Contract: game thread; `before` is a copy taken before the outfit was written.
	std::pair<std::vector<RE::TESObjectARMO*>, std::vector<RE::TESObjectARMO*>> ForgetArmorLeft(const Library::Outfit& before, RE::FormID windowActor)
	{
		const auto* now = Library::Find(before.id);
		if (!now) {
			return {};
		}
		const auto                      loadedBefore = Library::LoadedPieces(before);
		const auto                      loadedAfter = Library::LoadedPieces(*now);
		const auto                      lacks = [](const std::vector<RE::TESObjectARMO*>& in, const RE::TESObjectARMO* armor) { return std::ranges::find(in, armor) == in.end(); };
		std::vector<RE::TESObjectARMO*> added;
		std::vector<RE::TESObjectARMO*> removed;
		std::ranges::copy_if(loadedAfter, std::back_inserter(added), [&](const RE::TESObjectARMO* armor) { return lacks(loadedBefore, armor); });
		std::ranges::copy_if(loadedBefore, std::back_inserter(removed), [&](const RE::TESObjectARMO* armor) { return lacks(loadedAfter, armor); });
		// Every piece it no longer holds, those of plugins not loaded included, by plugin and local
		// FormID: a write names a piece anew from its form.
		std::vector<PieceFile::PieceRef> gone;
		std::ranges::copy_if(before.pieces, std::back_inserter(gone), [now](const PieceFile::PieceRef& piece) {
			return std::ranges::none_of(now->pieces, [&piece](const PieceFile::PieceRef& kept) {
				return kept.localID == piece.localID && ExampleMod::CaseInsensitiveEqual(kept.plugin, piece.plugin);
			});
		});
		std::vector<RE::FormID> removedIDs;
		for (const auto* armor : removed) {
			removedIDs.push_back(armor->GetFormID());
		}
		Storage::KeepDesignations(before.id, loadedAfter);
		Assignments::ForgetArmor(before.id, removedIDs);
		if (!gone.empty()) {
			if (const auto error = GroupStore::ForgetPieces(before.id, gone)) {
				logger::warn("group-rows.json still leaves off items outfit {} no longer holds: {}", before.id, *error);
			}
		}
		if (!added.empty() || !removed.empty()) {
			for (const auto& use : Assignments::UsesOf(before.id)) {
				if (use.actor != windowActor && WearsOutfit(Assignments::ChoicesOf(use.actor), before.id)) {
					Assignments::MarkPending(use.actor);
				}
			}
		}
		return { std::move(added), std::move(removed) };
	}

	// Contract: game thread; the user confirmed this outfit's update in the Save page's popup or
	// with the Dress page's Update.
	// Its pieces whose plugin is not loaded stay in it, the HUD message saying how many, unless
	// `removeMissing` (the Missing items popup's Remove) takes them out; the message names its
	// old name when it is renamed. Without `icon` it keeps its own, without `layer` its layer
	// flags, which only the Edit page changes (WriteEdit; CLAUDE.md §2.1). Its other wearers follow
	// as ForgetArmorLeft has them, `windowActor` (0 for a group) left to the caller.
	// Returns an error message, or nullopt on success (HUD message shown).
	std::optional<std::string> UpdateOutfit(std::uint32_t id, const std::string& name, const std::vector<RE::TESObjectARMO*>& armors, bool removeMissing, RE::FormID windowActor,
		const std::optional<OutfitIcons::Icon>& icon = std::nullopt, std::optional<bool> layer = std::nullopt, std::optional<bool> keepBeneath = std::nullopt)
	{
		const auto* outfit = Library::Find(id);
		if (!outfit) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		const auto  before = *outfit;  // the update leaves `outfit` stale
		const auto& oldName = before.name;
		std::size_t unloaded = 0;
		if (!removeMissing) {
			Library::LoadedPieces(before, &unloaded);
		}
		const bool keeps = layer ? keepBeneath.value_or(false) : before.keepBeneath;
		const bool wasLayer = before.layer;
		if (auto error = Library::Update(id, name, armors, icon.value_or(before.icon), layer.value_or(before.layer), keeps, removeMissing)) {
			return error;
		}
		ForgetArmorLeft(before, windowActor);  // a piece it no longer holds loses its designated item and the rows' settings for it
		if (layer && *layer != wasLayer) {
			GroupMembers::OnOutfitsChanged();  // the groups' rows merge per kind, base or layer
		}
		using Strings::Text;
		const auto message = name == oldName ? (unloaded ? Text::kHudUpdatedUnloaded : Text::kHudUpdated) :
		                                       (unloaded ? Text::kHudUpdatedRenamedUnloaded : Text::kHudUpdatedRenamed);
		Notify(Strings::Format(message, name, armors.size(), unloaded, oldName));
		return std::nullopt;
	}

	// Contract: game thread; the user pressed the Dress page's Update for the library outfit
	// Livery has on the actor. Only its pieces change (`removeMissing` as UpdateOutfit takes it);
	// its name stays. Saved, it goes first in Recently Saved.
	// Returns an error message, or nullopt on success (HUD message shown).
	std::optional<std::string> UpdateWornPieces(std::uint32_t id, const std::vector<RE::TESObjectARMO*>& armors, bool removeMissing, RE::FormID windowActor)
	{
		const auto* outfit = Library::Find(id);
		if (!outfit) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		// Copied: the update leaves `outfit` stale.
		const std::string name = outfit->name;
		auto              error = UpdateOutfit(id, name, armors, removeMissing, windowActor);
		if (!error) {
			NoteRecentOutfit(id);
		}
		return error;
	}

	// --- Preview --------------------------------------------------------------

	// The capture window set the player's kDisableSaving flag, so only it clears the flag.
	bool g_windowBlocksSaving = false;

	// Contract: game thread; from the window's opening to its close, Live Preview on or
	// off. The engine refuses a save silently while the window's menu is open, which
	// autosave mods may retry every frame, and one made during the preview would keep
	// its override and the free camera; the flag tells them not to ask (as Tailor's own
	// preview does). A flag another mod set is left alone.
	void BlockSaving()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}
		auto& flags = player->GetGameStatsData().byCharGenFlag;
		if (!flags.any(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving)) {
			flags.set(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving);
			g_windowBlocksSaving = true;
		}
	}

	// Contract: game thread.
	void AllowSaving()
	{
		if (!std::exchange(g_windowBlocksSaving, false)) {
			return;
		}
		if (auto* player = RE::PlayerCharacter::GetSingleton()) {
			player->GetGameStatsData().byCharGenFlag.reset(RE::PlayerCharacter::ByCharGenFlag::kDisableSaving);
		}
	}

	// Keeps the preview camera around the actor, so the preview cannot scout ahead. The distances
	// are the game's units; the slopes and heights place the actor at the edge of a 16:9 view:
	// their side at the left or right edge, their knees at the top, and the camera may rise well
	// above their head to look down on them.
	FreeCamera::MoveLimits PreviewMoveLimits()
	{
		constexpr float kMinDistance = 30.0f;  // just short of passing through them
		constexpr float kMaxDistance = 240.0f;
		constexpr float kSideSlope = 0.75f;
		constexpr float kTopHeight = 1.4f;    // of the actor's height
		constexpr float kKneeHeight = 0.28f;  // of the actor's height
		constexpr float kRiseSlope = 0.47f;
		constexpr float kZoomShare = 0.15f;  // of the distance, per wheel step

		FreeCamera::MoveLimits limits;
		limits.minActorDistance = kMinDistance;
		limits.maxActorDistance = kMaxDistance;
		limits.sideSlope = kSideSlope;
		limits.upperHeight = kTopHeight;
		limits.lowerHeight = kKneeHeight;
		limits.riseSlope = kRiseSlope;
		limits.zoomShare = kZoomShare;
		return limits;
	}

	// How OpenNameWindow takes the window: opened by the hotkey, Live Preview on as the
	// settings say, or an open window switched to another actor (docs/target-switching.md §4),
	// Live Preview on as its tick was. A far actor (`away`) leaves the camera, the movement hold
	// and the actor they are on as they are, greys Live Preview and offers the preview on the
	// actor in view (§6). One whose 3D is not loaded (`unloaded`) the window shows as a dressing
	// for the Default alone would leave them, and its writes change their rows only (§7).
	struct Opening
	{
		bool switched = false;
		bool previewOn = false;  // with `switched`
		bool away = false;       // with `switched`: the actor is far from the player
		bool unloaded = false;   // with `away`: their 3D is not loaded
	};

	bool PreviewWanted(const Opening& opening)
	{
		return opening.switched ? opening.previewOn : Settings::LivePreview();
	}

	// The live preview of a Save only window: the running game, nothing else.
	// Contract: game thread. It never calls OutfitPreview, so it cannot touch the inventory, and
	// leaves onPieceToggled and onPreviewPieces empty (Request::saveOnly).
	void AttachSaveOnlyPreview(CaptureWindow::Request& request, const Opening& opening)
	{
		request.onPreviewOn = [](const std::vector<std::size_t>&) { return std::string{}; };
		request.onPreviewOff = [] {};
		request.previewOn = PreviewWanted(opening);
	}

	// Wires the live preview into the window about to open. On the actor the window opens on (not
	// `opening.away`) it begins at once and stays on while the window shows them, so the ticks
	// dress them with Live Preview on or off (docs/realtime-dress.md): the tick only lets the
	// game run (PreviewWanted) or halts it. On a far actor's actor in view the tick under Live
	// Preview starts and ends it (GreyFarPreview). While it is on, ticks change the pieces
	// OutfitPreview dresses the actor in. When the preview cannot start, the window greys the tick
	// and says why.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachPreview(CaptureWindow::Request& request, RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors, const Opening& opening)
	{
		const bool stays = !opening.away;
		request.onPreviewOn = [handle = actor.GetHandle(), armors, stays](const std::vector<std::size_t>& pieces) -> std::string {
			if (stays && OutfitPreview::IsActive()) {
				return {};  // on since the window took them: only the game runs again
			}
			const auto target = handle.get();
			if (!target) {
				return Strings::Get(Strings::Text::kPreviewCharacterGone);
			}
			return OutfitPreview::Begin(*target, PickPieces(armors, pieces));
		};
		request.onPreviewOff = [stays] {
			if (!stays) {
				OutfitPreview::End(true);  // the window freezes the game next
			}
		};
		// These two do nothing while no preview is on.
		request.onPieceToggled = [armors](std::size_t index, bool on) { OutfitPreview::SetPiece(armors[index], on); };
		request.onPreviewPieces = [armors](const std::vector<std::size_t>& pieces) { OutfitPreview::Show(PickPieces(armors, pieces)); };

		if (stays) {
			std::vector<std::size_t> ticked;
			for (std::size_t i = 0; i < request.pieces.size(); ++i) {
				if (request.pieces[i].selected) {
					ticked.push_back(i);
				}
			}
			request.previewNote = OutfitPreview::Begin(actor, PickPieces(armors, ticked));
			request.previewOn = request.previewNote.empty() && PreviewWanted(opening);
		}
	}

	// A far actor's Live Preview (docs/target-switching.md §6): greyed with its reason, nothing
	// shown on anyone, and the game paused as with Live Preview off, until the tick under it
	// (Request::inViewName) starts the preview on the actor in view, through the handlers
	// AttachPreview wired to them.
	// Contract: after AttachPreview or AttachSaveOnlyPreview, which began nothing (Opening::away).
	void GreyFarPreview(CaptureWindow::Request& request)
	{
		request.previewOn = false;
		request.previewNote = Strings::Format(Strings::Text::kPreviewFar, request.actorName);
	}

	// Whether BeginCamera took the free camera for the open window, which a switch keeps.
	// Contract: game thread; cleared as the window closes.
	bool g_cameraTaken = false;

	void TakeViewInput(CaptureWindow::Request& request)
	{
		request.onViewInput = [](const CaptureWindow::ViewInput& input) { FreeCamera::Move(input, Settings::CameraSpeedScale(), PreviewMoveLimits()); };
	}

	// Takes the camera for the window about to open, Live Preview on or off: input over the
	// game moves FreeCamera. When it cannot take the camera (on a horse, seated) the game's own
	// view stays and the window gets no onViewInput, so a drag over the game moves the cursor
	// as usual. On the player it glides out of an over-the-shoulder offset (SmoothCam); an
	// NPC's view stays as it is. The window's close ends it (onClose).
	// Contract: game thread, after AttachPreview, so the camera starts on the dressed actor as before.
	void BeginCamera(CaptureWindow::Request& request, RE::Actor& actor)
	{
		constexpr float kCentreSeconds = 0.5f;  // the glide to the middle

		// Auto-move keeps feeding a forward move, which the free camera takes as its own and
		// carries the view through the ground; the window ends it.
		if (auto* controls = RE::PlayerControls::GetSingleton()) {
			controls->data.autoMove = false;
		}
		if (!FreeCamera::Begin(actor)) {
			return;
		}
		g_cameraTaken = true;
		TakeViewInput(request);
		if (actor.IsPlayerRef()) {
			FreeCamera::CentreSideways(actor, kCentreSeconds);
		}
	}

	// The camera of a window switched to `actor` (docs/target-switching.md §5): carried over
	// from the actor before when BeginCamera took it, or left on the actor it is on for a far
	// actor (`away`); when BeginCamera could not take it (on a horse, seated), the game's view
	// stays and the window gets no onViewInput, as BeginCamera leaves it.
	// Contract: game thread, where BeginCamera would run.
	void SwitchCamera(CaptureWindow::Request& request, RE::Actor& actor, bool away)
	{
		if (away ? g_cameraTaken : FreeCamera::Retarget(actor)) {
			TakeViewInput(request);
		}
	}

	// --- Capture --------------------------------------------------------------

	// Followers via the teammate flag; spouses via Skyrim.esm's PlayerMarriedFaction.
	// Spouses added by marriage mods that use another faction are not recognised.
	bool IsFollowerOrSpouse(RE::Actor& actor)
	{
		if (actor.IsPlayerTeammate()) {
			return true;
		}
		// Skyrim.esm always loads at index 00, so its FormIDs are fixed.
		constexpr RE::FormID kPlayerMarriedFaction = 0x000C6472;
		const auto*          married = RE::TESForm::LookupByID<RE::TESFaction>(kPlayerMarriedFaction);
		return married && actor.IsInFaction(married);
	}

	// Whether the game ranks the actor and the player Friend or better (Friend, Confidant, Ally,
	// Lover), by their relationship record; none is Acquaintance. With `log`, at a hotkey press,
	// the log shows what the game answered; the target dropdown asks quietly for everyone near.
	// Contract: relationship data is not stored for templated actors, and what scripts set on one
	// is gone when the game session ends (CK wiki, GetRelationshipRank), so such an NPC may count
	// as Other NPCs after a restart.
	bool IsPlayerFriend(RE::Actor& actor, bool log)
	{
		using Level = RE::BGSRelationship::RELATIONSHIP_LEVEL;
		auto* base = actor.GetTemplateBase();
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* playerBase = player ? player->GetActorBase() : nullptr;
		if (!base || !playerBase) {
			return false;
		}
		const auto* relationship = RE::BGSRelationship::GetRelationship(base, playerBase);
		if (!relationship) {
			if (log) {
				logger::info("{:08X} has no relationship with the player", actor.GetFormID());
			}
			return false;
		}
		if (log) {
			logger::info("{:08X} has relationship level {} with the player", actor.GetFormID(), relationship->level.underlying());
		}
		return relationship->level <= Level::kFriend;  // the enum runs from Lover (0) down to Archnemesis
	}

	// In priority order: followers and spouse, then friends, then everyone else. `log` as
	// IsPlayerFriend's.
	Settings::AccessTier TierOf(RE::Actor& actor, bool log)
	{
		if (IsFollowerOrSpouse(actor)) {
			return Settings::AccessTier::kFollowersAndSpouse;
		}
		return IsPlayerFriend(actor, log) ? Settings::AccessTier::kFriends : Settings::AccessTier::kOtherNpcs;
	}

	// What the hotkey allows on `actor`: the player always Full management, an NPC what their
	// access tier gives. nullopt for a child (Livery never dresses children; Assignments refuses
	// them too) or an NPC whose access is none; RefusalText says why.
	std::optional<Settings::NpcAccess> AccessFor(RE::Actor& actor, bool log)
	{
		if (actor.IsChild()) {
			return std::nullopt;
		}
		if (actor.IsPlayerRef()) {
			return Settings::NpcAccess::kFull;
		}
		const auto access = Settings::AccessOf(TierOf(actor, log));
		return access == Settings::NpcAccess::kDisabled ? std::nullopt : std::optional{ access };
	}

	// Whether the hotkey gives Full management on `actor` now: a dressing of one assigned by hand
	// borrows from the Wardrobe's storage only then (Assignments::SetMayBorrow).
	bool HasFullManagement(RE::Actor& actor)
	{
		const auto access = AccessFor(actor, false);
		return access && *access == Settings::NpcAccess::kFull;
	}

	std::string RefusalText(RE::Actor& actor)
	{
		if (actor.IsChild()) {
			return Strings::Get(Strings::Text::kHudNoChildren);
		}
		return Strings::Format(Strings::Text::kHudOwnWardrobe, actor.GetName() ? actor.GetName() : Strings::Get(Strings::Text::kNpc));
	}

	// A corpse: dead and not raised by Reanimate, whom the window never takes.
	bool IsCorpse(RE::Actor& actor)
	{
		const auto* state = actor.AsActorState();
		return actor.IsDead() && !(state && state->IsReanimated());
	}

	// Why the window may not take `actor` now (docs/design.md, Combat and corpses): a corpse, or a
	// fight, theirs or the player's; nullopt when it may. The window closes on the same grounds
	// (WatchForCombat).
	std::optional<std::string> BusyRefusal(RE::Actor& actor)
	{
		if (IsCorpse(actor)) {
			return Strings::Format(Strings::Text::kHudDead, actor.GetName() ? actor.GetName() : Strings::Get(Strings::Text::kNpc));
		}
		const auto* player = RE::PlayerCharacter::GetSingleton();
		if (actor.IsInCombat() || (player && player->IsInCombat())) {
			return Strings::Get(Strings::Text::kHudInCombat);
		}
		return std::nullopt;
	}

	std::string DisplayName(const RE::TESObjectARMO& armor)
	{
		const auto* name = armor.GetName();
		return name && *name ? name : std::format("{:08X}", armor.GetFormID());
	}

	// What marks a piece's row (CaptureWindow::Piece): the enchantment and the tempering of the
	// copy it stands for.
	struct CopyMarks
	{
		RE::EnchantmentItem* enchantment = nullptr;  // nullptr for none
		float                health = 1.0f;          // ExtraHealth: 1 for not tempered
	};

	struct InventoryArmor
	{
		RE::TESObjectARMO* armor;
		bool               worn;
		CopyMarks          marks;                   // CopyMarksOf the copy the row stands for
		bool               wornOutfitItem = false;  // a worn copy is an outfit item (WornOutfitItem)
	};

	// The plugin armor an inventory armor is listed as. The library names a piece by its
	// plugin, which runtime-created armor (FormID 0xFF......) does not have, so player-enchanted
	// gear is replaced by the plugin armor it was made from (templateArmor, TNAM); nullptr for
	// runtime-created armor without one.
	RE::TESObjectARMO* PluginArmor(RE::TESObjectARMO& armor)
	{
		if (!armor.IsDynamicForm()) {
			return &armor;
		}
		auto* base = armor.templateArmor;
		return base && !base->IsDynamicForm() ? base : nullptr;
	}

	// Enchanted first, then the most tempered, as Dressing ranks copies; a higher rank is the
	// better copy.
	std::pair<bool, float> RankOf(const CopyMarks& marks)
	{
		return { marks.enchantment != nullptr, marks.health };
	}

	// A player enchantment (ExtraEnchantment) and tempering (ExtraHealth) live on the copy.
	CopyMarks MarksOfCopy(const RE::ExtraDataList& extra)
	{
		const auto* added = extra.GetByType<RE::ExtraEnchantment>();
		const auto* health = extra.GetByType<RE::ExtraHealth>();
		return { added ? added->enchantment : nullptr, health ? health->health : 1.0f };
	}

	// The marks of the copy of `armor` a row stands for, from its inventory entry (null for
	// none) of `count` copies: the worn one, else the best ranked one (RankOf), which Dressing
	// puts on. The worn one may rank lower: the storage's order (docs/wardrobe-storage.md §8)
	// leaves an enchanted copy off for a plain one. `giving`: the copy the player hands over
	// (Dressing::MoveFromPlayer), the best unworn one, the worn one only when it is the only copy;
	// never one of `copies`, those Livery added to them (Dressing::IsAddedCopy), which `count`
	// leaves out. Without an enchantment of its own, the copy has the armor's (formEnchanting): a
	// plugin's enchanted armor and armor created in game carry their own.
	CopyMarks CopyMarksOf(const RE::TESObjectARMO& armor, const RE::InventoryEntryData* entry, std::int32_t count, bool giving,
		const std::vector<Dressing::InstanceKey>& copies = {})
	{
		CopyMarks best;  // a plain copy's: one ranked no higher marks nothing
		CopyMarks worn;
		bool      found = false;
		bool      wornFound = false;
		if (entry && entry->extraLists) {
			for (auto* extra : *entry->extraLists) {
				if (!extra || Dressing::IsAddedCopy(armor, extra, copies)) {
					continue;
				}
				const auto marks = MarksOfCopy(*extra);
				const bool isWorn = extra->GetWorn();
				if (isWorn) {
					worn = marks;
					wornFound = true;
					continue;
				}
				if (RankOf(marks) > RankOf(best)) {
					best = marks;
					found = true;
				}
			}
		}
		// Giving: the worn copy goes only when it is the only one; else a plain one does.
		if (giving ? !found && count <= 1 : wornFound) {
			best = worn;
		}
		if (!best.enchantment) {
			best.enchantment = armor.formEnchanting;
		}
		return best;
	}

	// The hover text of an enchanted piece's mark: the enchantment as the game's item card
	// describes it, else its name, else "Enchanted"; "" for nullptr, which shows no mark. One the
	// player gave the item (`byPlayer`) starts with `Enchanted by you.` on a line of its own.
	// Contract: game thread.
	std::string EnchantmentText(RE::EnchantmentItem* enchantment, bool byPlayer = false)
	{
		if (!enchantment) {
			return {};
		}
		const std::string first = byPlayer ? std::string{ Strings::Get(Strings::Text::kEnchantedByYou) } + "\n" : std::string{};
		RE::BSString      description;
		RE::MagicSystem::GetMagicItemDescription(description, enchantment, "", "");
		if (!description.empty()) {
			return first + description.c_str();
		}
		const auto* name = enchantment->GetName();
		return first + (name && *name ? name : Strings::Get(Strings::Text::kEnchanted));
	}

	// The hover text of a tempered piece's mark: its quality as the game names the item, "Fine"
	// from "Iron Helmet (Fine)", else that whole name; "" for `health` not tempered (no mark).
	// Contract: game thread. The display data is built apart from any copy, so no inventory
	// changes.
	std::string TemperText(RE::TESObjectARMO& armor, float health)
	{
		if (health <= 1.0f) {
			return {};
		}
		RE::ExtraTextDisplayData display;
		const char* const        name = display.GetDisplayName(&armor, health);
		const std::string_view   text = name ? name : "";
		if (const auto open = text.rfind('('); open != std::string_view::npos && text.ends_with(')')) {
			return std::string(text.substr(open + 1, text.size() - open - 2));
		}
		return std::string(text);
	}

	// How many of the entry's copies are the actor's own outfit items: those whose
	// ExtraOutfitItem names `outfit`, their base's defaultOutfit. The trade menu leaves exactly
	// these out (docs/design.md §3); 0 for an actor without a default outfit.
	std::int32_t OwnOutfitCopies(const RE::InventoryEntryData& entry, RE::FormID outfit)
	{
		std::int32_t copies = 0;
		if (outfit == 0 || !entry.extraLists) {
			return copies;
		}
		for (auto* extra : *entry.extraLists) {
			const auto* mark = extra ? extra->GetByType<RE::ExtraOutfitItem>() : nullptr;
			if (mark && mark->id == outfit) {
				copies += extra->GetCount();
			}
		}
		return copies;
	}

	// Whether a worn copy of the entry carries an ExtraOutfitItem of any outfit: the actor's
	// own, or one another mod handed out (SPID marks its items with that outfit's id). Such a
	// piece came with an outfit; a worn one without the mark is an item they were given.
	bool WornOutfitItem(const RE::InventoryEntryData& entry)
	{
		if (!entry.extraLists) {
			return false;
		}
		return std::ranges::any_of(*entry.extraLists, [](const RE::ExtraDataList* extra) {
			return extra && extra->GetWorn() && extra->HasType<RE::ExtraOutfitItem>();
		});
	}

	// Inventory armor as plugin-defined forms (PluginArmor), worn pieces first, each group in
	// name order; runtime-created armor without a plugin armor is left out. Only
	// worn pieces count in substituted and skipped. A form both worn and carried
	// is listed once, as worn.
	// Non-playable armor is left out uncounted: body-mod parts such as the BHUNP /
	// 3BA SMP objects (slot 48/50/51/60 per their MCM) are not clothing, and Dressing
	// leaves non-playable armor on. A worn outfit item is listed all the same: an NPC's outfit
	// may be non-playable so it cannot be looted (the Thieves Guild's variant armor), and
	// Dressing counts it as their clothes; no outfit or chest takes it (PieceFile::ToPieces).
	// The actor's own outfit copies (OwnOutfitCopies) are left out while unworn, as the trade
	// menu leaves them out, so the list shows what the trade menu shows; a worn one is listed
	// as worn, and a plain copy of the same armor beside them is listed.
	// `own` (a group's window, Assignments::OwnClothesOf): their own clothes, whose unworn items,
	// those Livery took off, are listed all the same, an outfit copy or a non-playable outfit item
	// included, so the preview can show them in their own clothes.
	std::vector<InventoryArmor> CollectArmor(RE::Actor& actor, std::size_t& skipped, std::size_t& substituted, const std::vector<RE::TESObjectARMO*>* own = nullptr)
	{
		const auto  inventory = actor.GetInventory([](RE::TESBoundObject& item) { return item.IsArmor(); });
		const auto* base = actor.GetActorBase();
		const auto  outfit = base && base->defaultOutfit ? base->defaultOutfit->GetFormID() : 0;

		std::vector<InventoryArmor> armors;
		armors.reserve(inventory.size());
		skipped = 0;
		substituted = 0;

		for (const auto& [object, itemData] : inventory) {
			const auto& [count, entry] = itemData;
			if (count <= 0) {
				continue;
			}
			auto* armor = object->As<RE::TESObjectARMO>();
			if (!armor) {
				continue;
			}
			const bool worn = entry && entry->IsWorn();
			const bool takenOff = !worn && own && std::ranges::find(*own, armor) != own->end();
			if ((armor->formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) && !(entry && WornOutfitItem(*entry)) && !takenOff) {
				continue;
			}
			if (!worn && !takenOff && entry && count <= OwnOutfitCopies(*entry, outfit)) {
				continue;
			}
			auto* plugin = PluginArmor(*armor);
			if (!plugin) {
				if (worn) {
					++skipped;
					logger::info("Skipped runtime-created armor {:08X}", armor->GetFormID());
				}
				continue;
			}
			if (plugin != armor && worn) {
				++substituted;
				logger::info("Using base armor {:08X} for runtime-created armor {:08X}", plugin->GetFormID(), armor->GetFormID());
			}
			const auto marks = CopyMarksOf(*armor, entry.get(), count, false);
			const bool outfitItem = worn && WornOutfitItem(*entry);
			armor = plugin;
			if (const auto found = std::ranges::find(armors, armor, &InventoryArmor::armor); found != armors.end()) {
				// One row for the plugin armor and those created from it: the worn copy, else the better marked one (CopyMarksOf).
				if ((worn && !found->worn) || (worn == found->worn && RankOf(marks) > RankOf(found->marks))) {
					found->marks = marks;
				}
				found->worn = found->worn || worn;
				found->wornOutfitItem = found->wornOutfitItem || outfitItem;
			} else {
				armors.push_back({ armor, worn, marks, outfitItem });
			}
		}

		std::ranges::sort(armors, [](const InventoryArmor& a, const InventoryArmor& b) {
			if (a.worn != b.worn) {
				return a.worn;
			}
			return _stricmp(DisplayName(*a.armor).c_str(), DisplayName(*b.armor).c_str()) < 0;
		});
		return armors;
	}

	// The player's items of `armor` from its inventory entry (null for none) of `count` items,
	// less `copies`, the copies Livery added to them (Dressing::IsAddedCopy): how many, and
	// whether one of them is worn.
	struct OwnItems
	{
		std::int32_t count = 0;
		bool         worn = false;
	};

	OwnItems OwnItemsOf(const RE::TESObjectARMO& armor, const RE::InventoryEntryData* entry, std::int32_t count, const std::vector<Dressing::InstanceKey>& copies)
	{
		OwnItems own{ .count = count };
		if (!entry || !entry->extraLists) {
			return own;
		}
		for (auto* extra : *entry->extraLists) {
			if (!extra) {
				continue;
			}
			if (Dressing::IsAddedCopy(armor, extra, copies)) {
				own.count -= extra->GetCount();
			} else if (extra->GetWorn()) {
				own.worn = true;
			}
		}
		return own;
	}

	// Whether Player's Inventory lists a form the player has `own` of: one at least, and a worn
	// one only with ShowPlayerWornPieces on (`showWorn`) or another to give. One item at most is
	// worn, so a count of two or more leaves one carried.
	bool OffersOwn(const OwnItems& own, bool showWorn)
	{
		return own.count > 0 && (!own.worn || showWorn || own.count >= 2);
	}

	// The player's armor an NPC's window lists under Player's Inventory, as plugin armor
	// (PluginArmor), each form once, per the settings: none with ShowPlayerInventory off, never a
	// quest item, a favorite only with ProtectFavorites off, and a form the player wears only with
	// ShowPlayerWornPieces on or when they carry another item of it (OffersOwn). The copies Livery
	// added to them are no items of theirs (OwnItemsOf): a form listed only for such copies is
	// not, and goes into `a_copiesOnly` when given. Each with the marks of the item the player
	// would hand over, from the first entry of its form.
	std::vector<InventoryArmor> OfferedPlayerArmor(RE::PlayerCharacter& player, std::vector<RE::TESObjectARMO*>* a_copiesOnly = nullptr)
	{
		std::vector<InventoryArmor> offered;
		if (!Settings::ShowPlayerInventory()) {
			return offered;
		}
		const bool showWorn = Settings::ShowPlayerWornPieces();
		const bool protectFavorites = Settings::ProtectFavorites();
		const auto copies = Assignments::AddedCopiesOf(player.GetFormID());
		const auto inventory = player.GetInventory([](RE::TESBoundObject& item) { return item.IsArmor(); });
		for (const auto& [object, itemData] : inventory) {
			const auto& [count, entry] = itemData;
			auto* armor = object->As<RE::TESObjectARMO>();
			if (count <= 0 || !armor || armor->formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) {
				continue;
			}
			if (entry && (entry->IsQuestObject() || (protectFavorites && entry->IsFavorited()))) {
				continue;
			}
			auto* plugin = PluginArmor(*armor);
			if (!plugin || std::ranges::find(offered, plugin, &InventoryArmor::armor) != offered.end()) {
				continue;
			}
			if (const auto own = OwnItemsOf(*armor, entry.get(), count, copies); OffersOwn(own, showWorn)) {
				offered.push_back({ plugin, own.worn, CopyMarksOf(*armor, entry.get(), own.count, true, copies) });
			} else if (a_copiesOnly && OffersOwn({ .count = count, .worn = entry && entry->IsWorn() }, showWorn)) {
				a_copiesOnly->push_back(plugin);
			}
		}
		if (a_copiesOnly) {  // a later entry of the same plugin armor may list it after all
			std::erase_if(*a_copiesOnly, [&offered](RE::TESObjectARMO* a_armor) { return std::ranges::find(offered, a_armor, &InventoryArmor::armor) != offered.end(); });
		}
		return offered;
	}

	std::vector<RE::TESObjectARMO*> WornArmors(const std::vector<InventoryArmor>& armors)
	{
		std::vector<RE::TESObjectARMO*> worn;
		for (const auto& piece : armors) {
			if (piece.worn) {
				worn.push_back(piece.armor);
			}
		}
		return worn;
	}

	// The body slots of `mask` as the Creation Kit numbers them, lowest first: "32, 34"; "" for none.
	std::string SlotText(std::uint32_t mask)
	{
		constexpr int kFirstSlot = 30;  // the number of bit 0's slot (kHead)

		std::string text;
		for (int bit = 0; bit < 32; ++bit) {
			if ((mask >> bit) & 1u) {
				text += std::format("{}{}", text.empty() ? "" : ", ", kFirstSlot + bit);
			}
		}
		return text;
	}

	// A row of the window's piece list, with SkyUI's Type (ArmorInfo), its body slots and its
	// icon. An I4 rule's Type text replaces SkyUI's, as SkyUI with I4 shows it; the sort order
	// stays the slot's.
	// `marks`: the copy's (CopyMarksOf), which mark its row.
	// Contract: game thread.
	CaptureWindow::Piece MakePiece(RE::TESObjectARMO& armor, CaptureWindow::PieceGroup group, bool selected, const CopyMarks& marks)
	{
		const auto type = ArmorInfo::TypeOf(armor);
		const auto slots = static_cast<std::uint32_t>(armor.GetSlotMask().underlying());
		auto       icon = PieceIcons::Resolve(armor);
		// The player enchants only armor with none of its own (formEnchanting).
		const bool byPlayer = marks.enchantment && marks.enchantment != armor.formEnchanting;

		// Its look, for Variations.
		auto                       lookName = VariationWords::LookName(armor);
		auto                       frequentWords = VariationWords::FrequentIn(armor.GetFormID(), lookName);
		std::vector<std::uint32_t> addons;
		for (const auto* addon : armor.armorAddons) {
			if (addon) {
				addons.push_back(addon->GetFormID());
			}
		}
		std::ranges::sort(addons);
		const auto repeated = std::ranges::unique(addons);
		addons.erase(repeated.begin(), repeated.end());
		return { .name = DisplayName(armor),
			.selected = selected,
			.slots = slots,
			.group = group,
			.type = !icon.typeName.empty() ? std::move(icon.typeName) : (type.name ? std::string(Strings::Get(*type.name)) : std::string()),
			.typeOrder = type.order,
			.slotText = SlotText(slots),
			.slotOrder = std::countr_zero(slots),
			.icon = std::move(icon.key),
			.iconColor = icon.color,
			.armor = armor.GetFormID(),
			.enchantment = EnchantmentText(marks.enchantment, byPlayer),
			.playerEnchanted = byPlayer,
			.temper = TemperText(armor, marks.health),
			.npcOnly = (armor.formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) != 0,
			.lookName = std::move(lookName),
			.addons = std::move(addons),
			.frequentWords = std::move(frequentWords),
			.armorClass = static_cast<std::uint32_t>(armor.GetArmorType()) };
	}

	// The group of a piece the actor carries: worn and put on by Livery from the library
	// outfit `livery` (or not a library one), worn as an outfit item (WornOutfitItem), or
	// carried, worn or not: an item they were given and put on is listed with their inventory.
	// A piece Livery put on from the layer over that outfit (`layer`, WornLibraryLayer) is listed
	// under the layer's own heading; one Livery put on that is in neither (the Dress page's
	// adjustment, docs/realtime-dress.md) with their inventory.
	bool OutfitHolds(const Library::Outfit* outfit, const RE::TESObjectARMO* armor)
	{
		return outfit && std::ranges::any_of(outfit->pieces, [armor](const Library::PieceRef& ref) { return PieceFile::ArmorOf(ref) == armor; });
	}

	CaptureWindow::PieceGroup OwnPieceGroup(const InventoryArmor& piece, const std::optional<Assignments::Choices>& choices, const Library::Outfit* livery,
		const Library::Outfit* layer)
	{
		using Group = CaptureWindow::PieceGroup;
		if (!piece.worn) {
			return Group::kCarried;
		}
		const bool byLivery = choices && std::ranges::find(choices->wornArmor, piece.armor->GetFormID()) != choices->wornArmor.end();
		if (!byLivery) {
			return piece.wornOutfitItem ? Group::kUnmanaged : Group::kCarried;
		}
		if (OutfitHolds(layer, piece.armor)) {
			return Group::kLiveryLayer;
		}
		if (!livery) {
			return Group::kNotInLibrary;
		}
		return OutfitHolds(livery, piece.armor) ? Group::kLiveryOutfit : Group::kCarried;
	}

	// The heading a piece of the library outfit `livery` or the layer `layer` they wear is listed
	// under while they do not wear it (docs/realtime-dress.md): an item the Dress page left off
	// stays in view, unticked, carried or not. nullopt for armor of neither.
	std::optional<CaptureWindow::PieceGroup> UnwornOutfitGroup(const RE::TESObjectARMO* armor, const Library::Outfit* livery, const Library::Outfit* layer)
	{
		if (OutfitHolds(layer, armor)) {
			return CaptureWindow::PieceGroup::kLiveryLayer;
		}
		return OutfitHolds(livery, armor) ? std::optional{ CaptureWindow::PieceGroup::kLiveryOutfit } : std::nullopt;
	}

	// The player dressing from what they carry only (CaptureWindow::Request::carriedOnly).
	bool DressesFromCarried(const RE::Actor& actor)
	{
		return actor.IsPlayerRef() && !Settings::PlayerAddsMissingPieces();
	}

	// Whether the player, who gets no copies (DressesFromCarried), still gets `armor`, a piece of the
	// outfit `livery` or the layer `layer` they wear that they do not carry: a dressing borrows a
	// stored item for it (Storage::HoldsFor; never with Inventory only). Such a piece is listed
	// under its heading as one they carry is (docs/wardrobe-storage.md §6.1), and the ticks count
	// it as unticked alike (Assignments::WearTicks).
	// Contract: game thread.
	bool BorrowsOutfitPiece(const RE::TESObjectARMO* armor, const Library::Outfit* livery, const Library::Outfit* layer)
	{
		if (Settings::PlayerEquipmentMode() == Settings::PlayerEquipment::kInventoryOnly) {
			return false;
		}
		const auto holds = [armor](const Library::Outfit* outfit) { return OutfitHolds(outfit, armor) && Storage::HoldsFor(outfit->id, armor->GetFormID()); };
		return holds(layer) || holds(livery);
	}

	// Index of the armor in `armors`; armor not there yet is appended to both
	// lists as a piece nobody carries, unticked.
	std::size_t PieceIndex(RE::TESObjectARMO* armor, std::vector<RE::TESObjectARMO*>& armors, std::vector<CaptureWindow::Piece>& pieces)
	{
		if (const auto found = std::ranges::find(armors, armor); found != armors.end()) {
			return static_cast<std::size_t>(found - armors.begin());
		}
		armors.push_back(armor);
		pieces.push_back(MakePiece(*armor, CaptureWindow::PieceGroup::kNotCarried, false, CopyMarks{ armor->formEnchanting }));
		return armors.size() - 1;
	}

	// An actor as the window's Remove popups name them: their name, or their FormID when not
	// in memory. Contract: game thread.
	std::string ActorLabel(RE::FormID id)
	{
		auto*       actor = RE::TESForm::LookupByID<RE::Actor>(id);
		const auto* name = actor ? actor->GetDisplayFullName() : nullptr;
		return name && *name ? name : std::format("{:08X}", id);
	}

	// Who has library outfit `id` among Livery's assignments, one line each for Remove's
	// popup: "Lydia: Default, Town", the FormID of an actor not in memory.
	// Contract: game thread.
	std::vector<std::string> UserLines(std::uint32_t id)
	{
		std::vector<std::string> lines;
		for (const auto& use : Assignments::UsesOf(id)) {
			std::string rows;
			for (const auto row : use.rows) {
				rows += (rows.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + SituationStore::Name(row);
			}
			lines.push_back(Strings::Format(Strings::Text::kUsedByLine, ActorLabel(use.actor), rows));
		}
		return lines;
	}

	// Who has outfits on the situation's list among Livery's assignments, one line each for
	// the Remove situation? popup: "Lydia: 2 outfits". Contract: game thread.
	std::vector<std::string> HolderLines(Situations::Situation situation)
	{
		std::vector<std::string> lines;
		for (const auto& holder : Assignments::HoldersOf(situation)) {
			lines.push_back(Strings::Format(holder.outfits == 1 ? Strings::Text::kHolderLineOne : Strings::Text::kHolderLine, ActorLabel(holder.actor), holder.outfits));
		}
		return lines;
	}

	// The window's rows (Request::situations): the Default, then the situations not removed
	// (SituationStore::Offered), each with its name, conditions (its rules and their Applies
	// line; the Default's words, which the Situations page draws with the situations' star,
	// DrawDefaultConditions) and who has outfits on it.
	// Contract: game thread.
	std::vector<CaptureWindow::SituationInfo> SituationInfos()
	{
		std::vector<CaptureWindow::SituationInfo> infos;
		const auto                                add = [&infos](Situations::Situation situation, std::vector<std::string> holders) {
			const auto* rules = SituationStore::RulesOf(situation);
			infos.push_back({ .situation = situation,
				.name = SituationStore::Name(situation),
				.user = Situations::IsUser(situation),
				.color = std::string{ SituationStore::Color(situation) },
				.rules = rules ? *rules : SituationRules::Rules{},
				.holders = std::move(holders) });
		};
		add(Situations::Situation::kDefault, {});
		for (const auto situation : SituationStore::Offered()) {
			add(situation, HolderLines(situation));
		}
		return infos;
	}

	// The pieces whose form is not found, in their plugin's case-insensitive name order, for the
	// count line's tooltip. Contract: game thread (looks the pieces up as armor forms).
	std::vector<CaptureWindow::UnloadedPiece> UnloadedPieces(const std::vector<PieceFile::PieceRef>& a_pieces)
	{
		std::vector<CaptureWindow::UnloadedPiece> unloaded;
		for (const auto& piece : a_pieces) {
			if (!PieceFile::ArmorOf(piece)) {
				unloaded.push_back({ .plugin = piece.plugin, .name = piece.name.empty() ? std::format("{:06X}", piece.localID) : piece.name });
			}
		}
		std::ranges::stable_sort(unloaded, [](const CaptureWindow::UnloadedPiece& a, const CaptureWindow::UnloadedPiece& b) { return _stricmp(a.plugin.c_str(), b.plugin.c_str()) < 0; });
		return unloaded;
	}

	// Marks each of `outfits`' designated items the player carries (DesignatedItem::withPlayer),
	// their inventory read once. A plain item, which has no extra list, designates none.
	// Contract: game thread.
	void MarkWithPlayer(std::vector<CaptureWindow::ExistingOutfit>& outfits)
	{
		std::vector<RE::FormID> armors;
		for (const auto& outfit : outfits) {
			for (const auto& designated : outfit.designated) {
				armors.push_back(designated.item.item);
			}
		}
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (armors.empty() || !player) {
			return;
		}
		const auto inventory = player->GetInventory([&armors](RE::TESBoundObject& object) { return std::ranges::find(armors, object.GetFormID()) != armors.end(); });
		for (auto& outfit : outfits) {
			for (auto& designated : outfit.designated) {
				auto*       armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(designated.item.item);
				const auto  found = armor ? inventory.find(armor) : inventory.end();
				const auto* entry = found != inventory.end() ? found->second.second.get() : nullptr;
				designated.withPlayer = entry && entry->extraLists && std::ranges::any_of(*entry->extraLists, [&](const RE::ExtraDataList* extra) {
					return extra && StorageRules::Designates(designated.item, Storage::IdentityOf(*armor, extra));
				});
			}
		}
	}

	// The library's outfits in case-insensitive name order, each with who has it and its
	// loaded pieces as indices from `indexOf`, which leaves out armor it returns nullopt for.
	// Contract: game thread (resolves the library's pieces to armor forms).
	std::vector<CaptureWindow::ExistingOutfit> ListOutfits(const std::function<std::optional<std::size_t>(RE::TESObjectARMO*)>& indexOf)
	{
		std::vector<const Library::Outfit*> library;
		for (const auto& outfit : Library::Outfits()) {
			library.push_back(&outfit);
		}
		std::ranges::sort(library, [](const Library::Outfit* a, const Library::Outfit* b) { return _stricmp(a->name.c_str(), b->name.c_str()) < 0; });

		std::vector<CaptureWindow::ExistingOutfit> outfits;
		outfits.reserve(library.size());
		for (const auto* stored : library) {
			CaptureWindow::ExistingOutfit outfit{
				.name = stored->name,
				.icon = stored->icon,
				.id = stored->id,
				.layer = stored->layer,
				.keepBeneath = stored->keepBeneath,
				.folder = stored->folder,
				.order = static_cast<std::size_t>(stored - Library::Outfits().data()),
				.users = UserLines(stored->id)
			};
			outfit.unloaded = UnloadedPieces(stored->pieces);
			// LoadedPieces lists each form once, so the indices do not repeat.
			for (auto* armor : Library::LoadedPieces(*stored, &outfit.unloadedPieces)) {
				if (const auto index = indexOf(armor)) {
					outfit.pieces.push_back(*index);
				}
			}
			std::ranges::sort(outfit.pieces);
			// Its designated items (docs/wardrobe-storage.md §8.2), for the popup an update asks
			// with; the name the player gave one is its row's name.
			for (auto& item : Storage::Designations(stored->id)) {
				auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(item.item);
				if (!armor) {
					continue;
				}
				auto* enchantment = item.enchantment != 0 ? RE::TESForm::LookupByID<RE::EnchantmentItem>(item.enchantment) : armor->formEnchanting;
				auto  piece = MakePiece(*armor, CaptureWindow::PieceGroup::kCarried, false, CopyMarks{ enchantment, 1.0f });
				if (!item.name.empty()) {
					piece.name = item.name;
				}
				outfit.designated.push_back({ .item = std::move(item), .piece = std::move(piece) });
			}
			outfits.push_back(std::move(outfit));
		}
		MarkWithPlayer(outfits);
		return outfits;
	}

	// The library's categories in the lists' order (Request::folders). Contract: game thread.
	std::vector<CaptureWindow::FolderInfo> FolderInfos()
	{
		std::vector<CaptureWindow::FolderInfo> folders;
		for (const auto& folder : Library::Folders()) {
			folders.push_back({ .id = folder.id, .name = folder.name, .icon = folder.icon });
		}
		return folders;
	}

	// The outfits as the window opens with them: `armors` gains the pieces the actor does
	// not carry (`pieces` matches it index for index).
	std::vector<CaptureWindow::ExistingOutfit> ExistingOutfits(std::vector<RE::TESObjectARMO*>& armors, std::vector<CaptureWindow::Piece>& pieces)
	{
		return ListOutfits([&](RE::TESObjectARMO* armor) -> std::optional<std::size_t> { return PieceIndex(armor, armors, pieces); });
	}

	// The outfits again for the open window, whose pieces are fixed: every loaded piece of
	// every outfit was listed at Open, and its edits pick only listed pieces. A piece not
	// found is left out, with an error in the log, so no index runs past the window's list.
	std::vector<CaptureWindow::ExistingOutfit> RebuiltOutfits(const std::vector<RE::TESObjectARMO*>& armors)
	{
		return ListOutfits([&](RE::TESObjectARMO* armor) -> std::optional<std::size_t> {
			if (const auto found = std::ranges::find(armors, armor); found != armors.end()) {
				return static_cast<std::size_t>(found - armors.begin());
			}
			logger::error("Outfit piece {:08X} is not in the capture window's list; left out of the rebuilt list", armor->GetFormID());
			return std::nullopt;
		});
	}

	// Whether the open window lists the chests (Request::offersChests at Open): their items
	// were added to its piece list then, so the rebuilt list can find them.
	bool g_chestsOffered = false;

	// The chests in case-insensitive name order, each with its loaded items as indices from
	// `indexOf`, as ListOutfits lists the outfits. Contract: game thread.
	std::vector<CaptureWindow::ChestInfo> ListChests(const std::function<std::optional<std::size_t>(RE::TESObjectARMO*)>& indexOf)
	{
		std::vector<const Chests::Chest*> stored;
		for (const auto& chest : Chests::All()) {
			stored.push_back(&chest);
		}
		std::ranges::sort(stored, [](const Chests::Chest* a, const Chests::Chest* b) { return _stricmp(a->name.c_str(), b->name.c_str()) < 0; });

		std::vector<CaptureWindow::ChestInfo> chests;
		chests.reserve(stored.size());
		for (const auto* chest : stored) {
			CaptureWindow::ChestInfo info{ .name = chest->name, .unloaded = UnloadedPieces(chest->pieces), .id = chest->id, .color = chest->color };
			for (auto* armor : Chests::LoadedPieces(*chest, &info.unloadedPieces)) {
				if (const auto index = indexOf(armor)) {
					info.pieces.push_back(*index);
				}
			}
			std::ranges::sort(info.pieces);
			chests.push_back(std::move(info));
		}
		return chests;
	}

	// The chests as the window opens with them: `armors` gains the items the actor does not
	// carry, as ExistingOutfits does.
	std::vector<CaptureWindow::ChestInfo> ExistingChests(std::vector<RE::TESObjectARMO*>& armors, std::vector<CaptureWindow::Piece>& pieces)
	{
		return ListChests([&](RE::TESObjectARMO* armor) -> std::optional<std::size_t> { return PieceIndex(armor, armors, pieces); });
	}

	// The chests again for the open window, as RebuiltOutfits; empty while it does not list them.
	std::vector<CaptureWindow::ChestInfo> RebuiltChests(const std::vector<RE::TESObjectARMO*>& armors)
	{
		if (!g_chestsOffered) {
			return {};
		}
		return ListChests([&](RE::TESObjectARMO* armor) -> std::optional<std::size_t> {
			if (const auto found = std::ranges::find(armors, armor); found != armors.end()) {
				return static_cast<std::size_t>(found - armors.begin());
			}
			logger::error("Chest item {:08X} is not in the capture window's list; left out of the rebuilt list", armor->GetFormID());
			return std::nullopt;
		});
	}

	// Whether the open window lists the NPC groups (Request::offersGroups at Open).
	bool g_groupsOffered = false;

	// Why group `a_entry` dresses no one, as the Groups page's note, or "": no outfit, no
	// condition with something selected (GroupRules::FitsNoOne), or a hostile faction while the
	// hostile setting is off (docs/npc-groups.md §5, §7).
	std::string UnableNote(const GroupTable::Table& table, const GroupTable::Entry& a_entry, bool hostileAllowed)
	{
		if (!GroupTable::HasOutfit(table, a_entry.key)) {
			return Strings::Get(Strings::Text::kGroupNoOutfit);
		}
		if (GroupRules::FitsNoOne(a_entry.conditions)) {
			return Strings::Get(Strings::Text::kGroupNoConditions);
		}
		if (!hostileAllowed && GroupTable::HoldsHostile(a_entry)) {
			return Strings::Get(Strings::Text::kGroupHostileOff);
		}
		return {};
	}

	// The groups not removed in groups.json's order, for the Groups page; empty while the window
	// does not list them. Contract: game thread.
	std::vector<CaptureWindow::GroupInfo> GroupInfos()
	{
		std::vector<CaptureWindow::GroupInfo> groups;
		if (!g_groupsOffered) {
			return groups;
		}
		const auto& table = GroupStore::Table();
		const bool  hostileAllowed = Settings::HostileGroups();
		for (const auto& entry : table.entries) {
			if (entry.removed) {
				continue;
			}
			groups.push_back({ .key = entry.key,
				.name = GroupTable::DisplayName(entry),
				.preset = !GroupTable::IsUser(entry),
				.hasOutfit = GroupTable::HasOutfit(table, entry.key),
				.unable = UnableNote(table, entry, hostileAllowed),
				.members = Assignments::CountMembers(entry.key),
				.color = entry.color,
				.conditions = entry.conditions });
		}
		return groups;
	}

	// A form's tip in the Groups page's editor: its editor ID when known, then its plugin and FormID,
	// to tell forms of one name apart.
	std::string GroupFormTip(std::string_view a_editorID, const PieceFile::PieceRef& a_ref)
	{
		const auto head = std::format("{} {:06X}", a_ref.plugin, a_ref.localID);
		return a_editorID.empty() ? head : std::format("{}\n{}", a_editorID, head);
	}

	// Whether the picker never offers `a_form` (GroupFactions::kNotOffered), compared as
	// GroupRules::Form compares.
	bool NotOffered(const GroupRules::Form& a_form)
	{
		return std::ranges::any_of(GroupFactions::kNotOffered, [&a_form](const GroupFactions::FactionRef& a_faction) {
			return a_faction.localID == a_form.ref.localID && ExampleMod::CaseInsensitiveEqual(a_faction.plugin, a_form.ref.plugin);
		});
	}

	// A faction or race as the Groups page's editor names it (CaptureWindow::GroupFormChoice): its
	// name in game, else its plugin and FormID; offered only with a name and not on
	// GroupFactions::kNotOffered, as a nameless one tells the user nothing. nullopt for a form
	// made in game, which no plugin names.
	std::optional<CaptureWindow::GroupFormChoice> GroupChoiceOf(const RE::TESForm& a_form)
	{
		const auto* file = a_form.IsDynamicForm() ? nullptr : a_form.GetFile(0);
		if (!file) {
			return std::nullopt;
		}
		const GroupRules::Form form{ .ref = { std::string{ file->GetFilename() }, a_form.GetLocalFormID(), a_form.GetName() }, .formID = a_form.GetFormID() };
		const auto*            editorID = a_form.GetFormEditorID();
		return CaptureWindow::GroupFormChoice{ .form = form,
			.label = form.ref.name.empty() ? std::format("{} {:06X}", form.ref.plugin, form.ref.localID) : form.ref.name,
			.tip = GroupFormTip(editorID ? editorID : "", form.ref),
			.offered = !form.ref.name.empty() && !NotOffered(form) };
	}

	// Adds `a_choice` to `a_choices` unless they name its form already.
	void AddGroupChoice(std::vector<CaptureWindow::GroupFormChoice>& a_choices, CaptureWindow::GroupFormChoice a_choice)
	{
		if (std::ranges::find(a_choices, a_choice.form, &CaptureWindow::GroupFormChoice::form) == a_choices.end()) {
			a_choices.push_back(std::move(a_choice));
		}
	}

	// The forms of `a_kind` the groups' conditions hold that `a_choices` do not name yet, each
	// as the game names it while loaded, else as groups.json does: the popup names them, and the
	// picker offers the loaded ones again.
	// Contract: game thread.
	void AddGroupsForms(std::vector<CaptureWindow::GroupFormChoice>& a_choices, GroupRules::Kind a_kind)
	{
		for (const auto& entry : GroupStore::Table().entries) {
			for (const auto& row : entry.conditions) {
				if (row.kind != a_kind) {
					continue;
				}
				for (const auto& form : row.forms) {
					const auto* loaded = form.formID != 0 ? RE::TESForm::LookupByID(form.formID) : nullptr;
					auto        choice = loaded ? GroupChoiceOf(*loaded) : std::nullopt;
					if (!choice) {
						const auto& ref = form.ref;
						choice = CaptureWindow::GroupFormChoice{ .form = form,
							.label = ref.name.empty() ? std::format("{} {:06X}", ref.plugin, ref.localID) : ref.name,
							.tip = GroupFormTip({}, ref),
							.offered = false };
					}
					AddGroupChoice(a_choices, std::move(*choice));
				}
			}
		}
	}

	// The factions `a_actor` is a member of now. A faction's last rank counts: a change after the
	// base's (a rank below 0 leaves it).
	std::vector<RE::TESFaction*> FactionsOf(RE::Actor& a_actor)
	{
		std::vector<std::pair<RE::TESFaction*, std::int8_t>> ranks;
		a_actor.VisitFactions([&ranks](RE::TESFaction* a_faction, std::int8_t a_rank) {
			if (a_faction) {
				const auto found = std::ranges::find(ranks, a_faction, &std::pair<RE::TESFaction*, std::int8_t>::first);
				if (found != ranks.end()) {
					found->second = a_rank;
				} else {
					ranks.emplace_back(a_faction, a_rank);
				}
			}
			return false;  // every faction
		});
		std::vector<RE::TESFaction*> factions;
		for (const auto& [faction, rank] : ranks) {
			if (rank >= 0) {
				factions.push_back(faction);
			}
		}
		return factions;
	}

	// The factions the Groups page's editor names (docs/npc-groups.md §9): the shipped ones under
	// their labels (a hostile one offered only with the hostile setting), the factions `a_actor`
	// is a member of now that the picker offers (GroupChoiceOf), then those the groups hold. When
	// `a_actor` is an NPC, the offered factions they are in come first, marked
	// (GroupFormChoice::npc): the shipped ones, Current Follower while they are the player's
	// teammate (GroupFactions::kCurrentFollower), then the others. Both parts go section by
	// section (GroupFactions::Section), those not shipped last; the holds, the jobs, the hostile
	// ones and those not shipped by their labels as shown, the rest in kShipped's order.
	// Contract: game thread, after kDataLoaded.
	std::vector<CaptureWindow::GroupFormChoice> GroupFactionChoices(RE::Actor& a_actor)
	{
		const bool                                  hostileAllowed = Settings::HostileGroups();
		const bool                                  npc = !a_actor.IsPlayerRef();
		const auto                                  factions = FactionsOf(a_actor);
		std::vector<CaptureWindow::GroupFormChoice> choices;
		for (const auto& shipped : GroupFactions::kShipped) {
			auto form = GroupFactions::FormOf(shipped.faction);
			form.formID = PieceFile::FormIDOf(form.ref);
			const bool offered = form.formID != 0 && (hostileAllowed || !GroupFactions::IsHostile(shipped.faction));
			const bool member = GroupFactions::SameFaction(shipped.faction, GroupFactions::kCurrentFollower) ?
			                        a_actor.IsPlayerTeammate() :
			                        std::ranges::any_of(factions, [&form](const RE::TESFaction* a_faction) { return a_faction->GetFormID() == form.formID; });
			choices.push_back({ .form = form,
				.label = Strings::Get(shipped.label),
				.tip = GroupFormTip(shipped.faction.editorID, form.ref),
				.offered = offered,
				.npc = npc && offered && member,
				.section = static_cast<std::uint8_t>(shipped.section) });
		}
		for (auto* faction : factions) {
			auto choice = GroupChoiceOf(*faction);
			if (choice && choice->offered) {  // one not offered needs no label unless a group holds it, added below
				choice->npc = npc;
				AddGroupChoice(choices, std::move(*choice));
			}
		}
		AddGroupsForms(choices, GroupRules::Kind::kFaction);
		for (std::size_t i = GroupFactions::kShipped.size(); i < choices.size(); ++i) {
			choices[i].section = static_cast<std::uint8_t>(GroupFactions::Section::kOthers);
		}
		std::ranges::stable_sort(choices, [](const CaptureWindow::GroupFormChoice& a_left, const CaptureWindow::GroupFormChoice& a_right) {
			if (a_left.npc != a_right.npc) {
				return a_left.npc;
			}
			if (a_left.section != a_right.section) {
				return a_left.section < a_right.section;
			}
			return GroupFactions::SortedByLabel(static_cast<GroupFactions::Section>(a_left.section)) && _stricmp(a_left.label.c_str(), a_right.label.c_str()) < 0;
		});
		return choices;
	}

	// The races the Groups page's editor names: the playable ones, then those the groups hold.
	// Contract: game thread, after kDataLoaded.
	std::vector<CaptureWindow::GroupFormChoice> GroupRaceChoices()
	{
		std::vector<CaptureWindow::GroupFormChoice> choices;
		if (auto* dataHandler = RE::TESDataHandler::GetSingleton()) {
			for (const auto* race : dataHandler->GetFormArray<RE::TESRace>()) {
				if (race && race->data.flags.all(RE::RACE_DATA::Flag::kPlayable)) {
					if (auto choice = GroupChoiceOf(*race)) {
						AddGroupChoice(choices, std::move(*choice));
					}
				}
			}
		}
		AddGroupsForms(choices, GroupRules::Kind::kRace);
		return choices;
	}

	// What the Groups page's Restore Presets would change; empty while the window does not list
	// the groups.
	std::vector<std::string> GroupRestoreChanges()
	{
		return g_groupsOffered ? GroupTable::RestoreChanges(GroupStore::Table()) : std::vector<std::string>{};
	}

	// How the armor they wear differs from what Livery put on them, by `inventory`
	// (CollectArmor): `notWorn`, Livery's pieces they wear no copy of (taken back in the trade
	// menu, or taken off by another mod or by the player in their own inventory); `extra`, worn
	// armor Livery did not put on (under the Dress page's Outfit (Unmanaged) or Inventory).
	// Both 0 when Livery has nothing on them.
	struct WornGaps
	{
		std::size_t notWorn = 0;
		std::size_t extra = 0;
	};

	WornGaps GapsOf(const std::optional<Assignments::Choices>& choices, const std::vector<InventoryArmor>& inventory)
	{
		if (!choices || !choices->dressed) {
			return {};
		}
		const auto& livery = choices->wornArmor;
		const auto  notWorn = std::ranges::count_if(livery, [&inventory](RE::FormID armor) {
			const auto found = std::ranges::find_if(inventory, [armor](const InventoryArmor& piece) { return piece.armor->GetFormID() == armor; });
			return found == inventory.end() || !found->worn;
		});
		// A layer over their own clothes leaves those on: they are no extra.
		const auto extra = choices->overOwn ? 0 : std::ranges::count_if(inventory, [&livery](const InventoryArmor& piece) {
			return piece.worn && std::ranges::find(livery, piece.armor->GetFormID()) == livery.end();
		});
		return { static_cast<std::size_t>(notWorn), static_cast<std::size_t>(extra) };
	}

	// Contract: game thread. The captured actor's GapsOf, read from their inventory with no
	// preview on: as the window opens, after each dressing with it open (DressCaptured) and
	// after the worn-gear pass that follows one changed what they wear (RefreshAfterPass). The
	// window freezes the game, so what they wear holds until the next.
	WornGaps g_capturedGaps;

	// Contract: game thread. The captured actor of a window that dresses them, and what shows
	// the window what they wear after the worn-gear pass changed it (RefreshAfterPass); set as
	// the window opens, cleared as it closes.
	RE::FormID            g_capturedActor = 0;
	std::function<void()> g_refreshCapturedWorn;

	// A real item the Dress page ticked that is on loan to an NPC (CaptureWindow::TickedItem::lentTo),
	// taken from them as the ticks go on (RecallTicked).
	struct LentItem
	{
		RE::FormID             borrower = 0;
		StorageRules::Identity item;
	};

	// The Dress page's ticks on the window's actor as it last handed them over
	// (Request::onDressTicks, docs/realtime-dress.md): the armor ticked, and those of it
	// under Player's Inventory; the real items ticked (docs/wardrobe-storage.md §8.3), which go on
	// first, of the player's the one each of `fromPlayer` names (nullopt for its own row), and those
	// on loan to an NPC.
	struct PendingTicks
	{
		RE::ActorHandle                                    actor;
		std::vector<RE::TESObjectARMO*>                    ticked;
		std::vector<RE::TESObjectARMO*>                    fromPlayer;
		std::vector<StorageRules::Identity>                items;
		std::vector<std::optional<StorageRules::Identity>> playerItems;
		std::vector<LentItem>                              lent;
		// The window took them with their 3D not loaded (g_awayActor): the ticks go on their rows
		// for their next dressing (Assignments::WearTicksAway), and nothing moves.
		bool away = false;
	};

	// Contract: game thread. nullopt while the ticks are what the actor wears. Dressed in as the
	// window leaves the actor (LeaveTarget: a close or a switch) or with a save that dresses them
	// (Request::onSave, onUpdateWorn); a tab leaves them (docs/realtime-dress.md). Dropped by any
	// other dressing of them with the window open that changes what they wear (DressCaptured;
	// ApplyOutfits keeps them for a row not worn now, a Situations page save one that leaves what
	// they wear as it was, ShownWear; the Edit page's Done follows the outfit edited,
	// TicksAfterEdit), as the window then follows what they wear,
	// by Restore, by a close the window did not ask for (a fight, a death, the game closing the
	// menu) and by a load.
	std::optional<PendingTicks> g_dressTicks;

	// Contract: game thread. The player's armor the open window lists under Player's Inventory
	// (AddPlayerPieces; a group's for the actor in view), which its handlers read: set as the
	// window takes a target, read again after a storage request moved an item (RunStorageRequest),
	// cleared as it leaves the target (LeaveTarget). Empty for the player's window and Save only.
	std::vector<RE::TESObjectARMO*> g_offered;

	// Contract: game thread. The window's actor when their 3D was not loaded as it took them
	// (docs/target-switching.md §7), whom it shows as a dressing for the Default alone would leave
	// them (Assignments::AtDefaultOf); 0 otherwise. Set as the window takes an actor, cleared as
	// it leaves the target (LeaveTarget).
	RE::FormID g_awayActor = 0;

	// Contract: game thread. The actor in view (docs/target-switching.md §2): whom the camera and
	// the movement hold are on, and whom Live Preview shows; the actor the window opened on, then
	// the near actor chosen last. Set as the window opens or switches to a near actor, cleared as
	// it closes.
	RE::ActorHandle g_inView;

	// Contract: game thread. The key of the group the open window edits (docs/target-switching.md
	// §7), "" while it edits an actor: CurrentOutfitList then shows the group's rows. Set as the
	// window switches to a group, cleared as it leaves the target (LeaveTarget).
	std::string g_groupTarget;

	// Contract: game thread. The lines under the group's name while the preview shows the actor
	// in view as its member (OpenGroupWindow), which CurrentOutfitList shows; nullopt while the
	// preview could not start, which leaves no line. Cleared as the window leaves the target
	// (LeaveTarget).
	std::optional<CaptureWindow::ActorSummary> g_memberSummary;

	// The outfits of a member's preview as their items stood when it began, less those their rows
	// leave off: a change to them (the Wardrobe page's Save, an item left off) shows as a change
	// of what the member would wear.
	struct MemberOutfits
	{
		std::vector<RE::TESObjectARMO*> base;
		std::vector<RE::TESObjectARMO*> layer;
		bool                            keepBeneath = false;  // the layer's

		bool operator==(const MemberOutfits&) const = default;
	};

	// Contract: game thread. The preview on the actor in view as the window's group's member
	// (OpenGroupWindow), while it is on: whom it dresses, the player's armor the list offers, and
	// what it shows, whose random picks stay while the window shows the group (a die's click,
	// `reroll`, draws that row's anew; an outfit an Apply gave a row, `given`, is that row's pick).
	// Recorded nowhere else. nullopt while the preview could not start; cleared as the window
	// leaves the target (LeaveTarget).
	struct MemberPreview
	{
		RE::ActorHandle                      shown;
		std::vector<RE::TESObjectARMO*>      offered;
		Assignments::Wearing                 wearing;
		MemberOutfits                        outfits;
		std::optional<Situations::Situation> reroll;
		// The rows and the outfits GiveGroupRows gave them, until FollowMemberPreview shows them.
		std::vector<std::pair<Situations::Situation, std::uint32_t>> given;
		// The Dress page's ticks just left items off on the group's rows (AttachGroupTicks): the
		// preview and the ticks, which show those items already, stay as they are.
		bool keepTicks = false;
	};
	std::optional<MemberPreview> g_memberPreview;

	std::optional<CaptureWindow::ActorPieces> FollowMemberPreview(const std::vector<RE::TESObjectARMO*>& armors);

	// `, 1 item not worn`, `, 2 extra items worn`, both, or "".
	std::string GapsText(const WornGaps& gaps)
	{
		using Strings::Text;
		const auto count = [](std::size_t n, Text one, Text many) {
			return n == 0 ? std::string{} : Strings::Format(n == 1 ? one : many, n);
		};
		return count(gaps.notWorn, Text::kGapNotWornOne, Text::kGapNotWornMany) + count(gaps.extra, Text::kGapExtraOne, Text::kGapExtraMany);
	}

	// The group's name as the window shows it (GroupTable::DisplayName), or "" when the list no
	// longer holds it.
	// Contract: game thread.
	std::string GroupName(const std::string& key)
	{
		const auto& entries = GroupStore::Table().entries;
		const auto  found = std::ranges::find(entries, key, &GroupTable::Entry::key);
		return found != entries.end() ? GroupTable::DisplayName(*found) : std::string{};
	}

	// The group's colour as stored, or "" when the list no longer holds it.
	// Contract: game thread.
	std::string GroupColor(const std::string& key)
	{
		const auto& entries = GroupStore::Table().entries;
		const auto  found = std::ranges::find(entries, key, &GroupTable::Entry::key);
		return found != entries.end() ? found->color : std::string{};
	}

	// The name and colour of the NPC group a member wears a library outfit from now, for the line
	// under their summary: the group giving the base of the row they wear it for, else the one
	// giving the layer (GroupMembers::FindGiver); empty for someone assigned by hand, or with no
	// library outfit of a group on them.
	// Contract: game thread; read only as the window builds the summary, so normal play pays nothing.
	struct MemberGroup
	{
		std::string name;
		std::string color;
	};

	MemberGroup MemberGroupOf(RE::FormID actor, const Assignments::Choices& choices)
	{
		const auto groups = Assignments::MemberGroups(actor);
		if (!groups || groups->empty() || !choices.dressed) {
			return {};
		}
		std::optional<std::string> giver;
		if (choices.wornOutfit != 0 && Library::IsKnown(choices.wornOutfit)) {
			giver = GroupMembers::FindGiver(*groups, choices.worn, false);
		} else if (choices.layer != 0 && choices.layerRow && Library::Find(choices.layer)) {
			giver = GroupMembers::FindGiver(*groups, *choices.layerRow, true);
		}
		if (!giver) {
			return {};
		}
		const auto& entries = GroupStore::Table().entries;
		const auto  found = std::ranges::find(entries, *giver, &GroupTable::Entry::key);
		return found != entries.end() ? MemberGroup{ GroupTable::DisplayName(*found), found->color } : MemberGroup{};
	}

	// The line under the actor's name: what Livery has on them now and what for, `Wearing X
	// for Town.` or `Wearing X as Default.`, the names picked out by the window. Items that are
	// not a saved outfit, or an outfit gone from the library (another save's), which the window
	// shows no row of, go unnamed: `Dressed by Livery.` With Livery's pieces off them the outfit
	// is only theirs, and the differences follow: `Assigned X as Default, 1 item not worn, 2
	// extra items worn.`
	// With a layer over the outfit, both are named, `B over A`, after the outfit's icon; a layer
	// over items that are no saved outfit, or over their own clothes, is named alone, for the
	// row it is from.
	// While their rows wait for a dressing at their 3D load (Choices::pending) the line says so,
	// `... until they are next nearby.`: the HUD is hidden while the window is open, and nothing
	// on them shows the change.
	// With nothing on for now by the Dress page's ticks (Choices::undressedForNow) the outfit is
	// only theirs too, and the line says so first: `Assigned X as Default, undressed for now.`
	// For the player (`player`) the line names an outfit or nothing: whether Livery holds what
	// you wear tells you nothing, as you change it yourself.
	// A group's member (`actor`) has the group named under that line (MemberGroupOf).
	CaptureWindow::ActorSummary DescribeAssignment(RE::FormID actor, const Assignments::Choices& choices, const WornGaps& gaps, bool player)
	{
		using Strings::Text;
		if (!choices.dressed) {
			if (player) {
				return {};
			}
			return { .lead = Strings::Get(choices.pending ? Text::kSummaryNotDressedUntilNearby : Text::kSummaryNotDressed) };
		}
		const auto* stored = choices.wornOutfit ? Library::Find(choices.wornOutfit) : nullptr;
		const auto* layer = choices.layer ? Library::Find(choices.layer) : nullptr;
		const auto  notes = std::string{ choices.undressedForNow ? Strings::Get(Text::kGapUndressedForNow) : "" } + GapsText(gaps) +
		                    (choices.pending ? Strings::Get(Text::kGapUntilNearby) : "");
		// Nothing is named as a library outfit is, with no icon but a layer's over it.
		const bool nothing = choices.wornOutfit == OutfitRows::kNothing;
		const bool base = stored || nothing;
		if (!base && !layer) {
			if (player) {
				return {};
			}
			return { .lead = Strings::Format(Text::kSummaryDressed, notes) };
		}
		const auto baseName = stored ? stored->name : std::string{ Strings::Get(Text::kNothing) };
		const auto row = base ? choices.worn : choices.layerRow.value_or(Situations::Situation::kDefault);
		const bool isDefault = row == Situations::Situation::kDefault;
		const bool wearing = gaps.notWorn == 0 && !choices.undressedForNow;
		const auto member = player ? MemberGroup{} : MemberGroupOf(actor, choices);
		return { .text = isDefault ? (wearing ? Text::kSummaryWearingAs : Text::kSummaryAssignedAs) : (wearing ? Text::kSummaryWearingFor : Text::kSummaryAssignedFor),
			.outfit = base && layer ? Strings::Format(Text::kOutfitOver, layer->name, baseName) : (base ? baseName : layer->name),
			.iconKey = stored ? stored->icon.key : (layer ? layer->icon.key : std::string{}),
			.iconColor = stored ? stored->icon.color : (layer ? layer->icon.color : std::string{}),
			.iconBadge = stored ? stored->layer : layer && layer->layer,
			.situation = SituationStore::Name(row),
			.situationColor = isDefault ? std::string{} : std::string{ SituationStore::Color(row) },
			.situationIsDefault = isDefault,
			.gaps = notes,
			.memberOf = member.name,
			.memberColor = member.color };
	}

	// The library layer Livery has on them over the base (docs/design.md §7 Layers); nullptr
	// when Livery has nothing on them, they wear no layer or it has left the library.
	// Contract: the pointer goes stale at the next Library::Create or Update.
	const Library::Outfit* WornLibraryLayer(const std::optional<Assignments::Choices>& choices)
	{
		if (!choices || !choices->dressed) {
			return nullptr;
		}
		return choices->layer ? Library::Find(choices->layer) : nullptr;
	}

	// The library outfit Livery has on them now, for the first heading of the piece list;
	// nullptr when Livery has nothing on them, the pieces are not a saved outfit (the
	// Default's pieces) or the outfit has left the library.
	// Contract: the pointer goes stale at the next Library::Create or Update.
	const Library::Outfit* WornLibraryOutfit(const std::optional<Assignments::Choices>& choices)
	{
		if (!choices || !choices->dressed) {
			return nullptr;
		}
		return choices->wornOutfit ? Library::Find(choices->wornOutfit) : nullptr;
	}

	// The base Livery has on them now as the window names it (Request::wornOutfit, outfitName):
	// the library outfit (WornLibraryOutfit), or Nothing; nullopt for neither.
	struct WornBase
	{
		std::string   name;
		std::uint32_t id = 0;
	};

	std::optional<WornBase> WornBaseOf(const std::optional<Assignments::Choices>& choices)
	{
		if (const auto* livery = WornLibraryOutfit(choices)) {
			return WornBase{ .name = livery->name, .id = livery->id };
		}
		if (choices && choices->dressed && choices->wornOutfit == OutfitRows::kNothing) {
			return WornBase{ .name = Strings::Get(Strings::Text::kNothing), .id = OutfitRows::kNothing };
		}
		return std::nullopt;
	}

	// Whether the base they wear is the items not in the Wardrobe of the row it is from
	// (OutfitRows::Row::pieces), which the window offers as Request::wornFor too.
	bool WearsRowPieces(const std::optional<Assignments::Choices>& choices)
	{
		return choices && choices->dressed && choices->wornOutfit == 0 && !choices->rows[OutfitRows::RowOf(choices->worn)].pieces.empty();
	}

	// Moves `moving`, the pieces ticked under Player's Inventory, to the NPC, each the item of
	// `items` (one per piece, or empty; the Dress page's ticked item) where it names one, and says
	// on the HUD how many went. Returns those that did not move, which the dressing then leaves
	// out: never a copy in their place.
	// Contract: game thread; no preview is on (DressCaptured).
	std::vector<RE::TESObjectARMO*> MovePlayerPieces(RE::Actor& npc, const std::vector<RE::TESObjectARMO*>& moving,
		std::span<const std::optional<StorageRules::Identity>> items = {})
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || npc.IsPlayerRef() || moving.empty()) {
			return {};
		}
		auto        notMoved = Dressing::MoveFromPlayer(*player, npc, moving, Settings::ShowPlayerWornPieces(), Assignments::AddedCopiesOf(player->GetFormID()), items);
		const auto* name = npc.GetDisplayFullName();
		const char* who = name && *name ? name : Strings::Get(Strings::Text::kHudThem);
		std::string left;
		for (const auto* armor : notMoved) {
			left += (left.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + DisplayName(*armor);
		}
		const auto message = !notMoved.empty() ? Strings::Text::kHudMovedNotAll : moving.size() == 1 ? Strings::Text::kHudMovedOne :
		                                                                                               Strings::Text::kHudMoved;
		Notify(Strings::Format(message, moving.size() - notMoved.size(), moving.size(), who, left));
		return notMoved;
	}

	// Whether `actor` wears an item of `armor` with the values `item` names.
	bool WearsItem(RE::Actor& actor, RE::TESObjectARMO& armor, const StorageRules::Identity& item)
	{
		const auto  inventory = actor.GetInventory([&armor](RE::TESBoundObject& object) { return &object == &armor; });
		const auto  found = inventory.find(&armor);
		const auto* entry = found != inventory.end() ? found->second.second.get() : nullptr;
		return entry && entry->extraLists && std::ranges::any_of(*entry->extraLists, [&](const RE::ExtraDataList* extra) {
			return extra && extra->GetWorn() && StorageRules::SameItem(Storage::IdentityOf(armor, extra), item);
		});
	}

	// An item on loan to NPC `borrowerID` leaves them by `move` (Storage::TakeLoan to the player,
	// Storage::Recall into the storage; docs/wardrobe-storage.md §6, §8.3): one they carry; with
	// `worn` (a Take's row listed worn, or a tick's, which wears it whenever they do) one they wear,
	// and a piece Livery put on them gets a copy in its place (Assignments::StoreWornPiece); any
	// other worn item comes off and leaves its slot to them. Nothing while their 3D is not loaded.
	// Contract: game thread; no preview on them (Storage's contract).
	bool MoveFromBorrower(RE::FormID borrowerID, const StorageRules::Identity& item, bool worn, bool (*move)(RE::Actor&, const StorageRules::Identity&, bool))
	{
		auto* borrower = RE::TESForm::LookupByID<RE::Actor>(borrowerID);
		auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(item.item);
		if (!borrower || !armor || !borrower->Is3DLoaded()) {
			return false;
		}
		if (!worn || !WearsItem(*borrower, *armor, item)) {
			return move(*borrower, item, false);
		}
		if (Assignments::WearsOwnPiece(*borrower, armor->GetFormID())) {
			return Assignments::StoreWornPiece(*borrower, armor->GetFormID(), [&] { return move(*borrower, item, false); });
		}
		const bool moved = move(*borrower, item, true);
		// The window froze the game, which skips the actor update that would show it off.
		if (moved && Dressing::GameHalted()) {
			Dressing::RefreshModel(*borrower);
		}
		return moved;
	}

	// The ticked items on loan to NPCs (PendingTicks::lent) go back into the storage from them
	// (MoveFromBorrower, Storage::Recall), so the dressing that follows lends them to the window's
	// actor (docs/wardrobe-storage.md §8.3). One that does not come back is logged; the dressing
	// then picks as ever.
	// Contract: game thread; no preview is on; right before the dressing of the ticks.
	void RecallTicked(std::span<const LentItem> lent)
	{
		for (const auto& item : lent) {
			if (!MoveFromBorrower(item.borrower, item.item, true, Storage::Recall)) {
				logger::warn("Storage: armor {:08X} on loan to {:08X} could not be taken back for the Dress page's tick", item.item.item, item.borrower);
			}
		}
	}

	// Dresses `target` in the Dress page's ticks `ticks` (Assignments::WearTicks), those under
	// Player's Inventory moved to them first (MovePlayerPieces) and those on loan to an NPC taken
	// back first (RecallTicked), the real items ticked on first; those that did not move stay out.
	// Contract: game thread; no preview is on; their 3D is loaded.
	void WearPendingTicks(RE::Actor& target, const PendingTicks& ticks)
	{
		const auto leaveOut = MovePlayerPieces(target, ticks.fromPlayer, ticks.playerItems);
		RecallTicked(ticks.lent);
		Assignments::WearTicks(target, ticks.ticked, leaveOut, ticks.items);
	}

	// The real items of `items` (CaptureWindow::TickedItem) as a dressing takes them, and of those
	// the player's for each of `fromPlayer` (indices into the window's pieces; nullopt for one with
	// no item), as MovePlayerPieces takes them.
	std::vector<StorageRules::Identity> ItemValues(const std::vector<CaptureWindow::TickedItem>& items)
	{
		std::vector<StorageRules::Identity> values;
		for (const auto& ticked : items) {
			values.push_back(ticked.item);
		}
		return values;
	}

	std::vector<std::optional<StorageRules::Identity>> PlayerItemsOf(const std::vector<CaptureWindow::TickedItem>& items, const std::vector<std::size_t>& fromPlayer)
	{
		std::vector<std::optional<StorageRules::Identity>> values;
		for (const auto piece : fromPlayer) {
			const auto found = std::ranges::find_if(items, [piece](const CaptureWindow::TickedItem& a_item) {
				return a_item.piece == piece && a_item.place == CaptureWindow::ItemPlace::kPlayer;
			});
			values.push_back(found != items.end() ? std::optional{ found->item } : std::nullopt);
		}
		return values;
	}

	// Those of `items` on loan to an NPC (CaptureWindow::TickedItem::lentTo), as RecallTicked takes
	// them.
	std::vector<LentItem> LentItemsOf(const std::vector<CaptureWindow::TickedItem>& items)
	{
		std::vector<LentItem> lent;
		for (const auto& ticked : items) {
			if (ticked.lentTo != 0) {
				lent.push_back({ .borrower = ticked.lentTo, .item = ticked.item });
			}
		}
		return lent;
	}

	// The window's ticks as the close or a save dresses them in (PendingTicks).
	PendingTicks PendingTicksOf(RE::ActorHandle actor, const std::vector<RE::TESObjectARMO*>& armors, const CaptureWindow::DressTicks& ticks, bool away)
	{
		return { .actor = actor,
			.ticked = PickPieces(armors, ticks.pieces),
			.fromPlayer = PickPieces(armors, ticks.fromPlayer),
			.items = ItemValues(ticks.items),
			.playerItems = PlayerItemsOf(ticks.items, ticks.fromPlayer),
			.lent = LentItemsOf(ticks.items),
			.away = away };
	}

	// The Dress page's ticks not gone on yet as the Edit page's Done leaves the outfit they were
	// made against (docs/wardrobe-edit.md §4 point 1): the armor it gained (`added`) ticked, that it
	// lost (`removed`) unticked with its items, an item added there too, but armor `kept` (the
	// other outfit they wear holds it).
	void TicksAfterEdit(PendingTicks& ticks, const std::vector<RE::TESObjectARMO*>& added, std::vector<RE::TESObjectARMO*> removed,
		const std::vector<RE::TESObjectARMO*>& kept)
	{
		std::erase_if(removed, [&kept](const RE::TESObjectARMO* armor) { return std::ranges::find(kept, armor) != kept.end(); });
		const auto gone = [&removed](const RE::TESObjectARMO* armor) { return std::ranges::find(removed, armor) != removed.end(); };
		const auto goneID = [&removed](RE::FormID id) {
			return std::ranges::any_of(removed, [id](const RE::TESObjectARMO* armor) { return armor->GetFormID() == id; });
		};
		std::erase_if(ticks.ticked, gone);
		for (std::size_t i = ticks.fromPlayer.size(); i-- > 0;) {
			if (gone(ticks.fromPlayer[i])) {
				ticks.fromPlayer.erase(ticks.fromPlayer.begin() + static_cast<std::ptrdiff_t>(i));
				ticks.playerItems.erase(ticks.playerItems.begin() + static_cast<std::ptrdiff_t>(i));  // one per fromPlayer
			}
		}
		std::erase_if(ticks.items, [&goneID](const StorageRules::Identity& item) { return goneID(item.item); });
		std::erase_if(ticks.lent, [&goneID](const LentItem& item) { return goneID(item.item.item); });
		for (auto* armor : added) {
			if (std::ranges::find(ticks.ticked, armor) == ticks.ticked.end()) {
				ticks.ticked.push_back(armor);
			}
		}
	}

	// A row of the window (Request::assigned) as Assignments names it: Default, then the
	// situations not removed (SituationStore::Offered).
	// Contract: SituationStore has not changed since the window got its rows (Open, SetOutfits).
	Situations::Situation RowSituation(std::size_t row)
	{
		return row == 0 ? Situations::Situation::kDefault : SituationStore::Offered()[row - 1];
	}

	// A row's outfit the window shows: one in the library, or Nothing.
	bool InLibrary(std::uint32_t id)
	{
		return Library::IsKnown(id);
	}

	// The actor's rows as they have them now, in RowSituation's order, without the outfits
	// gone from the library (OutfitRows::WithoutGone), which RowsWith keeps.
	std::vector<CaptureWindow::RowAssignment> AssignedRows(const std::optional<Assignments::Choices>& choices)
	{
		const auto                                offered = SituationStore::Offered();
		std::vector<CaptureWindow::RowAssignment> rows(offered.size() + 1);
		if (choices) {
			const auto shown = [&choices](Situations::Situation situation) { return OutfitRows::WithoutGone(choices->rows[OutfitRows::RowOf(situation)], InLibrary); };
			rows[0] = { .row = shown(Situations::Situation::kDefault) };
			for (std::size_t i = 0; i < offered.size(); ++i) {
				rows[i + 1] = { .row = shown(offered[i]) };
			}
		}
		return rows;
	}

	// Group `key`'s row for situation key `situation` as group-rows.json has it, or an empty row.
	// Contract: game thread.
	OutfitRows::Row StoredGroupRow(std::string_view key, std::string_view situation)
	{
		const auto& stored = GroupStore::Table().rows;
		const auto  found = std::ranges::find_if(stored, [&](const GroupTable::StoredRow& a_row) { return a_row.group == key && a_row.situation == situation; });
		return found != stored.end() ? found->row : OutfitRows::Row{};
	}

	// Group `key`'s row for `situation` as the window shows it, without the outfits gone from the
	// library; with random off the first base and the first layer on its list are the ones worn
	// (OutfitRows::SetRandom), as the merge gives them to the members.
	// Contract: game thread.
	OutfitRows::Row ShownGroupRow(const std::string& key, Situations::Situation situation)
	{
		auto row = OutfitRows::WithoutGone(StoredGroupRow(key, Situations::Name(situation)), InLibrary);
		if (!row.random) {
			OutfitRows::SetRandom(row, false, Library::IsLayer);
		}
		return row;
	}

	// Group `key`'s rows as the window shows them (ShownGroupRow), in RowSituation's order.
	// Contract: game thread.
	std::vector<CaptureWindow::RowAssignment> GroupAssignedRows(const std::string& key)
	{
		const auto                                offered = SituationStore::Offered();
		std::vector<CaptureWindow::RowAssignment> rows(offered.size() + 1);
		rows[0] = { .row = ShownGroupRow(key, Situations::Situation::kDefault) };
		for (std::size_t i = 0; i < offered.size(); ++i) {
			rows[i + 1] = { .row = ShownGroupRow(key, offered[i]) };
		}
		return rows;
	}

	// Gives group `key` the rows `edits`, each in place of its row for that situation, in the form
	// group-rows.json keeps (GroupTable::StoredForm, the outfits gone from the library kept,
	// OutfitRows::KeepGone), then has the members judged again (GroupMembers::OnGroupsChanged).
	// Returns why the write was refused or failed, which changes nothing.
	// Contract: game thread.
	std::optional<std::string> WriteGroupRows(const std::string& key, const std::vector<CaptureWindow::RowEdit>& edits)
	{
		std::vector<GroupTable::StoredRow> rows;
		for (const auto& [situation, row] : edits) {
			const std::string situationKey = Situations::Name(situation);
			rows.push_back({ .group = key,
				.situation = situationKey,
				.row = OutfitRows::KeepGone(GroupTable::StoredForm(row), StoredGroupRow(key, situationKey), InLibrary) });
		}
		if (auto error = GroupStore::SetRows(key, rows)) {
			return error;
		}
		GroupMembers::OnGroupsChanged();
		return std::nullopt;
	}

	// Gives window row `row` (RowSituation) of group `key` library outfit `outfit`
	// (docs/target-switching.md §7) as the Wardrobe page's Apply gives an actor's
	// (OutfitRows::Give), leaving `excluded` (armor FormIDs) off there, all its items worn with
	// none: the Default, or the situation the preview on the actor in view wears another outfit
	// for, which the Apply popup offered. It goes to the row as the window shows it: random off,
	// in the place of the outfit of its kind, which the popup named; random on, first on its list.
	// Nobody is dressed here; members get copies as they are dressed, and the preview shows the
	// outfit as that row's pick (MemberPreview::given). GiveGroupRows gives several outfits (a base
	// and a layer the Wardrobe page's Wear Now gives together) in one write, each as GiveGroupRow.
	// Contract: game thread. group-rows.json is written first, and a refused or failed write changes
	// no member (CLAUDE.md §2.1).
	std::optional<std::string> GiveGroupRows(const std::string& key, std::span<const CaptureWindow::ManageApply> gives)
	{
		std::vector<CaptureWindow::RowEdit> edits;
		for (const auto& give : gives) {
			if (!Library::Find(give.outfit)) {
				return Strings::Get(Strings::Text::kOutfitNoLongerExists);
			}
			const auto situation = RowSituation(give.row);
			if (std::ranges::find(edits, situation, &CaptureWindow::RowEdit::situation) == edits.end()) {
				edits.push_back({ .situation = situation, .row = ShownGroupRow(key, situation) });
			}
			auto& edit = *std::ranges::find(edits, situation, &CaptureWindow::RowEdit::situation);
			OutfitRows::Give(edit.row, give.outfit, give.excluded, Library::IsLayer);
		}
		if (auto error = WriteGroupRows(key, edits)) {
			return error;
		}
		for (const auto& give : gives) {
			const auto situation = RowSituation(give.row);
			if (g_memberPreview) {
				g_memberPreview->given.emplace_back(situation, give.outfit);
			}
			logger::info("Gave outfit {} to the row for {} of the group {} in group-rows.json.", give.outfit, Situations::Name(situation), key);
		}
		return std::nullopt;
	}

	std::optional<std::string> GiveGroupRow(const std::string& key, std::uint32_t outfit, std::size_t row)
	{
		const CaptureWindow::ManageApply give{ .outfit = outfit, .row = row };
		return GiveGroupRows(key, std::span{ &give, 1 });
	}

	// What a Wardrobe page, Situations page or Save page Update change redresses the captured
	// actor for (RedressCaptured; docs/outfit-management-ui.md §6).
	struct PendingRedress
	{
		std::uint32_t updated = 0;  // the outfit Update changed; 0 when a situation outfit they wear left the library
		// Their rows changed already (Assignments::SetRows): dressed for anew
		// (Assignments::Refresh), the rows they wear wearing `picks` when they gained them.
		bool               refresh = false;
		Assignments::Picks picks;
	};

	// Actors other than the captured one taken out of a removed situation outfit, or of a
	// removed situation, at the window's close, after its preview ended.
	// Contract: game thread; emptied by the close that runs them, and at kPreLoadGame
	// before that load closes the window.
	std::vector<RE::FormID> g_redressAtClose;

	// The open window saved the situations' conditions or order, or restored the presets: at
	// its close the poll sees everyone anew (Situations::SeeAnew).
	// Contract: game thread; read and cleared by the close.
	bool g_situationsEdited = false;

	// The situations whose Unequip weapons the open window turned on: at its close those who
	// wear one of them have their hands emptied (Assignments::UnequipWeaponsWornFor), as if the
	// situation had begun; the captured actor's were already, at the save (TurnedOnUnequip,
	// g_unequippedAtSave), so the close leaves them what went on since: a shield ticked by hand.
	// One turned off again leaves the list.
	// Contract: game thread; emptied by the close that runs it, and at kPreLoadGame.
	std::vector<Situations::Situation> g_unequipAtClose;
	RE::FormID                         g_unequippedAtSave = 0;

	// Writes the Situations page's names, colours, rules and order to situations.json
	// (SituationStore::Apply); returns why not, having changed nothing. After the write the
	// close has its work noted: g_situationsEdited, and g_unequipAtClose from the rules as they
	// were before it.
	// Contract: game thread; the save has edits or an order.
	std::optional<std::string> WriteSituations(const CaptureWindow::SituationSave& save)
	{
		std::vector<SituationStore::Edit>                   edits;
		std::vector<std::pair<Situations::Situation, bool>> flips;  // Unequip weapons, as it changes
		for (const auto& edit : save.edits) {
			const auto* old = edit.rules ? SituationStore::RulesOf(edit.situation) : nullptr;
			if (old && old->unequipWeapons != edit.rules->unequipWeapons) {
				flips.emplace_back(edit.situation, edit.rules->unequipWeapons);
			}
			edits.push_back({ .situation = edit.situation, .name = edit.name, .rules = edit.rules, .color = edit.color });
		}
		if (auto error = SituationStore::Apply(edits, save.order)) {
			return error;
		}
		logger::info("Saved the situations' names, colors, conditions and order.");
		g_situationsEdited = true;
		for (const auto& [situation, on] : flips) {
			std::erase(g_unequipAtClose, situation);
			if (on) {
				g_unequipAtClose.push_back(situation);
			}
		}
		return std::nullopt;
	}

	void QueueRedress(RE::FormID actor)
	{
		if (std::ranges::find(g_redressAtClose, actor) == g_redressAtClose.end()) {
			g_redressAtClose.push_back(actor);
		}
	}

	// Whether Livery has library outfit `id` on the actor now, for any row, as the base or the
	// layer.
	bool WearsOutfit(const std::optional<Assignments::Choices>& choices, std::uint32_t id)
	{
		return choices && choices->dressed && id != 0 && (choices->wornOutfit == id || choices->layer == id);
	}

	// Dresses them in library outfit `id` as it is now when they wear it, read from the
	// library again (an NPC gets a copy of a piece they lack; nothing moves from the player).
	// Not worn now: nothing, as every row reads its outfit each time it goes on.
	// Contract: game thread; no preview is on.
	void RedressFor(RE::Actor& actor, std::uint32_t id)
	{
		if (WearsOutfit(Assignments::ChoicesOf(actor.GetFormID()), id)) {
			Assignments::Refresh(actor, {});
		}
	}

	// An updated outfit as RedressFor puts it on; a situation outfit gone from the library
	// gives way to what applies now: another situation's outfit, or the default; changed rows
	// are dressed for (Assignments::Refresh).
	// Contract: game thread; no preview is on.
	void RunRedress(RE::Actor& actor, const PendingRedress& redress)
	{
		if (redress.refresh) {
			Assignments::Refresh(actor, {}, redress.picks);
		} else if (redress.updated != 0) {
			RedressFor(actor, redress.updated);
		} else {
			Assignments::WearFor(actor, Assignments::SituationsNow(actor));
		}
	}

	// --- A save's storing (docs/wardrobe-storage.md §4) -------------------------

	// Whether a save from the window stores the saved items of `actor` and designates them: the
	// player, or an NPC whose 3D is loaded, on whom the hotkey gives Full management now and whom
	// no group dresses. The player's own items may still stay out of the storage
	// (KeptFromStorage), and an NPC's own only a follower's go in (ManagesTheirItems).
	// Contract: game thread.
	bool StoresAtSave(RE::Actor& actor)
	{
		if (!actor.Is3DLoaded()) {
			return false;
		}
		if (actor.IsPlayerRef()) {
			return true;
		}
		const auto groups = Assignments::MemberGroups(actor.GetFormID());
		return (!groups || groups->empty()) && HasFullManagement(actor);
	}

	// Whether a save in `actor`'s window puts their own items under management (stored, kept on
	// loan, replaced by a copy, recorded as theirs): the player's, and a follower's now (the
	// teammate flag), as only followers borrow (Assignments' MayBorrow; docs/wardrobe-storage.md
	// §4.1). An NPC who is no follower keeps theirs, worn or carried, those the save hands them from
	// Player's Inventory included, a gift.
	bool ManagesTheirItems(RE::Actor& actor)
	{
		return actor.IsPlayerRef() || actor.IsPlayerTeammate();
	}

	// Storage's rule on an item `ownerID` carries, at a save: not a copy Livery added to them
	// (Dressing::IsAddedCopy). The save itself makes the armor the Wardrobe's.
	Storage::Allowed SavableFor(RE::FormID ownerID)
	{
		return [copies = Assignments::AddedCopiesOf(ownerID)](RE::TESObjectARMO& armor, const RE::ExtraDataList* extra) {
			return !Dressing::IsAddedCopy(armor, extra, copies);
		};
	}

	// One saved piece's item: whose it is, and what a save does with it.
	struct SaveItem
	{
		RE::FormID         owner = 0;
		Storage::SavedItem saved;
	};

	// Whether a save leaves `item`, of armor `armor`, out of the storage although StoresAtSave: while
	// the player dresses from their inventory only (Settings::PlayerEquipment), every item of theirs,
	// those the save handed to an NPC (`given`, the armor of its Player's Inventory ticks) included.
	// Such an item is neither stored nor kept on loan; a player enchantment is still designated.
	bool KeptFromStorage(const SaveItem& item, const RE::TESObjectARMO* armor, std::span<RE::TESObjectARMO* const> given)
	{
		if (Settings::PlayerEquipmentMode() != Settings::PlayerEquipment::kInventoryOnly) {
			return false;
		}
		const auto* player = RE::PlayerCharacter::GetSingleton();
		return (player && item.owner == player->GetFormID()) || std::ranges::find(given, armor) != given.end();
	}

	// A real item the Dress page or the Edit page ticked, as a save takes it
	// (CaptureWindow::TickedItem): its values, worn or not, and whether it is the player's in an
	// NPC's window (ItemPlace::kPlayer) or the window's actor's. One in the storage is none: a save
	// keeps it where it is (SaveTicksOf). `handed`: the save's dressing moved the player's to the
	// window's actor (StoreAtSave's `given`), so it is looked for on them first, as worn.
	struct SaveTick
	{
		Storage::WantedItem wanted;
		bool                player = false;
		bool                handed = false;
	};

	// The item each of `armors` stands for at a save from `actor`'s window (Storage::SavedItems):
	// theirs for armor they carry, else in an NPC's window the one the player would hand over for
	// armor of `offered`; nullopt for armor neither carries. `ticked`, one per armor or empty: the
	// real item the Dress page ticked (docs/wardrobe-storage.md §8.3), in place of that choice,
	// looked for only where it was ticked (theirs, or the player's), never a twin with its values
	// the other carries; nullopt when its owner no longer carries it. The player's that the save's
	// dressing handed to the actor (SaveTick::handed) is looked for on them, the one they wear
	// first, then in the player's, where it stays when the move did not take.
	// Contract: game thread, no preview on (Storage's contract).
	std::vector<std::optional<SaveItem>> SaveItemsOf(RE::Actor& actor, std::span<RE::TESObjectARMO* const> armors, const std::vector<RE::TESObjectARMO*>& offered,
		std::span<const std::optional<SaveTick>> ticked = {})
	{
		std::vector<std::optional<SaveItem>> items(armors.size());
		const auto                           actorID = actor.GetFormID();
		const auto                           tickOf = [&ticked](std::size_t i) { return i < ticked.size() ? ticked[i] : std::nullopt; };
		// An NPC's own item Livery put on them as a piece: a copy may take its place (3B).
		Storage::Allowed replaceable;
		if (!actor.IsPlayerRef()) {
			replaceable = [&actor](RE::TESObjectARMO& armor, const RE::ExtraDataList*) { return Assignments::WearsOwnPiece(actor, armor.GetFormID()); };
		}
		// The armor whose tick is the player's is looked for in their inventory alone (none here).
		std::vector<RE::TESObjectARMO*>                 ownArmors(armors.begin(), armors.end());
		std::vector<std::optional<Storage::WantedItem>> ownItems(armors.size());
		for (std::size_t i = 0; i < armors.size(); ++i) {
			if (const auto tick = tickOf(i); tick && tick->handed) {
				ownItems[i] = Storage::WantedItem{ .item = tick->wanted.item, .worn = true };
			} else if (tick && tick->player) {
				ownArmors[i] = nullptr;
			} else if (tick) {
				ownItems[i] = tick->wanted;
			}
		}
		const auto                                      own = Storage::SavedItems(actor, ownArmors, false, SavableFor(actorID), replaceable, ownItems);
		const bool                                      manages = ManagesTheirItems(actor);
		std::vector<RE::TESObjectARMO*>                 given;  // the player's, for the rows the NPC carries none of
		std::vector<std::optional<Storage::WantedItem>> givenItems;
		std::vector<std::size_t>                        givenAt;
		for (std::size_t i = 0; i < armors.size(); ++i) {
			const auto tick = tickOf(i);
			if (own[i]) {
				items[i] = SaveItem{ actorID, *own[i] };
				if (!manages) {
					items[i]->saved.move = StorageRules::SaveMove::kNone;  // still designated by its values
				}
			} else if (tick ? tick->player : std::ranges::find(offered, armors[i]) != offered.end()) {
				given.push_back(armors[i]);
				givenItems.push_back(tick ? std::optional{ tick->wanted } : std::nullopt);
				givenAt.push_back(i);
			}
		}
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (given.empty() || !player || actor.IsPlayerRef()) {
			return items;
		}
		const auto playerID = player->GetFormID();
		const auto theirs = Storage::SavedItems(*player, given, true, SavableFor(playerID), {}, givenItems);
		for (std::size_t i = 0; i < given.size(); ++i) {
			if (theirs[i]) {
				items[givenAt[i]] = SaveItem{ playerID, *theirs[i] };
			}
		}
		return items;
	}

	// Piece::storage of each of `armors` now; empty where a save stores nothing (StoresAtSave).
	// Contract: as SaveItemsOf's; `armors` matches the window's Request::pieces index for index.
	std::vector<CaptureWindow::PieceStorage> PieceStorageNow(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors, const std::vector<RE::TESObjectARMO*>& offered)
	{
		std::vector<CaptureWindow::PieceStorage> storage;
		if (!StoresAtSave(actor)) {
			return storage;
		}
		const auto items = SaveItemsOf(actor, armors, offered);
		storage.reserve(items.size());
		for (std::size_t i = 0; i < items.size(); ++i) {
			const auto& item = items[i];
			const bool  stores = item && StorageRules::Moves(item->saved.move) && !KeptFromStorage(*item, armors[i], {});
			storage.push_back({ .stores = stores, .move = stores ? item->saved.move : StorageRules::SaveMove::kNone, .item = item ? std::optional{ item->saved.item } : std::nullopt });
		}
		return storage;
	}

	// --- The last save's stored items (docs/wardrobe-storage.md §6.2) -----------

	// An item the window's last save that stored one put into the storage, those alike from one
	// owner once.
	struct LoggedItem
	{
		Storage::Identity identity;
		RE::FormID        owner = 0;  // the player, or the NPC whose item it was
		std::size_t       count = 1;
		std::string       name;  // as its row shows it, without the count (LogStored)
	};

	// Contract: game thread. g_storeLog is replaced only by a save that stored an item
	// (LogStored); its counts only go down after (StoreLogNow, RetrieveRows); it is cleared as the
	// window closes (OnWindowClosed). g_storeLogShown is the rows as last handed to the window,
	// index for index, so Retrieve finds their items.
	std::vector<LoggedItem> g_storeLog;
	std::string             g_storeLogNpc;          // whose the NPC's items in it were, by name
	bool                    g_storeLogNew = false;  // replaced since the window last got it (the kept line too)
	// A save kept a worn item on loan since the window last got the lists: it goes into the storage
	// at the next outfit change, so the storage is explained as after a save that stored one.
	bool                    g_keptOnLoanNew = false;
	std::vector<LoggedItem> g_storeLogShown;
	// The player's items the plain limit kept from the last save or Store that kept one, named as
	// the HUD named each (LogKept); cleared as a save stores an item (LogStored) and as the window
	// closes. The window shows them only while the log lists nothing (docs/wardrobe-storage.md §6.2).
	std::vector<std::string> g_keptLog;

	// The items a save stored (`stored`, from `actor`'s window) become the log, those alike from
	// one owner merged, the player's first; nothing changes for none.
	// Contract: game thread.
	void LogStored(RE::Actor& actor, const std::vector<LoggedItem>& stored)
	{
		if (stored.empty()) {
			return;
		}
		std::vector<LoggedItem> log;
		for (const auto& item : stored) {
			const auto same = std::ranges::find_if(log, [&item](const LoggedItem& logged) {
				return logged.owner == item.owner && StorageRules::SameItem(logged.identity, item.identity);
			});
			if (same != log.end()) {
				same->count += item.count;
			} else {
				log.push_back(item);
			}
		}
		const auto* player = RE::PlayerCharacter::GetSingleton();
		const auto  playerID = player ? player->GetFormID() : RE::FormID{ 0 };
		for (auto& item : log) {
			const auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(item.identity.item);
			item.name = !item.identity.name.empty() ? item.identity.name : (armor ? DisplayName(*armor) : std::string{});
		}
		std::ranges::stable_sort(log, [playerID](const LoggedItem& left, const LoggedItem& right) {
			return std::pair{ left.owner != playerID, left.name } < std::pair{ right.owner != playerID, right.name };
		});
		const char* name = actor.GetName();
		g_storeLogNpc = actor.IsPlayerRef() ? std::string{} : std::string{ name && *name ? name : Strings::Get(Strings::Text::kNpc) };
		g_storeLog = std::move(log);
		g_keptLog.clear();
		g_storeLogNew = true;
	}

	// The names of the player's items the plain limit kept (`kept`) become the kept line's;
	// nothing changes for none.
	// Contract: game thread.
	void LogKept(std::vector<std::string> kept)
	{
		if (kept.empty()) {
			return;
		}
		g_keptLog = std::move(kept);
		g_storeLogNew = true;
	}

	// The log as the window lists it: each item's count cut to what the storage still holds of
	// it, those alike shared out in the log's order, and the items with none left dropped for good
	// (an item lent and returned later does not come back to it). Fills g_storeLogShown. The kept
	// line's items go with it, those named alike once with their count.
	// Contract: game thread.
	CaptureWindow::StoreLog StoreLogNow()
	{
		CaptureWindow::StoreLog shown;
		g_storeLogShown.clear();
		shown.keptCount = g_keptLog.size();
		for (auto it = g_keptLog.begin(); it != g_keptLog.end(); ++it) {
			if (std::find(g_keptLog.begin(), it, *it) == it) {
				const auto count = std::count(it, g_keptLog.end(), *it);
				shown.kept.push_back(count > 1 ? Strings::Format(Strings::Text::kStoredItemCount, *it, count) : *it);
			}
		}
		if (g_storeLog.empty()) {
			return shown;
		}
		auto        stored = Storage::Stored();
		const auto* player = RE::PlayerCharacter::GetSingleton();
		for (auto& logged : g_storeLog) {
			const auto found = std::ranges::find_if(stored, [&logged](const Storage::Item& item) {
				return item.armor && StorageRules::SameItem(item.identity, logged.identity);
			});
			logged.count = found == stored.end() ? 0 : (std::min)(logged.count, found->count);
			if (logged.count == 0) {
				continue;
			}
			found->count -= logged.count;
			auto piece = MakePiece(*found->armor, CaptureWindow::PieceGroup::kCarried, false, CopyMarks{ found->enchantment, logged.identity.health });
			piece.name = logged.count > 1 ? Strings::Format(Strings::Text::kStoredItemCount, logged.name, logged.count) : logged.name;
			const bool fromPlayer = player && logged.owner == player->GetFormID();
			shown.items.push_back({ .piece = std::move(piece), .fromPlayer = fromPlayer, .count = logged.count, .lendable = logged.identity.enchantment == 0 });
			g_storeLogShown.push_back(logged);
		}
		std::erase_if(g_storeLog, [](const LoggedItem& logged) { return logged.count == 0; });
		if (std::ranges::any_of(shown.items, [](const CaptureWindow::StorageItem& item) { return !item.fromPlayer; })) {
			shown.npcName = g_storeLogNpc;
		}
		return shown;
	}

	// One saved item's move (KeepSavedItems): an NPC's plain piece Livery put on them goes into
	// the storage and a copy takes its place (Assignments::StoreWornPiece); any other is
	// Storage::KeepSaved's. Returns whether it took.
	// Contract: as SaveItemsOf's.
	bool KeepSavedItem(const SaveItem& item)
	{
		auto* owner = RE::TESForm::LookupByID<RE::Actor>(item.owner);
		if (!owner) {
			return false;
		}
		if (item.saved.move == StorageRules::SaveMove::kReplace) {
			return Assignments::StoreWornPiece(*owner, item.saved.item.item, [&] { return Storage::StoreReplaced(*owner, item.saved.item, SavableFor(item.owner)); });
		}
		return Storage::KeepSaved(*owner, item.saved, SavableFor(item.owner));
	}

	// Each item of `saved` goes into the storage, or the one worn stays on loan, or for an NPC's
	// plain piece is replaced by a copy (KeepSavedItem), as asked again now, but those the save
	// keeps from the storage (KeptFromStorage, `given`). Those that went into the storage (stored,
	// or replaced by a copy; not those kept on loan) become the window's log (LogStored), and a HUD
	// message tells how many; one of the player's the plain limit refuses stays with them, each
	// told on the HUD (docs/wardrobe-storage.md §3) and on the window's kept line (LogKept), an
	// NPC's silently, as does a plain one an NPC wears that no copy may replace
	// (Storage::KeepSaved). Returns the window's error for those that did not go in otherwise (""
	// for none).
	// Contract: as SaveItemsOf's.
	std::string KeepSavedItems(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& saved, const std::vector<RE::TESObjectARMO*>& offered,
		std::span<RE::TESObjectARMO* const> given, std::span<const std::optional<SaveTick>> ticked)
	{
		using StorageRules::SaveMove;
		const auto               items = SaveItemsOf(actor, saved, offered, ticked);
		const auto*              player = RE::PlayerCharacter::GetSingleton();
		const auto               playerID = player ? player->GetFormID() : RE::FormID{ 0 };
		std::vector<LoggedItem>  stored;
		std::vector<std::string> kept;
		std::string              failed;
		for (std::size_t i = 0; i < items.size(); ++i) {
			if (!items[i] || items[i]->saved.move == SaveMove::kNone || KeptFromStorage(*items[i], saved[i], given)) {
				continue;
			}
			const auto& item = *items[i];
			if (item.saved.move == SaveMove::kRefused) {
				if (item.owner == playerID) {
					kept.push_back(DisplayName(*saved[i]));
					Notify(Strings::Format(Strings::Text::kHudPlainKept, kept.back()));
				}
				continue;
			}
			if (item.saved.move == SaveMove::kKeepOnLoan && item.owner != playerID && StorageRules::IsPlain(item.saved.item)) {
				continue;  // theirs, unmanaged: no plain item is on loan to an NPC
			}
			if (!KeepSavedItem(*items[i])) {
				failed += (failed.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + DisplayName(*saved[i]);
			} else if (items[i]->saved.move != StorageRules::SaveMove::kKeepOnLoan) {
				stored.push_back({ .identity = items[i]->saved.item, .owner = items[i]->owner });
			} else {
				g_keptOnLoanNew = true;
			}
		}
		if (!stored.empty()) {
			Notify(Strings::Format(stored.size() == 1 ? Strings::Text::kHudStoredOne : Strings::Text::kHudStored, stored.size()));
		}
		LogStored(actor, stored);
		LogKept(std::move(kept));
		return failed.empty() ? std::string{} : Strings::Format(Strings::Text::kCouldNotStore, failed);
	}

	// What library outfit `outfit` designates for each of `armor` now (Storage::Designated).
	std::vector<std::optional<StorageRules::Identity>> DesignatedItems(std::uint32_t outfit, std::span<const RE::FormID> armor)
	{
		std::vector<std::optional<StorageRules::Identity>> items;
		for (const auto id : armor) {
			items.push_back(Storage::Designated(outfit, id));
		}
		return items;
	}

	// The armor of `armor` whose designated item differs in `before` and `after` (DesignatedItems
	// of it).
	std::vector<RE::FormID> DesignationsChanged(std::span<const RE::FormID> armor, const std::vector<std::optional<StorageRules::Identity>>& before,
		const std::vector<std::optional<StorageRules::Identity>>& after)
	{
		std::vector<RE::FormID> changed;
		for (std::size_t i = 0; i < armor.size(); ++i) {
			if (after[i].has_value() != before[i].has_value() || (after[i] && !StorageRules::Designates(*after[i], *before[i]))) {
				changed.push_back(armor[i]);
			}
		}
		return changed;
	}

	// The pieces an update stores and designates (docs/wardrobe-storage.md §4.1), as the Edit page's
	// Done does: of `saved`, the armor the outfit did not hold (`before`, its loaded pieces before
	// the write) and the pieces whose item the user chose again on the Update Outfit popup
	// (`redesignate`). A tick made earlier and a difference in tempering alone change nothing.
	std::vector<RE::TESObjectARMO*> ChangedPieces(const std::vector<RE::TESObjectARMO*>& saved, const std::vector<RE::TESObjectARMO*>& before,
		std::span<const std::uint32_t> redesignate)
	{
		std::vector<RE::TESObjectARMO*> changed;
		std::ranges::copy_if(saved, std::back_inserter(changed), [&](const RE::TESObjectARMO* armor) {
			return std::ranges::find(before, armor) == before.end() || std::ranges::find(redesignate, armor->GetFormID()) != redesignate.end();
		});
		return changed;
	}

	// The outfit's loaded pieces before a write of it, for ChangedPieces; empty for none.
	std::vector<RE::TESObjectARMO*> LoadedPiecesOf(std::uint32_t outfit)
	{
		const auto* stored = outfit != 0 ? Library::Find(outfit) : nullptr;
		return stored ? Library::LoadedPieces(*stored) : std::vector<RE::TESObjectARMO*>{};
	}

	// The player's items a save's dressing would hand to follower `actor` (`given` and
	// `givenItems`, as MovePlayerPieces takes them) that the plain limit refuses, of armor of
	// `saved`: each leaves the hand-over, so the dressing gives them what it gives a follower for
	// that armor (one of their own, else a copy; docs/wardrobe-storage.md §3), and is returned with
	// the values of the item, which stays with the player.
	// Contract: as SaveItemsOf's; `givenItems` is one per `given`, or empty.
	std::vector<std::pair<RE::TESObjectARMO*, StorageRules::Identity>> HoldBackPlain(std::span<RE::TESObjectARMO* const> saved, std::vector<RE::TESObjectARMO*>& given,
		std::vector<std::optional<StorageRules::Identity>>& givenItems)
	{
		std::vector<std::pair<RE::TESObjectARMO*, StorageRules::Identity>> held;
		auto*                                                              player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return held;
		}
		for (std::size_t i = given.size(); i-- > 0;) {
			auto* armor = given[i];
			if (std::ranges::find(saved, armor) == saved.end()) {
				continue;
			}
			const std::optional<Storage::WantedItem> wanted = i < givenItems.size() && givenItems[i] ? std::optional{ Storage::WantedItem{ .item = *givenItems[i] } } : std::nullopt;
			const auto                               found = Storage::SavedItems(*player, std::span{ &armor, 1 }, true, SavableFor(player->GetFormID()), {}, std::span{ &wanted, 1 });
			if (!found[0] || found[0]->move != StorageRules::SaveMove::kRefused) {
				continue;
			}
			held.emplace_back(armor, found[0]->item);
			given.erase(given.begin() + static_cast<std::ptrdiff_t>(i));
			if (i < givenItems.size()) {
				givenItems.erase(givenItems.begin() + static_cast<std::ptrdiff_t>(i));
			}
		}
		return held;
	}

	// A save's storing around the dressing it makes (`dress`; empty for none), with StoresAtSave as
	// it is before that dressing: the designations the user gave up on the window's popup or
	// changed on the Edit page (`redesignate`, the armor; SaveRequest::redesignate,
	// EditDone::redesignate) go first (Storage::Undesignate), then the player-enchanted items of
	// `saved` (library outfit `outfit`'s pieces the save stores: every one a Create saves, an
	// update's changes alone, ChangedPieces) are designated for it where it has none
	// (Storage::Designate), so the dressing wears them; after it, each item goes into the storage
	// or stays on loan (KeepSavedItems), but those KeptFromStorage keeps out (`given`: the armor
	// the dressing hands from the player to the NPC, `givenItems` the item of each, as the dressing
	// reads them). An item of the player's the plain limit refuses is first taken out of that
	// hand-over to a follower, so it stays with the player (HoldBackPlain). `items`: the real items
	// the Dress page or the Edit page ticked (SaveRequest::items, EditDone::items,
	// DressTicks::items), which stand for their armor: one carried is taken from its owner alone,
	// worn or not as ticked; a stored one stays where it is (docs/wardrobe-storage.md §4.1).
	// Returns the window's error for those that did not.
	// Contract: game thread, no preview on (Storage's contract); `outfit` was written; `dress`
	// reads `given` and `givenItems` as they are when it runs.
	std::string StoreAtSave(RE::Actor& actor, std::uint32_t outfit, const std::vector<RE::TESObjectARMO*>& saved, const std::vector<RE::TESObjectARMO*>& offered,
		std::vector<RE::TESObjectARMO*>& given, std::vector<std::optional<StorageRules::Identity>>& givenItems, const std::function<void()>& dress,
		std::span<const std::uint32_t> redesignate, const std::vector<CaptureWindow::TickedItem>& items)
	{
		const bool stores = outfit != 0 && StoresAtSave(actor);
		const bool handsOver = stores && dress && !actor.IsPlayerRef() && ManagesTheirItems(actor) &&
		                       Settings::PlayerEquipmentMode() != Settings::PlayerEquipment::kInventoryOnly;
		const auto heldBack = handsOver ? HoldBackPlain(saved, given, givenItems) : std::vector<std::pair<RE::TESObjectARMO*, StorageRules::Identity>>{};
		// The item ticked for each saved piece: its values, which it is designated by, and as a
		// save takes it (SaveTick). One ticked in the storage (Stored Items, or on loan to an NPC)
		// stays where it is: the piece stores and keeps on loan nothing (`kept` leaves it out). One
		// held back from the hand-over is looked for in the player's inventory.
		std::vector<std::optional<StorageRules::Identity>> values(saved.size());
		std::vector<std::optional<SaveTick>>               ticked(saved.size());
		std::vector<RE::TESObjectARMO*>                    kept;
		std::vector<std::optional<SaveTick>>               keptTicks;
		for (std::size_t i = 0; i < saved.size(); ++i) {
			const auto armor = saved[i]->GetFormID();
			const auto found = std::ranges::find_if(items, [armor](const CaptureWindow::TickedItem& item) { return item.item.item == armor; });
			const bool inStorage = found != items.end() && found->place == CaptureWindow::ItemPlace::kStorage;
			const auto held = std::ranges::find(heldBack, saved[i], [](const auto& entry) { return entry.first; });
			if (found != items.end()) {
				values[i] = found->item;
			}
			if (held != heldBack.end()) {
				ticked[i] = SaveTick{ .wanted = { .item = held->second }, .player = true };
			} else if (found != items.end() && !inStorage) {
				ticked[i] = SaveTick{ .wanted = { .item = found->item, .worn = found->worn }, .player = found->place == CaptureWindow::ItemPlace::kPlayer };
			}
			if (!inStorage) {
				kept.push_back(saved[i]);
				keptTicks.push_back(ticked[i]);
				// Read after the dressing, which hands the player's item to the actor.
				if (auto& tick = keptTicks.back(); tick && tick->player && dress && std::ranges::find(given, saved[i]) != given.end()) {
					tick->handed = true;
				}
			}
		}
		if (stores) {
			if (!redesignate.empty()) {
				Storage::Undesignate(outfit, redesignate);
			}
			std::vector<StorageRules::Designation> designations;
			const auto                             found = SaveItemsOf(actor, saved, offered, ticked);
			for (std::size_t i = 0; i < saved.size(); ++i) {
				const auto item = values[i] ? values[i] : (found[i] ? std::optional{ found[i]->saved.item } : std::nullopt);
				if (item && item->enchantment != 0) {
					designations.push_back({ outfit, *item });
				}
			}
			Storage::Designate(designations);
		}
		if (dress) {
			dress();
		}
		return stores ? KeepSavedItems(actor, kept, offered, given, keptTicks) : std::string{};
	}

	// --- The Dress page's items (docs/wardrobe-storage.md §8.3) ----------------

	// The real items of one inventory as the Dress page lists them, those alike once (AddHeld):
	// their values, whether the owner wears them, whether they are a favorite, whether they stand
	// for loans to the owner (MarkLoans) and whether they are copies Livery added to the owner, and
	// how many.
	struct HeldItem
	{
		RE::TESObjectARMO*     armor = nullptr;
		StorageRules::Identity item;
		bool                   worn = false;
		bool                   favorite = false;
		bool                   onLoan = false;
		bool                   copy = false;
		std::size_t            count = 1;
	};

	void AddHeld(std::vector<HeldItem>& items, HeldItem&& item)
	{
		const auto same = std::ranges::find_if(items, [&item](const HeldItem& listed) {
			return listed.armor == item.armor && listed.worn == item.worn && listed.favorite == item.favorite && listed.copy == item.copy &&
			       StorageRules::SameItem(listed.item, item.item);
		});
		if (same != items.end()) {
			same->count += item.count;
		} else {
			items.push_back(std::move(item));
		}
	}

	// Marks as on loan to `owner` as many of `items`, theirs, as they have loans with their values,
	// the worn ones first (StorageRules::LentCounts), `unlistedWorn` (worn items `items` leaves
	// out) counted among them; a row only partly on loan becomes two, the marked part first. A
	// copy Livery added to them is never the item lent.
	void MarkLoans(std::vector<HeldItem>& items, const std::vector<HeldItem>& unlistedWorn, RE::FormID owner)
	{
		std::vector<StorageRules::Identity> loans;
		for (auto& loan : Storage::Loans()) {
			if (loan.actor == owner) {
				loans.push_back(std::move(loan.item));
			}
		}
		if (loans.empty()) {
			return;
		}
		std::vector<StorageRules::Held> held;
		held.reserve(items.size() + unlistedWorn.size());
		for (const auto* list : { &std::as_const(items), &unlistedWorn }) {
			for (const auto& item : *list) {
				held.push_back({ .item = item.item, .worn = item.worn, .count = item.copy ? 0 : item.count });
			}
		}
		const auto            lent = StorageRules::LentCounts(held, loans);
		std::vector<HeldItem> marked;
		marked.reserve(items.size());
		for (std::size_t i = 0; i < items.size(); ++i) {
			if (lent[i] > 0) {
				auto part = items[i];
				part.onLoan = true;
				part.count = lent[i];
				marked.push_back(std::move(part));
			}
			if (items[i].count > lent[i]) {
				items[i].count -= lent[i];
				marked.push_back(std::move(items[i]));
			}
		}
		items = std::move(marked);
	}

	// The items `owner` holds of the armor of `armors`, made in a plugin (armor created in game is
	// left to its piece's own row). The window's actor (`player` false): as CollectArmor lists their
	// armor, their own outfit copies only while worn and non-playable armor only as a worn outfit
	// item, a copy Livery added to them marked so. The player in an NPC's window: as Player's
	// Inventory offers their armor
	// (OfferedPlayerArmor), no quest item, no copy Livery added, a favorite only with
	// ProtectFavorites off and a worn item only with ShowPlayerWornPieces on. Loans marked by count
	// (MarkLoans), never on every item with their values.
	// Contract: game thread; no preview on them, which dresses through the inventory.
	std::vector<HeldItem> HeldItemsOf(RE::Actor& owner, bool player, const std::vector<RE::TESObjectARMO*>& armors)
	{
		std::vector<HeldItem> items;
		const auto*           base = owner.GetActorBase();
		const auto            outfit = !player && base && base->defaultOutfit ? base->defaultOutfit->GetFormID() : 0;
		const auto            copies = Assignments::AddedCopiesOf(owner.GetFormID());
		const bool            showWorn = !player || Settings::ShowPlayerWornPieces();
		const bool            protectFavorites = player && Settings::ProtectFavorites();
		std::vector<HeldItem> unlistedWorn;  // MarkLoans: a loan stands for these first
		const auto            inventory = owner.GetInventory([](RE::TESBoundObject& item) { return item.IsArmor(); });
		for (const auto& [object, itemData] : inventory) {
			const auto& [count, entry] = itemData;
			auto* armor = object->As<RE::TESObjectARMO>();
			if (count <= 0 || !armor || armor->IsDynamicForm() || std::ranges::find(armors, armor) == armors.end() || (player && entry && entry->IsQuestObject())) {
				continue;
			}
			const bool   nonPlayable = (armor->formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) != 0;
			std::int32_t listed = 0;  // items on extra lists
			if (entry && entry->extraLists) {
				for (auto* extra : *entry->extraLists) {
					if (!extra) {
						continue;
					}
					listed += extra->GetCount();
					const bool  worn = extra->GetWorn();
					const auto* mark = extra->GetByType<RE::ExtraOutfitItem>();
					const bool  favorite = extra->HasType<RE::ExtraHotkey>();
					const bool  copy = Dressing::IsAddedCopy(*armor, extra, copies);
					if ((worn && !showWorn) || (!worn && mark && outfit != 0 && mark->id == outfit) || (nonPlayable && !(worn && mark)) || (player && copy) ||
						(favorite && protectFavorites)) {
						if (worn && !copy) {
							AddHeld(unlistedWorn, { .armor = armor, .item = Storage::IdentityOf(*armor, extra), .worn = true, .count = static_cast<std::size_t>(extra->GetCount()) });
						}
						continue;
					}
					AddHeld(items, { .armor = armor,
									   .item = Storage::IdentityOf(*armor, extra),
									   .worn = worn,
									   .favorite = favorite,
									   .copy = copy,
									   .count = static_cast<std::size_t>(extra->GetCount()) });
				}
			}
			if (count > listed && !nonPlayable) {
				AddHeld(items, { .armor = armor, .item = Storage::IdentityOf(*armor, nullptr), .count = static_cast<std::size_t>(count - listed) });
			}
		}
		MarkLoans(items, unlistedWorn, owner.GetFormID());
		return items;
	}

	// An item row of `armor` (CaptureWindow::PieceItem) for `count` items with the values `item`
	// in `place`: the name the player gave it, else the armor's, the count after it for two or
	// more, its enchantment's mark (the player's, else the armor's own) and its tempering's.
	CaptureWindow::PieceItem MakePieceItem(RE::TESObjectARMO& armor, const StorageRules::Identity& item, std::size_t count, CaptureWindow::ItemPlace place)
	{
		CaptureWindow::PieceItem row{ .item = item, .place = place };
		const auto               name = item.name.empty() ? DisplayName(armor) : item.name;
		row.name = count > 1 ? Strings::Format(Strings::Text::kStoredItemCount, name, count) : name;
		row.enchantment = EnchantmentText(item.enchantment != 0 ? RE::TESForm::LookupByID<RE::EnchantmentItem>(item.enchantment) : armor.formEnchanting, item.enchantment != 0);
		row.temper = TemperText(armor, item.health);
		return row;
	}

	// Whether item `left` comes before `right` as the one a piece's row stands for: by `rule` (the
	// order a dressing of the outfit they wear picks by), else as Dressing ranks the items of other
	// armor, a player enchantment first, then the most tempered.
	bool RanksBefore(const StorageRules::Identity& left, const StorageRules::Identity& right, const StorageRules::PieceRule* rule)
	{
		if (rule) {
			const auto leftRank = StorageRules::RankFor(left, *rule);
			const auto rightRank = StorageRules::RankFor(right, *rule);
			return leftRank && (!rightRank || StorageRules::Outranks(*leftRank, *rightRank));
		}
		if ((left.enchantment != 0) != (right.enchantment != 0)) {
			return left.enchantment != 0;
		}
		return left.health > right.health && !StorageRules::SameHealth(left.health, right.health);
	}

	// The index in `held` of the item a piece's own row stands for (CaptureWindow::PieceItem::primary)
	// among the window's actor's items (`player` false): the one they wear, else the one a dressing
	// picks (RanksBefore; none when `rule` wears none of them); among the player's: the one they
	// would hand over, an unworn one first. nullopt for none.
	std::optional<std::size_t> PrimaryOf(const std::vector<HeldItem>& held, bool player, const StorageRules::PieceRule* rule)
	{
		std::optional<std::size_t> primary;
		for (std::size_t i = 0; i < held.size(); ++i) {
			if (!player && held[i].worn) {
				return i;
			}
			if (!player && rule && !StorageRules::RankFor(held[i].item, *rule)) {
				continue;
			}
			const auto& best = primary ? held[*primary] : held[i];
			const bool  better = player && best.worn != held[i].worn ? !held[i].worn : RanksBefore(held[i].item, best.item, player ? nullptr : rule);
			if (!primary || better) {
				primary = i;
			}
		}
		return primary;
	}

	// Why the window's actor never borrows from the storage (docs/wardrobe-storage.md §8.1), which
	// greys the Stored Items rows: the player with Inventory only, a group's member, an NPC who is
	// no follower; "" when they may.
	std::string StorageRefusal(RE::Actor& target)
	{
		if (target.IsPlayerRef()) {
			return Settings::PlayerEquipmentMode() == Settings::PlayerEquipment::kInventoryOnly ? Strings::Get(Strings::Text::kNotWithInventoryOnly) : std::string{};
		}
		if (const auto groups = Assignments::MemberGroups(target.GetFormID()); groups && !groups->empty()) {
			return Strings::Get(Strings::Text::kNotForGroupMembers);
		}
		return target.IsPlayerTeammate() ? std::string{} : Strings::Get(Strings::Text::kOnlyFollowersTake);
	}

	// Whether a dressing of `actor` borrows from the storage (Assignments' MayBorrow, as the window
	// reads it: CaptureWindow::Request::borrowsStored): the player unless they dress from their
	// inventory only, a follower now in no group on whom the hotkey gives Full management.
	bool BorrowsStored(RE::Actor& actor)
	{
		if (actor.IsPlayerRef()) {
			return Settings::PlayerEquipmentMode() != Settings::PlayerEquipment::kInventoryOnly;
		}
		const auto groups = Assignments::MemberGroups(actor.GetFormID());
		return (!groups || groups->empty()) && actor.IsPlayerTeammate() && HasFullManagement(actor);
	}

	// What a save does with each of `items`' rows of the window's actor's or the player's (their
	// place's), as PieceStorageNow reads a piece's: nothing where a save stores nothing
	// (StoresAtSave).
	// Contract: as SaveItemsOf's; `armors` matches `items` index for index.
	void SetItemsStorage(RE::Actor& target, std::vector<std::vector<CaptureWindow::PieceItem>>& items, const std::vector<RE::TESObjectARMO*>& armors)
	{
		using Place = CaptureWindow::ItemPlace;
		if (!StoresAtSave(target)) {
			return;
		}
		auto* player = RE::PlayerCharacter::GetSingleton();
		for (const auto place : { Place::kTarget, Place::kPlayer }) {
			auto* owner = place == Place::kTarget ? &target : (target.IsPlayerRef() ? nullptr : player);
			if (!owner) {
				continue;
			}
			std::vector<RE::TESObjectARMO*>                 armor;
			std::vector<std::optional<Storage::WantedItem>> wanted;
			std::vector<CaptureWindow::PieceItem*>          rows;
			for (std::size_t i = 0; i < items.size(); ++i) {
				for (auto& row : items[i]) {
					if (row.place == place) {
						armor.push_back(armors[i]);
						wanted.emplace_back(Storage::WantedItem{ .item = row.item, .worn = row.worn });
						rows.push_back(&row);
					}
				}
			}
			if (rows.empty()) {
				continue;
			}
			Storage::Allowed replaceable;
			if (place == Place::kTarget && !target.IsPlayerRef()) {
				replaceable = [&target](RE::TESObjectARMO& a_armor, const RE::ExtraDataList*) { return Assignments::WearsOwnPiece(target, a_armor.GetFormID()); };
			}
			const auto ownerID = owner->GetFormID();
			const auto saved = Storage::SavedItems(*owner, armor, place == Place::kPlayer, SavableFor(ownerID), replaceable, wanted);
			const bool manages = place == Place::kPlayer || ManagesTheirItems(target);  // as SaveItemsOf
			for (std::size_t k = 0; k < rows.size(); ++k) {
				const bool stores = manages && saved[k] && StorageRules::Moves(saved[k]->move) && !KeptFromStorage({ ownerID, *saved[k] }, armor[k], {});
				rows[k]->storage = { .stores = stores, .move = stores ? saved[k]->move : StorageRules::SaveMove::kNone, .item = rows[k]->item };
			}
		}
	}

	// Why the storage never lends item `item` to the window's actor `target` although they borrow:
	// a plain one to an NPC, who wears a copy instead (StorageRules::MayLend); "" for none.
	std::string PlainRefusal(RE::Actor& target, const StorageRules::Identity& item)
	{
		return StorageRules::MayLend(item, target.IsPlayerRef()) ? std::string{} : Strings::Get(Strings::Text::kFollowersWearCopy);
	}

	// The Stored Items rows of each of `armors`, after `items`' others: the stored items
	// (Storage::Stored), greyed with `refusal` while the window's actor never borrows (StorageRefusal),
	// but for an NPC a plain one, which stays tickable for a copy (PieceItem::copyOnly; no lend ever
	// takes it, PlainRefusal), then those on loan to anyone else
	// (Storage::Loans), those alike with one borrower once, with who has them (`Worn by {0}.`,
	// `Held by {0}.`): an NPC's whose 3D is loaded may be ticked for a window's actor who borrows
	// (BorrowsStored; docs/wardrobe-storage.md §8.3) when it is no plain one for an NPC, taken from
	// them as the ticks go on (RecallTicked); any other is greyed, with `refusal` alone while the
	// window's actor never borrows, as a stored one, else with `Not available until they are
	// nearby.` for an NPC whose 3D is not loaded, else with the reason the window's actor may not
	// have it. In the window of an NPC who borrows, and for a plain one in that of an NPC who never
	// does, such a row is greyed on the Edit page alone: the Dress page ticks it for a copy
	// (PieceItem::copyOnly, `A copy will be worn instead.` after who has it) and shows the person
	// mark (PieceItem::holder).
	void AddStoredItems(std::vector<std::vector<CaptureWindow::PieceItem>>& items, RE::Actor& target, const std::vector<RE::TESObjectARMO*>& armors)
	{
		using Place = CaptureWindow::ItemPlace;
		const auto indexOf = [&armors](const RE::TESObjectARMO* armor) -> std::optional<std::size_t> {
			const auto found = std::ranges::find(armors, armor);
			return found != armors.end() ? std::optional{ static_cast<std::size_t>(found - armors.begin()) } : std::nullopt;
		};
		const auto refusal = StorageRefusal(target);
		// What an NPC's dressing leaves for the player's outfits (docs/wardrobe-storage.md §8.8).
		const auto keep = !target.IsPlayerRef() && refusal.empty() ? Assignments::KeepForPlayer() : Storage::Keep{};
		for (const auto& stored : Storage::Stored()) {
			if (const auto index = stored.armor ? indexOf(stored.armor) : std::nullopt) {
				auto row = MakePieceItem(*stored.armor, stored.identity, stored.count, Place::kStorage);
				row.stored = true;
				// A tick on it dresses an NPC in a copy (Lend refuses it, Dressing adds one), whether
				// they borrow or not; nothing leaves the storage, so nothing is kept for the player.
				if (!PlainRefusal(target, stored.identity).empty()) {
					row.copyOnly = Strings::Get(refusal.empty() ? Strings::Text::kFollowersWearCopy : Strings::Text::kCopyInstead);
				} else {
					row.unavailable = refusal;
				}
				if (row.unavailable.empty() && row.copyOnly.empty() && Storage::KeptForPlayer(keep, stored.identity)) {
					row.kept = std::format("{}\n{}", Strings::Get(Strings::Text::kReservedForYou), Strings::Get(Strings::Text::kFollowersWontEquip));
				}
				row.storage.item = stored.identity;
				items[*index].push_back(std::move(row));
			}
		}
		struct Lent
		{
			std::size_t            index = 0;
			RE::FormID             actor = 0;
			StorageRules::Identity item;
			bool                   worn = false;
			std::size_t            count = 1;
		};
		std::vector<Lent> lent;
		for (const auto& loan : Storage::Loans()) {
			auto*      armor = loan.actor != target.GetFormID() ? RE::TESForm::LookupByID<RE::TESObjectARMO>(loan.item.item) : nullptr;
			const auto index = armor ? indexOf(armor) : std::nullopt;
			if (!index) {
				continue;
			}
			auto*      borrower = RE::TESForm::LookupByID<RE::Actor>(loan.actor);
			const bool worn = borrower && WearsItem(*borrower, *armor, loan.item);
			const auto same = std::ranges::find_if(lent, [&](const Lent& listed) {
				return listed.index == *index && listed.actor == loan.actor && listed.worn == worn && StorageRules::SameItem(listed.item, loan.item);
			});
			if (same != lent.end()) {
				++same->count;
			} else {
				lent.push_back({ .index = *index, .actor = loan.actor, .item = loan.item, .worn = worn });
			}
		}
		const bool borrows = refusal.empty() && BorrowsStored(target);
		for (const auto& entry : lent) {
			auto       row = MakePieceItem(*armors[entry.index], entry.item, entry.count, Place::kStorage);
			auto*      borrower = RE::TESForm::LookupByID<RE::Actor>(entry.actor);
			const bool npc = borrower && !borrower->IsPlayerRef();
			const auto label = ActorLabel(entry.actor);
			auto       why = Strings::Format(entry.worn ? Strings::Text::kWornBy : Strings::Text::kHeldBy, label);
			row.storage.item = entry.item;
			if (npc && !borrower->Is3DLoaded()) {
				why += "\n" + std::string{ Strings::Get(Strings::Text::kNotAvailableUntilNearby) };
			}
			const auto reason = !refusal.empty() ? refusal : PlainRefusal(target, entry.item);
			if (npc && borrower->Is3DLoaded() && !reason.empty()) {
				why += "\n" + reason;
			}
			if (borrows && npc && borrower->Is3DLoaded() && reason.empty()) {
				row.lentTo = entry.actor;
				row.holder = std::move(why);
				row.lentToName = label;
				row.lentWorn = entry.worn;
			} else {
				// An NPC wears a copy for it, the item staying with who has it: one who borrows for
				// any, one who never borrows for a plain one, as for a stored one.
				if (!target.IsPlayerRef() && (refusal.empty() || !PlainRefusal(target, entry.item).empty())) {
					row.copyOnly = std::format("{}\n{}", Strings::Format(entry.worn ? Strings::Text::kWornBy : Strings::Text::kHeldBy, label), Strings::Get(Strings::Text::kCopyInstead));
					row.holder = row.copyOnly;
				}
				row.unavailable = refusal.empty() ? std::move(why) : refusal;
			}
			items[entry.index].push_back(std::move(row));
		}
	}

	// The Dress page's item rows of each of `armors` (CaptureWindow::Piece::items), index for
	// index: the window's actor's items, in an NPC's window then the player's
	// (Settings::ShowPlayerInventory), each piece's primary one first (PrimaryOf; the player's only
	// for a piece listed under Player's Inventory, `groups`, so an outfit's piece they do not
	// carry stays a copy's row), then the Stored Items rows (AddStoredItems).
	// Contract: game thread; no preview on them; `armors` and `groups` match the window's
	// Request::pieces.
	std::vector<std::vector<CaptureWindow::PieceItem>> PieceItemsOf(RE::Actor& target, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<CaptureWindow::PieceGroup>& groups)
	{
		using Place = CaptureWindow::ItemPlace;
		std::vector<std::vector<CaptureWindow::PieceItem>> items(armors.size());
		std::vector<std::vector<HeldItem>>                 theirs(armors.size());
		std::vector<std::vector<HeldItem>>                 players(armors.size());
		const auto                                         sortIn = [&armors](std::vector<std::vector<HeldItem>>& into, std::vector<HeldItem> held) {
			for (auto& item : held) {
				into[static_cast<std::size_t>(std::ranges::find(armors, item.armor) - armors.begin())].push_back(std::move(item));
			}
		};
		sortIn(theirs, HeldItemsOf(target, false, armors));
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (player && !target.IsPlayerRef() && Settings::ShowPlayerInventory()) {
			sortIn(players, HeldItemsOf(*player, true, armors));
		}
		const auto rules = Assignments::RulesNow(target.GetFormID());
		for (std::size_t i = 0; i < armors.size(); ++i) {
			const auto  found = std::ranges::find(rules, armors[i]->GetFormID(), &StorageRules::PieceRule::armor);
			const auto* rule = found != rules.end() ? &*found : nullptr;
			const bool  fromPlayer = theirs[i].empty();
			const auto  primary = fromPlayer && (i >= groups.size() || groups[i] != CaptureWindow::PieceGroup::kPlayer) ? std::nullopt :
			                                                                                                              PrimaryOf(fromPlayer ? players[i] : theirs[i], fromPlayer, rule);
			for (const bool ofPlayer : { false, true }) {
				const auto& held = ofPlayer ? players[i] : theirs[i];
				for (std::size_t k = 0; k < held.size(); ++k) {
					auto row = MakePieceItem(*armors[i], held[k].item, held[k].count, ofPlayer ? Place::kPlayer : Place::kTarget);
					row.worn = !ofPlayer && held[k].worn;
					row.favorite = held[k].favorite;
					if (held[k].onLoan) {
						row.onLoan = Strings::Get(Strings::Text::kFromWardrobe);
					}
					if (held[k].copy) {
						row.copy = Strings::Get(Strings::Text::kProvidedForOutfit);
					}
					row.primary = primary == k && ofPlayer == fromPlayer;
					items[i].insert(row.primary ? items[i].begin() : items[i].end(), std::move(row));
				}
			}
		}
		SetItemsStorage(target, items, armors);
		AddStoredItems(items, target, armors);
		return items;
	}

	// The marks of each of `armors`' rows now, as Open gives them (MakePiece): the copy they carry
	// (`inventory`), else the one the player would hand over (`offered`), else the armor's own
	// enchantment. A dressing may have changed which copy they wear, or lent or returned one.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index.
	void PieceMarksNow(CaptureWindow::ActorPieces& pieces, const std::vector<InventoryArmor>& inventory, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<RE::TESObjectARMO*>& offered)
	{
		auto*      player = RE::PlayerCharacter::GetSingleton();
		const auto playerArmor = player && !offered.empty() ? OfferedPlayerArmor(*player) : std::vector<InventoryArmor>{};
		for (auto* armor : armors) {
			CopyMarks marks{ armor->formEnchanting };
			if (const auto own = std::ranges::find(inventory, armor, &InventoryArmor::armor); own != inventory.end()) {
				marks = own->marks;
			} else if (const auto given = std::ranges::find(playerArmor, armor, &InventoryArmor::armor);
				given != playerArmor.end() && std::ranges::find(offered, armor) != offered.end()) {
				marks = given->marks;
			}
			const bool byPlayer = marks.enchantment && marks.enchantment != armor->formEnchanting;  // as MakePiece tells
			pieces.enchantments.push_back(EnchantmentText(marks.enchantment, byPlayer));
			pieces.playerEnchanted.push_back(byPlayer ? 1 : 0);
			pieces.tempers.push_back(TemperText(*armor, marks.health));
		}
	}

	// The pieces the open window lists (CaptureWindow::ActorPieces) for `choices`, what Livery has
	// on them, and `inventory`, their armor: each piece of `armors` in the group Open would give it
	// (`offered`: the player's armor the window lists; the worn outfit's and layer's unworn pieces
	// under their headings, UnwornOutfitGroup, but those the player neither carries nor borrows
	// while `carriedOnly`, BorrowsOutfitPiece), the worn ones ticked, each marked as Open marks it
	// (PieceMarksNow). Armor they carry that `armors` does not have stays unlisted, since the
	// window's indices are fixed.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index.
	CaptureWindow::ActorPieces ActorPiecesOf(const std::optional<Assignments::Choices>& choices, const std::vector<InventoryArmor>& inventory,
		const std::vector<RE::TESObjectARMO*>& armors, const std::vector<RE::TESObjectARMO*>& offered, bool carriedOnly)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto*                livery = WornLibraryOutfit(choices);
		const auto*                layer = WornLibraryLayer(choices);
		CaptureWindow::ActorPieces pieces{ .groups = std::vector<Group>(armors.size(), Group::kNotCarried) };
		PieceMarksNow(pieces, inventory, armors, offered);
		if (auto base = WornBaseOf(choices); base || WearsRowPieces(choices)) {
			if (base) {
				pieces.outfitName = std::move(base->name);
				pieces.wornOutfit = base->id;
			}
			pieces.wornFor = choices->worn;
		}
		if (layer) {
			pieces.wornLayer = layer->id;
			pieces.layerName = layer->name;
		}
		if (choices && choices->dressed) {
			pieces.wornLayerFor = choices->layerRow;
		}
		for (std::size_t i = 0; i < armors.size(); ++i) {
			const auto own = std::ranges::find(inventory, armors[i], &InventoryArmor::armor);
			const bool carried = own != inventory.end();
			if (!carried) {
				pieces.groups[i] = std::ranges::find(offered, armors[i]) != offered.end() ? Group::kPlayer : Group::kNotCarried;
			} else {
				pieces.groups[i] = OwnPieceGroup(*own, choices, livery, layer);
				if (own->worn) {
					pieces.ticked.push_back(i);
					continue;
				}
			}
			if (const auto group = UnwornOutfitGroup(armors[i], livery, layer); group && (carried || !carriedOnly || BorrowsOutfitPiece(armors[i], livery, layer))) {
				pieces.groups[i] = *group;
			}
		}
		return pieces;
	}

	// The pieces of `armors` Livery keeps off `actor` now with no act of the user's
	// (Assignments::ShieldsKeptOff), ascending, for Piece::keptOff.
	// Contract: game thread; no preview on (it reads what they wear).
	std::vector<std::size_t> KeptOffPieces(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors)
	{
		std::vector<std::size_t> pieces;
		const auto               shields = Assignments::ShieldsKeptOff(actor);
		for (std::size_t i = 0; i < armors.size() && !shields.empty(); ++i) {
			if (std::ranges::find(shields, armors[i]->GetFormID()) != shields.end()) {
				pieces.push_back(i);
			}
		}
		return pieces;
	}

	// The captured actor's pieces as the open window lists them now (ActorPiecesOf), from
	// `inventory`, their armor now, with what a save does with each (PieceStorageNow) and their
	// real items (PieceItemsOf).
	// Contract: as ActorPiecesOf's, and no preview on (it reads their inventory).
	CaptureWindow::ActorPieces CurrentActorPieces(RE::Actor& actor, const std::vector<InventoryArmor>& inventory, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<RE::TESObjectARMO*>& offered)
	{
		auto pieces = ActorPiecesOf(Assignments::ChoicesOf(actor.GetFormID()), inventory, armors, offered, DressesFromCarried(actor));
		pieces.keptOff = KeptOffPieces(actor, armors);
		pieces.storage = PieceStorageNow(actor, armors, offered);
		pieces.items = PieceItemsOf(actor, armors, pieces.groups);
		return pieces;
	}

	// `inventory` (CollectArmor) as a dressing for the Default alone would leave it
	// (Assignments::AtDefaultOf): worn the armor of `at.worn`, those they carry no copy of added
	// as worn, and Livery's copies that dressing takes back gone. One of their own clothes added
	// is an outfit copy of theirs Livery took off, which CollectArmor leaves out while unworn, so
	// it is listed as an outfit item.
	// Contract: game thread.
	std::vector<InventoryArmor> AtDefaultInventory(std::vector<InventoryArmor> inventory, const Assignments::AtDefault& at)
	{
		const auto pluginArmor = [](const std::vector<RE::FormID>& ids) {
			std::vector<RE::TESObjectARMO*> armor;
			for (const auto id : ids) {
				auto* form = RE::TESForm::LookupByID<RE::TESObjectARMO>(id);
				auto* plugin = form ? PluginArmor(*form) : nullptr;
				if (plugin && std::ranges::find(armor, plugin) == armor.end()) {
					armor.push_back(plugin);
				}
			}
			return armor;
		};
		const auto worn = pluginArmor(at.worn);
		const auto livery = pluginArmor(at.choices.wornArmor);
		const auto takenBack = pluginArmor(at.takenBack);
		const auto wears = [&worn](const RE::TESObjectARMO* armor) { return std::ranges::find(worn, armor) != worn.end(); };
		std::erase_if(inventory, [&](const InventoryArmor& piece) { return !wears(piece.armor) && std::ranges::find(takenBack, piece.armor) != takenBack.end(); });
		for (auto& piece : inventory) {
			piece.worn = wears(piece.armor);
			piece.wornOutfitItem = piece.wornOutfitItem && piece.worn;
		}
		for (auto* armor : worn) {
			if (std::ranges::find(inventory, armor, &InventoryArmor::armor) == inventory.end()) {
				const bool own = std::ranges::find(livery, armor) == livery.end();
				inventory.push_back({ armor, true, CopyMarks{ armor->formEnchanting }, own });
			}
		}
		return inventory;
	}

	// The Dress page's pieces for an NPC whose 3D is not loaded (g_awayActor): their armor as a
	// dressing for the Default alone would leave it (AtDefaultOf, AtDefaultInventory).
	// Contract: as ActorPiecesOf's.
	CaptureWindow::ActorPieces AwayActorPieces(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors, const std::vector<RE::TESObjectARMO*>& offered)
	{
		std::size_t skipped = 0;
		std::size_t substituted = 0;
		auto        inventory = CollectArmor(actor, skipped, substituted);
		const auto  at = Assignments::AtDefaultOf(actor);
		if (at) {
			inventory = AtDefaultInventory(std::move(inventory), *at);
		}
		return ActorPiecesOf(at ? std::optional{ at->choices } : std::nullopt, inventory, armors, offered, false);
	}

	// What Livery has on them as the window shows it: for an NPC whose 3D is not loaded
	// (g_awayActor) what a dressing for the Default alone would leave on them (AtDefaultOf).
	// Contract: game thread.
	std::optional<Assignments::Choices> ShownChoices(RE::FormID actorID)
	{
		if (actorID == 0 || actorID != g_awayActor) {
			return Assignments::ChoicesOf(actorID);
		}
		auto*      actor = RE::TESForm::LookupByID<RE::Actor>(actorID);
		const auto at = actor ? Assignments::AtDefaultOf(*actor) : std::nullopt;
		return at ? std::optional{ at->choices } : std::nullopt;
	}

	// A group's member's outfits worn now as the window shows them, with the items of those they
	// leave off now (CaptureWindow::MemberWear, Assignments::MemberLeavesOff): none worn for one in
	// their own clothes. nullopt for one who is no member.
	// Contract: game thread.
	std::optional<CaptureWindow::MemberWear> MemberWearOf(RE::FormID actorID)
	{
		auto*      actor = RE::TESForm::LookupByID<RE::Actor>(actorID);
		const auto groups = actor ? Assignments::MemberGroups(actorID) : std::nullopt;
		if (!groups || groups->empty()) {
			return std::nullopt;
		}
		CaptureWindow::MemberWear wear;
		const auto                choices = ShownChoices(actorID);
		if (!choices || !choices->dressed) {
			return wear;
		}
		const bool away = actorID == g_awayActor;
		for (const bool layer : { false, true }) {
			const auto outfit = layer ? choices->layer : choices->wornOutfit;
			if (const auto leftOff = outfit != 0 ? Assignments::MemberLeavesOff(*actor, outfit, away) : std::nullopt) {
				(layer ? wear.layer : wear.base) = outfit;
				wear.excluded.insert(wear.excluded.end(), leftOff->begin(), leftOff->end());
			}
		}
		return wear;
	}

	// What Livery has on them as the window shows it (ShownChoices): the rows and outfits of the
	// base and the layer, and the armor. A change that leaves it as it was keeps the Dress page's
	// ticks not gone on yet (docs/realtime-dress.md).
	struct ShownWear
	{
		bool                                 dressed = false;
		Situations::Situation                worn = Situations::Situation::kDefault;
		std::uint32_t                        wornOutfit = 0;
		std::optional<Situations::Situation> layerRow;
		std::uint32_t                        layer = 0;
		std::vector<RE::FormID>              armor;  // sorted

		bool operator==(const ShownWear&) const = default;
	};

	// One Livery does not dress (their own clothes) has the empty one, record or none.
	// Contract: game thread.
	ShownWear ShownWearOf(RE::FormID actorID)
	{
		const auto choices = ShownChoices(actorID);
		if (!choices || !choices->dressed) {
			return {};
		}
		ShownWear wear{ .dressed = true,
			.worn = choices->worn,
			.wornOutfit = choices->wornOutfit,
			.layerRow = choices->layerRow,
			.layer = choices->layer,
			.armor = choices->wornArmor };
		std::ranges::sort(wear.armor);
		return wear;
	}

	// Runs `dress` on the captured actor with the window open. Assignments run only with no
	// preview on, as the preview puts back what it found at Begin: with it on, it ends, `dress`
	// runs and it begins again on `shown`, or with none on what they wear now, on the actor in
	// view (them, or the one a far target leaves in view), the camera and the movement hold
	// staying; a refusal turns the preview off with the reason, the camera still staying. With it off
	// `dress` runs in the game the window froze, and an NPC's model is rebuilt after it, unless
	// `dress` changes nothing they wear (`wornChanges` false: a save that only stores). Then
	// returns their pieces for the window (SetOutfits).
	// Contract: game thread; `actor` is the captured actor; `armors` matches the window's
	// Request::pieces index for index, `offered` are the player's armor among them.
	CaptureWindow::ActorPieces DressCaptured(RE::Actor& actor, const std::function<void()>& dress, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<RE::TESObjectARMO*>& offered, const std::vector<RE::TESObjectARMO*>* shown, bool wornChanges = true)
	{
		g_dressTicks.reset();  // the Dress page follows what this leaves on them
		const bool previewing = OutfitPreview::IsActive();
		if (previewing) {
			OutfitPreview::End();
		}
		dress();
		// Contract: with no preview on, the window froze the game, which skips the NPC's actor
		// update that builds their new pieces' 3D, while a copy Livery took back lost its 3D at
		// once (their torso shows empty): rebuild the model now. Dress rebuilds the player's.
		if (!previewing && wornChanges && !actor.IsPlayerRef()) {
			Dressing::RefreshModel(actor);
		}
		std::size_t skipped = 0;
		std::size_t substituted = 0;
		const auto  inventory = CollectArmor(actor, skipped, substituted);
		g_capturedGaps = GapsOf(Assignments::ChoicesOf(actor.GetFormID()), inventory);  // before the preview begins again
		auto pieces = CurrentActorPieces(actor, inventory, armors, offered);            // the same: it reads their inventory
		if (previewing) {
			const auto inView = g_inView.get();
			const auto reason = inView ? OutfitPreview::Begin(*inView, shown ? *shown : WornArmors(inventory)) : std::string{ Strings::Get(Strings::Text::kPreviewCharacterGone) };
			if (!reason.empty()) {
				CaptureWindow::RefusePreview(reason);
			}
		}
		return pieces;
	}

	// Redresses the captured actor at once, Live Preview on or off (DressCaptured), returning
	// their pieces for the window (SetOutfits).
	// Contract: as DressCaptured's.
	CaptureWindow::ActorPieces RedressCaptured(RE::Actor& actor, const PendingRedress& redress, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<RE::TESObjectARMO*>& offered, const std::vector<RE::TESObjectARMO*>* shown)
	{
		return DressCaptured(actor, [&actor, &redress] { RunRedress(actor, redress); }, armors, offered, shown);
	}

	// The queued actors taken out of what they wore only while loaded and alive, as the poll
	// does; the others are dressed when they load (Assignments::ActorsWithSituations). The
	// player in beast form waits for the poll too, which dresses them once turned back
	// (Assignments::MarkPending): a redress now would put Livery's pieces in the transformation's way.
	// Contract: game thread, in LeaveTarget (the window's close or switch) after OutfitPreview::End.
	void RedressAtClose()
	{
		for (const auto id : std::exchange(g_redressAtClose, {})) {
			auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
			if (!actor || !actor->Is3DLoaded() || actor->IsDead()) {
				continue;
			}
			if (Situations::IsPlayerInBeastForm(*actor)) {
				Assignments::MarkPending(id);
				continue;
			}
			Assignments::WearFor(*actor, Assignments::SituationsNow(*actor));
		}
	}

	// After the worn-gear pass's take-off changed what an NPC wears (OwnOutfitGuard): when that is
	// the captured actor, the open window shows it. That pass follows a dressing with Live
	// Preview off; with it on, the preview dresses them again instead and this is not called.
	// Contract: game thread (OwnOutfitGuard's SKSE task).
	void RefreshAfterPass(RE::FormID actor)
	{
		if (actor == g_capturedActor && g_refreshCapturedWorn) {
			g_refreshCapturedWorn();
		}
	}

	// The Wardrobe page's Wear Now as Assignments' changes: each outfit to its window row
	// (RowSituation), leaving its unticked items off there.
	std::vector<Assignments::Changes> ChangesOf(std::span<const CaptureWindow::ManageApply> applies)
	{
		std::vector<Assignments::Changes> changes;
		for (const auto& apply : applies) {
			changes.push_back({ .outfit = apply.outfit, .assign = { RowSituation(apply.row) }, .excluded = apply.excluded });
		}
		return changes;
	}

	// the Wardrobe page's Apply: each of `applies` (the selected outfit, or a base and a layer
	// selected together) goes to its window row (RowSituation), the one the window chose: the
	// situation they wear another outfit for now, after the user agreed in its popup, the one
	// they wear it for, or the Default, leaving its `excluded` off there; then they are dressed
	// once for their situations now with the window open (DressCaptured): the preview begins again
	// on a base given alone as the Wardrobe page shows it, `basePieces` less its `excluded`; for a
	// layer, or a base and a layer, on what they wear now. Returns their pieces for the window
	// (SetOutfits); nullopt when the Dress page's ticks not gone on yet stay: no row given is one
	// they wear the base or the layer for now and they wear none of the outfits given (the
	// Wardrobe page's Save and Apply writes it first), so nothing they wear changed
	// (docs/realtime-dress.md).
	// Contract: as DressCaptured's.
	std::optional<CaptureWindow::ActorPieces> ApplyOutfits(RE::Actor& actor, std::span<const CaptureWindow::ManageApply> applies, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<RE::TESObjectARMO*>& offered, const std::vector<RE::TESObjectARMO*>& basePieces)
	{
		const auto changes = ChangesOf(applies);
		const auto dress = [&actor, &changes] { Assignments::Change(actor, changes); };
		const bool baseAlone = applies.size() == 1 && !Library::IsLayer(applies.front().outfit);
		const auto shown = baseAlone ? OutfitRows::WornPieces(basePieces, applies.front().excluded, [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); }) :
		                               std::vector<RE::TESObjectARMO*>{};
		auto       pending = g_dressTicks;  // DressCaptured drops them
		auto       dressed = DressCaptured(actor, dress, armors, offered, baseAlone ? &shown : nullptr);
		const auto after = Assignments::ChoicesOf(actor.GetFormID());
		const bool wornNow = std::ranges::any_of(applies, [&after](const CaptureWindow::ManageApply& apply) {
			const auto situation = RowSituation(apply.row);
			const bool layer = Library::IsLayer(apply.outfit);
			return WearsOutfit(after, apply.outfit) || (after && after->dressed && (layer ? after->layerRow == situation : after->worn == situation));
		});
		if (pending && !wornNow) {
			g_dressTicks = std::move(pending);
			return std::nullopt;
		}
		return dressed;
	}

	void ListStored(CaptureWindow::StorageLists& lists);

	// What the open window shows of the library and of the actor's rows now (SetOutfits), the line
	// under their name as ShownChoices reads it, and the stored items while it offers the storage
	// (a dressing lends and returns them), or of the group's while it edits one
	// (g_groupTarget): every write made with a group as the target ends here, so the preview on
	// the actor in view follows what the group gives them now (FollowMemberPreview), and the
	// Dress page with it.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index.
	CaptureWindow::OutfitList CurrentOutfitList(RE::FormID actorID, const std::vector<RE::TESObjectARMO*>& armors)
	{
		if (!g_groupTarget.empty()) {
			// The group's rows and line; `actorID` is not read. Before the line is read: it follows too.
			auto followed = FollowMemberPreview(armors);
			return { .existingOutfits = RebuiltOutfits(armors),
				.recentSaves = g_recentSaves,
				.savedRecent = std::exchange(g_recentNoted, false),
				.folders = FolderInfos(),
				.categories = CategoryOptions(),
				.assigned = GroupAssignedRows(g_groupTarget),
				.situations = SituationInfos(),
				.restoreChanges = SituationStore::RestoreChanges(),
				.chests = RebuiltChests(armors),
				.groups = GroupInfos(),
				.groupRestoreChanges = GroupRestoreChanges(),
				.actorSummary = g_memberSummary.value_or(CaptureWindow::ActorSummary{}),
				.actorPieces = std::move(followed),
				.targetName = GroupName(g_groupTarget),  // renamed on the Groups page or by Restore Presets
				.targetColor = GroupColor(g_groupTarget) };
		}
		const auto                choices = ShownChoices(actorID);
		CaptureWindow::OutfitList list{ .existingOutfits = RebuiltOutfits(armors),
			.recentSaves = g_recentSaves,
			.savedRecent = std::exchange(g_recentNoted, false),
			.folders = FolderInfos(),
			.categories = CategoryOptions(),
			.assigned = AssignedRows(choices),
			.situations = SituationInfos(),
			.restoreChanges = SituationStore::RestoreChanges(),
			.chests = RebuiltChests(armors),
			.groups = GroupInfos(),
			.groupRestoreChanges = GroupRestoreChanges() };
		if (choices) {
			const auto* player = RE::PlayerCharacter::GetSingleton();
			list.actorSummary = DescribeAssignment(actorID, *choices, g_capturedGaps, player && player->GetFormID() == actorID);
			list.dressed = choices->dressed;
			list.piecesNotWorn = choices->dressed ? g_capturedGaps.notWorn : 0;
			list.extraWorn = choices->dressed ? g_capturedGaps.extra : 0;
			list.undressedForNow = choices->undressedForNow;
		}
		list.member = MemberWearOf(actorID);
		if (actorID != g_awayActor) {  // the window shows them with Request::offersStorage
			CaptureWindow::StorageLists lists;
			ListStored(lists);
			list.stored = std::move(lists.stored);
			list.storeLog = StoreLogNow();
			const bool newLog = std::exchange(g_storeLogNew, false);
			list.newStoreLog = newLog && (!list.storeLog->items.empty() || !list.storeLog->kept.empty());
			// The first save ever that stored an item or kept a worn one on loan: the window
			// explains the storage once.
			const bool keptOnLoan = std::exchange(g_keptOnLoanNew, false);
			if (((newLog && !list.storeLog->items.empty()) || keptOnLoan) && !Settings::StorageExplained()) {
				Settings::SetStorageExplained();
				list.explainStorage = true;
			}
		}
		return list;
	}

	// The Dress page's ticks `ticked` on an NPC whose 3D is not loaded go on their rows for their
	// next dressing (Assignments::WearTicksAway); the window then shows them as a dressing for the
	// Default alone would leave them now (AwayActorPieces). Nothing moves.
	// Contract: game thread; their 3D is not loaded; `armors` matches request.pieces index for
	// index, `offered` are the player's armor among them.
	void WearAwayTicks(RE::Actor& target, const std::vector<RE::TESObjectARMO*>& ticked, const std::vector<RE::TESObjectARMO*>& armors,
		const std::vector<RE::TESObjectARMO*>& offered)
	{
		g_dressTicks.reset();  // the Dress page follows what this leaves on their rows
		Assignments::WearTicksAway(target, ticked);
		auto list = CurrentOutfitList(target.GetFormID(), armors);
		list.actorPieces = AwayActorPieces(target, armors, offered);
		CaptureWindow::SetOutfits(std::move(list));
	}

	std::optional<std::string> WriteGroupTicks(const std::string& key, const std::vector<RE::TESObjectARMO*>& armors, const CaptureWindow::GroupTicks& ticks);

	// The Save page: the actor's rows with what they have in each now, which its Create and
	// Apply popup names, and the save. The library is written first. Then a save that dresses
	// them (Create and Apply, Update with Apply Now, Update of an outfit they wear) dresses them
	// first in the Dress page's ticks not gone on yet, as the close would (g_dressTicks, their
	// Player's Inventory pieces moving with them; docs/realtime-dress.md), a group's rows taking
	// them likewise (SaveRequest::groupTicks); any other save leaves them to the window. Then
	// Create and Apply (Update with Apply Now alike) moves the Player's Inventory pieces still to
	// move and gives the outfit the one row the user applied it to, and Update dresses the actor
	// again when they wear the outfit, each at once with the window open, Live Preview on or off
	// (DressCaptured, as Apply). With the Wardrobe's actual items on, the saved items are designated before that
	// dressing and stored or kept on loan after it (StoreAtSave), with no dressing too when the
	// window saw an item to keep (SaveRequest::keepsItems); no storage write undoes the library
	// write or the row. The window, still open, shows the library as written, after Create with the
	// next free name for the Create tab and the new outfit as the Dress page's loaded one, and
	// goes back to the Dress page (SetOutfits). For an actor whose 3D is not loaded (`unloaded`)
	// both change their rows only (docs/target-switching.md §7), and nothing moves.
	// `actor` is null while the window edits group `group` (§7, "" for an actor): nobody is
	// dressed, and Create and Apply gives the outfit to the group's row its popup named (GiveGroupRow).
	// Contract: game thread; `armors` matches request.pieces index for index; g_offered is set. A
	// refused or failed write assigns nothing (CLAUDE.md §2.1).
	void AttachSave(CaptureWindow::Request& request, RE::Actor* actor, const std::vector<RE::TESObjectARMO*>& armors, const std::optional<Assignments::Choices>& choices, bool unloaded, const std::string& group = {})
	{
		request.situations = SituationInfos();
		request.assigned = AssignedRows(choices);
		request.onSave = [handle = actor ? actor->GetHandle() : RE::ActorHandle{}, actorID = actor ? actor->GetFormID() : RE::FormID{}, armors, name = request.actorName, unloaded,
							 group](const CaptureWindow::SaveRequest& save) {
			const auto& offered = g_offered;
			const auto  target = handle.get();
			// Before the write, so nothing is saved for a Create and Apply that cannot dress them, or
			// that the group cannot take.
			if (save.applyRow && !target && group.empty()) {
				CaptureWindow::SetError(Strings::Format(Strings::Text::kNoLongerHere, name));
				return;
			}
			if (save.applyRow && !group.empty()) {
				if (const auto refusal = GroupStore::CheckRows(group)) {
					CaptureWindow::SetError(*refusal);
					return;
				}
			}
			const auto picked = PickPieces(armors, save.pieces);
			const auto heldBefore = LoadedPiecesOf(save.outfit);  // read before the write, which leaves the outfit stale
			// The Update tab hands no layer flag over, so the outfit keeps its own.
			const auto error = save.outfit ? UpdateOutfit(save.outfit, save.name, picked, save.removeMissing, actorID, save.icon) :
			                                 SaveOutfit(save.name, picked, save.icon.value_or(OutfitIcons::Icon{}), save.layer.value_or(false), save.keepBeneath.value_or(false));
			if (error) {
				CaptureWindow::SetError(*error);
				return;
			}
			const auto* saved = save.outfit ? Library::Find(save.outfit) : Library::FindByName(save.name);
			const auto  outfit = saved ? saved->id : 0;
			if (outfit != 0) {
				NoteRecentOutfit(outfit);  // every save here, its items alike or not: it may store them
			}
			// What the save stores and designates: every piece a Create saves, an update's changes
			// alone (docs/wardrobe-storage.md §4.1).
			const auto storing = save.outfit ? ChangedPieces(picked, heldBefore, save.redesignate) : picked;
			// The outfit is saved by then: a refusal here is shown with the lists as written.
			std::string groupError;
			if (outfit != 0 && save.groupTicks && !group.empty()) {
				groupError = WriteGroupTicks(group, armors, *save.groupTicks).value_or(std::string{});
			}
			if (outfit != 0 && save.applyRow && !group.empty()) {
				if (auto refusal = GiveGroupRow(group, outfit, *save.applyRow)) {
					groupError = std::move(*refusal);
				}
			}

			// Taken only by a save that dresses them in the ticks: DressCaptured would drop them.
			const auto                                takeTicks = [] { return std::exchange(g_dressTicks, std::nullopt); };
			std::optional<CaptureWindow::ActorPieces> redressed;
			std::string                               storeError;  // the saved items that did not go into the storage (StoreAtSave)
			if (outfit != 0 && target && save.applyRow && unloaded) {
				if (const auto ticks = takeTicks(); ticks && ticks->away) {
					Assignments::WearTicksAway(*target, ticks->ticked);
				}
				Assignments::ChangeAway(*target, { .outfit = outfit, .assign = { RowSituation(*save.applyRow) } });
				redressed = AwayActorPieces(*target, armors, offered);
			} else if (target && save.outfit != 0 && unloaded) {
				const bool shown = WearsOutfit(ShownChoices(actorID), outfit);
				if (const auto ticks = shown ? takeTicks() : std::nullopt; ticks && ticks->away) {
					Assignments::WearTicksAway(*target, ticks->ticked);  // against the outfit as updated
				}
				if (WearsOutfit(Assignments::ChoicesOf(actorID), outfit)) {
					Assignments::MarkPending(actorID);
				}
				if (shown) {
					redressed = AwayActorPieces(*target, armors, offered);  // the Dress page follows the outfit as updated
				}
			} else if (outfit != 0 && target && save.applyRow) {
				// Create and Apply: the ticks go on first, their Player's Inventory pieces moving with
				// them, among them the saved ones; with none, the saved ones move. They move before the
				// row dresses anyone, so the dressing finds them carried; those that did not move stay
				// out of it, never a copy.
				// The real items ticked (docs/wardrobe-storage.md §8.3) go on first in both dressings,
				// so they wear what was ticked right after the save.
				const auto ticks = takeTicks();
				const bool withTicks = ticks && !ticks->away;
				auto       given = withTicks ? ticks->fromPlayer : PickPieces(armors, save.fromPlayer);
				auto       givenItems = withTicks ? ticks->playerItems : PlayerItemsOf(save.items, save.fromPlayer);
				const auto items = withTicks ? ticks->items : ItemValues(save.items);
				const auto lent = withTicks ? ticks->lent : LentItemsOf(save.items);
				const auto dress = [&] {
					Assignments::Changes changes{ .outfit = outfit, .assign = { RowSituation(*save.applyRow) }, .items = items };
					changes.leaveOut = MovePlayerPieces(*target, given, givenItems);
					RecallTicked(lent);
					if (withTicks) {
						Assignments::WearTicks(*target, ticks->ticked, changes.leaveOut, ticks->items);
					}
					Assignments::Change(*target, changes);
				};
				redressed = DressCaptured(
					*target, [&] { storeError = StoreAtSave(*target, outfit, storing, offered, given, givenItems, dress, save.redesignate, save.items); }, armors, offered, nullptr);
			} else if (target && save.outfit != 0 && WearsOutfit(Assignments::ChoicesOf(actorID), outfit)) {
				// The ticks go on against the outfit as updated, as the Dress page's Update dresses
				// them; with none, the outfit as updated goes on.
				auto                                               ticks = takeTicks();
				std::vector<RE::TESObjectARMO*>                    noneGiven;
				std::vector<std::optional<StorageRules::Identity>> noneItems;
				auto&                                              given = ticks && !ticks->away ? ticks->fromPlayer : noneGiven;
				auto&                                              givenItems = ticks && !ticks->away ? ticks->playerItems : noneItems;
				const auto                                         dress = [&] {
					if (ticks && !ticks->away) {
						WearPendingTicks(*target, *ticks);
					} else {
						RunRedress(*target, { .updated = outfit });
					}
				};
				redressed = DressCaptured(
					*target, [&] { storeError = StoreAtSave(*target, outfit, storing, offered, given, givenItems, dress, save.redesignate, save.items); }, armors, offered, nullptr);
			} else if (outfit != 0 && target && !unloaded && save.keepsItems) {
				// No dressing: the preview, which dresses through the inventory, is off only while
				// the items are read and moved, and only when the window saw one to keep. The Dress
				// page then follows what they wear and carry, as after a Store of Manage Stored Items.
				std::vector<RE::TESObjectARMO*>                    given;
				std::vector<std::optional<StorageRules::Identity>> givenItems;
				redressed = DressCaptured(
					*target, [&] { storeError = StoreAtSave(*target, outfit, storing, offered, given, givenItems, {}, save.redesignate, save.items); }, armors, offered, nullptr, false);
			}
			auto list = CurrentOutfitList(actorID, armors);  // after the dressing
			if (redressed) {
				list.actorPieces = std::move(redressed);  // else a group's, as its preview follows the write
			}
			list.error = groupError.empty() ? std::move(storeError) : std::move(groupError);
			if (save.outfit == 0) {
				list.suggestedName = NextAutomaticName();
				list.created = outfit;
			}
			CaptureWindow::SetOutfits(std::move(list));
		};
	}

	void RestoreTarget(RE::ActorHandle handle, bool previewOn, bool away);

	// The Dress page's ticks, Update and Restore, and the line under the actor's name. The window
	// shows an actor no Apply: the ticks dress them (onDressTicks, docs/realtime-dress.md), the
	// player's items among them moved to an NPC first. The
	// window stays open: they are dressed with no preview on (DressCaptured), and the Dress page
	// follows what they wear. Restore, shown while Livery has pieces on them, ends what Livery
	// chose for them and turns the window to them again (RestoreTarget). `away`: the window
	// shows them far from the player (Opening::away).
	// For an actor whose 3D is not loaded (`unloaded`) the window shows them as a dressing for the
	// Default alone would leave them, and the ticks change their rows as they would on them dressed
	// so (WearAwayTicks); nothing moves, and Restore is hidden (docs/target-switching.md §7).
	// `choices`: ShownChoices for them.
	// Contract: game thread; `armors` matches request.pieces index for index; g_offered is set. A
	// refused or failed library write moves and assigns nothing (CLAUDE.md §2.1).
	void AttachAssignment(CaptureWindow::Request& request, RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors, const std::optional<Assignments::Choices>& choices,
		bool unloaded, bool away)
	{
		const auto handle = actor.GetHandle();
		const auto actorID = actor.GetFormID();
		request.movesFromPlayer = !unloaded;
		request.follower = actor.IsPlayerTeammate();
		request.protectsFavorites = Settings::ProtectFavorites();
		request.offersWardrobe = true;  // with no copies for the player, rows no real item fills are greyed (docs/wardrobe-storage.md §8.4)
		request.carriedOnly = DressesFromCarried(actor);
		request.borrowsStored = BorrowsStored(actor);
		request.member = MemberWearOf(actorID);
		// The ticks dress them (docs/realtime-dress.md): handed over as they change, and
		// dressed in for real as the window leaves them (LeaveTarget: a close or a switch) or with
		// a save that dresses them (onSave, onUpdateWorn), never as a tab is left; for an NPC whose
		// 3D is not loaded they go on their rows for their next dressing (WearTicksAway).
		request.onDressTicks = [handle, armors, unloaded](const std::optional<CaptureWindow::DressTicks>& ticks) {
			if (!ticks) {
				g_dressTicks.reset();
				return;
			}
			g_dressTicks = PendingTicksOf(handle, armors, *ticks, unloaded);
		};
		// The Dress page's Update: the library write comes first, and a refused or failed one
		// changes nothing (CLAUDE.md §2.1); then the ticks dress them as at a close, which leaves
		// the outfit's items as ticked on its row and no adjustment once the ticks are the outfit.
		request.onUpdateWorn = [handle, actorID, armors, unloaded, name = request.actorName](std::uint32_t outfit, const std::vector<std::size_t>& outfitPieces,
								   const CaptureWindow::DressTicks& ticks, bool removeMissing, const std::vector<std::uint32_t>& redesignate) {
			const auto& offered = g_offered;
			const auto  target = handle.get();
			if (!target || (!unloaded && !target->Is3DLoaded())) {
				CaptureWindow::SetError(Strings::Format(Strings::Text::kNoLongerHere, name));
				return;
			}
			const auto heldBefore = LoadedPiecesOf(outfit);  // read before the write, which leaves the outfit stale
			if (const auto error = UpdateWornPieces(outfit, PickPieces(armors, outfitPieces), removeMissing, actorID)) {
				CaptureWindow::SetError(*error);
				return;
			}
			if (unloaded) {
				WearAwayTicks(*target, PickPieces(armors, ticks.pieces), armors, offered);
				return;
			}
			// The pieces it changed are designated before the dressing and stored after it
			// (StoreAtSave; docs/wardrobe-storage.md §4.1).
			auto        dressIn = PendingTicksOf(handle, armors, ticks, false);
			const auto  saved = ChangedPieces(PickPieces(armors, outfitPieces), heldBefore, redesignate);
			std::string storeError;
			const auto  dress = [&] { WearPendingTicks(*target, dressIn); };
			auto        dressed = DressCaptured(
				*target, [&] { storeError = StoreAtSave(*target, outfit, saved, offered, dressIn.fromPlayer, dressIn.playerItems, dress, redesignate, ticks.items); }, armors,
				offered, nullptr);
			auto list = CurrentOutfitList(actorID, armors);  // after the dressing
			list.actorPieces = std::move(dressed);
			list.error = std::move(storeError);
			CaptureWindow::SetOutfits(std::move(list));
		};
		if (!unloaded) {
			request.onRestore = [handle, away](bool previewOn) { RestoreTarget(handle, previewOn, away); };
		}
		if (choices) {
			request.actorSummary = DescribeAssignment(actor.GetFormID(), *choices, g_capturedGaps, actor.IsPlayerRef());
			request.dressed = choices->dressed;
			request.piecesNotWorn = choices->dressed ? g_capturedGaps.notWorn : 0;
			request.extraWorn = choices->dressed ? g_capturedGaps.extra : 0;
			request.undressedForNow = choices->undressedForNow;
		}
	}

	// The Wardrobe page's categories (docs/outfit-categories.md §6) and the drops in the outfit
	// lists (§5): each handler writes the library and ends with the lists as written, the pages
	// keeping their edits (folderChange). A category orders the lists and nothing else, so no row
	// changes and nobody is redressed, and no HUD message is shown.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachFolders(CaptureWindow::Request& request, RE::FormID actorID, const std::vector<RE::TESObjectARMO*>& armors)
	{
		const auto show = [actorID, armors](const std::optional<std::string>& a_error, bool a_dropped) {
			if (a_error) {
				CaptureWindow::SetError(*a_error);
				return;
			}
			auto list = CurrentOutfitList(actorID, armors);
			list.folderChange = true;
			list.dropped = a_dropped;
			CaptureWindow::SetOutfits(std::move(list));
		};
		request.onFolderCreate = [show](const std::string& name, const std::string& icon) { show(Library::CreateFolder(name, icon), false); };
		request.onFolderUpdate = [show](const CaptureWindow::FolderEdit& edit) { show(Library::UpdateFolder(edit.folder, edit.name, edit.icon), false); };
		request.onFolderRemove = [show](std::uint32_t folder) { show(Library::RemoveFolder(folder), false); };
		request.onOutfitPlace = [show](const std::vector<std::uint32_t>& outfits, std::uint32_t folder, std::uint32_t anchor, bool after) {
			show(anchor != 0 ? Library::PlaceOutfit(outfits, anchor, after) : Library::SetOutfitFolder(outfits, folder), true);
		};
		request.onFolderPlace = [show](std::uint32_t folder, std::uint32_t anchor, bool after) { show(Library::PlaceFolder(folder, anchor, after), true); };
	}

	// --- The Edit page (docs/wardrobe-edit.md §3, §4) ----------------------------

	// The Edit page's session: the outfit as stored as it began and the outfits' order in the file
	// then (their ids), which Revert Changes puts back (Library::Restore), until Done ends it
	// (EndEditSession) or the window leaves the target without it (LeaveTarget).
	// Contract: game thread.
	struct EditSession
	{
		Library::Outfit            start;
		std::vector<std::uint32_t> order;
	};
	std::optional<EditSession> g_editSession;

	// Whether outfit `start` and `now` differ in their layer flags (Library::Outfit::layer,
	// keepBeneath).
	bool LayerFlagsDiffer(const Library::Outfit& start, const Library::Outfit& now)
	{
		return start.layer != now.layer || start.keepBeneath != now.keepBeneath;
	}

	// The wearers but the window's actor `actorID` of outfit `id`, whose layer flags just changed,
	// are dressed anew by the poll once the window is closed and their 3D is loaded
	// (Assignments::MarkPending), and the groups' rows merge again per kind.
	// Contract: game thread.
	void FollowLayerFlags(std::uint32_t id, RE::FormID actorID)
	{
		for (const auto& use : Assignments::UsesOf(id)) {
			if (use.actor != actorID) {
				Assignments::MarkPending(use.actor);
			}
		}
		GroupMembers::OnOutfitsChanged();
	}

	// Writes the Edit page's `edit` (Library::Update, no HUD line: the page writes as it is
	// edited); its pieces whose plugin is not loaded stay unless Clean Up's `removeMissing`. No row
	// changes and nobody is dressed (FollowLayerFlags aside). Returns why it refused or failed.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index.
	std::optional<std::string> WriteEdit(const CaptureWindow::EditSave& edit, const std::vector<RE::TESObjectARMO*>& armors, RE::FormID actorID)
	{
		const auto* stored = Library::Find(edit.outfit);
		if (!stored) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		const auto before = *stored;  // the write leaves `stored` stale
		if (auto error = Library::Update(edit.outfit, edit.name, PickPieces(armors, edit.pieces), edit.icon, edit.layer, edit.keepBeneath, edit.removeMissing)) {
			return error;
		}
		if (const auto* after = Library::Find(edit.outfit); after && LayerFlagsDiffer(before, *after)) {
			FollowLayerFlags(edit.outfit, actorID);
		}
		return std::nullopt;
	}

	// What Done on the Edit page leaves for the window: the actor's pieces after a dressing, why
	// a saved item did not go into the storage, and whether the Dress page's ticks stay over
	// those pieces (OutfitList::keepTicks: a storing that dressed nobody).
	struct EditEnd
	{
		std::optional<CaptureWindow::ActorPieces> redressed;
		std::string                               storeError;
		bool                                      keepTicks = false;
	};

	// The loaded pieces of the other library outfit `choices` wears beside outfit `id` (the layer
	// over it, or the base under it); empty for none.
	std::vector<RE::TESObjectARMO*> OtherWornPieces(const std::optional<Assignments::Choices>& choices, std::uint32_t id)
	{
		const auto  other = !choices ? 0 : choices->wornOutfit == id ? choices->layer :
		                                                               choices->wornOutfit;
		const auto* outfit = other != 0 ? Library::Find(other) : nullptr;  // none for Nothing
		return outfit ? Library::LoadedPieces(*outfit) : std::vector<RE::TESObjectARMO*>{};
	}

	// Ends the Edit page's session on Done (docs/wardrobe-edit.md §4), from the outfit as it began
	// and as it is now, an item ticked and unticked again inside it changing nothing: the outfit's
	// designated items, the actors' and the groups' rows forget the armor it no longer holds
	// (Storage::KeepDesignations, Assignments::ForgetArmor, GroupStore::ForgetPieces); the window's
	// actor wearing it is dressed in it as it is now, the Dress page's ticks not gone on yet first,
	// the armor it gained ticked and that it lost unticked (TicksAfterEdit), the armor it gained and
	// the pieces whose item the page changed (`redesignate`, EditDone) stored as the Save page's
	// Update Existing stores them, those pieces designated anew without its popup (StoreAtSave, the
	// page's `items`), Live Preview on or off (DressCaptured); not wearing it, they are dressed in
	// nothing, those items still stored and designated, the Dress page's ticks following the items
	// (EditEnd::keepTicks), and they are dressed anew by the poll after the close when its layer
	// flags changed and they have it on a row. For a group, or an NPC whose 3D is not loaded,
	// nothing is stored, designated or dressed: their rows follow at their next dressing
	// (MarkPending), the ticks of one the window shows wearing it going on their rows first
	// (WearTicksAway), as at the close. Its other wearers follow as ForgetArmorLeft has them. Recently
	// Saved notes the outfit once when its armor or what it designates changed.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index; the
	// edits are written.
	EditEnd EndEditSession(const RE::ActorHandle& handle, RE::FormID actorID, const std::vector<RE::TESObjectARMO*>& armors, bool unloaded,
		std::span<const std::uint32_t> redesignate, const std::vector<CaptureWindow::TickedItem>& items)
	{
		EditEnd    end;
		const auto session = std::exchange(g_editSession, std::nullopt);
		const auto now = session ? Library::Find(session->start.id) : nullptr;
		if (!now) {
			return end;
		}
		const auto& start = session->start;
		const auto  id = start.id;
		const auto  after = Library::LoadedPieces(*now);
		const bool  flagsChanged = LayerFlagsDiffer(start, *now);
		const auto [added, removed] = ForgetArmorLeft(start, actorID);
		// The pieces StoreAtSave stores and designates: the armor gained, and the pieces it still
		// holds whose item the page changed to a real item.
		auto saved = added;
		for (auto* armor : after) {
			const auto formID = armor->GetFormID();
			const bool chosen = std::ranges::any_of(items, [formID](const CaptureWindow::TickedItem& item) { return item.item.item == formID; });
			if (std::ranges::find(redesignate, formID) != redesignate.end() && chosen && std::ranges::find(saved, armor) == saved.end()) {
				saved.push_back(armor);
			}
		}
		const auto designatedBefore = DesignatedItems(id, redesignate);

		const auto target = handle.get();
		const bool wears = target && WearsOutfit(Assignments::ChoicesOf(actorID), id);
		const bool holds = std::ranges::any_of(Assignments::UsesOf(id), [actorID](const Assignments::Use& use) { return use.actor == actorID; });
		if (target && unloaded) {
			const auto shown = ShownChoices(actorID);
			const bool shownWears = WearsOutfit(shown, id);
			// Their ticks go on their rows against the outfit as edited, as the Save page's Update
			// of it does.
			if (auto ticks = shownWears ? std::exchange(g_dressTicks, std::nullopt) : std::nullopt; ticks && ticks->away) {
				TicksAfterEdit(*ticks, added, removed, OtherWornPieces(shown, id));
				Assignments::WearTicksAway(*target, ticks->ticked);
			}
			if (wears || (flagsChanged && holds)) {
				Assignments::MarkPending(actorID);
			}
			if (shownWears) {
				end.redressed = AwayActorPieces(*target, armors, g_offered);  // the Dress page follows the outfit as written
			}
		} else if (target && wears) {
			// Taken before DressCaptured, which drops them.
			auto ticks = std::exchange(g_dressTicks, std::nullopt);
			if (ticks && !ticks->away) {
				TicksAfterEdit(*ticks, added, removed, OtherWornPieces(Assignments::ChoicesOf(actorID), id));
			}
			std::vector<RE::TESObjectARMO*>                    noneGiven;
			std::vector<std::optional<StorageRules::Identity>> noneItems;
			auto&                                              given = ticks && !ticks->away ? ticks->fromPlayer : noneGiven;
			auto&                                              givenItems = ticks && !ticks->away ? ticks->playerItems : noneItems;
			const auto                                         dress = [&] {
				if (ticks && !ticks->away) {
					WearPendingTicks(*target, *ticks);
				} else {
					RunRedress(*target, { .updated = id });
				}
			};
			end.redressed = DressCaptured(
				*target, [&] { end.storeError = StoreAtSave(*target, id, saved, g_offered, given, givenItems, dress, redesignate, items); }, armors, g_offered, nullptr);
		} else if (target) {
			if ((!saved.empty() || !redesignate.empty()) && StoresAtSave(*target)) {
				std::vector<RE::TESObjectARMO*>                    given;
				std::vector<std::optional<StorageRules::Identity>> givenItems;
				end.redressed = DressCaptured(
					*target, [&] { end.storeError = StoreAtSave(*target, id, saved, g_offered, given, givenItems, {}, redesignate, items); }, armors, g_offered, nullptr, false);
				end.keepTicks = true;  // nothing they wear changed: the ticks follow the items stored, as after a Store of Manage Stored Items
			}
			if (flagsChanged && holds) {
				Assignments::MarkPending(actorID);
			}
		}
		if (!added.empty() || !removed.empty() || !DesignationsChanged(redesignate, designatedBefore, DesignatedItems(id, redesignate)).empty()) {
			NoteRecentOutfit(id);
		}
		return end;
	}

	// The Edit page's session (Request::onEditBegin, onEditSave, onEditRevert, onEditDone). Each
	// write comes first, and a refused or failed one changes nothing else (CLAUDE.md §2.1); the
	// window, still open, shows the library as written. `actor` is null while the window edits a
	// group.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachEdit(CaptureWindow::Request& request, RE::Actor* actor, const std::vector<RE::TESObjectARMO*>& armors, bool unloaded)
	{
		const auto handle = actor ? actor->GetHandle() : RE::ActorHandle{};
		const auto actorID = actor ? actor->GetFormID() : RE::FormID{};
		request.onEditBegin = [](std::uint32_t outfit) {
			const auto& outfits = Library::Outfits();
			const auto  found = std::ranges::find(outfits, outfit, &Library::Outfit::id);
			g_editSession.reset();
			if (found != outfits.end()) {
				std::vector<std::uint32_t> order;
				std::ranges::transform(outfits, std::back_inserter(order), &Library::Outfit::id);
				g_editSession = EditSession{ .start = *found, .order = std::move(order) };
			}
		};
		request.onEditSave = [actorID, armors](const CaptureWindow::EditSave& edit) {
			if (const auto error = WriteEdit(edit, armors, actorID)) {
				CaptureWindow::SetError(*error);
				return;
			}
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
		request.onEditRevert = [actorID, armors](std::uint32_t outfit) {
			const auto* stored = Library::Find(outfit);
			if (!g_editSession || g_editSession->start.id != outfit || !stored) {
				CaptureWindow::SetError(Strings::Get(Strings::Text::kOutfitNoLongerExists));
				return;
			}
			const bool flagsChanged = LayerFlagsDiffer(g_editSession->start, *stored);
			if (const auto error = Library::Restore(g_editSession->start, g_editSession->order)) {
				CaptureWindow::SetError(*error);
				return;
			}
			if (flagsChanged) {
				FollowLayerFlags(outfit, actorID);
			}
			auto list = CurrentOutfitList(actorID, armors);
			list.editReverted = true;
			CaptureWindow::SetOutfits(std::move(list));
		};
		request.onEditDone = [handle, actorID, armors, unloaded](const CaptureWindow::EditDone& done) {
			if (const auto error = done.save ? WriteEdit(*done.save, armors, actorID) : std::nullopt) {
				CaptureWindow::SetError(*error);  // the session goes on
				return;
			}
			auto end = EndEditSession(handle, actorID, armors, unloaded, done.redesignate, done.items);
			auto list = CurrentOutfitList(actorID, armors);  // after the dressing
			if (end.redressed) {
				list.actorPieces = std::move(end.redressed);  // else a group's, as its preview follows
				list.keepTicks = end.keepTicks;
			}
			list.error = std::move(end.storeError);
			list.editDone = true;
			CaptureWindow::SetOutfits(std::move(list));
		};
	}

	// the Wardrobe page's Duplicate, Remove and Wear Now, and the Edit page (AttachEdit). Duplicate
	// and Remove write the library first; a refused or failed write changes nothing, assigns nothing
	// and redresses no one (CLAUDE.md §2.1). Then the actors are redressed (RedressCaptured,
	// QueueRedress, ApplyOutfits), and the window, still open, shows the library as written. Wear Now
	// writes nothing to the library. For an actor whose 3D is not loaded (`unloaded`) the changes to
	// their rows are made without dressing them (docs/target-switching.md §7): Assignments::ChangeAway.
	// `actor` is null while the window edits group `group` (§7, "" for an actor): nobody is
	// dressed, and AttachGroupApply sets Apply to #{Name}.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachManage(CaptureWindow::Request& request, RE::Actor* actor, const std::vector<RE::TESObjectARMO*>& armors, bool unloaded)
	{
		const auto handle = actor ? actor->GetHandle() : RE::ActorHandle{};
		const auto actorID = actor ? actor->GetFormID() : RE::FormID{};
		AttachEdit(request, actor, armors, unloaded);
		// The outfits (one, or the Wardrobe page's multiple selection) leave the library in one
		// write, then every row, each as a single Remove takes it: a Default this leaves wearing
		// nothing keeps its pieces (Assignments::ForgetOutfit; with several, those of the one taken
		// last); one HUD message sums it up. The captured actor, redressed once, is shown as they
		// are now, and the Dress page follows.
		request.onManageRemove = [handle, actorID, armors, unloaded](const std::vector<std::uint32_t>& outfits) {
			const auto& offered = g_offered;
			// Read before Remove, which leaves the library's outfits stale. The armor forms stay valid.
			struct Removed
			{
				std::uint32_t                   id = 0;
				std::string                     name;
				std::vector<RE::TESObjectARMO*> pieces;
				bool                            layer = false;
			};
			std::vector<Removed> removed;
			const auto           shown = unloaded ? ShownChoices(actorID) : std::nullopt;
			bool                 shownAway = false;  // the Dress page follows its Default without them
			for (const auto outfit : outfits) {
				const auto* stored = Library::Find(outfit);
				removed.push_back({ outfit, stored ? stored->name : std::string{}, stored ? Library::LoadedPieces(*stored) : std::vector<RE::TESObjectARMO*>{},
					stored && stored->layer });
				shownAway = shownAway || WearsOutfit(shown, outfit);
			}
			const auto users = outfits.size() == 1 ? Assignments::UsesOf(outfits.front()).size() : 0;
			if (const auto error = Library::Remove(outfits)) {
				CaptureWindow::SetError(*error);
				return;
			}
			std::vector<RE::FormID> wearing;
			for (const auto& outfit : removed) {
				Storage::KeepDesignations(outfit.id, {});  // its designated items, of this save; other saves' stay unused
				std::erase_if(g_recentSaves, [&outfit](const StorageRules::RecentSave& save) { return save.outfit == outfit.id; });
				for (const auto id : Assignments::ForgetOutfit(outfit.id, outfit.pieces, outfit.layer)) {
					if (std::ranges::find(wearing, id) == wearing.end()) {
						wearing.push_back(id);
					}
				}
			}
			// The outfits are gone from the library already, so a failed write here undoes nothing:
			// an id left on a group's row gives nothing (GroupMembers).
			if (const auto error = GroupStore::ForgetOutfit(outfits)) {
				logger::warn("group-rows.json still lists {} removed outfit(s) on the groups' rows: {}", outfits.size(), *error);
			}
			GroupMembers::OnOutfitsChanged();  // the groups' rows give their members something else, or nothing
			if (removed.size() == 1) {
				const auto text = users == 0 ? Strings::Text::kHudRemovedOutfit : users == 1 ? Strings::Text::kHudRemovedOutfitFromOne :
				                                                                               Strings::Text::kHudRemovedOutfitFrom;
				Notify(Strings::Format(text, removed.front().name, users));
			} else {
				Notify(Strings::Format(Strings::Text::kHudRemovedOutfits, removed.size()));  // the popup named them and who has them
			}
			const auto                                target = handle.get();
			std::optional<CaptureWindow::ActorPieces> redressed;
			for (const auto id : wearing) {
				if (id == actorID && target && !unloaded) {
					redressed = RedressCaptured(*target, {}, armors, offered, nullptr);
				} else {
					QueueRedress(id);
				}
			}
			if (shownAway && target) {
				redressed = AwayActorPieces(*target, armors, offered);
			}
			auto list = CurrentOutfitList(actorID, armors);
			if (redressed) {
				list.actorPieces = std::move(redressed);  // else a group's, as its preview follows the write
			}
			CaptureWindow::SetOutfits(std::move(list));
		};
		// A new outfit, the source as stored under the window's unused name; no row changes and
		// nobody is redressed. The window selects the copy.
		request.onManageDuplicate = [actorID, armors](std::uint32_t outfit, const std::string& name) {
			if (const auto error = Library::Duplicate(outfit, name)) {
				CaptureWindow::SetError(*error);
				return;
			}
			const auto* copy = Library::FindByName(name);
			// The copy wears the items its source designates (DSGN, this game save's only).
			if (copy) {
				std::vector<StorageRules::Designation> designations;
				for (const auto& item : Storage::Designations(outfit)) {
					designations.push_back({ .outfit = copy->id, .item = item });
				}
				Storage::Designate(designations);
			}
			Notify(Strings::Format(Strings::Text::kHudSaved, name, copy ? copy->pieces.size() : 0));
			auto list = CurrentOutfitList(actorID, armors);
			list.duplicatedOutfit = copy ? copy->id : 0;
			CaptureWindow::SetOutfits(std::move(list));
		};
		AttachFolders(request, actorID, armors);
		if (!actor) {
			return;  // a group's Apply to #{Name}: AttachGroupApply
		}
		// Apply to #{Name}: each outfit as the library has it goes to the row the window chose,
		// its unticked items left off there, and on (ApplyOutfits), the window staying open; the
		// Dress page follows what they wear. Every outfit is checked before anything changes.
		request.onManageApply = [handle, actorID, armors, name = request.actorName, unloaded](const std::vector<CaptureWindow::ManageApply>& applies) {
			const auto& offered = g_offered;
			const auto  target = handle.get();
			if (!target) {
				CaptureWindow::SetError(Strings::Format(Strings::Text::kNoLongerHere, name));
				return;
			}
			std::vector<RE::TESObjectARMO*> basePieces;
			for (const auto& apply : applies) {
				const auto* stored = Library::Find(apply.outfit);
				if (!stored) {
					CaptureWindow::SetError(Strings::Get(Strings::Text::kOutfitNoLongerExists));
					return;
				}
				auto pieces = Library::LoadedPieces(*stored);
				if (pieces.empty()) {
					CaptureWindow::SetError(Strings::Get(Strings::Text::kNoLoadedPiece));
					return;
				}
				if (!Library::IsLayer(apply.outfit)) {
					basePieces = std::move(pieces);
				}
			}
			if (unloaded) {
				Assignments::ChangeAway(*target, ChangesOf(applies));
				auto list = CurrentOutfitList(actorID, armors);
				list.actorPieces = AwayActorPieces(*target, armors, offered);
				CaptureWindow::SetOutfits(std::move(list));
				return;
			}
			auto dressed = ApplyOutfits(*target, applies, armors, offered, basePieces);
			auto list = CurrentOutfitList(actorID, armors);  // after the dressing
			list.actorPieces = std::move(dressed);
			CaptureWindow::SetOutfits(std::move(list));
		};
	}

	// The actor's rows with the Situations page's rows put in, by situation, each keeping the
	// outfits gone from the library that the window did not show (OutfitRows::KeepGone).
	// Contract: game thread.
	OutfitRows::Rows RowsWith(RE::FormID actorID, const std::vector<CaptureWindow::RowEdit>& edits)
	{
		const auto       choices = Assignments::ChoicesOf(actorID);
		OutfitRows::Rows rows = choices ? choices->rows : OutfitRows::Rows{};
		for (const auto& [situation, row] : edits) {
			auto& stored = rows[OutfitRows::RowOf(situation)];
			stored = OutfitRows::KeepGone(row, stored, InLibrary);
		}
		return rows;
	}

	// What the Situations page's save of rows reads ahead of Assignments::SetRows to tell whether
	// it left what the actor wears as it was (SaveLeftWornAsIs): their choices, or nullopt for one
	// such a save always dresses: Livery has nothing on them, their rows wait for a dressing
	// (Assignments::MarkPending), or a group dresses them, whose record the save makes the user's own.
	// Contract: game thread.
	std::optional<Assignments::Choices> WornBeforeSave(RE::FormID actorID)
	{
		auto choices = Assignments::ChoicesOf(actorID);
		if (!choices || !choices->dressed || choices->pending) {
			return std::nullopt;
		}
		const auto groups = Assignments::MemberGroups(actorID);
		return groups && !groups->empty() ? std::nullopt : choices;
	}

	// Whether a save of rows left what `actor` wears as it was: the rows their base and their layer
	// are from are as `before` has them, no random row they wear gained a pick (`picks`), and what
	// is due for the rows now is what they wear (Assignments::WouldRedress). Such a save dresses
	// no one: a dressing in the same pieces would only take them off and put them on again.
	// Contract: game thread; after SetRows, `before` read ahead of it (WornBeforeSave).
	bool SaveLeftWornAsIs(RE::Actor& actor, const Assignments::Choices& before, const Assignments::Picks& picks)
	{
		const auto after = Assignments::ChoicesOf(actor.GetFormID());
		if (!after || picks.base != 0 || picks.layer || actor.IsDead()) {
			return false;
		}
		const auto same = [&before, &after](Situations::Situation situation) {
			const auto row = OutfitRows::RowOf(situation);
			return before.rows[row] == after->rows[row];
		};
		return same(before.worn) && (!before.layerRow || same(*before.layerRow)) && !Assignments::WouldRedress(actor, Assignments::SituationsNow(actor));
	}

	// The situation `actorID` wears now when `save` turns its Unequip weapons on: their hands are
	// emptied at once, with the window open; everyone else's wait for its close (g_unequipAtClose).
	// Contract: game thread; read ahead of WriteSituations, which changes the rules it compares.
	std::optional<Situations::Situation> TurnedOnUnequip(const CaptureWindow::SituationSave& save, RE::FormID actorID)
	{
		const auto choices = Assignments::ChoicesOf(actorID);
		if (!choices) {
			return std::nullopt;
		}
		const auto* old = SituationStore::RulesOf(choices->worn);
		const bool  turnsOn = old && !old->unequipWeapons && std::ranges::any_of(save.edits, [&choices](const auto& edit) {
			return edit.situation == choices->worn && edit.rules && edit.rules->unequipWeapons;
		});
		return turnsOn ? std::optional{ choices->worn } : std::nullopt;
	}

	// The places the never-worn mark may meet (Situations::PlaceFacts): those of every
	// situation's rules, and those the Add place popup offers.
	// Contract: game thread.
	std::vector<std::uint32_t> PlacesToTell(const SituationRules::PlaceChoices& choices)
	{
		std::vector<std::uint32_t> places;
		for (const auto situation : Situations::Order()) {
			if (const auto* rules = SituationStore::RulesOf(situation)) {
				for (const auto& row : rules->rows) {
					for (const auto& place : row.places) {
						places.push_back(place.formID);
					}
				}
			}
		}
		for (int i = 0; const auto* place = choices.At(i); ++i) {
			places.push_back(place->formID);
		}
		return places;
	}

	// the Situations page's save, Remove (a situation) and Restore Presets, and the check of the
	// Edit situation popup's conditions. Each but the check, which writes nothing, writes
	// situations.json first; a refused or failed write changes no row and redresses no one
	// (CLAUDE.md §2.1). Then the captured actor's rows change and the actors are redressed
	// (RedressCaptured, QueueRedress), and the window, still open, shows the situations and
	// the rows as they are now. For an actor whose 3D is not loaded (`unloaded`) their rows
	// change without a dressing (Assignments::MarkPending), the places and spells offered are
	// the player's, and nothing reads what applies to them (docs/target-switching.md §7).
	// `actor` is null while the window edits a group (§7): the places and spells are the
	// player's, nothing is checked, and AttachGroupRows replaces the save.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachSituations(CaptureWindow::Request& request, RE::Actor* actor, const std::vector<RE::TESObjectARMO*>& armors, bool unloaded)
	{
		const auto handle = actor ? actor->GetHandle() : RE::ActorHandle{};
		const auto actorID = actor ? actor->GetFormID() : RE::FormID{};
		request.restoreChanges = SituationStore::RestoreChanges();
		request.customSituations = Settings::CustomSituations();
		request.situationsEnabled = Settings::SituationsEnabled();
		request.actorIsPlayer = actor && actor->IsPlayerRef();
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (request.customSituations && (unloaded || !actor) && player) {
			request.places = Situations::PlacesAround(*player);
			request.spells = Situations::SpellsAround(*player);
			request.spellsWithPlayer = request.spells;
			request.allSpells = Situations::AllSpells();
		} else if (request.customSituations && actor) {
			request.places = Situations::PlacesAround(*actor);
			request.spells = Situations::SpellsAround(*actor);
			if (player && !request.actorIsPlayer) {
				request.spellsWithPlayer = request.spells;
				std::ranges::move(Situations::SpellsAround(*player), std::back_inserter(request.spellsWithPlayer));
				SituationRules::MergeSameSpells(request.spellsWithPlayer);
			}
			request.allSpells = Situations::AllSpells();
		}
		request.placeFacts = Situations::PlaceFacts(PlacesToTell(request.places));
		// The rows are made at once, so the window shows them, and dressed for in one Refresh,
		// at once, Live Preview on or off (RedressCaptured, the preview begun again on the
		// outfit selected on the page, else on what they wear). The row they wear, when random,
		// wears the outfit it gained first, or with `reroll` one of its outfits picked anew at
		// random. `refresh` (the page's Refresh) dresses them so with no row changed. A save of
		// rows alone that leaves what they wear as it was (SaveLeftWornAsIs) dresses no one, and
		// the preview stays as it is.
		request.onSituationsSave = [handle, actorID, armors, unloaded](const CaptureWindow::SituationSave& save) {
			const auto& offered = g_offered;
			// A group's member's Wardrobe ticks of an outfit they wear now: they wear it so for now,
			// a member still, and no row changes (docs/npc-groups.md §6); at once, Live Preview on or
			// off, or for one whose 3D is not loaded at their next dressing.
			if (save.memberTicks) {
				const auto                                target = handle.get();
				const auto&                               ticks = *save.memberTicks;
				std::optional<CaptureWindow::ActorPieces> redressed;
				if (target && unloaded) {
					Assignments::WearMemberTicks(*target, ticks.outfit, ticks.excluded, true);
					redressed = AwayActorPieces(*target, armors, offered);
				} else if (target) {
					const auto shown = save.previewPieces ? PickPieces(armors, *save.previewPieces) : std::vector<RE::TESObjectARMO*>{};
					redressed = DressCaptured(
						*target, [&] { Assignments::WearMemberTicks(*target, ticks.outfit, ticks.excluded, false); }, armors, offered,
						save.previewPieces ? &shown : nullptr);
				}
				auto list = CurrentOutfitList(actorID, armors);
				list.actorPieces = std::move(redressed);
				CaptureWindow::SetOutfits(std::move(list));
				return;
			}
			const bool written = !save.edits.empty() || !save.order.empty();
			const auto turnedOn = unloaded ? std::nullopt : TurnedOnUnequip(save, actorID);
			if (written) {
				if (const auto error = WriteSituations(save)) {
					CaptureWindow::SetError(*error);
					return;
				}
				// No HUD message for the save: the page saves as it is edited. The captured actor is
				// dressed for the changed conditions or order below, with the poll's message; the
				// others when the window closes, by the poll (Situations::SeeAnew), which waits
				// while it is open.
			}
			const auto                                target = handle.get();
			const auto                                shown = save.previewPieces ? PickPieces(armors, *save.previewPieces) : std::vector<RE::TESObjectARMO*>{};
			std::optional<CaptureWindow::ActorPieces> redressed;
			auto                                      pending = g_dressTicks;  // DressCaptured drops them
			const auto                                wearBefore = pending ? std::optional{ ShownWearOf(actorID) } : std::nullopt;
			if (target && unloaded) {
				// No die is a button for them (Request::unloaded), so `reroll` is unset. The Dress page
				// follows their Default as saved.
				if (!save.rows.empty() && Assignments::SetRows(*target, RowsWith(actorID, save.rows))) {
					Assignments::MarkPending(actorID);
					redressed = AwayActorPieces(*target, armors, offered);
				}
			} else if (target && (!save.rows.empty() || save.reroll || save.refresh)) {
				// Ahead of SetRows; a die's click and Refresh dress them whatever the rows.
				const auto before = save.rows.empty() || save.reroll || save.refresh ? std::nullopt : WornBeforeSave(actorID);
				auto       picks = save.rows.empty() ? std::optional<Assignments::Picks>{ Assignments::Picks{} } :
				                                       Assignments::SetRows(*target, RowsWith(actorID, save.rows));
				if (picks && save.reroll) {
					picks = Assignments::PickAnother(actorID, *save.reroll);  // after SetRows, from the rows as saved
				}
				if (picks && !(before && SaveLeftWornAsIs(*target, *before, *picks))) {
					redressed = RedressCaptured(*target, { .refresh = true, .picks = *picks }, armors, offered,
						save.previewPieces ? &shown : nullptr);
				}
			}
			// Changed conditions or order with no row dressed for above: what applies to them now
			// goes on at once, as the poll would put it on. When it is what they wear, nothing
			// runs, so the preview and the Dress page's ticks stay as they are.
			if (written && !redressed && target && !unloaded && !target->IsDead() && Assignments::WouldRedress(*target, Assignments::SituationsNow(*target))) {
				redressed = RedressCaptured(*target, {}, armors, offered, save.previewPieces ? &shown : nullptr);
			}
			// Unequip weapons turned on for the situation they still wear: after the dressings above,
			// which put a shield on again. A shield may come off, so the Dress page follows what
			// they wear, with its ticks not gone on yet kept over that when nothing else changed
			// it (OutfitList::keepTicks), which the window hands over again.
			bool followsTicks = false;
			if (const auto now = target && turnedOn ? Assignments::ChoicesOf(actorID) : std::nullopt; now && now->worn == *turnedOn) {
				followsTicks = pending && wearBefore && ShownWearOf(actorID) == wearBefore;
				redressed = DressCaptured(
					*target, [&] { Assignments::UnequipWeaponsWornFor(std::span{ &*turnedOn, 1 }, actorID); }, armors, offered, save.previewPieces ? &shown : nullptr);
				g_unequippedAtSave = actorID;
			}
			// A save that left what they wear as it was (a row they do not wear now, or one whose
			// outfit and items stay) keeps the Dress page's ticks not gone on yet, and the Dress
			// page keeps them too; one that changed it is what they wear now (docs/realtime-dress.md).
			if (!followsTicks && redressed && pending && wearBefore && ShownWearOf(actorID) == wearBefore) {
				g_dressTicks = std::move(pending);
				redressed.reset();
			}
			auto list = CurrentOutfitList(actorID, armors);  // after the rows changed
			list.actorPieces = std::move(redressed);
			list.keepTicks = followsTicks;
			CaptureWindow::SetOutfits(std::move(list));
		};
		// A user's situation with no conditions: it never applies, and nobody's rows change.
		request.onSituationCreate = [actorID, armors](const std::string& name, const std::string& color) {
			auto created = Situations::Situation::kDefault;
			if (const auto error = SituationStore::Create(name, color, created)) {
				CaptureWindow::SetError(*error);
				return;
			}
			Notify(Strings::Format(Strings::Text::kHudCreatedSituation, name));
			auto list = CurrentOutfitList(actorID, armors);
			list.createdSituation = created;
			CaptureWindow::SetOutfits(std::move(list));
		};
		// The source's conditions under a new name, right after it; nobody's rows change, and
		// nobody is redressed, as the new situation holds no outfit on any row.
		request.onSituationDuplicate = [actorID, armors](Situations::Situation source, const std::string& name) {
			auto created = Situations::Situation::kDefault;
			if (const auto error = SituationStore::Duplicate(source, name, created)) {
				CaptureWindow::SetError(*error);
				return;
			}
			Notify(Strings::Format(Strings::Text::kHudCreatedSituation, name));
			auto list = CurrentOutfitList(actorID, armors);
			list.createdSituation = created;
			CaptureWindow::SetOutfits(std::move(list));
		};
		// Every row of the situation goes (Assignments::ForgetSituation), and those wearing it
		// are taken out of it as Remove takes them out of a removed outfit.
		request.onSituationRemove = [handle, actorID, armors, unloaded](Situations::Situation situation) {
			const auto& offered = g_offered;
			const auto  name = SituationStore::Name(situation);
			const auto  holders = Assignments::HoldersOf(situation).size();
			if (const auto error = SituationStore::Remove(situation)) {
				CaptureWindow::SetError(*error);
				return;
			}
			const auto wearing = Assignments::ForgetSituation(situation);
			const auto text = holders == 0 ? Strings::Text::kHudRemovedSituation : holders == 1 ? Strings::Text::kHudRemovedSituationFromOne :
			                                                                                      Strings::Text::kHudRemovedSituationFrom;
			Notify(Strings::Format(text, name, holders));
			const auto                                target = handle.get();
			std::optional<CaptureWindow::ActorPieces> redressed;
			for (const auto id : wearing) {
				if (id == actorID && target && !unloaded) {
					redressed = RedressCaptured(*target, {}, armors, offered, nullptr);
				} else {
					QueueRedress(id);
				}
			}
			auto list = CurrentOutfitList(actorID, armors);
			list.actorPieces = std::move(redressed);
			CaptureWindow::SetOutfits(std::move(list));
		};
		// Nobody's rows change: a restored situation comes back empty in this save.
		request.onRestorePresets = [actorID, armors] {
			if (const auto error = SituationStore::RestorePresets()) {
				CaptureWindow::SetError(*error);
				return;
			}
			Notify(Strings::Get(Strings::Text::kHudRestoredPresets));
			g_situationsEdited = true;
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
		if (unloaded || !actor) {
			return;  // no check reads them
		}
		// The Edit situation popup's conditions, as edited, read for the actor now: nothing is
		// written and nobody is redressed.
		request.onCheckConditions = [handle](std::uint32_t ask, const std::vector<SituationRules::Row>& rows) {
			if (const auto target = handle.get()) {
				CaptureWindow::SetConditionsHeld(ask, Situations::RowsHold(*target, rows));
			}
		};
		// What applies to the actor now, for the Situation List's colours: nothing is written and
		// nobody is redressed.
		request.onCheckSituations = [handle](std::uint32_t ask) {
			if (const auto target = handle.get()) {
				CaptureWindow::SetSituationsNow(ask, Assignments::SituationsNow(*target));
			}
		};
	}

	// The Situations page's save while group `key` is the window's target (docs/target-switching.md
	// §7, docs/npc-groups.md §4): the situations' names, conditions and order go to
	// situations.json as for an actor, then the group's rows to group-rows.json in the form it keeps
	// (GroupTable::StoredForm, the outfits gone from the library kept, OutfitRows::KeepGone); each
	// write comes first, and a refused or failed one changes nothing after it. The members are
	// judged again once the window closes (GroupMembers::OnGroupsChanged); the window, still
	// open, shows the rows as written, and the preview on the actor in view follows them
	// (CurrentOutfitList). A die's click (`reroll`) draws that row's pick of the preview anew and
	// writes nothing: no member's draw changes. Refresh (`refresh`) needs nothing of its own: the
	// preview follows the situations that apply to the actor in view now, its picks kept.
	// Contract: game thread; after AttachSituations, whose save it replaces.
	void AttachGroupRows(CaptureWindow::Request& request, const std::string& key, const std::vector<RE::TESObjectARMO*>& armors)
	{
		request.onSituationsSave = [key, armors](const CaptureWindow::SituationSave& save) {
			if (!save.edits.empty() || !save.order.empty()) {
				if (const auto error = WriteSituations(save)) {
					CaptureWindow::SetError(*error);
					return;
				}
			}
			if (!save.rows.empty()) {
				if (const auto error = WriteGroupRows(key, save.rows)) {
					CaptureWindow::SetError(*error);
					return;
				}
				logger::info("Saved the rows of the group {} in group-rows.json.", key);  // no HUD message: the page saves as it is edited
			}
			if (g_memberPreview) {
				g_memberPreview->reroll = save.reroll;
			}
			CaptureWindow::SetOutfits(CurrentOutfitList(0, armors));
		};
	}

	// The Wardrobe page's Apply while group `key` is the window's target
	// (docs/target-switching.md §7): each library outfit (the selected one, or a base and a layer
	// selected together) goes to the group's row the window hands over, the Default or the
	// situation its popup offered, leaving the items unticked in its list off there, in one write
	// (GiveGroupRows), and the window, still open, shows the rows as written. Nothing moves from
	// the player's inventory.
	// Contract: game thread; after AttachManage, which sets no Apply for a group.
	void AttachGroupApply(CaptureWindow::Request& request, const std::string& key, const std::vector<RE::TESObjectARMO*>& armors)
	{
		request.onManageApply = [key, armors](const std::vector<CaptureWindow::ManageApply>& applies) {
			if (const auto error = GiveGroupRows(key, applies)) {
				CaptureWindow::SetError(*error);
				return;
			}
			CaptureWindow::SetOutfits(CurrentOutfitList(0, armors));
		};
	}

	// The Dress page's Update while a group is the window's target: the library outfit the
	// preview shows (Request::wornOutfit) takes the ticks less the layer's, after the popup that
	// names it (CLAUDE.md §2.1). The write comes first, and a refused or failed one changes
	// nothing. No row changes and no item is left off here (the ticks dress nobody). The group's
	// members with the outfit on a row wear it as saved from their next dressing, which the poll
	// runs once the window is closed (Assignments::MarkPending), and the preview on the actor in
	// view follows the outfit as written (CurrentOutfitList), its layer's items ticked as the row
	// leaves them.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachGroupUpdate(CaptureWindow::Request& request, const std::vector<RE::TESObjectARMO*>& armors)
	{
		request.onUpdateWorn = [armors](std::uint32_t outfit, const std::vector<std::size_t>& outfitPieces, const CaptureWindow::DressTicks&, bool removeMissing,
								   const std::vector<std::uint32_t>&) {
			if (const auto error = UpdateWornPieces(outfit, PickPieces(armors, outfitPieces), removeMissing, 0)) {
				CaptureWindow::SetError(*error);
				return;
			}
			for (const auto& use : Assignments::UsesOf(outfit)) {
				if (const auto groups = Assignments::MemberGroups(use.actor); groups && !groups->empty()) {
					Assignments::MarkPending(use.actor);
				}
			}
			CaptureWindow::SetOutfits(CurrentOutfitList(0, armors));
		};
	}

	// The Dress page's ticks while group `key` is the window's target (docs/realtime-dress.md): the
	// items of the outfit and the layer the preview shows (GroupTicks::outfit, layer) left unticked
	// are left off on the group's rows they are shown for, as an actor's ticks leave them
	// (OutfitRows::ExcludedByTicks: nothing for an outfit with none of its items ticked); the other
	// ticks give the group nothing. group-rows.json is written only for a change, first, and a
	// refused or failed write changes nothing (its error returned); the members are judged again
	// once the window closes (GroupMembers::OnGroupsChanged). After a write the preview and the
	// ticks stay as they are at the next SetOutfits (MemberPreview::keepTicks).
	// Contract: game thread; `armors` matches request.pieces index for index; g_memberPreview is
	// the group's.
	std::optional<std::string> WriteGroupTicks(const std::string& key, const std::vector<RE::TESObjectARMO*>& armors, const CaptureWindow::GroupTicks& ticks)
	{
		const auto                          ticked = PickPieces(armors, ticks.pieces);
		const auto                          armorOf = [](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); };
		const auto                          slotsOf = [](const RE::TESObjectARMO* a_piece) { return a_piece->GetSlotMask().underlying(); };
		std::vector<CaptureWindow::RowEdit> edits;
		const auto                          leaveOff = [&](Situations::Situation situation, std::uint32_t outfit) {
			const auto* stored = outfit != 0 ? Library::Find(outfit) : nullptr;
			if (!stored) {
				return;  // none, Nothing, or gone from the library
			}
			auto found = std::ranges::find(edits, situation, &CaptureWindow::RowEdit::situation);
			if (found == edits.end()) {
				edits.push_back({ .situation = situation, .row = ShownGroupRow(key, situation) });  // the base and the layer may share it
				found = std::prev(edits.end());
			}
			auto& row = found->row;
			if (std::ranges::find(row.outfits, outfit) == row.outfits.end()) {
				return;  // SetExcluded's contract: the outfit is on the row
			}
			if (auto excluded = OutfitRows::ExcludedByTicks(Library::LoadedPieces(*stored), OutfitRows::ExcludedOf(row, outfit), ticked, armorOf, slotsOf)) {
				OutfitRows::SetExcluded(row, outfit, std::move(*excluded));
			}
		};
		leaveOff(ticks.row, ticks.outfit);
		if (ticks.layerRow) {
			leaveOff(*ticks.layerRow, ticks.layer);
		}
		std::erase_if(edits, [&key](const CaptureWindow::RowEdit& a_edit) { return a_edit.row == ShownGroupRow(key, a_edit.situation); });
		if (edits.empty()) {
			return std::nullopt;
		}
		if (auto error = WriteGroupRows(key, edits)) {
			return error;
		}
		logger::info("Saved the items left off by the Dress page's ticks on the rows of the group {} in group-rows.json.", key);
		if (g_memberPreview) {
			g_memberPreview->keepTicks = true;
		}
		return std::nullopt;
	}

	// The Dress page's ticks while group `key` is the window's target, handed over as the window
	// closes or turns to another target (WriteGroupTicks); a refusal goes to the log, and the
	// window gets no list. A save of the Save page that dresses the group writes them itself
	// (SaveRequest::groupTicks).
	// Contract: game thread; `armors` matches request.pieces index for index. Queued before the
	// close or the switch, so g_memberPreview is still the group's.
	void AttachGroupTicks(CaptureWindow::Request& request, const std::string& key, const std::vector<RE::TESObjectARMO*>& armors)
	{
		request.onGroupTicks = [key, armors](const CaptureWindow::GroupTicks& ticks) {
			if (const auto error = WriteGroupTicks(key, armors, ticks)) {
				logger::warn("The items left off by the Dress page's ticks were not saved for the group {}: {}", key, *error);
			}
		};
	}

	// The Chests page and the chest editor (docs/chest-ui.md): each handler writes chests.json
	// first and changes nothing on a refused or failed write; no chest is worn, so no row or
	// dressing changes. The window, still open, shows the chests as written.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachChests(CaptureWindow::Request& request, RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors)
	{
		const auto actorID = actor.GetFormID();
		request.onChestCreate = [actorID, armors](const std::string& name, const std::string& color) {
			if (const auto error = Chests::Create(name, color)) {
				CaptureWindow::SetError(*error);
				return;
			}
			Notify(Strings::Format(Strings::Text::kHudCreatedChest, name));
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
		request.onChestUpdate = [actorID, armors](const CaptureWindow::ChestEdit& edit) {
			const auto* chest = Chests::Find(edit.chest);
			if (!chest) {
				CaptureWindow::SetError(Strings::Get(Strings::Text::kChestNoLongerExists));
				return;
			}
			const auto  oldName = chest->name;  // the update leaves `chest` stale
			const auto  oldColor = chest->color;
			std::size_t unloaded = 0;
			Chests::LoadedPieces(*chest, &unloaded);
			const auto picked = PickPieces(armors, edit.pieces);
			if (const auto error = Chests::Update(edit.chest, edit.name, picked, edit.color)) {
				CaptureWindow::SetError(*error);
				return;
			}
			auto text = edit.name == oldName ? std::format("Livery: updated the chest \"{}\" ({} items)", edit.name, picked.size()) :
			                                   std::format("Livery: updated the chest \"{}\", renamed from \"{}\" ({} items)", edit.name, oldName, picked.size());
			if (unloaded) {
				text += std::format("; {} items from plugins that are not loaded stay in it", unloaded);
			}
			if (edit.color != oldColor) {
				text += std::format("; color {}", edit.color);
			}
			logger::info("{}.", text);  // no HUD message: the editor saves as it is edited
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
		request.onChestRemove = [actorID, armors](std::uint32_t id) {
			const auto* chest = Chests::Find(id);
			const auto  name = chest ? chest->name : std::string{};  // read before Remove, which leaves `chest` stale
			if (const auto error = Chests::Remove(id)) {
				CaptureWindow::SetError(*error);
				return;
			}
			Notify(Strings::Format(Strings::Text::kHudRemovedChest, name));
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
	}

	// A row of the window's storage popups (docs/wardrobe-storage.md) as last handed over: whose
	// item it is and the values Storage finds it by.
	struct StorageRow
	{
		RE::FormID        owner = 0;     // 0 for a stored item or one on loan
		RE::FormID        borrower = 0;  // the actor it is on loan to (Manage Stored Items); 0 for none
		Storage::Identity identity;
		std::string       name;          // as its row shows it
		bool              worn = false;  // on loan and worn by them as listed
	};

	// Contract: game thread. The rows of CaptureWindow::StorageLists as the window has them, index
	// for index (ListStorageItems, ListLoans), so a row's Take or Store finds its item; cleared as
	// the window leaves the target (LeaveTarget).
	std::vector<StorageRow> g_storedRows;
	std::vector<StorageRow> g_storableRows;

	// What the storage popups' Outfits and Collections columns read (docs/wardrobe-storage.md §6):
	// each library outfit's and each collection's loaded armor, by id, and the items with a player
	// enchantment the outfits designate.
	struct WardrobeUses
	{
		std::vector<std::pair<std::uint32_t, std::unordered_set<RE::FormID>>> outfits;
		std::vector<std::pair<std::uint32_t, std::unordered_set<RE::FormID>>> collections;
		std::vector<StorageRules::Designation>                                designations;
	};

	// Contract: game thread.
	WardrobeUses WardrobeUsesNow()
	{
		const auto armorOf = [](const std::vector<PieceFile::PieceRef>& pieces) {
			std::unordered_set<RE::FormID> armor;
			for (const auto& piece : pieces) {
				if (const auto* form = PieceFile::ArmorOf(piece)) {
					armor.insert(form->GetFormID());
				}
			}
			return armor;
		};
		WardrobeUses uses;
		for (const auto& outfit : Library::Outfits()) {
			uses.outfits.emplace_back(outfit.id, armorOf(outfit.pieces));
			for (auto& item : Storage::Designations(outfit.id)) {
				uses.designations.push_back({ .outfit = outfit.id, .item = std::move(item) });
			}
		}
		for (const auto& chest : Chests::All()) {
			uses.collections.emplace_back(chest.id, armorOf(chest.pieces));
		}
		return uses;
	}

	// The Class column of `armor`'s rows (ArmorInfo::ClassOf) and its order; "" for none.
	std::pair<std::string, int> ClassColumnOf(const RE::TESObjectARMO& armor)
	{
		using ArmorInfo::ArmorClass;
		const auto armorClass = ArmorInfo::ClassOf(armor);
		const auto order = static_cast<int>(armorClass);
		switch (armorClass) {
		case ArmorClass::kLight:
			return { Strings::Get(Strings::Text::kClassLight), order };
		case ArmorClass::kHeavy:
			return { Strings::Get(Strings::Text::kClassHeavy), order };
		case ArmorClass::kClothing:
			return { Strings::Get(Strings::Text::kClassClothing), order };
		case ArmorClass::kJewelry:
			return { Strings::Get(Strings::Text::kClassJewelry), order };
		case ArmorClass::kOther:
			break;
		}
		return { std::string{}, order };
	}

	// A storage popup's row for the items with values `item` of `armor`, `count` of them: its
	// piece (name with the count, icon, marks), its columns, the outfits that use it (those
	// holding its armor; for a player enchantment, those of them that designate it) and the
	// collections of its armor.
	// Contract: game thread.
	CaptureWindow::StorageItem MakeStorageItem(RE::TESObjectARMO& armor, const Storage::Identity& item, std::size_t count, const WardrobeUses& uses)
	{
		auto* enchantment = item.enchantment != 0 ? RE::TESForm::LookupByID<RE::EnchantmentItem>(item.enchantment) : armor.formEnchanting;
		auto  piece = MakePiece(armor, CaptureWindow::PieceGroup::kCarried, false, CopyMarks{ enchantment, item.health });
		auto  name = item.name.empty() ? DisplayName(armor) : item.name;  // the name the player gave it, if any
		// Those alike on one row, counted as the game's inventory counts them.
		piece.name = count > 1 ? Strings::Format(Strings::Text::kStoredItemCount, name, count) : name;
		auto [className, classOrder] = ClassColumnOf(armor);
		CaptureWindow::StorageItem shown{ .piece = std::move(piece),
			.name = std::move(name),
			.count = count,
			.health = item.health,
			.className = std::move(className),
			.classOrder = classOrder };
		for (const auto& [id, held] : uses.outfits) {
			const auto designates = [&](const StorageRules::Designation& designation) { return designation.outfit == id && StorageRules::Designates(designation.item, item); };
			if (held.contains(item.item) && (item.enchantment == 0 || std::ranges::any_of(uses.designations, designates))) {
				shown.outfits.push_back(id);
			}
		}
		for (const auto& [id, held] : uses.collections) {
			if (held.contains(item.item)) {
				shown.collections.push_back(id);
			}
		}
		return shown;
	}

	// Adds `items` (Storage::Stored or Candidates), by name, to a storage popup's list `shown` and
	// to its rows `rows`, index for index. `owner`: whose they are, 0 for stored ones.
	// Contract: game thread.
	void ListStorageItems(std::vector<Storage::Item> items, RE::FormID owner, bool fromPlayer, std::vector<CaptureWindow::StorageItem>& shown,
		std::vector<StorageRow>& rows, const WardrobeUses& uses)
	{
		std::erase_if(items, [](const Storage::Item& item) { return !item.armor; });
		for (const auto& item : items) {
			auto row = MakeStorageItem(*item.armor, item.identity, item.count, uses);
			row.fromPlayer = fromPlayer;
			row.lendable = owner == 0 && item.identity.enchantment == 0;
			rows.push_back({ .owner = owner, .identity = item.identity, .name = row.name });
			shown.push_back(std::move(row));
		}
	}

	// Whether the Dress page's ticks not gone on yet (g_dressTicks) leave off the item `item` of
	// `armor` that the window's actor `actorID` wears: its armor unticked, or another item of it
	// ticked. Never for one whose 3D is not loaded, whose ticks move nothing.
	// Contract: game thread.
	bool UntickedOnDressPage(RE::FormID actorID, const RE::TESObjectARMO& armor, const StorageRules::Identity& item)
	{
		const auto actor = g_dressTicks && !g_dressTicks->away ? g_dressTicks->actor.get() : nullptr;
		if (!actor || actor->GetFormID() != actorID) {
			return false;
		}
		if (std::ranges::find(g_dressTicks->ticked, &armor) == g_dressTicks->ticked.end()) {
			return true;
		}
		const auto ofArmor = [&armor](const StorageRules::Identity& ticked) { return ticked.item == armor.GetFormID(); };
		return std::ranges::any_of(g_dressTicks->items, ofArmor) &&
		       std::ranges::none_of(g_dressTicks->items, [&item](const StorageRules::Identity& ticked) { return StorageRules::SameItem(ticked, item); });
	}

	// Adds the items on loan to `shown` and `rows`, as ListStorageItems adds the stored ones: those
	// alike lent to one actor and worn, or carried, by them alike on one row, with whose they are
	// on the person mark (StorageItem::holder); one the window's actor wears that the Dress page's
	// ticks leave off (UntickedOnDressPage) reads as held, though it comes off only as the ticks
	// go on, and Take still takes it as worn. The player's may be taken (Storage::EndPlayerLoan),
	// and an NPC's while their 3D is loaded (MoveFromBorrower), one they wear after Take asks
	// (StorageItem::borrower).
	// Contract: game thread.
	void ListLoans(std::vector<CaptureWindow::StorageItem>& shown, std::vector<StorageRow>& rows, const WardrobeUses& uses)
	{
		struct Lent
		{
			RE::FormID             actor = 0;
			RE::TESObjectARMO*     armor = nullptr;
			StorageRules::Identity item;
			bool                   worn = false;
			std::size_t            count = 1;
		};
		std::vector<Lent> lent;
		for (const auto& loan : Storage::Loans()) {
			auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(loan.item.item);
			if (!armor) {
				continue;
			}
			auto*      borrower = RE::TESForm::LookupByID<RE::Actor>(loan.actor);
			const bool worn = borrower && WearsItem(*borrower, *armor, loan.item);
			const auto same = std::ranges::find_if(lent, [&](const Lent& listed) { return listed.actor == loan.actor && listed.worn == worn && StorageRules::SameItem(listed.item, loan.item); });
			if (same != lent.end()) {
				++same->count;
			} else {
				lent.push_back({ .actor = loan.actor, .armor = armor, .item = loan.item, .worn = worn });
			}
		}
		const auto* player = RE::PlayerCharacter::GetSingleton();
		for (const auto& entry : lent) {
			const bool toPlayer = player && entry.actor == player->GetFormID();
			const bool shownWorn = entry.worn && !UntickedOnDressPage(entry.actor, *entry.armor, entry.item);
			auto       row = MakeStorageItem(*entry.armor, entry.item, entry.count, uses);
			if (toPlayer) {
				row.holder = Strings::Get(shownWorn ? Strings::Text::kWornByYou : Strings::Text::kInYourInventory);
			} else {
				auto*      borrower = RE::TESForm::LookupByID<RE::Actor>(entry.actor);
				const auto label = ActorLabel(entry.actor);
				row.holder = Strings::Format(shownWorn ? Strings::Text::kWornBy : Strings::Text::kHeldBy, label);
				row.takeable = borrower && borrower->Is3DLoaded();
				if (!row.takeable) {
					row.holder += "\n" + std::string{ Strings::Get(Strings::Text::kNotAvailableUntilNearby) };
				} else if (entry.worn) {
					row.borrower = label;
				}
			}
			rows.push_back({ .borrower = entry.actor, .identity = entry.item, .name = row.name, .worn = entry.worn });
			shown.push_back(std::move(row));
		}
	}

	// The stored items and those on loan, as Manage Stored Items lists them and its link counts
	// them.
	// Contract: game thread.
	void ListStored(CaptureWindow::StorageLists& lists, const WardrobeUses& uses)
	{
		lists.stored.clear();
		g_storedRows.clear();
		ListStorageItems(Storage::Stored(), 0, false, lists.stored, g_storedRows, uses);
		ListLoans(lists.stored, g_storedRows, uses);
	}

	void ListStored(CaptureWindow::StorageLists& lists)
	{
		ListStored(lists, WardrobeUsesNow());
	}

	// The armor the Wardrobe knows, which alone may be stored (docs/wardrobe-storage.md §3): the
	// loaded pieces of every outfit and of every collection, offered in the window or not.
	// Contract: game thread.
	std::unordered_set<RE::FormID> WardrobeArmor()
	{
		std::unordered_set<RE::FormID> known;
		const auto                     add = [&known](const std::vector<PieceFile::PieceRef>& pieces) {
			for (const auto& piece : pieces) {
				if (const auto* armor = PieceFile::ArmorOf(piece)) {
					known.insert(armor->GetFormID());
				}
			}
		};
		for (const auto& outfit : Library::Outfits()) {
			add(outfit.pieces);
		}
		for (const auto& chest : Chests::All()) {
			add(chest.pieces);
		}
		return known;
	}

	// Storage's rule on an item `ownerID` carries: of armor the Wardrobe knows (`known`,
	// WardrobeArmor), and not a copy Livery added to them (Dressing::IsAddedCopy).
	// Contract: game thread; `known` outlives the rule.
	Storage::Allowed StorableFor(RE::FormID ownerID, const std::unordered_set<RE::FormID>& known)
	{
		return [&known, copies = Assignments::AddedCopiesOf(ownerID)](RE::TESObjectARMO& armor, const RE::ExtraDataList* extra) {
			return known.contains(armor.GetFormID()) && !Dressing::IsAddedCopy(armor, extra, copies);
		};
	}

	// The lists of Manage Stored Items' tabs as the game has them now (docs/wardrobe-storage.md §6):
	// the stored items and those on loan, then the player's items that may be stored, whoever the
	// window's target is, never an NPC's. A plain one the plain limit refuses (§3) is greyed with
	// the reason.
	// Contract: game thread, no preview on (Storage's contract: it dresses through the inventory).
	CaptureWindow::StorageLists StorageListsNow()
	{
		CaptureWindow::StorageLists lists;
		const auto                  uses = WardrobeUsesNow();
		ListStored(lists, uses);
		g_storableRows.clear();
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return lists;
		}
		const auto known = WardrobeArmor();
		const auto playerID = player->GetFormID();
		ListStorageItems(Storage::Candidates(*player, StorableFor(playerID, known)), playerID, true, lists.storable, g_storableRows, uses);
		for (std::size_t i = 0; i < lists.storable.size(); ++i) {
			if (Storage::RefusesPlain(g_storableRows[i].identity)) {
				lists.storable[i].takeable = false;
				lists.storable[i].refusal = Strings::Get(Strings::Text::kPlainInWardrobe);
			}
		}
		return lists;
	}

	// What a Take or a Store did: how many items moved, and the names of those that did not.
	struct StorageMoves
	{
		std::size_t moved = 0;
		std::string failed;
	};

	void AddFailedMove(StorageMoves& moves, const std::string& name)
	{
		moves.failed += (moves.failed.empty() ? "" : Strings::Get(Strings::Text::kListSeparator)) + name;
	}

	// Manage Stored Items' Take: each ticked row's item goes to the player, one at a time; one on
	// loan to the player stays where it is and is no longer on loan (Storage::EndPlayerLoan); one
	// on loan to an NPC comes from them (MoveFromBorrower; one they wear only for a row of one they
	// wear, as Take asked).
	// Contract: as StorageListsNow's; `items` index g_storedRows.
	StorageMoves TakeStoredRows(const std::vector<std::size_t>& items)
	{
		const auto*  player = RE::PlayerCharacter::GetSingleton();
		StorageMoves moves;
		for (const auto index : items) {
			if (index >= g_storedRows.size()) {
				continue;
			}
			const auto& row = g_storedRows[index];
			bool        taken = false;
			if (row.borrower == 0) {
				taken = Storage::Take(row.identity);
			} else if (player && row.borrower == player->GetFormID()) {
				taken = Storage::EndPlayerLoan(row.identity);
			} else {
				taken = MoveFromBorrower(row.borrower, row.identity, row.worn, Storage::TakeLoan);
			}
			if (taken) {
				++moves.moved;
			} else {
				AddFailedMove(moves, row.name);
			}
		}
		return moves;
	}

	// Your Inventory's Store: each ticked row's item goes from the player into the storage, one at
	// a time, under the rules it was listed by (Storage::Store asks them again). A plain one the
	// plain limit refuses, judged right before its move, stays with them, told as a save tells it
	// (docs/wardrobe-storage.md §3).
	// Contract: as StorageListsNow's; `items` index g_storableRows.
	StorageMoves StoreRows(const std::vector<std::size_t>& items)
	{
		StorageMoves             moves;
		std::vector<std::string> kept;
		const auto               known = WardrobeArmor();
		for (const auto index : items) {
			if (index >= g_storableRows.size()) {
				continue;
			}
			const auto& row = g_storableRows[index];
			auto*       owner = RE::TESForm::LookupByID<RE::Actor>(row.owner);
			if (owner && Storage::RefusesPlain(row.identity)) {
				const auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(row.identity.item);
				kept.push_back(armor ? DisplayName(*armor) : row.name);
				Notify(Strings::Format(Strings::Text::kHudPlainKept, kept.back()));
				continue;
			}
			if (owner && Storage::Store(*owner, row.identity, StorableFor(row.owner, known))) {
				++moves.moved;
			} else {
				AddFailedMove(moves, row.name);
			}
		}
		LogKept(std::move(kept));
		return moves;
	}

	// The collection editor's leave (docs/wardrobe-storage.md §8.7): of each of `armor` (FormIDs) one
	// of the player's items goes into the storage, under Store's rules, as its row shows one: the
	// most tempered with no player enchantment, else the most tempered other; none with Inventory
	// only. One the plain limit refuses stays with them, told as a save tells it. What went in is
	// the window's log (LogStored) and goes into Recently Saved's history (NoteRecentItems).
	// Contract: as StorageListsNow's; `actor` is the window's.
	StorageMoves StoreCollectionItems(RE::Actor& actor, const std::vector<std::uint32_t>& armor)
	{
		StorageMoves moves;
		auto*        player = RE::PlayerCharacter::GetSingleton();
		if (!player || Settings::PlayerEquipmentMode() == Settings::PlayerEquipment::kInventoryOnly) {
			return moves;
		}
		const auto               known = WardrobeArmor();
		const auto               allowed = StorableFor(player->GetFormID(), known);
		std::vector<LoggedItem>  stored;
		std::vector<std::string> kept;
		for (const auto wanted : armor) {
			std::vector<Storage::Identity> values;
			for (const auto& candidate : Storage::Candidates(*player, allowed)) {
				if (candidate.identity.item == wanted) {
					values.push_back(candidate.identity);
				}
			}
			auto pick = StorageRules::PickedFor(values, std::nullopt);
			if (!pick && !values.empty()) {
				pick = static_cast<std::size_t>(std::ranges::max_element(values, {}, &Storage::Identity::health) - values.begin());
			}
			if (!pick) {
				continue;  // none of theirs: stored already, worn, or never carried
			}
			const auto& item = values[*pick];
			const auto* form = RE::TESForm::LookupByID<RE::TESObjectARMO>(item.item);
			const auto  name = !item.name.empty() ? item.name : form ? DisplayName(*form) :
			                                                           std::string{};
			if (Storage::RefusesPlain(item)) {
				Notify(Strings::Format(Strings::Text::kHudPlainKept, name));
				kept.push_back(name);
				continue;
			}
			if (Storage::Store(*player, item, allowed)) {
				++moves.moved;
				stored.push_back({ .identity = item, .owner = player->GetFormID() });
			} else {
				AddFailedMove(moves, name);
			}
		}
		LogStored(actor, stored);
		LogKept(std::move(kept));
		if (!stored.empty()) {
			std::vector<StorageRules::Identity> items;
			for (const auto& item : stored) {
				items.push_back(item.identity);
			}
			NoteRecentItems(std::move(items));
		}
		return moves;
	}

	// The Retrieve popup's Retrieve: each ticked row's items, as many as the row counts, go to the
	// player one at a time (Storage::Take), and the log counts them no more.
	// Contract: as StorageListsNow's; `rows` index g_storeLogShown.
	StorageMoves RetrieveRows(const std::vector<std::size_t>& rows)
	{
		StorageMoves moves;
		for (const auto index : rows) {
			if (index >= g_storeLogShown.size()) {
				continue;
			}
			const auto& row = g_storeLogShown[index];
			std::size_t taken = 0;
			while (taken < row.count && Storage::Take(row.identity)) {
				++taken;
			}
			moves.moved += taken;
			const auto logged = std::ranges::find_if(g_storeLog, [&row](const LoggedItem& item) {
				return item.owner == row.owner && StorageRules::SameItem(item.identity, row.identity);
			});
			if (logged != g_storeLog.end()) {
				logged->count -= (std::min)(logged->count, taken);
			}
			if (taken < row.count) {
				AddFailedMove(moves, row.name);
			}
		}
		return moves;
	}

	// The player's armor among `armors` that Player's Inventory lists for `actor` now, as
	// AddPlayerPieces listed it as the window opened: what the player offers (OfferedPlayerArmor)
	// and `inventory`, the actor's armor (CollectArmor), lacks; none for the player.
	// Contract: game thread; no preview on the player.
	std::vector<RE::TESObjectARMO*> OfferedNow(RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors, const std::vector<InventoryArmor>& inventory)
	{
		std::vector<RE::TESObjectARMO*> offered;
		auto*                           player = RE::PlayerCharacter::GetSingleton();
		if (!player || actor.IsPlayerRef()) {
			return offered;
		}
		for (const auto& piece : OfferedPlayerArmor(*player)) {
			if (std::ranges::find(armors, piece.armor) != armors.end() && std::ranges::find(inventory, piece.armor, &InventoryArmor::armor) == inventory.end()) {
				offered.push_back(piece.armor);
			}
		}
		return offered;
	}

	// A Take or a Store of the storage popups: what moves the items, the HUD message for those
	// that moved ({0}: how many) and the window's error for those that did not ({0}: their names).
	struct StorageMove
	{
		std::function<StorageMoves()> run;
		Strings::Text                 hud;     // the HUD message for the items moved
		Strings::Text                 hudOne;  // the same for one item
		Strings::Text                 failed;
	};

	// A request of the storage popups with the window open: `move` (none for the lists alone) runs
	// with no preview on, as the preview dresses through the inventory and its copies are no real
	// items; then the lists are read and the preview begins again on what the actor wears, on the
	// actor in view, as after a dressing (DressCaptured). A Take of an item an NPC wears rebuilds
	// their model itself (MoveFromBorrower).
	// The window gets the lists (SetOutfits), with what did not move as its error and, after a
	// move, the actor's pieces as they are now, the player's armor listed under Player's Inventory
	// read again (g_offered), with its ticks kept (OutfitList::keepTicks). The ticks handed over
	// are dropped, their items' values and places as they were: the window hands them over again.
	// Contract: game thread; `armors` as DressCaptured's.
	void RunStorageRequest(RE::ActorHandle handle, const std::string& name, const std::vector<RE::TESObjectARMO*>& armors, const StorageMove* move)
	{
		const auto actor = handle.get();
		if (!actor) {
			CaptureWindow::SetError(Strings::Format(Strings::Text::kNoLongerHere, name));
			return;
		}
		const bool previewing = OutfitPreview::IsActive();
		if (previewing) {
			OutfitPreview::End();
		}
		const auto moves = move ? move->run() : StorageMoves{};
		if (moves.moved > 0) {
			Notify(Strings::Format(moves.moved == 1 ? move->hudOne : move->hud, moves.moved));
		}
		auto        lists = StorageListsNow();
		std::size_t skipped = 0;
		std::size_t substituted = 0;
		const auto  inventory = CollectArmor(*actor, skipped, substituted);
		g_capturedGaps = GapsOf(Assignments::ChoicesOf(actor->GetFormID()), inventory);  // before the preview begins again
		// The same: they read the inventories. The Dress page follows what they carry now.
		if (moves.moved > 0) {
			g_offered = OfferedNow(*actor, armors, inventory);
		}
		auto pieces = moves.moved > 0 ? std::optional{ CurrentActorPieces(*actor, inventory, armors, g_offered) } : std::nullopt;
		if (previewing) {
			const auto inView = g_inView.get();
			const auto reason = inView ? OutfitPreview::Begin(*inView, WornArmors(inventory)) : std::string{ Strings::Get(Strings::Text::kPreviewCharacterGone) };
			if (!reason.empty()) {
				CaptureWindow::RefusePreview(reason);
			}
		}
		auto list = CurrentOutfitList(actor->GetFormID(), armors);
		list.storage = std::move(lists);
		if (!moves.failed.empty()) {
			list.error = Strings::Format(move->failed, moves.failed);
		}
		if (pieces) {
			g_dressTicks.reset();
			list.actorPieces = std::move(*pieces);
			list.keepTicks = true;
		}
		CaptureWindow::SetOutfits(std::move(list));
	}

	// The Wardrobe page's storage popups (docs/wardrobe-storage.md): Manage Stored Items' lists,
	// its tabs' Take and Store, for the rows the user ticked. Each moves the player's real
	// items one at a time and creates, copies or deletes none (Storage); a move that did not take
	// changes nothing else and is named to the user. No outfit, row or dressing changes.
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachStorage(CaptureWindow::Request& request, RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors)
	{
		ListStored(request.storage);  // for the link's count; the popup asks for both lists
		request.onStorageList = [handle = actor.GetHandle(), name = request.actorName, armors] { RunStorageRequest(handle, name, armors, nullptr); };
		request.onStore = [handle = actor.GetHandle(), name = request.actorName, armors](const std::vector<std::size_t>& items) {
			const StorageMove move{ [&items] { return StoreRows(items); }, Strings::Text::kHudStored, Strings::Text::kHudStoredOne, Strings::Text::kCouldNotStore };
			RunStorageRequest(handle, name, armors, &move);
		};
		request.onTake = [handle = actor.GetHandle(), name = request.actorName, armors](const std::vector<std::size_t>& items) {
			const StorageMove move{ [&items] { return TakeStoredRows(items); }, Strings::Text::kHudTookStored, Strings::Text::kHudTookStoredOne, Strings::Text::kCouldNotTake };
			RunStorageRequest(handle, name, armors, &move);
		};
		// The collection editor's leave stores an item of the armor its visit added
		// (docs/wardrobe-storage.md §8.7).
		request.onChestStore = [handle = actor.GetHandle(), name = request.actorName, armors](const std::vector<std::uint32_t>& armor) {
			const StorageMove move{ [&armor, handle] {
									   const auto actor = handle.get();
									   return actor ? StoreCollectionItems(*actor, armor) : StorageMoves{};
								   },
				Strings::Text::kHudStored, Strings::Text::kHudStoredOne, Strings::Text::kCouldNotStore };
			RunStorageRequest(handle, name, armors, &move);
		};
		// The last save's stored items (docs/wardrobe-storage.md §6.2), kept across a switch.
		request.storeLog = StoreLogNow();
		request.onRetrieve = [handle = actor.GetHandle(), name = request.actorName, armors](const std::vector<std::size_t>& rows) {
			const StorageMove move{ [&rows] { return RetrieveRows(rows); }, Strings::Text::kHudTookStored, Strings::Text::kHudTookStoredOne, Strings::Text::kCouldNotTake };
			RunStorageRequest(handle, name, armors, &move);
		};
	}

	std::optional<std::string> SwitchToOpenedOn();

	// The Groups page (docs/npc-groups.md §9): each handler writes groups.json first (Duplicate and
	// Remove group-rows.json after it) and changes nothing on a refused or failed write, but for
	// GroupStore's Commit's one case; one that took has the NPCs loaded now judged again
	// (GroupMembers::OnGroupsChanged), who wait while the window is open. The window, still open,
	// shows the groups as written, the window's group target by its name now; with that group
	// removed it turns back to the actor it opened on (SwitchToOpenedOn).
	// Contract: game thread; `armors` matches request.pieces index for index.
	void AttachGroups(CaptureWindow::Request& request, RE::Actor& actor, const std::vector<RE::TESObjectARMO*>& armors)
	{
		const auto actorID = actor.GetFormID();
		request.groups = GroupInfos();
		request.groupRestoreChanges = GroupRestoreChanges();
		request.groupFactions = GroupFactionChoices(actor);
		request.groupRaces = GroupRaceChoices();
		// A new group at the bottom of the list. The window selects it.
		request.onGroupCreate = [actorID, armors](const std::string& name, const std::string& color) {
			std::string created;
			if (const auto error = GroupStore::Create(name, color, created)) {
				CaptureWindow::SetError(*error);
				return;
			}
			GroupMembers::OnGroupsChanged();
			Notify(Strings::Format(Strings::Text::kHudCreatedGroup, name));
			auto list = CurrentOutfitList(actorID, armors);
			list.createdGroup = std::move(created);
			CaptureWindow::SetOutfits(std::move(list));
		};
		// The source's conditions and rows under a new name, right after it: the copy takes the
		// source's members, in the same outfits (GroupMembers::OnGroupsChanged). The window selects it.
		request.onGroupDuplicate = [actorID, armors](const std::string& key, const std::string& name) {
			std::string created;
			if (const auto error = GroupStore::Duplicate(key, name, created)) {
				CaptureWindow::SetError(*error);
				return;
			}
			GroupMembers::OnGroupsChanged();
			Notify(Strings::Format(Strings::Text::kHudCreatedGroup, name));
			auto list = CurrentOutfitList(actorID, armors);
			list.createdGroup = std::move(created);
			CaptureWindow::SetOutfits(std::move(list));
		};
		// The selected group's name and conditions and the list's order, in one write.
		request.onGroupsSave = [actorID, armors](const std::optional<CaptureWindow::GroupEdit>& edit, const std::vector<std::string>& order) {
			std::vector<GroupStore::Edit> edits;
			if (edit) {
				edits.push_back({ .key = edit->key, .name = edit->name, .conditions = edit->conditions, .color = edit->color });
			}
			if (const auto error = GroupStore::Apply(edits, order)) {
				CaptureWindow::SetError(*error);
				return;
			}
			GroupMembers::OnGroupsChanged();
			// No HUD message: the page saves as it is edited, as the Situations page does.
			if (edit) {
				logger::info("Livery: saved the group \"{}\"{}{}", edit->name, edit->conditions ? " with its conditions" : "", order.empty() ? "" : " and the groups' order");
			} else {
				logger::info("Livery: saved the groups' order");
			}
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
		request.onGroupRemove = [actorID, armors](const std::string& key) {
			const auto name = GroupName(key);  // read before Remove, which replaces the table
			if (const auto error = GroupStore::Remove(key)) {
				CaptureWindow::SetError(*error);
				return;
			}
			GroupMembers::OnGroupsChanged();
			Notify(Strings::Format(Strings::Text::kHudRemovedGroup, name));
			std::optional<std::string> refusal;
			if (key == g_groupTarget) {
				// A refused switch leaves the window on the group, saying why, with the lists as
				// written: SetError would not outlast SetOutfits, so the list carries it.
				refusal = SwitchToOpenedOn();
				if (!refusal) {
					return;
				}
			}
			auto list = CurrentOutfitList(actorID, armors);
			list.error = refusal.value_or(std::string{});
			CaptureWindow::SetOutfits(std::move(list));
		};
		request.onGroupRestorePresets = [actorID, armors] {
			if (const auto error = GroupStore::RestorePresets()) {
				CaptureWindow::SetError(*error);
				return;
			}
			GroupMembers::OnGroupsChanged();
			Notify(Strings::Get(Strings::Text::kHudRestoredGroupPresets));
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
		// Clear Group Outfits on group `key`, the Dress page's on the window's group or the Groups
		// page's on the selected one: every outfit leaves its rows (GroupStore::ClearRows), its name
		// and conditions staying. With the group the window's target, the preview on the actor in
		// view follows the rows as written (CurrentOutfitList).
		request.onClearGroup = [actorID, armors](const std::string& key) {
			if (const auto error = GroupStore::ClearRows(key)) {
				CaptureWindow::SetError(*error);
				return;
			}
			logger::info("Cleared the rows of the group {} in group-rows.json.", key);
			GroupMembers::OnGroupsChanged();
			CaptureWindow::SetOutfits(CurrentOutfitList(actorID, armors));
		};
	}

	// The player's armor under Player's Inventory, for an NPC: the forms the NPC does
	// not carry; the others are listed once, under the NPC's own headings. Returns the armor
	// it added. `copiesLeftOut`: a form the NPC does not carry is not listed only because the
	// player has nothing of it but copies Livery added to them (OfferedPlayerArmor).
	// Contract: game thread; `armors` matches `pieces` index for index.
	std::vector<RE::TESObjectARMO*> AddPlayerPieces(RE::Actor& actor, std::vector<RE::TESObjectARMO*>& armors, std::vector<CaptureWindow::Piece>& pieces,
		bool& copiesLeftOut)
	{
		std::vector<RE::TESObjectARMO*> added;
		copiesLeftOut = false;
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player || actor.IsPlayerRef()) {
			return added;
		}
		std::vector<RE::TESObjectARMO*> copiesOnly;
		for (const auto& offered : OfferedPlayerArmor(*player, &copiesOnly)) {
			if (std::ranges::find(armors, offered.armor) == armors.end()) {
				pieces.push_back(MakePiece(*offered.armor, CaptureWindow::PieceGroup::kPlayer, false, offered.marks));
				armors.push_back(offered.armor);
				added.push_back(offered.armor);
			}
		}
		copiesLeftOut = std::ranges::any_of(copiesOnly, [&armors](RE::TESObjectARMO* a_armor) { return std::ranges::find(armors, a_armor) == armors.end(); });
		return added;
	}

	// The armor of the stored items and of those on loan (Storage::Stored, Loans) that `armors`
	// lacks, listed as pieces nobody carries (PieceIndex): the Dress page's Stored Items rows show
	// every one, and an item a Take or a Retrieve hands the player finds its armor listed.
	// Contract: game thread; `armors` matches `pieces` index for index.
	void AddStoredPieces(std::vector<RE::TESObjectARMO*>& armors, std::vector<CaptureWindow::Piece>& pieces)
	{
		for (const auto& stored : Storage::Stored()) {
			if (stored.armor) {
				PieceIndex(stored.armor, armors, pieces);
			}
		}
		for (const auto& loan : Storage::Loans()) {
			if (auto* armor = RE::TESForm::LookupByID<RE::TESObjectARMO>(loan.item.item)) {
				PieceIndex(armor, armors, pieces);
			}
		}
	}

	// [Debug] VariationTest's armor (VariationTest::HeldArmor) that `armors` lacks, listed as pieces
	// nobody carries, and the indices of every one of it in `armors`, ascending
	// (CaptureWindow::Request::variationTest). Empty while it is off.
	// Contract: game thread; `armors` matches `pieces` index for index.
	std::vector<std::size_t> AddVariationTestPieces(std::vector<RE::TESObjectARMO*>& armors, std::vector<CaptureWindow::Piece>& pieces)
	{
		const auto& test = VariationTest::HeldArmor();
		if (test.empty()) {
			return {};
		}
		// A set, as PieceIndex's search through `armors` for each of thousands of armor would not do.
		std::unordered_set<RE::TESObjectARMO*> listed(armors.begin(), armors.end());
		for (auto* armor : test) {
			if (listed.insert(armor).second) {
				armors.push_back(armor);
				pieces.push_back(MakePiece(*armor, CaptureWindow::PieceGroup::kNotCarried, false, CopyMarks{ armor->formEnchanting }));
			}
		}
		const std::unordered_set<RE::TESObjectARMO*> wanted(test.begin(), test.end());
		std::vector<std::size_t>                     indices;
		for (std::size_t i = 0; i < armors.size(); ++i) {
			if (wanted.contains(armors[i])) {
				indices.push_back(i);
			}
		}
		return indices;
	}

	// The actor the hotkey opened the window on, which the target dropdown offers second; kept
	// while the window switches, cleared as it closes.
	// Contract: game thread.
	RE::FormID g_openedOn = 0;

	// Leaves the window's actor as the window's close leaves them: the preview ends on them, they
	// are dressed in the Dress page's ticks (g_dressTicks), the
	// actors the Wardrobe page or the Situations page left for the close are redressed, those who
	// wear a situation whose Unequip weapons was turned on have their hands emptied (but the
	// window's actor, whose were at the save: g_unequippedAtSave), the poll
	// sees everyone anew when the situations' conditions or order changed (Situations::SeeAnew),
	// and an NPC looks where they like again. The movement hold stays: it is on the actor the
	// camera shows, whom a switch to a far actor or a group keeps (MovementHold::End at the
	// close). A group the window edited is left too. The NPC is judged for the NPC groups again
	// (GroupMembers::Reconsider): the window may have left them assigned by hand no more.
	// `gameHalts`: the window shows the next target with Live Preview off, so the game freezes
	// (OutfitPreview::End).
	// Contract: game thread, as the window closes or switches to another target
	// (docs/target-switching.md §4).
	void LeaveTarget(bool gameHalts = false)
	{
		// An Edit page's session its Done did not end (docs/wardrobe-edit.md §4): the outfit stays as
		// written, nothing is stored or designated, and the settings for armor it no longer holds
		// go (ForgetArmorLeft), a group's session too; the actor wearing it, or holding it on a row
		// while its layer flags changed, is dressed anew by the poll.
		const auto edited = g_capturedActor != 0 ? g_capturedActor : g_awayActor;  // the window's actor
		const auto session = std::exchange(g_editSession, std::nullopt);
		if (session) {
			ForgetArmorLeft(session->start, edited);
		}
		if (session && edited != 0) {
			const auto* now = Library::Find(session->start.id);
			const bool  holds = std::ranges::any_of(Assignments::UsesOf(session->start.id), [edited](const Assignments::Use& use) { return use.actor == edited; });
			if (WearsOutfit(Assignments::ChoicesOf(edited), session->start.id) || (now && LayerFlagsDiffer(session->start, *now) && holds)) {
				Assignments::MarkPending(edited);
			}
		}
		GroupMembers::Reconsider(std::exchange(g_capturedActor, 0));
		g_refreshCapturedWorn = nullptr;
		g_awayActor = 0;
		g_groupTarget.clear();
		g_memberSummary.reset();
		g_memberPreview.reset();
		g_storedRows.clear();
		g_storableRows.clear();
		g_offered.clear();
		OutfitPreview::End(gameHalts);
		// The Dress page's ticks go on for real (Request::onDressTicks), for an NPC whose 3D is not
		// loaded on their rows; for a game about to halt, an NPC's model is rebuilt, as End rebuilt it.
		if (const auto ticks = std::exchange(g_dressTicks, std::nullopt)) {
			if (const auto target = ticks->actor.get(); target && ticks->away) {
				Assignments::WearTicksAway(*target, ticks->ticked);
			} else if (target && target->Is3DLoaded()) {
				WearPendingTicks(*target, *ticks);
				if (gameHalts && !target->IsPlayerRef()) {
					Dressing::RefreshModel(*target);
				}
			}
		}
		RedressAtClose();
		const auto unequipped = std::exchange(g_unequippedAtSave, 0);
		if (const auto unequip = std::exchange(g_unequipAtClose, {}); !unequip.empty()) {
			Assignments::UnequipWeaponsWornFor(unequip, 0, unequipped);
		}
		if (std::exchange(g_situationsEdited, false)) {
			Situations::SeeAnew();
		}
		NpcReaction::End();
	}

	// Every close, whatever closed the window, ends the camera, leaves the target (LeaveTarget),
	// lets the NPC the camera shows walk again, lets saving back on and writes the lists' sorts
	// and closed category headings the player changed.
	// Contract: game thread (Request::onClose).
	void OnWindowClosed()
	{
		FreeCamera::End();
		g_cameraTaken = false;
		LeaveTarget();
		MovementHold::End();
		g_openedOn = 0;
		g_inView = {};
		g_storeLog.clear();  // the log lasts while the window is open (docs/wardrobe-storage.md §6.2)
		g_storeLogShown.clear();
		g_keptLog.clear();
		g_storeLogNew = false;
		g_keptOnLoanNew = false;
		AllowSaving();
		Settings::SaveSorts();
		Settings::SaveCollapsedCategories();
	}

	// Contract: game thread. A close for a fight or a death is queued (WatchForCombat), so the
	// frames before it runs queue no other.
	bool g_closeQueued = false;

	// Closes the window as a fight begins for the player, the actor in view or the actor it
	// dresses, or as one of them dies (BusyRefusal's grounds). The Dress page's ticks are dropped,
	// so the actor wears what they wore as it opened; the edits not saved yet are given up, as a
	// load gives them up. The HUD says why whatever Show notifications says.
	// Contract: game thread, once a frame while the window is open (Overlay::Config::advance);
	// the close runs as an SKSE task, outside the menu's AdvanceMovie.
	void WatchForCombat()
	{
		if (g_closeQueued || !CaptureWindow::IsOpen()) {
			return;
		}
		std::optional<std::string> why;
		const auto                 check = [&why](RE::Actor* actor) {
			if (!actor || why) {
				return;
			}
			if (IsCorpse(*actor)) {
				why = Strings::Format(Strings::Text::kHudDead, actor->GetName() ? actor->GetName() : Strings::Get(Strings::Text::kNpc));
			} else if (actor->IsInCombat()) {
				why = Strings::Get(Strings::Text::kHudClosedInCombat);
			}
		};
		check(RE::PlayerCharacter::GetSingleton());
		check(g_inView.get().get());
		if (g_capturedActor != 0) {
			check(RE::TESForm::LookupByID<RE::Actor>(g_capturedActor));
		}
		if (!why) {
			return;
		}
		g_closeQueued = true;
		SKSE::GetTaskInterface()->AddTask([text = std::move(*why)] {
			g_closeQueued = false;
			if (!CaptureWindow::IsOpen()) {
				return;
			}
			g_dressTicks.reset();  // the close dresses nobody in them (LeaveTarget)
			CaptureWindow::Close();
			NotifyAlways(text);
		});
	}

	void AttachTargets(CaptureWindow::Request& request, RE::FormID actor, const std::string& group, bool away);

	// Contract: game thread (library reads that hand out armor forms run here, so
	// the window itself never calls the library).
	// Every inventory piece is listed, the worn ones under the library outfit Livery put on
	// them, Livery's pieces that are not one, or those Livery did not put on; worn ones start
	// ticked. For an NPC the player's armor follows (AddPlayerPieces), then the library
	// outfits' other pieces, for Load Outfit.
	// `saveOnly`: the window only saves what `inventory` holds, the worn armor, as an outfit
	// (Request::saveOnly). The library write stays the Save page's; nothing else is attached
	// but the target dropdown.
	// With `opening.switched` the open window turns to `actor` (CaptureWindow::Switch), after
	// LeaveTarget left the actor before: the camera is carried over, or stays for a far actor,
	// and saving stays blocked. For a far actor Live Preview shows the actor in view (§6); one
	// whose 3D is not loaded is shown as a dressing for the Default alone would leave them, their
	// armor as AtDefaultInventory reads it (§7).
	void OpenNameWindow(RE::Actor& actor, const std::vector<InventoryArmor>& inventory, bool saveOnly, const Opening& opening)
	{
		Storage::FindLostContainer();
		CaptureWindow::Request request;
		request.actorName = actor.GetName() ? actor.GetName() : Strings::Get(Strings::Text::kNpc);
		if (const auto* player = RE::PlayerCharacter::GetSingleton(); player && player->GetName()) {
			request.playerName = player->GetName();
		}
		if (!opening.away) {
			g_inView = actor.GetHandle();
		}
		const auto inView = opening.away && !saveOnly ? g_inView.get() : RE::NiPointer<RE::Actor>{};
		if (inView) {
			const char* name = inView->GetName();
			request.inViewName = name && *name ? name : Strings::Get(Strings::Text::kNpc);
		}
		request.suggestedName = NextAutomaticName();
		request.categories = CategoryOptions();
		const auto choices = Assignments::ChoicesOf(actor.GetFormID());
		// What the list shows of what Livery has on them and of their armor: for an actor without 3D
		// as a dressing for the Default alone would leave them.
		const auto atDefault = opening.unloaded ? Assignments::AtDefaultOf(actor) : std::nullopt;
		const auto listed = opening.unloaded ? (atDefault ? std::optional{ atDefault->choices } : std::nullopt) : choices;
		const auto shownArmor = atDefault ? AtDefaultInventory(inventory, *atDefault) : inventory;
		g_awayActor = opening.unloaded ? actor.GetFormID() : 0;
		request.unloaded = opening.unloaded;
		const auto* livery = WornLibraryOutfit(listed);
		if (auto base = WornBaseOf(listed); base || WearsRowPieces(listed)) {
			if (base) {
				request.outfitName = std::move(base->name);
				request.wornOutfit = base->id;
			}
			request.wornFor = listed->worn;
		}
		if (const auto* layer = WornLibraryLayer(listed)) {
			request.wornLayer = layer->id;
			request.layerName = layer->name;
		}
		if (listed && listed->dressed) {
			request.wornLayerFor = listed->layerRow;
		}
		// Read before the preview begins; none for an actor without 3D, shown dressed as Livery would dress them.
		g_capturedGaps = opening.unloaded ? WornGaps{} : GapsOf(listed, inventory);
		std::vector<RE::TESObjectARMO*> armors;
		armors.reserve(shownArmor.size());
		for (const auto& piece : shownArmor) {
			const auto group = OwnPieceGroup(piece, listed, livery, WornLibraryLayer(listed));
			request.pieces.push_back(MakePiece(*piece.armor, group, piece.worn, piece.marks));
			armors.push_back(piece.armor);
		}
		const auto offered = saveOnly ? std::vector<RE::TESObjectARMO*>{} : AddPlayerPieces(actor, armors, request.pieces, request.copiesLeftOut);
		g_offered = offered;
		// What a save does with the storage for each row, read before the preview begins
		// (AttachPreview), which dresses through the inventory.
		const auto storage = PieceStorageNow(actor, armors, offered);
		for (std::size_t i = 0; i < storage.size() && i < request.pieces.size(); ++i) {
			request.pieces[i].storage = storage[i];
		}
		request.existingOutfits = ExistingOutfits(armors, request.pieces);  // every loaded piece of the worn outfit and layer in `armors` now
		AttachRecent(request);
		request.folders = FolderInfos();
		// As ActorPiecesOf lists them; a Save only window lists what they wear alone.
		const bool carriedOnly = DressesFromCarried(actor);
		for (std::size_t i = 0; i < request.pieces.size() && !saveOnly; ++i) {
			auto&      piece = request.pieces[i];
			const bool carried = piece.group != CaptureWindow::PieceGroup::kNotCarried;
			const auto* layer = WornLibraryLayer(listed);
			if (const auto group = UnwornOutfitGroup(armors[i], livery, layer);
				group && !piece.selected && (carried || !carriedOnly || BorrowsOutfitPiece(armors[i], livery, layer))) {
				piece.group = *group;
			}
		}
		if (!saveOnly && !opening.unloaded) {
			for (const auto index : KeptOffPieces(actor, armors)) {
				request.pieces[index].keptOff = true;
			}
		}
		// The chests' items join the list only while the window offers them, so a window
		// without the Chests tab lists nothing of theirs.
		g_chestsOffered = !saveOnly && Settings::ItemChests();
		if (g_chestsOffered) {
			request.offersChests = true;
			request.chests = ExistingChests(armors, request.pieces);
		}
		if (!saveOnly) {
			request.variationTest = AddVariationTestPieces(armors, request.pieces);
		}
		// The Dress page's real items (docs/wardrobe-storage.md §8.3), once every piece is listed and
		// before the preview begins; none for Save only or an actor whose 3D is not loaded.
		if (!saveOnly && !opening.unloaded) {
			AddStoredPieces(armors, request.pieces);
			std::vector<CaptureWindow::PieceGroup> groups;
			for (const auto& piece : request.pieces) {
				groups.push_back(piece.group);
			}
			auto items = PieceItemsOf(actor, armors, groups);
			for (std::size_t i = 0; i < items.size() && i < request.pieces.size(); ++i) {
				request.pieces[i].items = std::move(items[i]);
			}
		}
		g_groupsOffered = !saveOnly && Settings::NpcGroups();
		request.offersGroups = g_groupsOffered;
		AttachSave(request, &actor, armors, choices, opening.unloaded);
		if (saveOnly) {
			request.saveOnly = true;
			request.offersWardrobe = false;
			request.actorSummary.lead = Strings::Format(Strings::Text::kSummarySaveOnly, request.actorName);
			AttachSaveOnlyPreview(request, opening);
		} else {
			AttachAssignment(request, actor, armors, listed, opening.unloaded, opening.away);
			AttachPreview(request, inView ? *inView : actor, armors, opening);
			AttachManage(request, &actor, armors, opening.unloaded);
			AttachSituations(request, &actor, armors, opening.unloaded);
			if (request.offersChests) {
				AttachChests(request, actor, armors);
			}
			if (request.offersGroups) {
				AttachGroups(request, actor, armors);
			}
			// The Wardrobe's storage moves real items, so never for an actor whose 3D is not
			// loaded; a group's window never comes here.
			request.offersStorage = !opening.unloaded;
			if (request.offersStorage) {
				AttachStorage(request, actor, armors);
			}
		}
		if (opening.away) {
			GreyFarPreview(request);
		}
		AttachTargets(request, actor.GetFormID(), {}, opening.away);
		if (opening.switched) {
			SwitchCamera(request, actor, opening.away);
		} else {
			BeginCamera(request, actor);
		}
		// A Save only window lists what they wear as it opened: its game runs, and a refresh at each
		// pass would undo the ticks the player is choosing. An actor without 3D is never dressed
		// with the window open.
		if (!saveOnly && !opening.unloaded) {
			g_capturedActor = actor.GetFormID();
			g_refreshCapturedWorn = [handle = actor.GetHandle(), actorID = actor.GetFormID(), armors, offered] {
				const auto target = handle.get();
				if (!target) {
					return;
				}
				std::size_t skipped = 0;
				std::size_t substituted = 0;
				const auto  inventory = CollectArmor(*target, skipped, substituted);
				g_capturedGaps = GapsOf(Assignments::ChoicesOf(actorID), inventory);
				auto list = CurrentOutfitList(actorID, armors);
				list.actorPieces = CurrentActorPieces(*target, inventory, armors, offered);
				CaptureWindow::SetOutfitsWhileIdle(std::move(list));
			};
		}
		request.onClose = OnWindowClosed;
		if (!opening.switched) {
			BlockSaving();
		}
		if (!opening.away) {
			MovementHold::Begin(actor);
		}
		// A frozen game (Live Preview off) would hold the head turn and the greeting until the close.
		if (request.previewOn) {
			NpcReaction::Begin(actor);
		}
		if (opening.switched) {
			CaptureWindow::Switch(std::move(request));
		} else {
			CaptureWindow::Open(std::move(request));
		}
	}

	// Opens the window on `actor` with what `access` allows, or turns the open window to them
	// (`opening`): Save only lists only what they wear.
	// One whose 3D is not loaded is listed too, as a dressing for the Default alone would leave
	// them (docs/target-switching.md §7).
	// Contract: game thread; `access` is AccessFor's for them.
	void OpenOn(RE::Actor& actor, Settings::NpcAccess access, const Opening& opening)
	{
		const bool  saveOnly = access == Settings::NpcAccess::kSaveOnly;
		std::size_t skipped = 0;
		std::size_t substituted = 0;
		auto        inventory = CollectArmor(actor, skipped, substituted);
		if (saveOnly) {
			std::erase_if(inventory, [](const InventoryArmor& piece) { return !piece.worn; });
		}
		// The window also offers carried armor and Load Outfit, so it opens even when
		// the actor carries no armor.
		OpenNameWindow(actor, inventory, saveOnly, opening);
	}

	// The actor in view's pieces as a group's window lists them (OpenGroupWindow): their armor
	// under the Inventory heading, their own clothes ticked (their worn items, or for one Livery
	// dresses those but the copies it added and their own it took off, Assignments::OwnClothesOf: the
	// group's member wears those when it gives them nothing), then the player's other armor
	// (`offered`) under the player's.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index; read
	// with no preview on them.
	CaptureWindow::ActorPieces InViewPieces(RE::Actor& shown, const std::vector<RE::TESObjectARMO*>& armors, const std::vector<RE::TESObjectARMO*>& offered)
	{
		using Group = CaptureWindow::PieceGroup;
		std::size_t                skipped = 0;
		std::size_t                substituted = 0;
		const auto                 own = Assignments::OwnClothesOf(shown);
		const auto                 inventory = CollectArmor(shown, skipped, substituted, own ? &*own : nullptr);
		const auto                 isOwn = [&own](const RE::TESObjectARMO* listed) { return std::ranges::any_of(*own, [listed](RE::TESObjectARMO* armor) { return PluginArmor(*armor) == listed; }); };
		CaptureWindow::ActorPieces pieces{ .groups = std::vector<Group>(armors.size(), Group::kNotCarried) };
		for (std::size_t i = 0; i < armors.size(); ++i) {
			const auto carried = std::ranges::find(inventory, armors[i], &InventoryArmor::armor);
			if (carried == inventory.end()) {
				pieces.groups[i] = std::ranges::find(offered, armors[i]) != offered.end() ? Group::kPlayer : Group::kNotCarried;
				continue;
			}
			pieces.groups[i] = Group::kCarried;
			if (own ? isOwn(armors[i]) : carried->worn) {
				pieces.ticked.push_back(i);
			}
		}
		return pieces;
	}

	// What the preview on the actor in view as a group's member shows (MemberViewOf): the Dress
	// page's pieces, the ticked ones being what the preview dresses them in, and the lines under
	// the group's name.
	struct MemberView
	{
		CaptureWindow::ActorPieces  pieces;
		CaptureWindow::ActorSummary summary;
	};

	// Why group `key` gives the actor in view nothing to wear now, as the line under
	// `Previewing on #{Name}`, the first that fits: the group has no outfit on any row; the outfit
	// due (`outfit`, the base before the layer) has no item of a loaded plugin; situations are
	// off, which leaves the empty Default alone; or no row that applies now has one.
	std::string NotDressedNote(const std::string& key, const Library::Outfit* outfit)
	{
		using Strings::Text;
		if (!GroupTable::HasOutfit(GroupStore::Table(), key)) {
			return Strings::Get(Text::kSummaryGroupNoOutfits);
		}
		if (outfit) {
			return Strings::Format(Text::kSummaryGroupNotLoaded, outfit->name);
		}
		return Strings::Get(Settings::SituationsEnabled() ? Text::kSummaryGroupNotDressed : Text::kSummaryGroupNoDefault);
	}

	// Group `key`'s rows alone as a member's (GroupMerge::Merge): what the preview on the actor in
	// view reads.
	// Contract: game thread.
	OutfitRows::Rows MemberRows(const std::string& key)
	{
		const auto rowOf = [](std::string_view a_key) -> std::optional<std::size_t> {
			const auto situation = Situations::FromKey(a_key);
			return situation && !SituationStore::IsRemoved(*situation) ? std::optional{ OutfitRows::RowOf(*situation) } : std::nullopt;
		};
		return GroupMerge::Merge(GroupStore::Table().rows, { key }, OutfitRows::Rows{}, rowOf, Library::IsLayer, InLibrary);
	}

	// The items of `wearing`'s outfits now, less those they leave off on their rows of `rows`
	// (g_memberPreview).
	MemberOutfits MemberOutfitsOf(const Assignments::Wearing& wearing, const OutfitRows::Rows& rows)
	{
		const auto worn = [&rows](const Library::Outfit* outfit, std::optional<Situations::Situation> row) {
			if (!outfit || !row) {
				return std::vector<RE::TESObjectARMO*>{};
			}
			return OutfitRows::WornPieces(Library::LoadedPieces(*outfit), OutfitRows::ExcludedOf(rows[OutfitRows::RowOf(*row)], outfit->id),
				[](const RE::TESObjectARMO* a_piece) { return a_piece->GetFormID(); });
		};
		const auto* base = wearing.outfit != 0 ? Library::Find(wearing.outfit) : nullptr;
		const auto* layer = wearing.layer != 0 ? Library::Find(wearing.layer) : nullptr;
		return { .base = worn(base, wearing.row), .layer = worn(layer, wearing.layerRow), .keepBeneath = layer && layer->keepBeneath };
	}

	// Whether `wearing` dresses a member: an item of a loaded plugin in its base or its layer, or
	// Nothing, which shows them with no item on; else they keep their own clothes.
	bool DressesMember(const Assignments::Wearing& wearing)
	{
		const auto outfits = MemberOutfitsOf(wearing, OutfitRows::Rows{});  // an item left off never leaves none (OutfitRows::WornPieces)
		return wearing.outfit == OutfitRows::kNothing || !outfits.base.empty() || !outfits.layer.empty();
	}

	// The lines under the group's name for the actor in view as group `key`'s member wearing
	// `wearing`: `Previewing on #{Name}`, then the outfit and the situation as an actor's line
	// names them, or why the group gives them nothing to wear now (NotDressedNote). Reads no
	// inventory.
	// Contract: game thread.
	CaptureWindow::ActorSummary MemberSummaryOf(RE::Actor& shown, const std::string& key, const Assignments::Wearing& wearing)
	{
		constexpr auto              kDefault = Situations::Situation::kDefault;
		const auto*                 base = wearing.outfit != 0 ? Library::Find(wearing.outfit) : nullptr;
		const auto*                 layer = wearing.layer != 0 ? Library::Find(wearing.layer) : nullptr;
		const char*                 name = shown.GetName();
		CaptureWindow::ActorSummary summary;
		summary.previewingOn = name && *name ? name : Strings::Get(Strings::Text::kNpc);
		if (!DressesMember(wearing)) {
			summary.lead = NotDressedNote(key, base ? base : layer);
			return summary;
		}
		// Named as DescribeAssignment names what an actor wears: both outfits, for the base's row.
		const bool hasBase = base || wearing.outfit == OutfitRows::kNothing;
		const auto baseName = base ? base->name : std::string{ Strings::Get(Strings::Text::kNothing) };
		const auto row = hasBase ? wearing.row : wearing.layerRow.value_or(kDefault);
		const bool isDefault = row == kDefault;
		summary.text = isDefault ? Strings::Text::kSummaryWearingAs : Strings::Text::kSummaryWearingFor;
		summary.outfit = hasBase && layer ? Strings::Format(Strings::Text::kOutfitOver, layer->name, baseName) : (hasBase ? baseName : layer->name);
		summary.iconKey = base ? base->icon.key : (layer ? layer->icon.key : std::string{});  // none for Nothing alone
		summary.iconColor = base ? base->icon.color : (layer ? layer->icon.color : std::string{});
		summary.iconBadge = base ? base->layer : layer && layer->layer;
		summary.situation = SituationStore::Name(row);
		summary.situationColor = isDefault ? std::string{} : std::string{ SituationStore::Color(row) };
		summary.situationIsDefault = isDefault;
		return summary;
	}

	// The actor in view as group `key`'s member dressed in `wearing` (Assignments::WouldPick on
	// `rows`, MemberRows): the outfits' items ticked under their headings, those their rows leave
	// off or the layer leaves beneath it unticked there, as an actor's Dress page lists them
	// (UnwornOutfitGroup), with the outfits and their rows as an actor's pieces name what they
	// wear, and the rest of their armor as InViewPieces lists it, the summary as MemberSummaryOf's;
	// when the group gives them nothing to wear now (their own clothes), their armor as they wear
	// it. Nothing shows them with no item on.
	// Contract: game thread; `armors` matches the window's Request::pieces index for index; read
	// with no preview on them.
	MemberView MemberViewOf(RE::Actor& shown, const std::string& key, const std::vector<RE::TESObjectARMO*>& armors, const std::vector<RE::TESObjectARMO*>& offered,
		const Assignments::Wearing& wearing, const OutfitRows::Rows& rows)
	{
		MemberView view{ .pieces = InViewPieces(shown, armors, offered), .summary = MemberSummaryOf(shown, key, wearing) };
		if (!DressesMember(wearing)) {
			return view;
		}
		const auto* base = wearing.outfit != 0 ? Library::Find(wearing.outfit) : nullptr;
		const auto* layer = wearing.layer != 0 ? Library::Find(wearing.layer) : nullptr;
		const auto  worn = Assignments::ArmorOf(shown, wearing, rows);
		auto&       pieces = view.pieces;
		pieces.ticked.clear();
		for (std::size_t i = 0; i < armors.size(); ++i) {
			if (const auto group = UnwornOutfitGroup(armors[i], base, layer)) {
				pieces.groups[i] = *group;
			}
			if (std::ranges::find(worn, armors[i]) != worn.end()) {
				pieces.ticked.push_back(i);
			}
		}
		pieces.outfitName = base ? base->name : std::string{};
		pieces.wornOutfit = base ? base->id : wearing.outfit == OutfitRows::kNothing ? OutfitRows::kNothing :
		                                                                               0;
		pieces.wornFor = wearing.row;
		pieces.wornLayer = layer ? layer->id : 0;
		pieces.layerName = layer ? layer->name : std::string{};
		pieces.wornLayerFor = wearing.layerRow;
		return view;
	}

	// The preview on the actor in view as the window's group's member follows what the group
	// gives them now, after a write (CurrentOutfitList) or a die's click: the picks it shows are
	// kept while their rows keep them (Assignments::WouldPick), and while they would wear the same
	// outfits with the same items nothing moves, so the Dress page's ticks stay, as they do after
	// a write of those ticks' items left off (MemberPreview::keepTicks); else the preview ends,
	// shows them as dressed anew and returns their pieces for the window. The lines under the
	// group's name follow either way (an outfit renamed).
	// Contract: game thread, a group as the window's target; `armors` matches the window's
	// Request::pieces index for index. Writes nothing: the preview dresses through the inventory.
	std::optional<CaptureWindow::ActorPieces> FollowMemberPreview(const std::vector<RE::TESObjectARMO*>& armors)
	{
		if (!g_memberPreview || !OutfitPreview::IsActive()) {
			return std::nullopt;
		}
		auto&      preview = *g_memberPreview;
		const auto shown = preview.shown.get();
		if (!shown) {
			return std::nullopt;
		}
		auto kept = preview.wearing;
		if (const auto reroll = std::exchange(preview.reroll, std::nullopt)) {
			if (kept.row == *reroll) {
				kept.outfit = 0;  // no pick to keep: drawn anew
			}
			if (kept.layerRow == reroll) {
				kept.layerRow.reset();
			}
		}
		// The outfit an Apply gave a row is the one shown for it, a random row's draw aside.
		for (const auto& [row, outfit] : std::exchange(preview.given, {})) {
			if (Library::IsLayer(outfit)) {
				kept.layerRow = row;
				kept.layer = outfit;
			} else if (kept.row == row) {
				kept.outfit = outfit;
			}
		}
		const auto rows = MemberRows(g_groupTarget);
		const auto wearing = Assignments::WouldPick(*shown, rows, &kept);
		auto       outfits = MemberOutfitsOf(wearing, rows);
		g_memberSummary = MemberSummaryOf(*shown, g_groupTarget, wearing);
		const bool ticksWrote = std::exchange(preview.keepTicks, false);
		if (wearing == preview.wearing && (outfits == preview.outfits || ticksWrote)) {
			preview.outfits = std::move(outfits);
			return std::nullopt;
		}
		OutfitPreview::End();  // their own clothes are read with it off (MemberViewOf)
		auto view = MemberViewOf(*shown, g_groupTarget, armors, preview.offered, wearing, rows);
		if (const auto reason = OutfitPreview::Begin(*shown, PickPieces(armors, view.pieces.ticked)); !reason.empty()) {
			CaptureWindow::RefusePreview(reason);
		}
		preview.wearing = wearing;
		preview.outfits = std::move(outfits);
		return std::move(view.pieces);
	}

	// What applies now to `shown`, the actor in view, as group `key`'s member, for the Situation
	// List's colours and the Edit situation popup's conditions, as AttachSituations asks for an
	// actor: the group's rows as written, read as the preview reads them (Assignments::WouldPick).
	// Nothing is written and nobody is redressed.
	// Contract: game thread; after AttachSituations, which attaches neither on a group.
	void AttachGroupChecks(CaptureWindow::Request& request, RE::Actor& shown, const std::string& key)
	{
		const auto handle = shown.GetHandle();
		request.onCheckConditions = [handle](std::uint32_t ask, const std::vector<SituationRules::Row>& rows) {
			if (const auto target = handle.get()) {
				CaptureWindow::SetConditionsHeld(ask, Situations::RowsHold(*target, rows));
			}
		};
		request.onCheckSituations = [handle, key](std::uint32_t ask) {
			if (const auto target = handle.get()) {
				CaptureWindow::SetSituationsNow(ask, Situations::Evaluate(*target, MemberRows(key)));
			}
		};
	}

	// Turns the open window to group `a_entry` (docs/target-switching.md §6, §7, docs/npc-groups.md
	// §9), after LeaveTarget left the target before. It lists the actor in view's armor under
	// `#{Name}'s Inventory` (the player's alone when they are the one), then the player's other
	// armor; shows and saves the group's rows (AttachGroupRows). The preview begins at once on the
	// actor in view as the group's member would be dressed now (MemberViewOf), those items ticked
	// under the outfits' headings and the lines under the group's name saying whom and what it
	// shows (g_memberSummary); it stays on while the window shows the group, Live Preview's tick
	// (`previewOn`) only letting the game run, as for a near actor (AttachPreview), and follows
	// every write made meanwhile (g_memberPreview, FollowMemberPreview). Nothing is
	// written for it: the preview dresses through the inventory only, and a random row's draw is
	// kept for the window alone. Create and Apply and the Wardrobe page's Apply give the group's
	// Default, or the situation the preview wears another outfit for after Yes on their popup
	// (AttachGroupApply, AttachSave, AttachManage), and the Dress page's ticks leave the items of
	// the outfits shown off on their rows as the window closes or switches, or with a save that
	// dresses the group (AttachGroupTicks, WriteGroupTicks); Restore is
	// hidden. The camera and the movement hold stay on the actor in view; nobody is dressed for
	// good and nothing moves.
	// Contract: game thread, the window open; `a_entry` is a group not removed.
	void OpenGroupWindow(const GroupTable::Entry& a_entry, RE::PlayerCharacter& player, bool previewOn)
	{
		const auto             inView = g_inView.get();
		auto&                  shown = inView ? *inView : static_cast<RE::Actor&>(player);
		const char*            shownName = shown.GetName();
		Storage::FindLostContainer();
		CaptureWindow::Request request;
		request.actorName = GroupTable::DisplayName(a_entry);
		request.groupTarget = true;
		request.targetGroup = a_entry.key;
		request.groupColor = a_entry.color;
		if (player.GetName()) {
			request.playerName = player.GetName();
		}
		request.inventoryOwner = shownName && *shownName ? shownName : Strings::Get(Strings::Text::kNpc);
		request.suggestedName = NextAutomaticName();
		request.categories = CategoryOptions();
		g_groupTarget = a_entry.key;
		g_capturedGaps = {};
		std::size_t                     skipped = 0;
		std::size_t                     substituted = 0;
		std::vector<RE::TESObjectARMO*> armors;
		// With their own clothes Livery took off, which the preview shows them in when the group
		// gives them nothing (InViewPieces).
		const auto own = Assignments::OwnClothesOf(shown);
		for (const auto& piece : CollectArmor(shown, skipped, substituted, own ? &*own : nullptr)) {
			request.pieces.push_back(MakePiece(*piece.armor, CaptureWindow::PieceGroup::kCarried, piece.worn, piece.marks));
			armors.push_back(piece.armor);
		}
		const auto offered = AddPlayerPieces(shown, armors, request.pieces, request.copiesLeftOut);
		g_offered = offered;
		request.existingOutfits = ExistingOutfits(armors, request.pieces);
		AttachRecent(request);
		request.folders = FolderInfos();
		g_chestsOffered = Settings::ItemChests();
		if (g_chestsOffered) {
			request.offersChests = true;
			request.chests = ExistingChests(armors, request.pieces);
		}
		request.variationTest = AddVariationTestPieces(armors, request.pieces);
		// The pieces as the preview shows them; read before AttachPreview begins it on the ticks.
		const auto rows = MemberRows(a_entry.key);
		const auto wearing = Assignments::WouldPick(shown, rows, nullptr);
		auto       view = MemberViewOf(shown, a_entry.key, armors, offered, wearing, rows);
		for (std::size_t i = 0; i < request.pieces.size(); ++i) {
			request.pieces[i].group = view.pieces.groups[i];
			request.pieces[i].selected = std::ranges::binary_search(view.pieces.ticked, i);
		}
		request.outfitName = std::move(view.pieces.outfitName);
		request.wornOutfit = view.pieces.wornOutfit;
		request.wornFor = view.pieces.wornFor;
		request.wornLayer = view.pieces.wornLayer;
		request.layerName = std::move(view.pieces.layerName);
		request.wornLayerFor = view.pieces.wornLayerFor;
		g_groupsOffered = true;  // the dropdown offers groups only then
		request.offersGroups = true;
		AttachSave(request, nullptr, armors, std::nullopt, false, a_entry.key);
		request.assigned = GroupAssignedRows(a_entry.key);
		request.movesFromPlayer = false;
		request.protectsFavorites = Settings::ProtectFavorites();
		AttachPreview(request, shown, armors, { .switched = true, .previewOn = previewOn });
		if (request.previewNote.empty()) {
			g_memberSummary = std::move(view.summary);
			request.actorSummary = *g_memberSummary;
			g_memberPreview = MemberPreview{ .shown = shown.GetHandle(), .offered = offered, .wearing = wearing, .outfits = MemberOutfitsOf(wearing, rows) };
		}
		AttachManage(request, nullptr, armors, false);
		AttachGroupApply(request, a_entry.key, armors);
		AttachGroupUpdate(request, armors);
		AttachGroupTicks(request, a_entry.key, armors);
		AttachSituations(request, nullptr, armors, false);
		AttachGroupRows(request, a_entry.key, armors);
		AttachGroupChecks(request, shown, a_entry.key);
		if (request.offersChests) {
			AttachChests(request, shown, armors);  // CurrentOutfitList reads the group, not `shown`
		}
		AttachGroups(request, shown, armors);  // the factions offered are the actor in view's
		AttachTargets(request, 0, a_entry.key, false);
		SwitchCamera(request, shown, true);
		request.onClose = OnWindowClosed;
		// As OpenNameWindow: a frozen game would hold the head turn and the greeting until the close.
		if (request.previewOn) {
			NpcReaction::Begin(shown);
		}
		CaptureWindow::Switch(std::move(request));
	}

	// --- Switching the target ---------------------------------------------------

	// Where the target dropdown ranks an access tier (TargetOrder).
	TargetOrder::Tier OrderTier(Settings::AccessTier tier)
	{
		switch (tier) {
		case Settings::AccessTier::kFollowersAndSpouse:
			return TargetOrder::Tier::kFollowersAndSpouse;
		case Settings::AccessTier::kFriends:
			return TargetOrder::Tier::kFriends;
		default:
			return TargetOrder::Tier::kOtherNpcs;
		}
	}

	// Near the player (docs/target-switching.md §2): 3D loaded and within kNearUnits, `distance`
	// being the units from the player in a straight line, the height counted.
	bool IsNear(RE::Actor& actor, float distance)
	{
		constexpr float kNearUnits = 4096.0f;  // an exterior cell's side
		return actor.Is3DLoaded() && distance <= kNearUnits;
	}

	// The actors the target dropdown offers now, in its order (docs/target-switching.md §3,
	// TargetOrder): the player, the actor the window opened on, then the NPCs near the player
	// whom the hotkey would take, alive (Reanimate counts), out of combat and not disabled, then
	// the far ones with 3D whom Livery dresses, then those in memory without 3D whom Livery
	// dresses and the hotkey gives Full management (Save only reads what they wear, which is not
	// listed for them, §7); `current`,
	// the window's actor, is marked and always listed. Livery dresses an NPC when the user
	// assigned them, not when a group does. Then, while the window offers groups, the groups not
	// removed in their order, `currentGroup` (the group the window edits, "" for none) marked.
	// Contract: game thread, as the dropdown opens: it reads every actor in high process and
	// every actor assigned by hand.
	std::vector<CaptureWindow::TargetChoice> Targets(RE::FormID current, const std::string& currentGroup)
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		auto* lists = RE::ProcessLists::GetSingleton();
		if (!player || !lists) {
			return {};
		}
		std::vector<RE::Actor*>             actors{ player };
		std::vector<TargetOrder::Candidate> candidates{ { .rank = TargetOrder::Rank::kPlayer } };
		const auto                          from = player->GetPosition();
		const auto                          consider = [&](RE::Actor* actor) {
			if (!actor || actor->IsPlayerRef() || !actor->IsHumanoid() || actor->IsChild() || IsCorpse(*actor) || actor->IsInCombat() || actor->IsDisabled()) {
				return;
			}
			const auto id = actor->GetFormID();
			if (std::ranges::find(actors, actor) != actors.end()) {
				return;
			}
			const bool  loaded = actor->Is3DLoaded();
			const float distance = loaded ? from.GetDistance(actor->GetPosition()) : 0.0f;
			const bool  nearby = IsNear(*actor, distance);
			const auto  groups = Assignments::MemberGroups(id);
			const bool  dressed = groups && groups->empty();
			if (!nearby && !dressed && id != current) {
				return;
			}
			const auto tier = TierOf(*actor, false);
			const auto access = Settings::AccessOf(tier);
			if ((access == Settings::NpcAccess::kDisabled || (!loaded && access != Settings::NpcAccess::kFull)) && id != current) {
				return;
			}
			auto rank = access == Settings::NpcAccess::kFull ? TargetOrder::Rank::kFull : TargetOrder::Rank::kSaveOnly;
			if (!loaded) {
				rank = TargetOrder::Rank::kAway;
			} else if (!nearby) {
				rank = TargetOrder::Rank::kFar;
			} else if (id == g_openedOn) {
				rank = TargetOrder::Rank::kOpenedOn;
			}
			actors.push_back(actor);
			candidates.push_back({ .rank = rank, .tier = OrderTier(tier), .dressed = dressed, .distance = distance });
		};
		for (const auto& handle : lists->highActorHandles) {
			consider(handle.get().get());
		}
		// An actor away from the player may be in a lower process, their 3D loaded or not.
		for (const auto id : Assignments::ActorsAssignedByHand()) {
			consider(RE::TESForm::LookupByID<RE::Actor>(id));
		}

		constexpr std::size_t                    kOthersOffered = 10;  // of the NPCs Livery does not dress, the nearest for each access
		std::vector<CaptureWindow::TargetChoice> choices;
		for (const auto index : TargetOrder::Order(candidates, kOthersOffered)) {
			auto*       actor = actors[index];
			const char* name = actor->GetName();
			choices.push_back({ .actor = actor->GetFormID(), .name = name && *name ? name : Strings::Get(Strings::Text::kNpc), .current = actor->GetFormID() == current, .unloaded = !actor->Is3DLoaded() });
		}
		if (g_groupsOffered) {
			for (const auto& entry : GroupStore::Table().entries) {
				if (!entry.removed) {
					choices.push_back({ .group = entry.key, .name = GroupTable::DisplayName(entry), .color = entry.color, .current = entry.key == currentGroup });
				}
			}
		}
		return choices;
	}

	// Live Preview's tick as the last near actor left it: a far actor greys it, and the next near
	// one takes it back (docs/target-switching.md §4).
	// Contract: game thread.
	bool g_previewTick = false;

	// Turns the open window to `target` (docs/target-switching.md §4): the actor before is left as
	// the window's close leaves them (LeaveTarget), then the window is built for the new one as
	// the hotkey builds it, Live Preview on with `previewOn` for a near one. A near one takes the
	// movement hold; a far one leaves it, and the camera, on the actor they are on. One without 3D
	// is taken only while Livery dresses them by the user's assignment and the hotkey gives Full
	// management (§7). When the hotkey would refuse them now, or they are gone, nothing changes
	// and it returns why, for the window to say; nullopt once switched, or with the window closed.
	// With `restore` (RestoreTarget) Livery lets them go (Assignments::Unassign) between the
	// leave and the new window, as a Restore between the window's close and the hotkey would.
	// Contract: game thread (SKSE task queued by the window), the window open.
	std::optional<std::string> SwitchTarget(RE::FormID target, bool previewOn, bool restore = false)
	{
		// A load closes the window between the pick and this task; holding the new actor then
		// would outlast the window.
		if (!CaptureWindow::IsOpen()) {
			return std::nullopt;
		}
		auto*       player = RE::PlayerCharacter::GetSingleton();
		auto*       actor = RE::TESForm::LookupByID<RE::Actor>(target);
		const auto  groups = actor ? Assignments::MemberGroups(target) : std::optional<std::vector<std::string>>{};
		const bool  unloaded = actor && !actor->Is3DLoaded();
		const char* name = actor ? actor->GetName() : nullptr;
		const auto  gone = Strings::Format(Strings::Text::kNoLongerHere, name && *name ? name : Strings::Get(Strings::Text::kNpc));
		if (!player || !actor || actor->IsDisabled() || (unloaded && !(groups && groups->empty()))) {
			return gone;
		}
		const auto access = AccessFor(*actor, true);
		if (!access) {
			return RefusalText(*actor);
		}
		if (auto refusal = BusyRefusal(*actor)) {
			return refusal;
		}
		if (unloaded && *access != Settings::NpcAccess::kFull) {
			return gone;  // Targets no longer offers them
		}
		g_previewTick = previewOn;
		const bool nearby = !unloaded && IsNear(*actor, player->GetPosition().GetDistance(actor->GetPosition()));
		logger::info("The window switches to {:08X}{}", target, unloaded ? ", whose 3D is not loaded" : (nearby ? "" : ", far from the player"));
		const bool halts = !(nearby && previewOn);
		LeaveTarget(halts);
		if (restore) {
			Assignments::Unassign(*actor);
			// Contract: the window keeps the game frozen with no preview on, which skips the NPC's
			// actor update that builds their own pieces' 3D: rebuild the model now, as DressCaptured
			// does. Release rebuilds the player's.
			if (halts && !actor->IsPlayerRef()) {
				Dressing::RefreshModel(*actor);
			}
		}
		if (nearby) {
			MovementHold::End();
		}
		OpenOn(*actor, *access, { .switched = true, .previewOn = nearby && previewOn, .away = !nearby, .unloaded = unloaded });
		return std::nullopt;
	}

	// Turns the open window back to the actor it opened on, as the target dropdown would, after
	// the group it showed was removed; returns why it could not, as SwitchTarget.
	// Contract: game thread, the window open.
	std::optional<std::string> SwitchToOpenedOn()
	{
		return SwitchTarget(g_openedOn, g_previewTick);  // the tick as the switch to the group carried it
	}

	// The Dress page's Restore (Request::onRestore) on the window's actor `handle`: the window
	// leaves them as its close would, Livery lets them go, and the window turns to them again as
	// the hotkey would open it on them now (SwitchTarget with `restore`), on the page it shows,
	// Live Preview as its tick `previewOn` (`away`: the window shows them far from the player,
	// its tick greyed, so the one the last near actor left). Where the hotkey would refuse them
	// now, or they are gone, the window closes and Livery lets them go after it.
	// Contract: game thread (SKSE task queued by the window).
	void RestoreTarget(RE::ActorHandle handle, bool previewOn, bool away)
	{
		g_dressTicks.reset();  // Restore ends what Livery chose: the leave dresses them in no ticks
		const auto target = handle.get();
		if (target && !SwitchTarget(target->GetFormID(), away ? g_previewTick : previewOn, true)) {
			return;  // switched, or a load closed the window first
		}
		CaptureWindow::Close();
		if (target) {
			Assignments::Unassign(*target);
		}
	}

	// Turns the open window to group `key` (docs/target-switching.md §4, §7): the target before is
	// left as the window's close leaves it (LeaveTarget), then the window is built for the group
	// (OpenGroupWindow); the camera and the movement hold stay on the actor in view. A group
	// removed since, or groups turned off, changes nothing, and the window says why.
	// Contract: game thread (SKSE task queued by the window), the window open.
	void SwitchToGroup(const std::string& key, bool previewOn)
	{
		if (!CaptureWindow::IsOpen()) {
			return;  // as SwitchTarget: a load closed it
		}
		auto*       player = RE::PlayerCharacter::GetSingleton();
		const auto& entries = GroupStore::Table().entries;
		const auto  found = std::ranges::find(entries, key, &GroupTable::Entry::key);
		if (!player || !g_groupsOffered || found == entries.end() || found->removed) {
			CaptureWindow::SetError(Strings::Get(Strings::Text::kGroupNoLongerExists));
			return;
		}
		g_previewTick = previewOn;
		logger::info("The window switches to the group {}", key);
		LeaveTarget(!previewOn);  // writes nothing to groups.json, so `found` holds
		OpenGroupWindow(*found, *player, previewOn);
	}

	// The target dropdown's handlers, for every window: `actor` or `group` is the window's target.
	// Live Preview is greyed on a far actor (`away`), so a switch from one carries the tick the
	// last near actor or group left (g_previewTick).
	// Contract: game thread.
	void AttachTargets(CaptureWindow::Request& request, RE::FormID actor, const std::string& group, bool away)
	{
		request.onListTargets = [actor, group](std::uint32_t ask) { CaptureWindow::SetTargets(ask, Targets(actor, group)); };
		request.onSwitchTarget = [away](std::uint32_t target, const std::string& pickedGroup, bool previewOn) {
			const bool tick = away ? g_previewTick : previewOn;
			if (pickedGroup.empty()) {
				if (const auto refusal = SwitchTarget(target, tick)) {
					CaptureWindow::SetError(*refusal);
				}
			} else {
				SwitchToGroup(pickedGroup, tick);
			}
		};
	}

	// Contract: game thread (SKSE task queued by the hotkey sink).
	void Capture(RE::ObjectRefHandle handle)
	{
		if (!g_ready) {
			NotifyAlways(Strings::Get(Strings::Text::kHudNotReady));
			return;
		}
		if (CaptureWindow::IsOpen()) {
			return;
		}
		// No overlay (Skyrim VR, or ImGui failed to initialise): the hotkey only opens the window.
		if (!Overlay::IsRenderReady()) {
			NotifyAlways(Strings::Get(Strings::Text::kHudWindowUnavailable));
			return;
		}

		// Nothing under the crosshair, or anything but a person (an object, a horse, a creature:
		// no ActorTypeNPC keyword), captures the player.
		auto*      player = RE::PlayerCharacter::GetSingleton();
		const auto ref = handle.get();
		auto*      actor = ref ? ref->As<RE::Actor>() : nullptr;
		if (!actor || !actor->IsHumanoid()) {
			actor = player;
		}
		if (!actor) {
			return;
		}
		// The NPC's access tier says what the hotkey may do, at this press only: outfits they
		// already wear stay on whatever their tier is now.
		const auto access = AccessFor(*actor, true);
		if (!access) {
			NotifyAlways(RefusalText(*actor));
			return;
		}
		if (const auto refusal = BusyRefusal(*actor)) {
			NotifyAlways(*refusal);
			return;
		}
		g_openedOn = actor->GetFormID();
		OpenOn(*actor, *access, {});
	}

	// Release everyone's part for the Wardrobe's storage (docs/wardrobe-storage.md §7): every
	// stored item goes back to the player and the emptied container is deleted (Storage::ReturnAll),
	// so removing the mod strands no item; announced when any came back.
	// Contract: game thread, the window closed.
	void ReturnStoredItems()
	{
		if (const auto returned = Storage::ReturnAll(); returned > 0) {
			NotifyAlways(Strings::Format(returned == 1 ? Strings::Text::kHudReturnedStoredOne : Strings::Text::kHudReturnedStored, returned));
		}
	}

	// The settings page's Release everyone, refused while a release could break what the
	// window is doing.
	// Contract: SKSE Menu Framework's render thread; the release runs as an SKSE task.
	void QueueReleaseEveryone()
	{
		SKSE::GetTaskInterface()->AddTask([] {
			if (!g_ready || CaptureWindow::IsOpen()) {
				NotifyAlways(Strings::Get(Strings::Text::kHudLoadSaveFirst));
				return;
			}
			Assignments::ReleaseEveryone();
			ReturnStoredItems();
			GroupMembers::Hold();  // or the groups would dress their members again at once
		});
	}

	// The settings page turned situations on or off (Settings::SituationsEnabled): the poll sees
	// everyone anew and redresses those in reach at its usual pace, one per poll.
	// Contract: SKSE Menu Framework's render thread; SeeAnew runs as an SKSE task.
	void QueueSituationsChanged()
	{
		SKSE::GetTaskInterface()->AddTask([] { Situations::SeeAnew(); });
	}

	// [Uninstall] ReleaseEveryone: every save load releases everyone, announced each time so the
	// player knows the mode is still on; Livery never turns it off by itself.
	// Contract: queued at kPostLoadGame, after the co-save was read; the window is closed then
	// (kPreLoadGame closed it) and the release runs as an SKSE task, as the settings page's does.
	void QueueUninstallRelease()
	{
		SKSE::GetTaskInterface()->AddTask([] {
			NotifyAlways(Strings::Get(Strings::Text::kHudUninstallMode));
			Assignments::ReleaseEveryone();
			ReturnStoredItems();
		});
	}

	// --- Event sinks ----------------------------------------------------------

	class CrosshairSink final : public RE::BSTEventSink<SKSE::CrosshairRefEvent>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(const SKSE::CrosshairRefEvent* event, RE::BSTEventSource<SKSE::CrosshairRefEvent>*) override
		{
			g_target = event && event->crosshairRef ? event->crosshairRef->GetHandle() : RE::ObjectRefHandle{};
			return RE::BSEventNotifyControl::kContinue;
		}

		static CrosshairSink& Get()
		{
			static CrosshairSink sink;
			return sink;
		}
	};

	class InputSink final : public RE::BSTEventSink<RE::InputEvent*>
	{
	public:
		RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* events, RE::BSTEventSource<RE::InputEvent*>*) override
		{
			if (!events || !*events || !g_ready || RE::UI::GetSingleton()->GameIsPaused()) {
				return RE::BSEventNotifyControl::kContinue;
			}

			for (auto* event = *events; event; event = event->next) {
				auto* button = event->AsButtonEvent();
				if (!button || !button->IsDown()) {
					continue;
				}
				const auto device = button->GetDevice();
				const auto code = button->GetIDCode();
				if ((device == RE::INPUT_DEVICE::kKeyboard && Settings::IsHotkey(code)) ||
					(device == RE::INPUT_DEVICE::kGamepad && Settings::IsGamepadHotkey(code))) {
					const auto handle = g_target;
					SKSE::GetTaskInterface()->AddTask([handle] { Capture(handle); });
					break;
				}
			}
			return RE::BSEventNotifyControl::kContinue;
		}

		static InputSink& Get()
		{
			static InputSink sink;
			return sink;
		}
	};

	// --- Messaging ------------------------------------------------------------

	void OnMessage(SKSE::MessagingInterface::Message* message)
	{
		switch (message->type) {
		case SKSE::MessagingInterface::kPostLoad:
			Settings::RegisterMenu(QueueReleaseEveryone, GroupMembers::OnSettingsChanged, QueueSituationsChanged);
			break;

		case SKSE::MessagingInterface::kInputLoaded:
			RE::BSInputDeviceManager::GetSingleton()->AddEventSink(&InputSink::Get());
			break;

		case SKSE::MessagingInterface::kDataLoaded:
			// First: the game's sLanguage is read by now, and nothing shows text yet.
			Strings::Load(Settings::Language());
			Theme::SetTexts({ .currentOutfit = Strings::Get(Strings::Text::kCurrentOutfit),
				.defaultOutfit = Strings::Get(Strings::Text::kDefaultOutfit),
				.edit = Strings::Get(Strings::Text::kEdit) });
			SituationStore::Load();  // before any co-save load, which drops the rows of removed situations
			Library::Load();         // pieces resolve against the loaded plugins, so not before this
			Chests::Load();          // the same; read whether or not the Item chests setting is on
			GroupStore::Load();      // its factions and races resolve against the loaded plugins too
			CorpseLootList::Load();  // the same; read only, never written
			PieceIcons::Load();      // its rule files go by the loaded plugins' names
			SceneMods::LoadForms();  // other mods' forms resolve only now; before the sinks that ask it
			SKSE::GetCrosshairRefEventSource()->AddEventSink(&CrosshairSink::Get());
			Assignments::RegisterSinks();
			Assignments::SetMayBorrow(HasFullManagement);
			GroupMembers::RegisterSinks();
			Overlay::RegisterMenu();
			OwnOutfitGuard::Install(RefreshAfterPass);  // not before this: it has to wrap the hook SPID makes at kPostLoad
			VariationTest::Load();                      // a testing aid; after Strings, which names the list's Type
			break;

		case SKSE::MessagingInterface::kPreLoadGame:
			g_ready = false;
			g_target = {};
			Situations::Stop();
			GroupMembers::Hold();
			// The world the preview was set in is being replaced, inventories included: drop
			// the preview without dressing anyone.
			OutfitPreview::Abandon();
			g_unequipAtClose.clear();
			g_unequippedAtSave = 0;
			g_redressAtClose.clear();  // its actor is going away with the world
			g_dressTicks.reset();      // likewise: the close dresses nobody in them
			CaptureWindow::Close();    // discard a pending capture; its actor is going away
			break;

		case SKSE::MessagingInterface::kNewGame:
			OutfitPreview::Abandon();  // a new game replaces the world without a kPreLoadGame
			[[fallthrough]];
		case SKSE::MessagingInterface::kPostLoadGame:
			g_ready = true;
			g_target = {};
			// Before the tasks this load queued run any dressing, so the worn items it reads are
			// still those the save left on; a new game has nobody to read.
			Assignments::DesignateWornOnce();
			Situations::Start();
			// A new game has no one to release. In the uninstall mode the groups dress nobody:
			// their hold stays (GroupMembers starts held, and kPreLoadGame holds).
			if (Settings::ReleaseEveryoneOnLoad()) {
				if (message->type == SKSE::MessagingInterface::kPostLoadGame) {
					QueueUninstallRelease();
				}
			} else {
				GroupMembers::OnGameLoaded();
			}
			break;

		default:
			break;
		}
	}

	// --- Entry ----------------------------------------------------------------

	void SetupLog()
	{
		const auto dir = logger::log_directory();
		if (!dir) {
			return;
		}
		const auto path = *dir / "Livery.log";
		auto       sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path.string(), true);
		auto       log = std::make_shared<spdlog::logger>("global", sink);
		spdlog::set_default_logger(std::move(log));
		spdlog::set_level(spdlog::level::info);
		spdlog::flush_on(spdlog::level::info);
	}

	// The capture window's overlay (sarrai-common): Livery's menu name and asset folder, the
	// piece icons for its rows, the console over the window only with [Debug] AllowConsole, and
	// the capture window behind every callback.
	// Contract: after Settings::Load, which reads AllowConsole.
	void InstallOverlay()
	{
		Overlay::Install({ .menuName = "LiveryMenu",
			.pluginName = "Livery",
			.assetFolder = L"Data/SKSE/Plugins/Livery",
			.defaultIconKey = std::string{ OutfitIcons::kDefaultKey },
			.allowConsole = Settings::AllowConsole(),
			.iconFiles = PieceIcons::FindFiles,
			.isOpen = CaptureWindow::IsOpen,
			.queueInput = CaptureWindow::QueueInput,
			.prepareFrame =
				[](float a_displayHeight) {
					Theme::Apply(Settings::Skin(), Settings::Palette(), a_displayHeight);
					CaptureWindow::FeedInput();
				},
			.draw = CaptureWindow::Draw,
			.advance =
				[] {
					MovementHold::Enforce();
					WatchForCombat();
					OutfitPreview::FollowLateEquips();
				},
			// The game closed the menu on its own: the Dress page's ticks not gone on yet are
			// dropped, as for a fight (WatchForCombat), so the close dresses nobody in them.
			.close =
				[] {
					g_dressTicks.reset();
					CaptureWindow::Close();
				} });
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
	// Six write_call<5> hooks (two in sarrai-common's Overlay.cpp, three in TradeFilter.cpp, one in
	// OwnOutfitGuard.cpp) need 14 bytes each; 128 leaves room to grow.
	SKSE::Init(skse, { .trampoline = true, .trampolineSize = 128 });
	SetupLog();
	// The build's git state tells which build runs (a worktree's, a branch's, one with local edits).
	logger::info("Livery {} loaded ({} on {})", LIVERY_VERSION, LIVERY_BUILD_DESCRIBE, LIVERY_BUILD_BRANCH);
	logger::info("Skyrim runtime {}", REL::Module::get().version().string("."));
	Settings::Load();
	Assignments::RegisterCoSave();
	InstallOverlay();
	TradeFilter::Install();
	return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
