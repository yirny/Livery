// SPDX-License-Identifier: GPL-3.0-or-later
//
// The capture window's the Situations page (docs/situation-management-ui.md §3-§6; see
// CaptureWindow.cpp for the window, CaptureWindowInternal.h for the state the pages share).
//
// FILE MAP
//   Constants       - the drag's open delay, the page's popups, texts and reasons
//   Edits           - the form from the request, what differs from it, a name's rule at the
//                     end of its edit
//   Drag and drop   - an outfit dragged from either pane, dropped on a situation (at its front,
//                     or between two of its outfits; moved with the items it leaves off) or on
//                     the outfit list (taken off its row); a base dropped on a Default with items
//                     not in the Wardrobe asks first; a folded heading opens once a drag has
//                     hovered it a while; a situation dropped between two others (the order)
//   Never worn      - which situations one lower in the list covers (SituationRules::CoveredBy)
//   Situation List  - the left pane: the Default's heading, a rule, then a heading per
//                     situation in the order (Edit opens the Edit situation popup, its chevron
//                     folds, the die of the row worn puts on another of its outfits) over the
//                     outfits it shows, the one worn now green, one met but outranked faint
//                     green (CheckSituations), its Applies text with its conditions coloured
//                     as a tooltip; a click on an outfit row of either list selects it and
//                     puts it on the preview, its chevron shows its details in a third column
//   Condition editor - a situation's conditions (docs/custom-situations.md §7): per condition a
//                     heading with its Remove and a row that reads as a sentence (whose state or
//                     the subject, an operator dropdown and its values), places or spells under it
//                     with a × each, the one clicked in the Applies text lit; Add Condition...,
//                     Allow during combat. The dropdowns, the form list and the box are
//                     ConditionParts.cpp's
//   Right pane      - the outfit list; beside it, while they are open, the selected outfit's details
//                     with Open in Wardrobe, its pieces ticked as the row it was selected under wears
//                     them; a drag from the Situation List dropped on either takes it off
//   Buttons, popups - New Situation..., Refresh at the row's left end, Restore Presets (?) at
//                     its right; the New situation, Remove's and
//                     Restore Presets' popups, each handing its write to the Request's handler;
//                     the popup that asks before a drop replaces the Default's items;
//                     the Edit situation popup (name, never worn, the Applies text with a link per
//                     condition, Random Outfit (for #{Name}); the editor beside them; Done with
//                     Remove Situation and Duplicate, the copy handed to the Request's handler once
//                     the edits are saved) with the Add place and Add spell popups over it, edits of
//                     the selected situation's Place or Spell row; Add spell is a picker over the
//                     spells (SpellSource, FormPicker.cpp)
//   Saving          - an edit is saved shortly after the last one, as the page is left, or with
//                     a die's click or Refresh (ScheduleAutosave, SaveSituationEdits,
//                     RequestReroll, RequestRefresh)
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "OutfitBrowser.h"
#include "OutfitRows.h"
#include "SituationTable.h"
#include "Utils.h"
#include "sarrai/Theme.h"

#include <imgui.h>
#include <imgui_internal.h>  // BeginDragDropTargetCustom, ImRect, GetActiveID

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	namespace
	{
		// --- Constants --------------------------------------------------------

		// How long a drag hovers a folded heading before it opens (seconds).
		constexpr double       kDragExpandDelay = 1.0;
		constexpr const char*  kRemoveSituationPopup = "Remove situation?";
		constexpr const char*  kRestorePresetsPopup = "Restore presets?";
		constexpr const char*  kNewSituationPopup = "New situation";
		constexpr const char*  kAddPlacePopup = "Add location";
		constexpr const char*  kAddSpellPopup = "Add spell";
		constexpr const char*  kEditSituationPopup = "Edit situation";
		constexpr const char*  kSituationColorPopup = "Situation color";
		constexpr const char*  kReplaceItemsPopup = "Replace items?";
		constexpr Strings::Ref kNewSituation{ Text::kNewSituation };
		// How often the Edit situation popup asks whether its conditions are met (seconds): the
		// weather, the time and the actor change under it.
		constexpr double kHoldsRefresh = 0.5;
		// The most values a kind has (SituationRules::KindInfo::values), which a values dropdown
		// offers (ValueOptionsOf).
		constexpr std::size_t kMostValues = [] {
			std::size_t most = 0;
			for (const auto& info : SituationRules::kKinds) {
				most = (std::max)(most, info.values.size());
			}
			return most;
		}();
		// Reasons a button is greyed out, shown on hover.
		constexpr Strings::Ref kAsInstalled{ Text::kPresetsAsInstalled };
		// The name a situation gets when neither the one typed nor the one before can be used.
		constexpr Strings::Ref kUnnamed{ Text::kUnnamedSituation };
		// Minutes between the times a Time of day dropdown offers.
		constexpr std::uint16_t kTimeStep = 30;
		// A situation dragged by its heading's grip to another place in the order.
		constexpr const char* kSituationPayload = "LiverySituation";

		// --- Edits ------------------------------------------------------------

		void CopyToField(std::array<char, kNameCapacity>& a_field, const std::string& a_text)
		{
			a_field.fill('\0');
			std::strncpy(a_field.data(), a_text.c_str(), kNameCapacity - 1);
		}

		// A situation's name differs from situations.json.
		bool NamesChanged(const State& a_state)
		{
			const auto& entries = a_state.situationForm.entries;
			for (std::size_t i = 0; i < entries.size(); ++i) {
				if (Trimmed(entries[i].name.data()) != a_state.request.situations[i].name) {
					return true;
				}
			}
			return false;
		}

		// Entry `a_index`'s conditions differ from situations.json; the Default has none.
		bool RulesChanged(const State& a_state, std::size_t a_index)
		{
			return a_index > 0 && a_state.situationForm.entries[a_index].rules != a_state.request.situations[a_index].rules;
		}

		// Entry `a_index`'s colour differs from situations.json; the Default has none.
		bool ColorChanged(const State& a_state, std::size_t a_index)
		{
			return a_index > 0 && a_state.situationForm.entries[a_index].color != a_state.request.situations[a_index].color;
		}

		// The Situation List's order differs from situations.json's, request.situations' own.
		bool OrderChanged(const SituationForm& a_form)
		{
			for (std::size_t i = 0; i < a_form.order.size(); ++i) {
				if (a_form.order[i] != i + 1) {
					return true;
				}
			}
			return false;
		}

		// A row differs from the actor's, its pieces included.
		bool RowsChanged(const State& a_state)
		{
			const auto& form = a_state.situationForm;
			for (std::size_t i = 0; i < form.entries.size(); ++i) {
				if (form.entries[i].row != a_state.request.assigned[i].row) {
					return true;
				}
			}
			return false;
		}

		// Why the trimmed name `a_name` cannot be given to entry `a_entry` (nullopt for a new
		// situation), or empty: another situation listed has it (ASCII case ignored), or it is
		// another preset's name as installed (SituationTable::IsReservedName) that the entry did
		// not have as its edit began. As SituationStore refuses it; for the name fields as they
		// are typed, and their ends.
		std::string SituationNameProblem(const State& a_state, std::string_view a_name, std::optional<std::size_t> a_entry)
		{
			const auto& form = a_state.situationForm;
			if (a_name.empty()) {
				return {};
			}
			for (std::size_t j = 0; j < form.entries.size(); ++j) {
				if ((!a_entry || j != *a_entry) && ExampleMod::CaseInsensitiveEqual(ExampleMod::TrimWhitespace(form.entries[j].name.data()), a_name)) {
					return Strings::Format(Text::kSituationNameTaken, a_name);
				}
			}
			const auto index = a_entry ? SituationTable::IndexOf(a_state.request.situations[*a_entry].situation) : Situations::kPresetCount;
			const bool before = a_entry && ExampleMod::TrimWhitespace(form.entries[*a_entry].nameBefore) == a_name;
			if (!before && SituationTable::IsReservedName(index, a_name)) {
				return Strings::Format(Text::kPresetNameReserved, a_name);
			}
			return {};
		}

		// Entry `a_entry`'s name as typed, while its field is being edited: why it cannot be
		// given (SituationNameProblem), or empty. A name not being edited is the one saved.
		std::string NameEditProblem(const State& a_state, std::size_t a_entry)
		{
			const auto& form = a_state.situationForm;
			if (form.nameEditing != static_cast<int>(a_entry)) {
				return {};
			}
			return SituationNameProblem(a_state, ExampleMod::TrimWhitespace(form.entries[a_entry].name.data()), a_entry);
		}

		// The end of an edit of entry `a_index`'s name: an empty name, or one it cannot be given
		// (SituationNameProblem), gives way to the name it had as the edit began, or with that
		// unusable too, kUnnamed. The name is kept trimmed.
		void EndNameEdit(State& a_state, std::size_t a_index)
		{
			auto& entry = a_state.situationForm.entries[a_index];
			auto  name = Trimmed(entry.name.data());
			if (name.empty() || !SituationNameProblem(a_state, name, a_index).empty()) {
				name = Trimmed(entry.nameBefore.c_str());
				if (name.empty() || !SituationNameProblem(a_state, name, a_index).empty()) {
					name = kUnnamed;
				}
			}
			CopyToField(entry.name, name);
		}

		// The name being typed, if any, ends its edit before a save reads the names.
		void EndNameEditing(State& a_state)
		{
			auto& form = a_state.situationForm;
			if (form.nameEditing >= 0 && static_cast<std::size_t>(form.nameEditing) < form.entries.size()) {
				EndNameEdit(a_state, static_cast<std::size_t>(form.nameEditing));
			}
			form.nameEditing = -1;
		}

		// A name field that is no longer active ends its edit, before anything this frame reads
		// the name; it may have gone from view, its situation unselected. The name so entered
		// is saved as any edit is.
		void EndInactiveNameEdit(State& a_state)
		{
			auto& form = a_state.situationForm;
			if (form.nameEditing >= 0 && ImGui::GetActiveID() != form.nameField) {
				if (static_cast<std::size_t>(form.nameEditing) < form.entries.size()) {
					EndNameEdit(a_state, static_cast<std::size_t>(form.nameEditing));
					ScheduleAutosave(a_state);
				}
				form.nameEditing = -1;
			}
		}

		// --- Drag and drop ----------------------------------------------------

		// Accepts the drag over the drop target just begun when it carries an outfit, with the
		// line at `a_lineY` while it hovers, and ends the target. Returns the payload once dropped.
		// Contract: right after a BeginDragDropTarget that returned true.
		std::optional<OutfitPayload> AcceptOnSituation(float a_lineY)
		{
			std::optional<OutfitPayload> dropped;
			const auto*                  dragged = DraggedOutfit();
			if (dragged && dragged->outfit != 0) {
				if (const auto* payload = ImGui::AcceptDragDropPayload(kOutfitPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
					DrawInsertLine(a_lineY);
					if (payload->IsDelivery()) {
						dropped = *static_cast<const OutfitPayload*>(payload->Data);
					}
				}
			}
			ImGui::EndDragDropTarget();
			return dropped;
		}

		// A drop changed the rows: the preview follows the outfit selected when what it
		// wears changed (`a_before`, ViewedOutfitPieces before the drop).
		void FollowViewedPieces(const State& a_state, const std::vector<std::size_t>& a_before)
		{
			if (a_state.situationForm.viewedOutfit == 0) {
				return;
			}
			if (auto now = ViewedOutfitPieces(a_state); now != a_before) {
				QueuePreview(a_state, std::move(now));
			}
		}

		// An outfit dropped on situation `a_target`, before what it shows at `a_index` (the
		// front with random off, where only `chosen` shows): from the outfit list a copy, all its
		// items worn, with the default chance; from a situation moved, off its row first (its
		// `chosen` 0 if it was that) with the items it left off there, its chance and its row
		// designations (docs/wardrobe-storage.md §8.3), which it keeps on the new row unless that
		// has it already, its selection following it; or within its own row reordered. A base
		// drops the Default's pieces (OutfitRows::Place), as Assignments does: DropOrAsk asks
		// before that.
		void DropOnSituation(State& a_state, std::size_t a_target, std::size_t a_index, const OutfitPayload& a_payload)
		{
			auto&                                  form = a_state.situationForm;
			const auto                             before = ViewedOutfitPieces(a_state);
			const bool                             moved = a_payload.from >= 0 && static_cast<std::size_t>(a_payload.from) != a_target;
			std::vector<std::uint32_t>             carried;
			auto                                   chance = OutfitRows::kDefaultChance;
			std::vector<StorageRules::Designation> designations;
			if (moved) {
				auto& source = form.entries[static_cast<std::size_t>(a_payload.from)].row;
				carried = OutfitRows::ExcludedOf(source, a_payload.outfit);
				chance = OutfitRows::ChanceOf(source, a_payload.outfit);
				designations = OutfitRows::DesignationsOf(source, a_payload.outfit);
				OutfitRows::Take(source, a_payload.outfit);
			}
			auto&      row = form.entries[a_target].row;
			const bool arrives = std::ranges::find(row.outfits, a_payload.outfit) == row.outfits.end();
			OutfitRows::Place(row, a_payload.outfit, row.random ? a_index : 0, [&a_state](std::uint32_t a_outfit) { return IsLayerOutfit(a_state, a_outfit); });
			if (moved && arrives) {
				OutfitRows::SetExcluded(row, a_payload.outfit, std::move(carried));
				OutfitRows::SetChance(row, a_payload.outfit, chance);
				OutfitRows::SetDesignations(row, a_payload.outfit, designations);
			}
			if (moved && form.viewedOutfit == a_payload.outfit && form.viewedRow == a_payload.from) {
				form.viewedRow = static_cast<int>(a_target);
			}
			FollowViewedPieces(a_state, before);
			ScheduleAutosave(a_state);
		}

		// A drop on situation `a_target` as DropOnSituation, unless it puts a base (Nothing too) on
		// a Default with items not in the Wardrobe, which the base replaces: that drop is held
		// (SituationForm::heldDrop) and the page asks first (kReplaceItemsPopup). A layer goes
		// over those items, unasked.
		void DropOrAsk(State& a_state, std::size_t a_target, std::size_t a_index, const OutfitPayload& a_payload)
		{
			auto& form = a_state.situationForm;
			if (a_target == 0 && !form.entries[0].row.pieces.empty() && !IsLayerOutfit(a_state, a_payload.outfit)) {
				form.heldDrop = a_payload;
				form.heldDropIndex = a_index;
				return;
			}
			DropOnSituation(a_state, a_target, a_index, a_payload);
		}

		// A situation dragged by its grip: the entry it is.
		struct SituationPayload
		{
			std::size_t entry = 0;
		};

		// The situation the drag on now carries; nullptr for none.
		const SituationPayload* DraggedSituation()
		{
			const auto* payload = ImGui::GetDragDropPayload();
			return payload && payload->IsDataType(kSituationPayload) ? static_cast<const SituationPayload*>(payload->Data) : nullptr;
		}

		// Accepts a situation dragged over the drop target just begun, with the line at `a_lineY`
		// while it hovers, and ends the target. Returns the dragged entry once dropped.
		// Contract: right after a BeginDragDropTarget that returned true.
		std::optional<std::size_t> AcceptSituation(float a_lineY)
		{
			std::optional<std::size_t> dropped;
			if (DraggedSituation()) {
				if (const auto* payload = ImGui::AcceptDragDropPayload(kSituationPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
					DrawInsertLine(a_lineY);
					if (payload->IsDelivery()) {
						dropped = static_cast<const SituationPayload*>(payload->Data)->entry;
					}
				}
			}
			ImGui::EndDragDropTarget();
			return dropped;
		}

		// Situation `a_entry` dropped before the one at `a_place` in the order (its end with
		// order.size()). The page's save dresses the captured actor for it; the poll follows
		// the order for the others once the window closes.
		void DropSituation(State& a_state, std::size_t a_entry, std::size_t a_place)
		{
			auto&      order = a_state.situationForm.order;
			const auto from = std::ranges::find(order, a_entry);
			if (from == order.end()) {
				return;
			}
			const auto index = static_cast<std::size_t>(from - order.begin());
			const auto place = a_place > index ? a_place - 1 : a_place;  // the place once it is out
			if (place == index) {
				return;
			}
			order.erase(from);
			order.insert(order.begin() + static_cast<std::ptrdiff_t>(place), a_entry);
			a_state.situationForm.neverWornStale = true;
			ScheduleAutosave(a_state);
		}

		// Situation `a_entry`'s drag from anywhere on its heading (Theme::SituationHeadingLook::grip),
		// a see-through copy of the heading, its name in the heading's `a_nameColor`, following the
		// mouse (Theme::SituationDragGhost).
		// Contract: right after the SituationHeading it drags, whose part held is the last item.
		void OfferSituationDrag(std::size_t a_entry, const char* a_name, unsigned a_nameColor)
		{
			if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
				return;
			}
			const SituationPayload payload{ .entry = a_entry };
			ImGui::SetDragDropPayload(kSituationPayload, &payload, sizeof(payload));
			Theme::SituationDragGhost(a_name, a_nameColor);
			ImGui::EndDragDropSource();
		}

		// A drag from the Situation List dropped on the outfit list: the outfit leaves its row
		// (its `chosen` 0 if it was that).
		void DropOnOutfitList(State& a_state, const OutfitPayload& a_payload)
		{
			auto& form = a_state.situationForm;
			if (a_payload.from < 0) {
				return;
			}
			ScheduleAutosave(a_state);
			auto&      row = form.entries[static_cast<std::size_t>(a_payload.from)].row;
			const auto before = ViewedOutfitPieces(a_state);
			OutfitRows::Take(row, a_payload.outfit);
			FollowViewedPieces(a_state, before);
		}

		// --- Never worn -------------------------------------------------------

		// For each situation, those lower in the list that apply whenever it does
		// (SituationRules::CoveredBy, from the rules and the order as edited), nearest first. At
		// most kMaxSituations squared pairs, each a few rows.
		void TellNeverWorn(State& a_state)
		{
			auto& form = a_state.situationForm;
			form.neverWornBy.assign(form.entries.size(), {});
			for (std::size_t p = 0; p < form.order.size(); ++p) {
				const auto& rules = form.entries[form.order[p]].rules;
				for (std::size_t q = p + 1; q < form.order.size(); ++q) {
					if (SituationRules::CoveredBy(rules, form.entries[form.order[q]].rules, a_state.request.placeFacts)) {
						form.neverWornBy[form.order[p]].push_back(form.order[q]);
					}
				}
			}
			form.neverWornStale = false;
		}

		// The nearest entry lower in the list that applies whenever entry `a_entry` does, so that
		// one is never worn; none while it may be worn.
		std::optional<std::size_t> NeverWornBy(const SituationForm& a_form, std::size_t a_entry)
		{
			if (a_entry >= a_form.neverWornBy.size() || a_form.neverWornBy[a_entry].empty()) {
				return std::nullopt;
			}
			return a_form.neverWornBy[a_entry].front();
		}

		// "Never worn: Rainy town, lower in the list, applies whenever this does." and how to
		// change that, naming entry `a_by` (NeverWornBy) after its star in the emphasis, each
		// sentence wrapped (Theme::RunTextWrapped) in the text colour pushed now; its lines as
		// close as a wrapped text's.
		void DrawNeverWornText(const SituationForm& a_form, std::size_t a_by)
		{
			const auto name = Trimmed(a_form.entries[a_by].name.data());
			const auto color = std::string_view{ a_form.entries[a_by].color };
			const auto why = RunsOf(Text::kNeverWorn, { SituationRun(name.c_str(), false, color) });
			const auto fix = RunsOf(Text::kNeverWornFix, { SituationRun(name.c_str(), false, color) });
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
			Theme::RunTextWrapped(why.Parts());
			ImGui::PopStyleVar();
			Theme::RunTextWrapped(fix.Parts());
		}

		// Entry `a_entry` applies whenever entry `a_of` (-1 for none) does, so `a_of` is never
		// worn: its heading's name shows in the error colour while `a_of` is selected or its
		// never-worn mark hovered.
		bool Overrides(const SituationForm& a_form, int a_of, std::size_t a_entry)
		{
			if (a_of <= 0 || static_cast<std::size_t>(a_of) >= a_form.neverWornBy.size()) {
				return false;
			}
			const auto& by = a_form.neverWornBy[static_cast<std::size_t>(a_of)];
			return std::ranges::find(by, a_entry) != by.end();
		}

		// --- Situation List ---------------------------------------------------

		// The number of the last ask handed to Request::onCheckConditions, never reset, so an
		// answer to an ask of a window closed since matches none.
		// Contract: under the window state's mutex (the page draws, SetConditionsHeld reads the form).
		std::uint32_t g_checkAsks = 0;

		// Asks Request::onCheckConditions whether each of `a_rules`' conditions is met now: at once
		// when they differ from those last asked (another situation, an edit), the answer to those
		// dropped, else every kHoldsRefresh once the last ask was answered, so a stalled game
		// thread gets no queue of asks. SetConditionsHeld takes the answer to the latest ask only.
		void CheckConditions(State& a_state, const SituationRules::Rules& a_rules)
		{
			auto&       form = a_state.situationForm;
			const auto& onCheck = a_state.request.onCheckConditions;
			if (!onCheck || a_rules.rows.empty()) {
				return;
			}
			const double now = ImGui::GetTime();
			const bool   same = a_rules.rows == form.checkedRows;
			if (same && (!form.checkAnswered || now - form.checkedAt < kHoldsRefresh)) {
				return;
			}
			if (!same) {
				form.conditionsHeld.clear();  // the answer to other rows; the same rows' stays until the next
			}
			form.checkedRows = a_rules.rows;
			form.checkedAt = now;
			form.checkAnswered = false;
			form.checkAsk = ++g_checkAsks;
			SKSE::GetTaskInterface()->AddTask([onCheck, ask = form.checkAsk, rows = a_rules.rows] { onCheck(ask, rows); });
		}

		// The number of the last ask handed to Request::onCheckSituations, never reset, so an
		// answer to an ask of a window closed since matches none.
		// Contract: under the window state's mutex (the page draws, SetSituationsNow reads the form).
		std::uint32_t g_situationsAsks = 0;

		// Asks Request::onCheckSituations what applies to the actor now: at once the first time,
		// then every kHoldsRefresh once the last ask was answered, so a stalled game thread gets
		// no queue of asks. SetSituationsNow takes the answer to the latest ask only; the one
		// before stays shown while it waits.
		void CheckSituations(State& a_state)
		{
			auto&       form = a_state.situationForm;
			const auto& onCheck = a_state.request.onCheckSituations;
			if (!onCheck) {
				return;
			}
			const double now = ImGui::GetTime();
			if (form.situationsAsk != 0 && (!form.situationsAnswered || now - form.situationsAskedAt < kHoldsRefresh)) {
				return;
			}
			form.situationsAskedAt = now;
			form.situationsAnswered = false;
			form.situationsAsk = ++g_situationsAsks;
			SKSE::GetTaskInterface()->AddTask([onCheck, ask = form.situationsAsk] { onCheck(ask); });
		}

		// How entry `a_entry` stands by the last answer (SituationForm::situationsNow).
		enum class NowState
		{
			kNone,      // not met, or no answer yet
			kWorn,      // the one worn now: the lowest that applies, or the Default while none does
			kOutranked  // met now, but a lower situation is worn
		};

		// OutfitRows' `a_isLayer` and `a_wearable` by the window's outfit list: whether an outfit
		// is a layer, and whether it has an item loaded.
		bool IsLayer(const State& a_state, std::uint32_t a_outfit)
		{
			return IsLayerOutfit(a_state, a_outfit);
		}

		bool HasLoadedItem(const State& a_state, std::uint32_t a_outfit)
		{
			const int index = IndexOfOutfit(a_state, a_outfit);
			return index >= 0 && !OutfitAt(a_state, index).pieces.empty();
		}

		// Which entries the situations met now are worn from, by the rows as edited (design.md §7
		// Layers): the base from the first met entry that has one, else the Default (0); the
		// layer from the first met entry that has one, else the Default when it has one, else
		// none (-1).
		struct WornNow
		{
			std::size_t base = 0;
			int         layer = -1;
		};

		WornNow EntriesWornNow(const State& a_state)
		{
			const auto& form = a_state.situationForm;
			const auto& situations = a_state.request.situations;
			const auto  isLayer = [&a_state](std::uint32_t a_outfit) { return IsLayer(a_state, a_outfit); };
			const auto  loaded = [&a_state](std::uint32_t a_outfit) { return HasLoadedItem(a_state, a_outfit); };
			WornNow     worn;
			bool        baseFound = false;
			for (std::size_t k = 0; form.situationsKnown && k < form.situationsNow.count; ++k) {
				const auto found = std::ranges::find(situations, form.situationsNow.items[k], &CaptureWindow::SituationInfo::situation);
				const auto entry = static_cast<std::size_t>(found - situations.begin());
				if (found == situations.end() || entry >= form.entries.size()) {
					continue;
				}
				const auto& row = form.entries[entry].row;
				if (!baseFound && OutfitRows::PicksBase(row, isLayer)) {
					worn.base = entry;
					baseFound = true;
				}
				if (worn.layer < 0 && OutfitRows::PicksLayer(row, isLayer, loaded)) {
					worn.layer = static_cast<int>(entry);
				}
			}
			if (worn.layer < 0 && !form.entries.empty() && OutfitRows::PicksLayer(form.entries[0].row, isLayer, loaded)) {
				worn.layer = 0;
			}
			return worn;
		}

		// A met entry is worn when the base or the layer is from it (`a_worn`, EntriesWornNow); the
		// Default is met always.
		NowState StateNow(const State& a_state, const WornNow& a_worn, std::size_t a_entry)
		{
			const auto& form = a_state.situationForm;
			if (!form.situationsKnown) {
				return NowState::kNone;
			}
			if (a_worn.base == a_entry || a_worn.layer == static_cast<int>(a_entry)) {
				return NowState::kWorn;
			}
			if (a_entry == 0) {
				return NowState::kNone;
			}
			const auto situation = a_state.request.situations[a_entry].situation;
			const auto items = std::span(form.situationsNow.items.data(), form.situationsNow.count);
			return std::ranges::find(items, situation) != items.end() ? NowState::kOutranked : NowState::kNone;
		}

		// The last answer taken (CheckConditions) while it is `a_rules`' own, kept while the same
		// rows are asked again: whether each condition is met now, one per row; empty while unknown.
		const std::vector<bool>& HeldFor(const State& a_state, const SituationRules::Rules& a_rules)
		{
			static const std::vector<bool> kUnknown;
			const auto&                    form = a_state.situationForm;
			const bool                     own = form.checkedRows == a_rules.rows && form.conditionsHeld.size() == a_rules.rows.size();
			return own ? form.conditionsHeld : kUnknown;
		}

		// A user's situation's Applies text as SituationRules::Text words it, for Theme::RunLinks
		// (AppliesSentenceRuns: run / 2 is the row), each condition a link, one met by `a_held`
		// (HeldFor) in the palette's positive colour. `a_phrases` keeps the texts the runs point
		// into.
		// Contract: a_rules has rows; the runs are valid while `a_phrases` is.
		std::vector<Theme::LinkRun> AppliesRuns(const SituationRules::Rules& a_rules, const std::vector<bool>& a_held, std::vector<AppliesPhrase>& a_phrases)
		{
			const bool known = a_held.size() == a_rules.rows.size();
			const auto positive = Theme::PositiveColor();
			a_phrases.clear();
			a_phrases.reserve(a_rules.rows.size());
			for (std::size_t i = 0; i < a_rules.rows.size(); ++i) {
				const auto& row = a_rules.rows[i];
				a_phrases.push_back({ .text = SituationRules::RowText(row), .leftOut = SituationRules::NothingSelected(row), .color = known && a_held[i] ? positive : 0u });
			}
			return AppliesSentenceRuns(a_phrases, true);
		}

		// A blank line between two blocks of a tooltip, as "\n\n" leaves in one text.
		void TooltipBlankLine()
		{
			const auto& style = ImGui::GetStyle();
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, 0.0f));
			ImGui::Dummy(ImVec2(0.0f, (std::max)(0.0f, ImGui::GetTextLineHeight() - style.ItemSpacing.y)));
			ImGui::PopStyleVar();
		}

		// A heading's tooltip: for entry `a_by` (NeverWornBy, if any) why it is never worn, else
		// for one met but outranked which situation is worn instead, each followed by a blank
		// line; then its Applies text, the Default's words or AppliesRuns with the conditions
		// met now coloured (CheckConditions asks for the hovered entry's rules).
		void DrawHeadingTip(State& a_state, std::size_t a_entry, std::optional<std::size_t> a_by)
		{
			auto&       form = a_state.situationForm;
			const auto& rules = form.entries[a_entry].rules;
			BeginHelpTooltip();
			if (a_by) {
				DrawNeverWornText(form, *a_by);
				TooltipBlankLine();
			} else if (const auto wornNow = EntriesWornNow(a_state); StateNow(a_state, wornNow, a_entry) == NowState::kOutranked) {
				const auto worn = wornNow.base;
				const auto name = Trimmed(form.entries[worn].name.data());
				const auto why = RunsOf(Text::kMetButOverridden, { SituationRun(name.c_str(), worn == 0, form.entries[worn].color) });
				Theme::RunTextWrapped(why.Parts());
				TooltipBlankLine();
			}
			if (a_entry == 0) {
				ImGui::TextUnformatted(Strings::Get(Text::kDefaultConditions));
			} else if (rules.rows.empty()) {
				ImGui::TextUnformatted(SituationRules::Text(rules).c_str());
			} else {
				CheckConditions(a_state, rules);
				std::vector<AppliesPhrase> phrases;
				const auto                 runs = AppliesRuns(rules, HeldFor(a_state, rules), phrases);
				Theme::RunLinks(runs, false);
			}
			EndHelpTooltip();
		}

		// The selected outfit is deselected: its details' column goes too (Draw narrows the window),
		// and the preview shows the Dress page's ticks again. Nothing with none selected.
		void DeselectOutfit(State& a_state)
		{
			auto& form = a_state.situationForm;
			form.detailsOpen = false;
			if (form.viewedOutfit == 0) {
				return;
			}
			form.viewedOutfit = 0;
			form.viewedRow = -1;
			QueuePreview(a_state, TickedPieces(a_state));
		}

		// Outfit `a_index`, under situation `a_row`'s heading or on the outfit list (-1), is
		// selected: on the preview less the items that row leaves off, and in the details while
		// they are open.
		void SelectOutfit(State& a_state, int a_index, int a_row)
		{
			auto& form = a_state.situationForm;
			form.viewedOutfit = OutfitAt(a_state, a_index).id;
			form.viewedRow = a_row;
			QueuePreview(a_state, ViewedOutfitPieces(a_state));
		}

		// A click on an outfit row of either list (SelectOutfit's arguments) selects it, the
		// details staying open or closed; on the row selected, it deselects it, closing them.
		void ClickOutfit(State& a_state, int a_index, int a_row)
		{
			const auto& form = a_state.situationForm;
			if (form.viewedOutfit == OutfitAt(a_state, a_index).id && form.viewedRow == a_row) {
				DeselectOutfit(a_state);
				return;
			}
			SelectOutfit(a_state, a_index, a_row);
		}

		// A click on the chevron of an outfit row (SelectOutfit's arguments), `a_selected` as the row
		// was drawn (OutfitChevron): on the selected row with the details open it closes them,
		// the outfit staying selected; otherwise they open on that outfit, selected first.
		void ClickChevron(State& a_state, int a_index, int a_row, bool a_selected)
		{
			auto& form = a_state.situationForm;
			if (a_selected && form.detailsOpen) {
				form.detailsOpen = false;
				return;
			}
			if (!a_selected) {
				SelectOutfit(a_state, a_index, a_row);
			}
			form.detailsOpen = true;
		}

		// The entry whose row the ticks of the shown outfit's pieces edit: the one it was clicked
		// under, while that row holds it (OutfitRows::Holds); -1 for none, the pieces read only.
		int EditedRow(const SituationForm& a_form)
		{
			const auto row = a_form.viewedRow;
			if (row < 0 || static_cast<std::size_t>(row) >= a_form.entries.size()) {
				return -1;
			}
			return OutfitRows::Holds(a_form.entries[static_cast<std::size_t>(row)].row, a_form.viewedOutfit) ? row : -1;
		}

		// What a heading shows under it: every outfit on the list with random on; with it off
		// the base it wears, then the layer over it (OutfitRows::ChosenOf).
		std::vector<std::uint32_t> ShownOutfits(const State& a_state, const OutfitRows::Row& a_row)
		{
			if (a_row.random) {
				return a_row.outfits;
			}
			const auto                 isLayer = [&a_state](std::uint32_t a_outfit) { return IsLayer(a_state, a_outfit); };
			std::vector<std::uint32_t> shown;
			for (const bool layer : { false, true }) {
				if (const auto outfit = OutfitRows::ChosenOf(a_row, layer, isLayer); outfit != 0) {
					shown.push_back(outfit);
				}
			}
			return shown;
		}

		// Situation `a_entry` wears something: an outfit, or the Default its items not in the
		// Wardrobe, which no line shows. One with nothing wears nothing: its heading has a greyed
		// name.
		bool ShowsAnything(const State& a_state, std::size_t a_entry)
		{
			return OutfitRows::HoldsAny(a_state.situationForm.entries[a_entry].row);
		}

		// The Situation List's height with every heading open, capped as ListHeight caps it, and
		// at least to the bottom of the outfit list's column, `a_top` (pixels) below the
		// column's top, so folding does not move the buttons. An outfit's details may be taller,
		// moving them (DrawOutfitView).
		// Contract: with no item spacing pushed.
		float SituationListHeight(const State& a_state, float a_top)
		{
			const auto& form = a_state.situationForm;
			float       rows = form.entries.size() > 1 ? Theme::ListHeadingHeight() : 0.0f;  // the order's caption
			for (std::size_t i = 0; i < form.entries.size(); ++i) {
				rows += Theme::SituationHeadingHeight();
				rows += static_cast<float>(ShownOutfits(a_state, form.entries[i].row).size()) * Theme::OutfitRowHeight();
			}
			return (std::max)(FittedListHeight(rows, Theme::SituationHeadingHeight()), form.outfitPaneHeight - a_top);
		}

		// The outfits situation `a_entry` shows, each with a grip, dragged to move it, and a drop
		// place: before it on its upper half, after it on its lower half (random on; the front
		// with it off).
		void DrawShownOutfits(State& a_state, std::size_t a_entry)
		{
			auto&      form = a_state.situationForm;
			const auto shown = ShownOutfits(a_state, form.entries[a_entry].row);
			const bool random = form.entries[a_entry].row.random;
			for (std::size_t k = 0; k < shown.size(); ++k) {
				// Contract: every outfit on the rows is on the window's list, or is Nothing: AssignedRows
				// (Plugin.cpp) leaves out those gone from the library, and SetOutfits refills the rows
				// with the list.
				const int   index = IndexOfOutfit(a_state, shown[k]);
				const auto* known = KnownOutfit(a_state, shown[k]);
				if (!known) {
					continue;
				}
				ImGui::PushID(static_cast<int>(k));
				const float top = ImGui::GetCursorScreenPos().y;
				// No star: every row here is one chosen for a situation. Nothing has no details to show:
				// its chevron's room stays empty.
				const bool viewed = form.viewedOutfit == shown[k] && form.viewedRow == static_cast<int>(a_entry);
				const auto excluded = OutfitRows::ExcludedOf(form.entries[a_entry].row, shown[k]);
				const auto chevron = index >= 0 ? OutfitChevron(a_state, viewed) : Theme::RowChevron::kRoom;
				bool       chevronClicked = false;
				if (DrawOutfitRowOf(a_state, *known, {}, viewed, Theme::Grip::kName, false, &excluded, chevron, &chevronClicked) && index >= 0) {
					QueueMenuSound(kFocusSound);
					ClickOutfit(a_state, index, static_cast<int>(a_entry));
				}
				if (chevronClicked) {
					QueueMenuSound(kFocusSound);
					ClickChevron(a_state, index, static_cast<int>(a_entry), viewed);
				}
				const float bottom = ImGui::GetItemRectMax().y;
				const auto& outfit = *known;
				const auto* icon = shown[k] == OutfitRows::kNothing ? nullptr : &outfit.icon;  // Nothing has none
				OfferOutfitDrag({ .from = static_cast<int>(a_entry), .outfit = shown[k] }, outfit.name.c_str(), Theme::Grip::kName, icon, outfit.layer);
				if (ImGui::BeginDragDropTarget()) {
					const bool after = random && ImGui::GetMousePos().y >= (top + bottom) * 0.5f;
					if (const auto dropped = AcceptOnSituation(after ? bottom : top)) {
						DropOrAsk(a_state, a_entry, after ? k + 1 : k, *dropped);
					}
				}
				ImGui::PopID();
			}
		}

		// The die of situation `a_entry`'s heading, random on: a button while the actor wears an
		// outfit of its list (as edited) for it and another is on the list, with what a click
		// does on hover; else the reason it is not, on hover.
		struct Dice
		{
			bool        button = false;
			std::string tip;
		};

		// The actor wears for it when their base is from it, or their layer (a draw of none too);
		// a click then picks the base anew, which needs two on the list, or draws the layer anew,
		// which needs one (Assignments::PickAnother). On a group the wearer is the actor in view
		// as the preview dresses them, and a click draws for that preview alone.
		Dice DiceOf(const State& a_state, std::size_t a_entry)
		{
			const auto& request = a_state.request;
			const auto& outfits = a_state.situationForm.entries[a_entry].row.outfits;
			const auto  situation = request.situations[a_entry].situation;
			const auto  onList = [&outfits](std::uint32_t a_outfit) { return std::ranges::find(outfits, a_outfit) != outfits.end(); };
			const auto  layers = std::ranges::count_if(outfits, [&a_state](std::uint32_t a_outfit) { return IsLayer(a_state, a_outfit); });
			const bool  wearsBase = request.wornOutfit != 0 && situation == request.wornFor && onList(request.wornOutfit);
			const bool  wearsLayer = request.wornLayerFor == situation && (request.wornLayer == 0 || onList(request.wornLayer));
			const char* line = Strings::Get(Text::kRandomLine);
			// A group's die draws for the actor in view the preview dresses as its member
			// (ActorSummary::previewingOn), and for no member: each picks their own.
			const auto& wearer = request.groupTarget ? request.actorSummary.previewingOn : request.actorName;
			if (wearer.empty() || request.unloaded) {
				return { .tip = line };  // no preview on a group; nothing changes on an NPC away until they are nearby
			}
			if (!wearsBase && !wearsLayer) {
				return { .tip = std::format("{}\n{}", line, Strings::Format(Text::kRandomNotWearing, wearer)) };
			}
			const bool another = (wearsBase && static_cast<std::ptrdiff_t>(outfits.size()) - layers >= 2) || (wearsLayer && layers >= 1);
			if (!another) {
				return { .tip = std::format("{}\n{}", line, Strings::Get(Text::kRandomAddAnother)) };
			}
			return { .button = true, .tip = std::format("{}\n{}", line, Strings::Get(Text::kRandomClick)) };
		}

		// Situation `a_entry`'s heading, then, unless folded, what it shows. Edit asks for its Edit
		// situation popup, the chevron folds it, and a click elsewhere on it does nothing; it is
		// drawn selected while the popup is open on it. Every heading
		// but the Default's drags from anywhere on it to another place in the order while the page
		// offers that (Request::customSituations). A heading that is never worn carries a warning
		// mark after its name, saying why on hover, then its Applies text (DrawHeadingTip, which
		// the hovered name shows too); one whose situation makes
		// the one the popup is open on, or the one whose mark is hovered, never worn has its name in the error
		// colour (Overrides): those are lower in the list, drawn after the mark; else the name of
		// the one worn now is in the positive colour, one met but outranked fainter (StateNow). Its die and
		// count show with random on alone; the die is a button as DiceOf says. Only random on
		// with something to show has the chevron; else it is never folded (random off shows its
		// one outfit, a drop shows what it got). With nothing to show its name is greyed. A drop
		// on the heading, its rule included, adds at the front. `a_dragHovered` becomes the entry
		// while a drag hovers its folded heading, which opens once DrawSituationList has seen
		// that for kDragExpandDelay. Returns HeadingClick::kDice or kEdit when its die or Edit was
		// clicked, else kNone. `a_worn` is EntriesWornNow, read once for the list.
		Theme::HeadingClick DrawSituationEntry(State& a_state, const WornNow& a_worn, std::size_t a_entry, int& a_dragHovered)
		{
			auto&      form = a_state.situationForm;
			auto&      entry = form.entries[a_entry];
			const int  index = static_cast<int>(a_entry);
			const int  editedNow = form.editing ? form.selected : -1;
			const bool shows = ShowsAnything(a_state, a_entry);
			const bool foldable = shows && entry.row.random;
			if (!foldable) {
				entry.folded = false;
			}
			const auto  dice = entry.row.random ? DiceOf(a_state, a_entry) : Dice{};
			const auto  neverWornBy = NeverWornBy(form, a_entry);
			const bool  grip = a_entry != 0 && a_state.request.customSituations;
			const float top = ImGui::GetCursorScreenPos().y;
			// The name's colour by what applies now (StateNow): worn, the positive colour; met but
			// outranked, the same at kOutrankedAlpha of its opacity; otherwise the subheading colour,
			// at kEmptyAlpha of its opacity on a heading wearing nothing, its count and rule too.
			constexpr float kOutrankedAlpha = 0.5f;
			constexpr float kEmptyAlpha = 0.5f;
			const auto      faded = [](unsigned a_color, float a_alpha) {
				return (a_color & ~IM_COL32_A_MASK) | (static_cast<unsigned>(std::lround((a_color >> IM_COL32_A_SHIFT) * a_alpha)) << IM_COL32_A_SHIFT);
			};
			unsigned nameColor = shows ? Theme::SubheadingColor() : faded(Theme::SubheadingColor(), kEmptyAlpha);
			if (shows) {
				switch (StateNow(a_state, a_worn, a_entry)) {
				case NowState::kWorn:
					nameColor = Theme::PositiveColor();
					break;
				case NowState::kOutranked:
					nameColor = faded(Theme::PositiveColor(), kOutrankedAlpha);
					break;
				case NowState::kNone:
					break;
				}
			}
			bool                        warningHovered = false;
			bool                        nameHovered = false;
			Theme::SituationHeadingLook look{ .count = entry.row.random ? static_cast<int>(entry.row.outfits.size()) : -1,
				.random = entry.row.random,
				.diceButton = dice.button,
				.diceTip = dice.tip.empty() ? nullptr : dice.tip.c_str(),
				.open = !entry.folded,
				.foldable = foldable,
				.selected = editedNow == index,
				.dim = !shows,
				.icon = a_entry == 0 ? Theme::HeadingIcon::kNone : Theme::HeadingIcon::kStar,  // the Default is no situation: no star
				.grip = grip,
				.alert = Overrides(form, editedNow, a_entry) || Overrides(form, form.warningHovered, a_entry),
				.nameColor = nameColor,
				.faint = shows ? 1.0f : kEmptyAlpha,
				.warning = neverWornBy.has_value(),
				.warningHovered = &warningHovered,
				.nameHovered = &nameHovered };
			if (a_entry != 0) {
				look.layers = SituationStar(entry.color).layers;  // its own colour, in place of the line star
			}
			const auto click = Theme::SituationHeading(entry.name.data(), look);
			if (warningHovered) {
				form.warningHovered = index;
				DrawHeadingTip(a_state, a_entry, neverWornBy);
			} else if (nameHovered) {
				DrawHeadingTip(a_state, a_entry, std::nullopt);
			}
			if (grip) {
				OfferSituationDrag(a_entry, entry.name.data(), nameColor);
			}
			const float bottom = top + Theme::SituationHeadingHeight();
			if (form.scrollToSelected && form.selected == index) {
				ImGui::SetScrollHereY(0.0f);
				form.scrollToSelected = false;
			}
			if (click == Theme::HeadingClick::kFold) {
				QueueMenuSound(kFocusSound);
				entry.folded = !entry.folded;
			}
			const float  left = ImGui::GetWindowPos().x;
			const ImRect heading(ImVec2(left, top), ImVec2(left + ImGui::GetWindowWidth(), bottom));
			if (ImGui::BeginDragDropTargetCustom(heading, ImGui::GetID("headingDrop"))) {
				if (entry.folded && DraggedOutfit()) {
					a_dragHovered = index;
					if (form.dragHover == index && ImGui::GetTime() - form.dragHoverSince >= kDragExpandDelay) {
						entry.folded = false;
					}
				}
				if (const auto dropped = AcceptOnSituation(bottom)) {
					DropOrAsk(a_state, a_entry, 0, *dropped);
				}
			}
			if (!entry.folded) {
				DrawShownOutfits(a_state, a_entry);
			}
			return click == Theme::HeadingClick::kDice || click == Theme::HeadingClick::kEdit ? click : Theme::HeadingClick::kNone;
		}

		// The help of the Situation List's label: what the list is, which situation is worn; the
		// order's drag only while the page offers it.
		std::string SituationListHelp(const State& a_state)
		{
			const auto& request = a_state.request;
			auto        help = Strings::Format(Text::kSituationListHelp, request.actorName);
			if (request.customSituations) {
				help += '\n';
				help += Strings::Get(Text::kSituationListHelpDrag);
			}
			return help;
		}

		// The situation at place `a_place` of the order, its heading and what it shows: a drop of
		// a situation over its heading's upper half goes before it, anywhere lower in its block
		// after it. Returns what DrawSituationEntry returns.
		Theme::HeadingClick DrawOrderedEntry(State& a_state, const WornNow& a_worn, std::size_t a_place, int& a_dragHovered)
		{
			const auto  entry = a_state.situationForm.order[a_place];
			const float top = ImGui::GetCursorScreenPos().y;
			ImGui::PushID(static_cast<int>(entry));
			const auto   click = DrawSituationEntry(a_state, a_worn, entry, a_dragHovered);
			const float  bottom = ImGui::GetCursorScreenPos().y;
			const float  left = ImGui::GetWindowPos().x;
			const ImRect block(ImVec2(left, top), ImVec2(left + ImGui::GetWindowWidth(), bottom));
			if (DraggedSituation() && ImGui::BeginDragDropTargetCustom(block, ImGui::GetID("situationDrop"))) {
				const bool before = ImGui::GetMousePos().y < top + Theme::SituationHeadingHeight() * 0.5f;
				if (const auto dropped = AcceptSituation(before ? top : bottom)) {
					DropSituation(a_state, *dropped, before ? a_place : a_place + 1);
				}
			}
			ImGui::PopID();
			return click;
		}

		// What a click in the Situation List asks of the page.
		struct ListClick
		{
			int dice = -1;  // a heading's die: the entry whose row picks again; -1 for none
			int edit = -1;  // a heading's Edit: the entry to open the Edit situation popup on; -1 for none
		};

		// The left pane: the Situation List (?) label over the Default's heading, a rule, then a
		// heading per situation in the order.
		ListClick DrawSituationList(State& a_state)
		{
			auto& form = a_state.situationForm;
			if (form.neverWornStale) {
				TellNeverWorn(a_state);
			}
			CheckSituations(a_state);
			form.warningHovered = -1;  // set again by its heading, before those it names
			const float paneTop = ImGui::GetCursorPosY();
			Theme::LabelText(Strings::Get(Text::kSituationList));
			const bool helpHovered = Theme::LabelHelpMark();
			if (FocusStandIn("##listHelp") || helpHovered) {
				DrawHelpTooltip(SituationListHelp(a_state));
			}
			const float top = ImGui::GetCursorPosY() - paneTop;
			// No gap between rows: the headings and rows hold it themselves (Theme::OutfitRow).
			// Popped before EndList, as the outfit list's spacing is.
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
			const auto worn = EntriesWornNow(a_state);
			int        dragHovered = -1;
			ListClick  result;
			const auto take = [&result](Theme::HeadingClick a_click, std::size_t a_entry) {
				if (a_click == Theme::HeadingClick::kDice) {
					result.dice = static_cast<int>(a_entry);
				} else if (a_click == Theme::HeadingClick::kEdit) {
					result.edit = static_cast<int>(a_entry);
				}
			};
			if (Theme::BeginList("situations", SituationListHeight(a_state, top)) && !form.entries.empty()) {
				ImGui::PushID(0);
				take(DrawSituationEntry(a_state, worn, 0, dragHovered), 0);
				ImGui::PopID();
				if (!form.order.empty()) {
					// The rule between the Default and the order takes a situation dropped on it first.
					const float captionTop = ImGui::GetCursorScreenPos().y;
					Theme::ListHeading("", Theme::HeadingIcon::kNone, true);  // a plain rule alone: no situation's heading
					const float  captionBottom = ImGui::GetCursorScreenPos().y;
					const float  left = ImGui::GetWindowPos().x;
					const ImRect caption(ImVec2(left, captionTop), ImVec2(left + ImGui::GetWindowWidth(), captionBottom));
					if (DraggedSituation() && ImGui::BeginDragDropTargetCustom(caption, ImGui::GetID("captionDrop"))) {
						if (const auto dropped = AcceptSituation(captionBottom)) {
							DropSituation(a_state, *dropped, 0);
						}
					}
				}
				for (std::size_t p = 0; p < form.order.size(); ++p) {
					take(DrawOrderedEntry(a_state, worn, p, dragHovered), form.order[p]);
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
			if (form.dragHover != dragHovered) {
				form.dragHover = dragHovered;
				form.dragHoverSince = ImGui::GetTime();
			}
			return result;
		}

		// --- Condition editor -------------------------------------------------
		//
		// Each condition has a heading, its kind's name with (?) and Remove at the line's right end,
		// and under it reads as a sentence (docs/custom-situations.md §7): a kind reading an actor's
		// state starts with whose, the wearer or the player (a dropdown), the others with their
		// subject ("The weather"); then an operator dropdown ("is" / "is not", "is any of" / "is
		// none of" with several selected, "between" / "not between") and the values: a
		// multi-choice dropdown, the two times, or the places or spells listed under, each with a
		// ×. An Indoors row is its subject and one dropdown of Indoors and Outdoors.

		// The operator a row reads with: "is" / "is not" up to one selected, "is any of" / "is none
		// of" with more (`a_several`); an Active Effects row "is affected by" / "is not affected by",
		// "is affected by any of" / "is not affected by any of"; a Crafting row "is doing" / "is not
		// doing", "is doing any of" / "is doing none of"; a Time of day row "between" / "not
		// between". An Indoors row has its two choices there instead, "Indoors" / "Outdoors".
		Text OperatorText(SituationRules::Kind a_kind, bool a_several, bool a_negated)
		{
			if (a_kind == SituationRules::Kind::kIndoors) {
				return a_negated ? Text::kValueOutdoors : Text::kValueIndoors;
			}
			if (a_kind == SituationRules::Kind::kTimeOfDay) {
				return a_negated ? Text::kOperatorNotBetween : Text::kOperatorBetween;
			}
			if (a_kind == SituationRules::Kind::kSpell) {
				if (a_several) {
					return a_negated ? Text::kOperatorHasNoneOf : Text::kOperatorHasAnyOf;
				}
				return a_negated ? Text::kOperatorHasNot : Text::kOperatorHas;
			}
			if (a_kind == SituationRules::Kind::kCrafting) {
				if (a_several) {
					return a_negated ? Text::kOperatorDoingNoneOf : Text::kOperatorDoingAnyOf;
				}
				return a_negated ? Text::kOperatorNotDoing : Text::kOperatorDoing;
			}
			if (a_several) {
				return a_negated ? Text::kOperatorIsNoneOf : Text::kOperatorIsAnyOf;
			}
			return a_negated ? Text::kOperatorIsNot : Text::kOperatorIs;
		}

		// The row's operator as it stands, or negated.
		const char* OperatorLabel(const SituationRules::Row& a_row, bool a_negated)
		{
			const auto count = SituationRules::HasValues(a_row.kind) ? static_cast<std::size_t>(std::popcount(a_row.values)) : SituationRules::FormsOf(a_row).size();
			return Strings::Get(OperatorText(a_row.kind, count > 1, a_negated));
		}

		// A row's operator dropdown is as wide as its widest wording (OperatorText), so a second
		// value ticked ("is" to "is any of") never widens it.
		float OperatorWidth(SituationRules::Kind a_kind)
		{
			const bool takesSeveral = SituationRules::HasValues(a_kind) || SituationRules::HasForms(a_kind);
			float      widest = WidestDropdown({ Strings::Get(OperatorText(a_kind, false, false)), Strings::Get(OperatorText(a_kind, false, true)) });
			if (takesSeveral) {
				widest = (std::max)(widest, WidestDropdown({ Strings::Get(OperatorText(a_kind, true, false)), Strings::Get(OperatorText(a_kind, true, true)) }));
			}
			return widest;
		}

		// Whose state the row reads (SituationRules::Target): the wearer, named as the actor, or
		// the player. In the player's own window both name them, so the help tells the wearer
		// (whoever wears the outfit) from the player (always you). Returns true when switched.
		bool DrawTargetDropdown(const CaptureWindow::Request& a_request, SituationRules::Row& a_row)
		{
			const char*             player = Strings::Get(Text::kPlayer);
			const char*             wearer = a_request.actorName.c_str();
			const Theme::FieldStyle style{};
			ImGui::SetNextItemWidth(WidestDropdown({ wearer, player }));
			const bool open = Theme::BeginCombo("##target", ImGuiComboFlags_None, style);
			const bool hovered = !open && ImGui::IsItemHovered();
			bool       changed = false;
			if (open) {
				for (const auto target : { SituationRules::Target::kWearer, SituationRules::Target::kPlayer }) {
					bool chosen = target == a_row.target;
					if (Theme::DropdownRow(target == SituationRules::Target::kPlayer ? player : wearer, &chosen, false) && target != a_row.target) {
						a_row.target = target;
						changed = true;
					}
				}
			}
			Theme::EndCombo(open, a_row.target == SituationRules::Target::kPlayer ? player : wearer, style);
			if (hovered) {
				Theme::Tooltip(Strings::Format(a_request.actorIsPlayer ? Text::kTargetHelpPlayer : Text::kTargetHelp, wearer).c_str());
			}
			return changed;
		}

		using ValueOptions = std::array<ValueOption, kMostValues>;

		// The values of `a_kind` as a values dropdown offers them, filled into `a_options`; a rule
		// between groups of values (Value::ruleAbove). With `a_neverInCombat` In combat's tip warns
		// that the row would never hold: the situation does not apply in combat
		// (SituationRules::AppliesInCombat) and the row is not negated.
		std::span<const ValueOption> ValueOptionsOf(SituationRules::Kind a_kind, bool a_neverInCombat, ValueOptions& a_options)
		{
			const auto values = SituationRules::InfoOf(a_kind).values;
			for (std::size_t i = 0; i < values.size(); ++i) {
				const auto& value = values[i];
				const bool  never = a_neverInCombat && a_kind == SituationRules::Kind::kState && value.bit == SituationRules::kInCombat;
				a_options[i] = { .label = Strings::Get(value.label),
					.bit = value.bit,
					.ruleAbove = value.ruleAbove,
					.tip = value.tip ? Strings::Get(never ? Text::kTipInCombatNotAllowed : *value.tip) : nullptr };
			}
			return { a_options.data(), values.size() };
		}

		// The values of `a_row`'s kind as a values dropdown (DrawValuesDropdown), `a_width` the
		// room it takes; `a_combatAllowed`: the situation applies in combat (ValueOptionsOf).
		// Returns true when one was ticked or unticked.
		bool DrawRowValues(SituationRules::Row& a_row, float a_width, bool a_combatAllowed)
		{
			ValueOptions options;
			return DrawValuesDropdown(ValueOptionsOf(a_row.kind, !a_combatAllowed && !a_row.negated, options), a_row.values, a_width);
		}

		ValuesWidth RowValuesWidth(SituationRules::Kind a_kind)
		{
			ValueOptions options;
			return ValuesDropdownWidth(ValueOptionsOf(a_kind, false, options));
		}

		// How wide a Time of day dropdown is: as its widest time, as the chosen language writes them.
		// Contract: the window's thread only. Measured once per font and size, which a skin or the
		// scale changes; the language is the same for the whole game.
		float TimeDropdownWidth()
		{
			static const ImFont* measuredFont = nullptr;
			static float         measuredSize = 0.0f;
			static float         width = 0.0f;
			if (measuredFont != ImGui::GetFont() || measuredSize != ImGui::GetFontSize()) {
				measuredFont = ImGui::GetFont();
				measuredSize = ImGui::GetFontSize();
				width = 0.0f;
				for (std::uint16_t minute = 0; minute < SituationRules::kMinutesPerDay; minute += kTimeStep) {
					width = (std::max)(width, Theme::DropdownWidth(SituationRules::TimeText(minute).c_str(), Theme::FieldStyle{}));
				}
			}
			return width;
		}

		// A dropdown of the times of day, `a_minutes` (after midnight) its choice. Returns true
		// when another was chosen.
		bool DrawTimeDropdown(const char* a_id, std::uint16_t& a_minutes)
		{
			const Theme::FieldStyle style{};
			const auto              current = SituationRules::TimeText(a_minutes);
			ImGui::SetNextItemWidth(TimeDropdownWidth());
			const bool open = Theme::BeginCombo(a_id, ImGuiComboFlags_HeightLarge, style);
			bool       changed = false;
			if (open) {
				for (std::uint16_t minute = 0; minute < SituationRules::kMinutesPerDay; minute += kTimeStep) {
					bool chosen = minute == a_minutes;
					if (Theme::DropdownRow(SituationRules::TimeText(minute).c_str(), &chosen, false) && minute != a_minutes) {
						a_minutes = minute;
						changed = true;
					}
				}
			}
			Theme::EndCombo(open, current.c_str(), style);
			return changed;
		}

		// `[8 PM] and [6 AM]`, a Time of day row's range. Returns true when a time was changed.
		bool DrawTimeRange(SituationRules::Row& a_row)
		{
			bool changed = DrawTimeDropdown("##from", a_row.from);
			ImGui::SameLine();
			AlignTextToField();
			ImGui::TextUnformatted(Strings::Get(Text::kTimeRangeAnd));
			ImGui::SameLine();
			return DrawTimeDropdown("##to", a_row.to) || changed;
		}

		float TimeRangeWidth()
		{
			const float spacing = ImGui::GetStyle().ItemSpacing.x;
			return TimeDropdownWidth() * 2.0f + ImGui::CalcTextSize(Strings::Get(Text::kTimeRangeAnd)).x + spacing * 2.0f;
		}

		// Whether `a_width` more fits on the line just laid out, before `a_right`.
		bool FitsOnLine(float a_width, float a_right)
		{
			return ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + a_width <= a_right;
		}

		enum class ConditionEdit
		{
			kNone,
			kChanged,
			kRemove,
			kAddForm  // a Place row's Add Location... or a Spell row's Add Spell... pressed
		};

		// A spell's hover: its plugin and FormID, then its visible effects a line each
		// (SituationRules::SpellChoice::effectLines; none when `a_effectLines` is empty).
		std::string SpellTip(const SituationRules::Spell& a_spell, const std::string& a_effectLines)
		{
			const auto head = std::format("{} {:06X}", a_spell.ref.plugin, a_spell.ref.localID);
			return a_effectLines.empty() ? head : head + "\n" + a_effectLines;
		}

		// The Add spell popup's entry for a spell of a row: the same spell, or one it was merged
		// with (the same name and effects); null when no list has it.
		const SituationRules::SpellChoice* ChoiceFor(const CaptureWindow::Request& a_request, const SituationRules::Spell& a_spell)
		{
			const auto same = [&a_spell](const SituationRules::SpellChoice& a_choice) {
				const auto& spell = a_choice.spell;
				return SituationRules::SameForm(spell.ref, a_spell.ref) ||
				       (!a_spell.effects.empty() && spell.effects == a_spell.effects && ExampleMod::CaseInsensitiveEqual(spell.ref.name, a_spell.ref.name));
			};
			using Choices = std::span<const SituationRules::SpellChoice>;
			for (const Choices list : { Choices(a_request.spellsWithPlayer), Choices(a_request.spells), a_request.allSpells }) {
				if (const auto found = std::ranges::find_if(list, same); found != list.end()) {
					return &*found;
				}
			}
			return nullptr;
		}

		// The effect lines of a row's spell (ChoiceFor); "" when no list has it.
		const std::string& EffectLinesOf(const CaptureWindow::Request& a_request, const SituationRules::Spell& a_spell)
		{
			static const std::string none;
			const auto*              choice = ChoiceFor(a_request, a_spell);
			return choice ? choice->effectLines : none;
		}

		// The icon before a spell's name in the Add spell popup's list.
		Theme::RowIcon IconOf(const SituationRules::SpellChoice& a_choice)
		{
			return { .key = a_choice.icon, .rgb = a_choice.iconColor.value_or(0), .textColor = !a_choice.iconColor };
		}

		// The icon before a row's spell (ChoiceFor's); no key when no list has the spell or its
		// plugin is not loaded.
		// Contract: the window's thread only. A row's lines are drawn every frame, so the search of
		// the lists is kept per FormID, which a spell's icon follows alone; what was kept is dropped
		// when the window has read the actor's spells again, for a spell no list had before. It
		// keeps the key's own text: a list's entries go with that read.
		Theme::RowIcon RowSpellIcon(const CaptureWindow::Request& a_request, const SituationRules::Spell& a_spell)
		{
			struct Kept
			{
				std::string                  key;
				std::optional<std::uint32_t> color;
			};
			static std::unordered_map<RE::FormID, Kept> icons;
			static const void*                          readSpells = nullptr;
			static std::size_t                          readCount = 0;
			if (a_spell.formID == 0) {
				return {};
			}
			const auto count = a_request.spells.size() + a_request.spellsWithPlayer.size();
			if (readSpells != a_request.spells.data() || readCount != count) {
				icons.clear();
				readSpells = a_request.spells.data();
				readCount = count;
			}
			auto found = icons.find(a_spell.formID);
			if (found == icons.end()) {
				const auto* choice = ChoiceFor(a_request, a_spell);
				found = icons.emplace(a_spell.formID, choice ? Kept{ choice->icon, choice->iconColor } : Kept{}).first;
			}
			const auto& kept = found->second;
			return { .key = kept.key, .rgb = kept.color.value_or(0), .textColor = !kept.color };
		}

		// The hover of a form's row in DrawFormList: over its ×, what the × removes; over the rest,
		// that its plugin is not loaded, or a spell's effects (none for a place).
		void ShowFormTip(const CaptureWindow::Request& a_request, const SituationRules::FormRef& a_form, bool a_place, Theme::RemovableRowPart a_hovered)
		{
			if (a_hovered == Theme::RemovableRowPart::kRemove) {
				Theme::Tooltip(Strings::Get(a_place ? Text::kRemoveThisLocation : Text::kRemoveThisSpell));
			} else if (a_hovered == Theme::RemovableRowPart::kRow) {
				if (a_form.formID == 0) {
					Theme::Tooltip(AfterClippedText(Strings::Format(Text::kPluginNotLoaded, a_form.ref.plugin)).c_str());
				} else if (!a_place) {
					Theme::Tooltip(AfterClippedText(SpellTip(a_form, EffectLinesOf(a_request, a_form))).c_str());
				} else {
					ShowClippedTip();
				}
			}
		}

		// A Place or Spell row's forms as a list (Theme::BeginList, within the condition's box), a
		// row each with a × at its right end (Theme::RemovableRow), a spell after its icon, one
		// whose plugin is not loaded greyed and saying so on hover, a spell's effects on hover; no
		// list while the row has no form. Then Add Location... or Add Spell.... Returns true when
		// one was removed; sets `a_add` when the Add link was pressed.
		bool DrawFormList(const CaptureWindow::Request& a_request, SituationRules::Row& a_row, bool& a_add)
		{
			const bool                 place = a_row.kind == SituationRules::Kind::kPlace;
			auto&                      forms = SituationRules::FormsOf(a_row);
			std::optional<std::size_t> removed;
			if (!forms.empty()) {
				if (BeginFormList(forms.size())) {
					for (std::size_t i = 0; i < forms.size(); ++i) {
						const auto& form = forms[i];
						const auto  icon = place ? Theme::RowIcon{} : RowSpellIcon(a_request, form);
						auto        hovered = Theme::RemovableRowPart::kNone;
						ImGui::PushID(static_cast<int>(i));
						if (Theme::RemovableRow(SituationRules::FormName(form).c_str(),
								{ .greyed = form.formID == 0, .icon = place ? nullptr : &icon }, &hovered)) {
							removed = i;
						}
						ImGui::PopID();
						ShowFormTip(a_request, form, place, hovered);
					}
				}
				EndFormList();
			}
			if (removed) {
				forms.erase(forms.begin() + static_cast<std::ptrdiff_t>(*removed));
			}
			a_add = Theme::LabelLink(Strings::Get(place ? Text::kAddLocation : Text::kAddSpell), Theme::LinkLine::kNextLeft);
			return removed.has_value();
		}

		// A row's first words for a kind that is not targetable (KindInfo::subject); "" for a
		// targetable kind, whose row starts with whose state.
		const char* SubjectOf(const SituationRules::KindInfo& a_info)
		{
			return a_info.subject ? Strings::Get(*a_info.subject) : "";
		}

		// How wide a row of `a_kind` is with every value shown on it: whose state or its subject,
		// the operator, then the values or the times. A Place or Spell row lists its forms under
		// it, so only its first line counts.
		float ConditionRowWidth(const CaptureWindow::Request& a_request, SituationRules::Kind a_kind)
		{
			const auto& info = SituationRules::InfoOf(a_kind);
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			float       width = info.targetable ? WidestDropdown({ a_request.actorName.c_str(), Strings::Get(Text::kPlayer) }) :
			                                      ImGui::CalcTextSize(SubjectOf(info)).x;
			width += gap + OperatorWidth(a_kind);
			if (!info.values.empty()) {
				width += gap + RowValuesWidth(a_kind).most;
			} else if (a_kind == SituationRules::Kind::kTimeOfDay) {
				width += gap + TimeRangeWidth();
			}
			return width;
		}

		// One condition: its heading (the kind's name, its help on the (?), a warning mark while
		// nothing is selected, a Remove link at the line's right end, `a_lineRight`), then the row
		// under it as the section says; a Place or Spell row lists its forms under that, each with
		// a ×; values or times that do not fit the row go under it. `a_combatAllowed`: the
		// situation applies in combat (DrawRowValues).
		ConditionEdit DrawConditionRow(const CaptureWindow::Request& a_request, SituationRules::Row& a_row, float a_lineRight, bool a_combatAllowed)
		{
			constexpr float kListIndent = 16.0f;  // pixels at 1080p, what sits under the row in from its left

			const auto& info = SituationRules::InfoOf(a_row.kind);
			Theme::LabelText(Strings::Get(info.label), Theme::HeadingIcon::kNone, false);  // the box sets the conditions apart
			if (Theme::LabelHelpMark()) {
				Theme::Tooltip(Strings::Format(info.tip, a_request.actorName).c_str());
			}
			// After the (?), so it stays put as the mark comes and goes.
			if (SituationRules::NothingSelected(a_row) && Theme::LabelWarningMark()) {
				Theme::Tooltip(Strings::Get(Text::kNothingSelectedTip));
			}
			const bool removed = Theme::LabelLineLink(Theme::LinkIcon::kMinus, Strings::Get(Text::kRemove));  // a word, not a ×, apart from the forms' ×s under it

			const bool time = a_row.kind == SituationRules::Kind::kTimeOfDay;
			bool       changed = false;
			bool       ignored = false;
			if (info.targetable) {
				changed = DrawTargetDropdown(a_request, a_row);
				ImGui::SameLine();
			} else {
				AlignTextToField();
				ImGui::TextUnformatted(SubjectOf(info));
				ImGui::SameLine();
			}
			changed = DrawNegationDropdown("##operator", OperatorLabel(a_row, false), OperatorLabel(a_row, true), OperatorWidth(a_row.kind), a_row.negated, ignored) ||
			          changed;
			// The values on the row while they fit, else under it.
			bool under = false;
			if (!info.values.empty()) {
				const auto width = RowValuesWidth(a_row.kind);
				if (FitsOnLine(width.least, a_lineRight)) {
					ImGui::SameLine();
					changed = DrawRowValues(a_row, (std::min)(width.most, a_lineRight - ImGui::GetCursorScreenPos().x), a_combatAllowed) || changed;
				} else {
					under = true;
				}
			} else if (time) {
				if (FitsOnLine(TimeRangeWidth(), a_lineRight)) {
					ImGui::SameLine();
					changed = DrawTimeRange(a_row) || changed;
				} else {
					under = true;
				}
			}
			bool addForm = false;
			if (under || SituationRules::HasForms(a_row.kind)) {
				const float indent = kListIndent * Theme::Scale();
				ImGui::Indent(indent);
				if (!info.values.empty()) {
					changed = DrawRowValues(a_row, (std::min)(RowValuesWidth(a_row.kind).most, a_lineRight - ImGui::GetCursorScreenPos().x), a_combatAllowed) || changed;
				} else if (time) {
					changed = DrawTimeRange(a_row) || changed;
				} else {
					changed = DrawFormList(a_request, a_row, addForm) || changed;
				}
				ImGui::Unindent(indent);
			}
			if (removed) {
				return ConditionEdit::kRemove;
			}
			if (addForm) {
				return ConditionEdit::kAddForm;
			}
			return changed ? ConditionEdit::kChanged : ConditionEdit::kNone;
		}

		// Add Condition...: a dropdown of the kinds in a fixed order, the same in every language, closed
		// by a choice; returns the one chosen. As wide as its widest kind needs: the list is as wide
		// as the field, and a language may word a kind longer than the field's own label.
		std::optional<SituationRules::Kind> DrawAddCondition()
		{
			using Kind = SituationRules::Kind;
			// What the actor does first, then the location kinds next to each other.
			constexpr std::array<Kind, SituationRules::kKinds.size()> kOrder{ Kind::kState, Kind::kCrafting, Kind::kLocationType, Kind::kPlace, Kind::kIndoors,
				Kind::kWeather, Kind::kTimeOfDay, Kind::kSpell };

			const char*             label = Strings::Get(Text::kAddCondition);
			const Theme::FieldStyle style{ .icon = Theme::FieldIcon::kAdd, .previewIsHint = true };
			float                   width = Theme::DropdownWidth(label, style);
			for (const auto& info : SituationRules::kKinds) {
				width = (std::max)(width, Theme::DropdownWidth(Strings::Get(info.label), style));
			}
			ImGui::SetNextItemWidth(width);
			const bool                          open = Theme::BeginCombo("##addCondition", ImGuiComboFlags_HeightLargest, style);
			std::optional<SituationRules::Kind> added;
			if (open) {
				for (const Kind kind : kOrder) {
					const auto* info = &SituationRules::InfoOf(kind);
					bool        chosen = false;
					if (Theme::DropdownRow(Strings::Get(info->label), &chosen, false)) {
						added = info->kind;
						ImGui::CloseCurrentPopup();
					}
					if (info->addTip && ImGui::IsItemHovered()) {
						Theme::Tooltip(Strings::Get(*info->addTip));
					}
				}
			}
			Theme::EndCombo(open, label, style);
			return added;
		}

		// Allow during combat, ticked and greyed while a State condition of In combat alone needs it
		// (SituationRules::AppliesInCombat).
		bool DrawAllowDuringCombat(const State& a_state, SituationRules::Rules& a_rules)
		{
			const bool forced = !a_rules.applyInCombat && SituationRules::AppliesInCombat(a_rules);
			bool       ticked = forced || a_rules.applyInCombat;
			BeginItemDisabled(a_state, forced);
			const bool changed = Theme::Checkbox(Strings::Get(Text::kAllowDuringCombat), &ticked);
			const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			EndItemDisabled();
			const bool focused = forced && FocusStandIn("##allowDuringCombat");
			// After EndDisabled, so the tooltip is not drawn faded.
			if (hovered || focused) {
				Theme::Tooltip(Strings::Get(forced ? Text::kAllowDuringCombatForced : Text::kAllowDuringCombatTip));
			}
			if (changed) {
				a_rules.applyInCombat = ticked;
			}
			return changed;
		}

		// The fill inside `a_box`, the box of the condition clicked in the Applies text
		// (SituationForm::editorFocus), as tall as the box was last drawn, fading out; scrolls the
		// editor to it while SituationForm::editorScroll frames remain.
		// Contract: right after BeginConditionBox, so the fill lies under the condition's row.
		void LightFocusedCondition(SituationForm& a_form, const ConditionBox& a_box)
		{
			if (a_form.editorScroll > 0) {
				ImGui::SetScrollHereY(0.0f);
				--a_form.editorScroll;
			}
			const double lit = 1.0 - (ImGui::GetTime() - a_form.editorFocusFrom) / kLightSeconds;
			if (lit <= 0.0 || a_form.editorFocusHeight <= 0.0f) {
				return;
			}
			ImVec4 fill = ImGui::GetStyleColorVec4(ImGuiCol_Header);  // a selected row's
			fill.w *= static_cast<float>(lit);
			ImGui::GetWindowDrawList()->AddRectFilled(a_box.topLeft, ImVec2(a_box.right, a_box.topLeft.y + a_form.editorFocusHeight), ImGui::GetColorU32(fill),
				a_box.rounding);
		}

		// The editor's content width: the widest row any kind can have (ConditionRowWidth) in its
		// box, so only a Place or Spell row's list goes under its row. The scroll bar goes past it
		// (Theme::BeginScrollArea).
		float EditorContentWidth(const CaptureWindow::Request& a_request)
		{
			float widest = 0.0f;
			for (const auto& info : SituationRules::kKinds) {
				widest = (std::max)(widest, ConditionRowWidth(a_request, info.kind));
			}
			return ConditionBoxWidth(widest);
		}

		// A user's situation's conditions as edited: a row each (DrawConditionRow) in a box of a
		// 1px rule-coloured line with round corners, the one clicked in the Applies text lit
		// (LightFocusedCondition), then Add Condition... and Allow during combat. Returns true on
		// a change; sets `a_addForm` when a Place or Spell row's Add link was pressed, that row in
		// SituationForm::formRow, or when Add Condition... chose Place or Spell, its kind in
		// SituationForm::formNewKind: the row joins on its popup's Add alone (DrawAddFormPopups).
		bool DrawConditionEditor(State& a_state, SituationRules::Rules& a_rules, bool& a_addForm)
		{
			auto&                      form = a_state.situationForm;
			const float                boxRight = std::round(ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x);
			const bool                 combatAllowed = SituationRules::AppliesInCombat(a_rules);
			bool                       changed = false;
			std::optional<std::size_t> removed;
			for (std::size_t i = 0; i < a_rules.rows.size(); ++i) {
				const bool focused = static_cast<int>(i) == form.editorFocus;
				const auto box = BeginConditionBox(boxRight);
				if (focused) {
					LightFocusedCondition(form, box);
				}
				ImGui::PushID(static_cast<int>(i));
				const auto edit = DrawConditionRow(a_state.request, a_rules.rows[i], boxRight - box.padding.x, combatAllowed);
				ImGui::PopID();
				const float height = EndConditionBox(box);
				if (focused) {
					form.editorFocusHeight = height;
				}
				if (edit == ConditionEdit::kAddForm) {
					form.formRow = static_cast<int>(i);
					form.formNewKind.reset();
					a_addForm = true;
					continue;
				}
				changed = changed || edit != ConditionEdit::kNone;
				if (edit == ConditionEdit::kRemove) {
					removed = i;
				}
			}
			if (removed) {
				a_rules.rows.erase(a_rules.rows.begin() + static_cast<std::ptrdiff_t>(*removed));
				form.editorFocus = -1;  // its index may now name another
			}
			if (const auto kind = DrawAddCondition()) {
				// A Place or Spell row would start empty: its popup opens for the user instead.
				if (SituationRules::HasForms(*kind)) {
					form.formRow = -1;
					form.formNewKind = *kind;
					a_addForm = true;
				} else {
					a_rules.rows.push_back({ .kind = *kind });
					changed = true;
				}
			}
			Theme::SectionGap();  // not a condition: apart from the list
			changed = DrawAllowDuringCombat(a_state, a_rules) || changed;
			if (changed) {
				QueueMenuSound(kFocusSound);
			}
			return changed;
		}

		// --- Right pane: the outfit list --------------------------------------

		// What the outfit list's column drew: its rect on the screen, and whether Escape cleared
		// its search.
		struct OutfitPane
		{
			ImRect rect;
			bool   escapeTaken = false;
		};

		// The Outfit List (?) label over the outfit list with its own search and sort, its rows
		// dragged as copies, a click on one selecting it and its chevron showing its details
		// (`a_viewed`'s row selected).
		OutfitPane DrawOutfitPane(State& a_state, int a_viewed)
		{
			const ImVec2 top = ImGui::GetCursorScreenPos();
			const float  width = ImGui::GetContentRegionAvail().x;
			Theme::LabelText(Strings::Get(Text::kOutfitList));
			const bool helpHovered = Theme::LabelHelpMark();
			if (FocusStandIn("##outfitListHelp") || helpHovered) {
				DrawHelpTooltip(Strings::Get(Text::kOutfitListHelp));
			}
			const auto  controls = DrawBrowserControls(a_state, a_state.situationBrowser, true);
			int         chevron = -1;
			const int   clicked = DrawOutfitList(a_state, a_state.situationBrowser, a_viewed, true, &chevron);
			const float bottom = ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y;
			a_state.situationForm.outfitPaneHeight = bottom - top.y;
			// DrawOutfitList played the focus sound.
			if (clicked >= 0) {
				ClickOutfit(a_state, clicked, -1);
			}
			if (chevron >= 0) {
				ClickChevron(a_state, chevron, -1, chevron == a_viewed);
			}
			return { .rect = ImRect(top, ImVec2(top.x + width, bottom)), .escapeTaken = controls.escapeTaken };
		}

		// A drag from the Situation List dropped anywhere on `a_pane` (the outfit list's column,
		// with the details' beside it) takes that outfit off its row.
		void AcceptTakeOff(State& a_state, const ImRect& a_pane)
		{
			if (!ImGui::BeginDragDropTargetCustom(a_pane, ImGui::GetID("outfitListDrop"))) {
				return;
			}
			const auto* dragged = DraggedOutfit();
			if (dragged && dragged->from >= 0) {
				if (const auto* payload = ImGui::AcceptDragDropPayload(kOutfitPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
					DrawDropFrame(a_pane.Min, a_pane.Max);
					if (payload->IsDelivery()) {
						DropOnOutfitList(a_state, *static_cast<const OutfitPayload*>(payload->Data));
					}
				}
			}
			ImGui::EndDragDropTarget();
		}

		// --- Edit situation: settings -----------------------------------------

		// What the Default is, under its name.
		void DrawDefaultNote(const State& a_state)
		{
			const auto whose = Strings::Format(Text::kDefaultOutfitOf, a_state.request.actorName);
			Theme::SectionGap();
			RunLine({ TextRun(whose.c_str()) });
		}

		// The Default's conditions as Situations::ConditionsText words them, with the star of the
		// situations before "situation", all in the text colour pushed now, where a field's text
		// sits (DrawFieldText); its two lines as close as a wrapped text's.
		void DrawDefaultConditions()
		{
			const auto                              first = RunsOf(Text::kDefaultWornWhere, { SituationRun("") });
			const std::array<Theme::SubtitleRun, 1> second{ { TextRun(Strings::Get(Text::kDefaultWornInCombat)) } };
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().FramePadding.y);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
			Theme::RunText(first.Parts(), true);
			ImGui::PopStyleVar();
			Theme::RunText(second, true);
		}

		// Why a situation is never worn (DrawNeverWornText), in the error colour, wrapped to the pane.
		void DrawNeverWorn(const SituationForm& a_form, std::size_t a_entry)
		{
			const auto by = NeverWornBy(a_form, a_entry);
			if (!by) {
				return;
			}
			Theme::SectionGap();
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
			DrawNeverWornText(a_form, *by);
			ImGui::PopStyleColor();
		}

		// "Always overrides Rainy town." for each situation higher in the list that entry
		// `a_entry` applies whenever it does, so that one is never worn (Overrides): in the error
		// colour, one line each in the list's order, as close as a wrapped text's lines.
		void DrawOverrides(const SituationForm& a_form, std::size_t a_entry)
		{
			std::vector<std::size_t> overridden;
			for (const auto other : a_form.order) {
				if (Overrides(a_form, static_cast<int>(other), a_entry)) {
					overridden.push_back(other);
				}
			}
			if (overridden.empty()) {
				return;
			}
			Theme::SectionGap();
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
			for (std::size_t i = 0; i < overridden.size(); ++i) {
				const bool last = i + 1 == overridden.size();
				const auto name = Trimmed(a_form.entries[overridden[i]].name.data());
				const auto line = RunsOf(Text::kAlwaysOverrides, { SituationRun(name.c_str(), false, a_form.entries[overridden[i]].color) });
				if (!last) {
					ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
				}
				Theme::RunTextWrapped(line.Parts());
				if (!last) {
					ImGui::PopStyleVar();
				}
			}
			ImGui::PopStyleColor();
		}

		// A user's situation's Applies text (AppliesRuns), each condition a link (Theme::RunLinks),
		// where a field's text sits (DrawFieldText), in the text colour pushed now, a condition met
		// now (CheckConditions) in the palette's positive colour: lit while hovered with the editor
		// on offer (Request::customSituations); its tooltip says whether it is met now, and without
		// the editor how to offer it. An edit's rows are uncoloured until their own answer comes, a
		// frame or so later. Returns the condition clicked (index into rules.rows), or -1.
		int DrawAppliesLinks(const State& a_state, const SituationRules::Rules& a_rules)
		{
			if (a_rules.rows.empty()) {
				DrawFieldText(SituationRules::Text(a_rules).c_str());  // "-"
				return -1;
			}
			const auto&                held = HeldFor(a_state, a_rules);
			const bool                 known = !held.empty();
			std::vector<AppliesPhrase> phrases;
			const auto                 runs = AppliesRuns(a_rules, held, phrases);

			const bool editable = a_state.request.customSituations;
			int        hovered = -1;
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().FramePadding.y);
			const int clicked = Theme::RunLinks(runs, editable, &hovered);
			if (hovered >= 0) {
				std::string tip = known ? Strings::Get(held[static_cast<std::size_t>(hovered / 2)] ? Text::kMetNow : Text::kNotMetNow) : "";
				if (!editable) {
					tip += tip.empty() ? "" : "\n\n";
					tip += Strings::Get(Text::kTurnOnCustom);
				}
				if (!tip.empty()) {
					Theme::Tooltip(tip.c_str());
				}
			}
			return editable && clicked >= 0 ? clicked / 2 : -1;
		}

		// The most an Edit situation popup's scroll area or list starting at the cursor may take,
		// so the popup stays within kMaxWindowHeightRatio of the screen: from the popup's top to the
		// cursor and the room under its columns (SituationForm::editorBelow) left out. Each
		// column's area goes by its own top, whichever column is the taller.
		// Contract: inside the popup, outside any list, at the area's top.
		float EditorAreaCap(const SituationForm& a_form)
		{
			const float top = ImGui::GetCursorScreenPos().y - ImGui::GetWindowPos().y;
			return ImGui::GetIO().DisplaySize.y * kMaxWindowHeightRatio - top - a_form.editorBelow;
		}

		// The bottom of what was laid out last (screen Y), the item spacing under it left out.
		float LaidOutBottom()
		{
			return ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y;
		}

		// The chance slider's frame padding above and below its text: a frame's, less half of
		// kShrink.
		float ChanceSliderPadY()
		{
			constexpr float kShrink = 8.0f;  // the slider's height under a frame's (pixels at 1080p)
			return (std::max)(0.0f, ImGui::GetStyle().FramePadding.y - kShrink * 0.5f * Theme::Scale());
		}

		// The Selection Weight slider over `a_chance` (an outfit's selection chance on a row,
		// OutfitRows::kMaxChance at most) from the cursor to `a_right` (screen X), its padding
		// ChanceSliderPadY, its grab in the scroll bar's grey (the label colour while dragged),
		// with `Selection Weight: 100` on it. Returns true when it moved.
		bool DrawChanceSlider(std::uint8_t& a_chance, float a_right)
		{
			const auto& style = ImGui::GetStyle();
			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, ChanceSliderPadY()));
			ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImGui::GetStyleColorVec4(ImGuiCol_ScrollbarGrab));
			ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			// ImGui's format: the text with its % doubled, %d where its value goes.
			std::string format;
			for (const auto& piece : Strings::Pieces(Text::kSelectionWeightValue)) {
				if (piece.value >= 0) {
					format += "%d";
					continue;
				}
				for (const char* c = piece.words; *c != '\0'; ++c) {
					if (*c == '%') {
						format += '%';
					}
					format += *c;
				}
			}
			int value = a_chance;
			ImGui::SetNextItemWidth((std::max)(1.0f, a_right - ImGui::GetCursorScreenPos().x));
			const bool moved = ImGui::SliderInt("##chance", &value, 0, OutfitRows::kMaxChance, format.empty() ? "%d" : format.c_str(), ImGuiSliderFlags_AlwaysClamp);
			if (moved) {
				a_chance = static_cast<std::uint8_t>(value);
			}
			ImGui::PopStyleColor(2);
			ImGui::PopStyleVar();
			return moved;
		}

		// The Edit situation popup's `Selection Chances (?)`, under Random Outfit while it is on
		// and the row has an outfit: the row's outfits in its order as the outfit list's rows,
		// with no grip and, in place of their marks, the chance a new pick is that outfit
		// (OutfitRows::ChanceTotal, as Pick draws; for a layer, times LayerDrawChance), to one
		// decimal place. A click opens the
		// outfit's chance slider (DrawChanceSlider) under its row, drawn selected, and closes
		// the one open; a click on the open one closes it. The list scrolls to keep the popup
		// within kMaxWindowHeightRatio of the screen. A move of a slider edits the row, saved once
		// the popup closes (TakeAutosaveDue waits for it).
		void DrawSelectionChances(State& a_state, OutfitRows::Row& a_row)
		{
			auto& form = a_state.situationForm;
			Theme::LabelText(Strings::Get(Text::kSelectionChance));
			if (Theme::LabelHelpMark()) {
				DrawHelpTooltip(Strings::Get(Text::kSelectionChanceHelp));
			}
			const float gap = ImGui::GetStyle().ItemSpacing.y;  // above and below an open slider
			const float rowHeight = Theme::OutfitRowHeight();
			const bool  open = std::ranges::find(a_row.outfits, form.chancesOpen) != a_row.outfits.end();
			const float slider = open ? gap * 2.0f + ImGui::GetFontSize() + ChanceSliderPadY() * 2.0f : 0.0f;
			const float full = static_cast<float>(a_row.outfits.size()) * rowHeight + slider + Theme::ListPaddingY() * 2.0f;
			const float height = std::ceil((std::max)(rowHeight, (std::min)(full, EditorAreaCap(form))));
			// No gap under a row, as the outfit list has none (Theme::OutfitRow).
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
			if (Theme::BeginList("chances", height)) {
				// Bases and layers are drawn apart (design.md §7 Layers): a base among the bases; a
				// layer among the wearable layers, after the draw of any layer at all.
				const auto isBase = [&a_state](std::uint32_t a_outfit) { return !IsLayer(a_state, a_outfit); };
				const auto isLayer = [&a_state](std::uint32_t a_outfit) { return IsLayer(a_state, a_outfit) && HasLoadedItem(a_state, a_outfit); };
				const auto baseTotal = OutfitRows::ChanceTotal(a_row, isBase);
				const auto layerTotal = OutfitRows::ChanceTotal(a_row, isLayer);
				const auto layerDrawn = OutfitRows::LayerDrawChance(a_row, isLayer);
				for (std::size_t k = 0; k < a_row.outfits.size(); ++k) {
					const auto  id = a_row.outfits[k];
					const auto* known = KnownOutfit(a_state, id);  // a library outfit, or Nothing (a base)
					if (!known) {
						continue;
					}
					const auto chance = OutfitRows::ChanceOf(a_row, id);
					double     percent = 0.0;
					if (isBase(id) && baseTotal > 0) {
						percent = 100.0 * chance / static_cast<double>(baseTotal);
					} else if (isLayer(id) && layerTotal > 0) {
						percent = 100.0 * layerDrawn * chance / static_cast<double>(layerTotal);
					}
					const auto  share = std::format("{:.1f}%", percent);
					const auto& outfit = *known;
					const auto  icon = RowIconOf(outfit);
					ImGui::PushID(static_cast<int>(k));
					if (Theme::OutfitRow(outfit.name.c_str(), id == form.chancesOpen, { .trailing = share.c_str() }, Theme::Grip::kNone,
							id == OutfitRows::kNothing ? nullptr : &icon)) {  // Nothing has none
						QueueMenuSound(kFocusSound);
						form.chancesOpen = id == form.chancesOpen ? 0 : id;
					}
					ShowClippedTip();
					if (id == form.chancesOpen) {
						ImGui::Dummy(ImVec2(0.0f, gap));
						auto        edited = chance;
						const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x - ImGui::GetStyle().FramePadding.x;
						if (DrawChanceSlider(edited, right)) {
							OutfitRows::SetChance(a_row, id, edited);
							ScheduleAutosave(a_state);
						}
						ImGui::Dummy(ImVec2(0.0f, gap));
					}
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
		}

		// A situation's Unequip weapons, with its help on a (?), saved with the conditions
		// (SituationRules::Rules); editable with Custom situations off too. Not the Default's.
		void DrawUnequipWeapons(State& a_state, SituationRules::Rules& a_rules)
		{
			if (Theme::Checkbox(Strings::Get(Text::kUnequipWeapons), &a_rules.unequipWeapons)) {
				QueueMenuSound(kFocusSound);
				ScheduleAutosave(a_state);
			}
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");
			const bool helpHovered = ImGui::IsItemHovered();
			if (FocusStandIn("##unequipWeaponsHelp") || helpHovered) {
				DrawHelpTooltip(Strings::Get(Text::kUnequipWeaponsHelp));
			}
		}

		// The Edit situation popup's settings, its left column: the name (the Default says what it
		// is under it), why it is never
		// worn, the situations it always overrides, `Applies` over the conditions, the Default's
		// read only, another's Applies text (DrawAppliesLinks) with the label's help, greyed and
		// read only unless the page offers the editor (Request::customSituations); then Random
		// Outfit (for #{Name}), another's Unequip weapons (DrawUnequipWeapons), and while Random
		// Outfit is on, the row's Selection Chances (DrawSelectionChances). Returns the condition
		// clicked in the Applies text (index into rules.rows), or -1. `a_colorClicked` says
		// whether Icon Color was clicked: the caller opens its popup outside the columns.
		int DrawSituationSettings(State& a_state, std::size_t a_entry, bool& a_colorClicked)
		{
			auto&       form = a_state.situationForm;
			auto&       entry = form.entries[a_entry];
			const auto& name = a_state.request.actorName;
			const bool  isDefault = a_entry == 0;
			Theme::LabelText(Strings::Get(Text::kNameLabel));
			ImGui::SetNextItemWidth(-FLT_MIN);
			const auto              problem = NameEditProblem(a_state, a_entry);
			const Theme::FieldStyle style{ .look = problem.empty() ? Theme::FieldLook::kNormal : Theme::FieldLook::kError };
			Theme::InputText("##name", entry.name.data(), entry.name.size(), ImGuiInputTextFlags_None, kNeedName, style);
			if (ImGui::IsItemActivated()) {
				entry.nameBefore = entry.name.data();
				form.nameEditing = static_cast<int>(a_entry);
				form.nameField = ImGui::GetItemID();
			}
			if (!problem.empty()) {
				DrawError(problem);
			}
			if (!isDefault) {
				Theme::LabelText(Strings::Get(Text::kSituationColor));
				const auto icon = SituationStar(entry.color);
				if (Theme::IconField("##situationColor", icon)) {
					QueueMenuSound(kOkSound);
					form.colorPick = entry.color;
					form.colorHover.clear();
					a_colorClicked = true;
				}
				if (ImGui::IsItemHovered()) {
					Theme::Tooltip(Strings::Get(Text::kSituationColor));
				}
			}
			if (isDefault) {
				DrawDefaultNote(a_state);
			}
			DrawNeverWorn(form, a_entry);
			DrawOverrides(form, a_entry);
			Theme::LabelText(Strings::Get(Text::kApplies));
			int        clicked = -1;
			const bool editable = !isDefault && a_state.request.customSituations;
			if (!isDefault && Theme::LabelHelpMark()) {
				DrawHelpTooltip(Strings::Get(Text::kConditionsHelp));
			}
			if (!editable) {
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			}
			if (isDefault) {
				DrawDefaultConditions();
			} else {
				clicked = DrawAppliesLinks(a_state, entry.rules);
			}
			if (!editable) {
				ImGui::PopStyleColor();
			}

			Theme::LabelText(Strings::Get(Text::kOptionsLabel));
			Theme::TickUnderLabelGap();
			bool              random = entry.row.random;
			const std::string randomLabel = Strings::Format(Text::kRandomOutfitFor, name);
			const float       left = ImGui::GetCursorScreenPos().x;
			if (Theme::Checkbox(randomLabel.c_str(), &random)) {
				QueueMenuSound(kFocusSound);
				// Off keeps the last picks on; a base kept on drops the row's pieces, as a drop does.
				OutfitRows::SetRandom(entry.row, random, [&a_state](std::uint32_t a_outfit) { return IsLayerOutfit(a_state, a_outfit); });
				ScheduleAutosave(a_state);
			}
			ImGui::SameLine();
			ImGui::TextDisabled("(?)");
			const bool helpHovered = ImGui::IsItemHovered();
			form.randomLineWidth = ImGui::GetItemRectMax().x - left;  // the name is never cut short
			if (FocusStandIn("##randomHelp") || helpHovered) {
				DrawHelpTooltip(Strings::Format(Text::kRandomOutfitHelp, name));
			}
			if (!isDefault) {
				DrawUnequipWeapons(a_state, entry.rules);
			}
			if (entry.row.random && !entry.row.outfits.empty()) {
				DrawSelectionChances(a_state, entry.row);
			}
			return clicked;
		}

		// --- Right pane: an outfit's details ----------------------------------

		enum class OutfitViewAction
		{
			kNone,
			kOpenWardrobe,
			kClose
		};

		// The rows the page's edits give outfit `a_outfit`, named as the Wardrobe page's dropdown
		// names them (`Default, Town`); "" when no row holds it.
		std::string HeldRowsText(const State& a_state, std::uint32_t a_outfit)
		{
			std::string names;
			for (const auto& entry : a_state.situationForm.entries) {
				if (OutfitRows::Holds(entry.row, a_outfit)) {
					names += std::format("{}{}", names.empty() ? "" : Strings::Get(Text::kListSeparator), Trimmed(entry.name.data()));
				}
			}
			return names;
		}

		// The outfit selected (`a_viewed`, its index into request.existingOutfits) as Manage
		// Wardrobe lays it out (DrawOutfitSummary), its rows as the page's edits have them, its
		// pieces ticked as the row it was clicked under wears them, a tick an edit of that row
		// (read only from the outfit list, or once the row lost it); then Open in Wardrobe centred.
		// It grows with the pieces, moving the page's buttons when taller than the Situation
		// List; its pieces' list scrolls only to keep the window within kMaxWindowHeightRatio of
		// the screen, as every list does (ListBottom). Escape, unless the outfit list's search
		// took it (`a_escapeTaken`), closes it, and sets `a_escapeTaken` so it does not also close
		// the window.
		// Contract: called at the top of the third column.
		OutfitViewAction DrawOutfitView(State& a_state, int a_viewed, bool& a_escapeTaken)
		{
			const RowButton open{ Strings::Get(Text::kOpenInWardrobe), Theme::HeadingIcon::kWardrobe };
			const float     buttonRow = ImGui::GetStyle().ItemSpacing.y + ButtonRowGap() + Theme::ButtonHeight();  // under the pieces' list
			const float     bottom = ListBottom();                                                                 // the view's lowest
			ImGui::PushID("outfitView");
			auto&      form = a_state.situationForm;
			const auto edited = EditedRow(form);
			auto*      row = edited >= 0 ? &form.entries[static_cast<std::size_t>(edited)].row : nullptr;
			auto       excluded = row ? OutfitRows::ExcludedOf(*row, form.viewedOutfit) : std::vector<std::uint32_t>{};
			if (DrawOutfitSummary(a_state, a_viewed, HeldRowsText(a_state, form.viewedOutfit), bottom - buttonRow, row ? &excluded : nullptr, row)) {
				OutfitRows::SetExcluded(*row, form.viewedOutfit, std::move(excluded));
				QueuePreview(a_state, ViewedOutfitPieces(a_state));
				ScheduleAutosave(a_state);
			}
			BeginButtonRow({ open });
			const bool openWardrobe = Theme::Button(open.icon, open.label);
			const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !a_escapeTaken && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
			ImGui::PopID();
			a_escapeTaken = a_escapeTaken || escape;
			if (openWardrobe) {
				return OutfitViewAction::kOpenWardrobe;
			}
			return escape ? OutfitViewAction::kClose : OutfitViewAction::kNone;
		}

		// --- Buttons, popups --------------------------------------------------

		enum class SituationAction
		{
			kNone,
			kNew,
			kRestore,
			kRefresh,
			kExit
		};

		// What the Edit situation popup's links ask for as they close it.
		enum class EditAction
		{
			kNone,
			kRemove,
			kDuplicate
		};

		// New Situation... (while the page offers it, Request::customSituations), centred as the
		// other pages' buttons, then Restore Presets (?) at the row's right end, a link as the Edit
		// situation popup's Remove Situation is, greyed while every preset is as installed, and
		// Refresh after its icon at the row's left end, greyed for an NPC whose 3D is not loaded or
		// a group whose preview was refused: nobody there to dress or preview. Without New
		// Situation... the links keep a row of a button's height.
		// a_escapeTaken: the browser used this frame's Escape, which otherwise closes the window.
		SituationAction DrawSituationButtons(const State& a_state, bool a_escapeTaken)
		{
			const auto& request = a_state.request;
			bool        create = false;
			if (request.customSituations) {
				BeginButtonRow({ { kNewSituation, Theme::HeadingIcon::kStar } });
				BeginItemDisabled(a_state, !request.onSituationCreate);
				create = Theme::Button(Theme::HeadingIcon::kStar, kNewSituation);
				EndItemDisabled();
			} else {
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ButtonRowGap());
				ImGui::Dummy(ImVec2(0.0f, Theme::ButtonHeight()));  // the line the links take
			}
			const bool exit = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !a_escapeTaken && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);

			const bool installed = request.restoreChanges.empty();
			BeginItemDisabled(a_state, installed || !request.onRestorePresets);
			bool       helpHovered = false;
			const bool restore = Theme::LineHelpLink(Theme::LinkIcon::kTurnBack, Strings::Get(Text::kRestorePresets), &helpHovered);
			bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			EndItemDisabled();
			if (installed && FocusStandIn("##restorePresets")) {
				hovered = true;
			}
			// After EndDisabled, so the tooltip is not drawn faded.
			if (installed && hovered) {
				Theme::Tooltip(kAsInstalled);
			} else if (helpHovered) {
				DrawHelpTooltip(Strings::Get(Text::kRestorePresetsHelp));
			}

			// On a group it previews the actor in view anew (Request::inventoryOwner), so a refused
			// preview leaves nothing for it to do.
			const bool noOne = request.groupTarget ? !request.previewNote.empty() : request.unloaded;
			BeginItemDisabled(a_state, noOne || !request.onSituationsSave);
			const bool refresh = Theme::LeftLineLink(Theme::HeadingIcon::kReload, Strings::Get(Text::kRefresh));
			bool       refreshHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			EndItemDisabled();
			if (noOne && FocusStandIn("##refresh")) {
				refreshHovered = true;
			}
			if (refreshHovered) {
				if (request.groupTarget) {
					DrawHelpTooltip(noOne ? request.previewNote : Strings::Format(Text::kRefreshGroupHelp, request.inventoryOwner));
				} else {
					DrawHelpTooltip(Strings::Format(request.unloaded ? Text::kRefreshTooFar : Text::kRefreshHelp, request.actorName));
				}
			}

			if (create) {
				return SituationAction::kNew;
			}
			if (restore) {
				return SituationAction::kRestore;
			}
			if (refresh) {
				return SituationAction::kRefresh;
			}
			return exit ? SituationAction::kExit : SituationAction::kNone;
		}

		// Confirm and Cancel under a popup's text; Escape is Cancel. Returns true on Confirm.
		// Contract: inside a BeginModal popup.
		bool DrawPopupButtons(const char* a_confirm)
		{
			BeginButtonRow({ a_confirm, Strings::Get(Text::kCancel) });
			const bool confirm = Theme::Button(a_confirm);
			ImGui::SameLine();
			const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (confirm || cancel) {
				QueueMenuSound(confirm ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			return confirm;
		}

		// `Remove Town?` (the name after its star), who has outfits on it in this save, and for a
		// preset what Restore Presets brings back; Remove / Cancel. Returns true on Remove.
		bool DrawRemoveSituationPopup(const State& a_state)
		{
			if (!BeginModal(kRemoveSituationPopup)) {
				return false;
			}
			const int selected = a_state.situationForm.selected;
			if (selected <= 0) {
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return false;
			}
			const auto& saved = a_state.request.situations[static_cast<std::size_t>(selected)];
			const auto  situation = SituationRun(saved.name.c_str(), false, saved.color);
			RunLine(Text::kRemoveSituationQuestion, { situation });
			if (!saved.holders.empty()) {
				ImGui::TextUnformatted(Strings::Get(Text::kUsedBy));
				for (const auto& holder : saved.holders) {
					ImGui::BulletText("%s", holder.c_str());
				}
			}
			if (!saved.user) {
				ImGui::TextUnformatted(Strings::Get(saved.holders.empty() ? Text::kRestoreBringsBack : Text::kRestoreBringsBackNoOutfits));
			}
			const bool remove = DrawPopupButtons(Strings::Get(Text::kRemove));
			ImGui::EndPopup();
			return remove;
		}

		// What Restore Presets changes, one line per situation; Restore / Cancel. Returns true
		// on Restore.
		bool DrawRestorePresetsPopup(const State& a_state)
		{
			if (!BeginModal(kRestorePresetsPopup)) {
				return false;
			}
			ImGui::TextUnformatted(Strings::Get(Text::kRestorePresetsQuestion));
			for (const auto& line : a_state.request.restoreChanges) {
				ImGui::BulletText("%s", line.c_str());
			}
			const bool restore = DrawPopupButtons(Strings::Get(Text::kRestore));
			ImGui::EndPopup();
			return restore;
		}

		// A base was dropped on the Default, which has items not in the Wardrobe (DropOrAsk): what
		// it has, `Replace them with {outfit}?`, Yes / Cancel (Escape). Yes makes the held drop;
		// Cancel leaves the row as it is.
		void DrawReplaceItemsPopup(State& a_state)
		{
			if (!BeginModal(kReplaceItemsPopup)) {
				return;
			}
			auto&       form = a_state.situationForm;
			const auto* outfit = form.heldDrop ? KnownOutfit(a_state, form.heldDrop->outfit) : nullptr;
			// The form may have been filled again under the popup: nothing held, or its row gone.
			if (!outfit || form.entries.empty() || form.heldDrop->from >= static_cast<int>(form.entries.size())) {
				form.heldDrop.reset();
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return;
			}
			ImGui::TextUnformatted(Strings::Get(Text::kDefaultHasItems));
			RunLine(Text::kReplaceThemWith, { OutfitRun(*outfit) });
			const bool yes = DrawPopupButtons(Strings::Get(Text::kYes));
			ImGui::EndPopup();
			// Contract: asked after EndPopup, in the page's window and popup level, where OpenPopup
			// opened it. Inside the popup IsPopupOpen looks one level deeper, with the popup's own
			// ID stack, and always says no.
			if (!ImGui::IsPopupOpen(kReplaceItemsPopup)) {
				const auto drop = *form.heldDrop;
				form.heldDrop.reset();
				if (yes) {
					DropOnSituation(a_state, 0, form.heldDropIndex, drop);
				}
			}
		}

		// The New situation popup: the name, then Create (Enter with a name typed) / Cancel
		// (Escape). Returns true on Create; the name is SituationForm::newName.
		bool DrawNewSituationPopup(State& a_state)
		{
			if (!BeginModal(kNewSituationPopup)) {
				return false;
			}
			auto& name = a_state.situationForm.newName;
			ImGui::TextUnformatted(Strings::Get(Text::kNameNewSituation));
			const auto problem = SituationNameProblem(a_state, ExampleMod::TrimWhitespace(name.data()), std::nullopt);
			const bool enter = DrawNameField(a_state, name, nullptr, nullptr, Strings::Get(Text::kSituationNameHint), false, problem);
			BeginButtonRow({ Strings::Get(Text::kCreate), Strings::Get(Text::kCancel) });
			const bool  typed = !Trimmed(name.data()).empty();
			const char* reason = problem.empty() ? nullptr : problem.c_str();
			const bool  create = ReasonButton(Strings::Get(Text::kCreate), typed ? reason : kNeedName) || enter;
			ImGui::SameLine();
			const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (create || cancel) {
				QueueMenuSound(create ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
			return create;
		}

		// The row of `a_kind` the Add place or Add spell popup adds to (SituationForm::formRow) as
		// edited; nullptr once it is gone, or while the popup is for a row to come
		// (SituationForm::formNewKind).
		SituationRules::Row* FormRow(State& a_state, SituationRules::Kind a_kind)
		{
			auto& form = a_state.situationForm;
			if (form.formNewKind || form.selected < 0 || static_cast<std::size_t>(form.selected) >= form.entries.size() || form.formRow < 0) {
				return nullptr;
			}
			auto&      rows = form.entries[static_cast<std::size_t>(form.selected)].rules.rows;
			const auto index = static_cast<std::size_t>(form.formRow);
			return index < rows.size() && rows[index].kind == a_kind ? &rows[index] : nullptr;
		}

		// The Add spell popup's row checks the player (SituationRules::Target::kPlayer) in another
		// actor's window, so its first line speaks of you.
		bool ChecksPlayer(State& a_state)
		{
			const auto* row = FormRow(a_state, SituationRules::Kind::kSpell);
			return row && row->target == SituationRules::Target::kPlayer && !a_state.request.actorIsPlayer;
		}

		// What the Add spell popup lists from: the actor's spells, with Show player spells those and
		// the player's, or with Show all spells every one.
		std::span<const SituationRules::SpellChoice> OfferedSpells(const State& a_state)
		{
			const auto& form = a_state.situationForm;
			const auto& request = a_state.request;
			if (form.spellShowAll) {
				return request.allSpells;
			}
			return form.spellShowPlayer && !request.actorIsPlayer ? request.spellsWithPlayer : request.spells;
		}

		// Whether `a_spells` holds `a_spell` (SituationRules::SameForm).
		bool HoldsSpell(std::span<const SituationRules::Spell> a_spells, const SituationRules::Spell& a_spell)
		{
			return std::ranges::any_of(a_spells, [&a_spell](const SituationRules::Spell& a_other) {
				return SituationRules::SameForm(a_other.ref, a_spell.ref);
			});
		}

		// The Add spell popup's Show player spells, right of Show all spells and greyed while it is
		// ticked; not drawn in the player's own window. Returns true when ticked or unticked.
		bool DrawShowPlayerSpells(State& a_state, const char* a_label)
		{
			auto& form = a_state.situationForm;
			ImGui::SameLine();
			ImGui::BeginDisabled(form.spellShowAll);
			const bool changed = Theme::Checkbox(a_label, &form.spellShowPlayer);
			bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			ImGui::EndDisabled();
			if (form.spellShowAll && FocusStandIn(a_label)) {
				hovered = true;
			}
			// After EndDisabled, so the tooltip is not drawn faded.
			if (hovered) {
				Theme::Tooltip(Strings::Get(Text::kShowPlayerSpellsTip));
			}
			return changed;
		}

		// The Add spell popup's entries (FormPickerSource): the spells offered (OfferedSpells), as
		// Show all spells and Show player spells, its options, choose; one the row has already
		// held, those ticked in SituationForm::spellPicks. A spell's hover gives its plugin and
		// FormID, to tell the same names apart, then its effects.
		// Contract: what it offers is read at each call, as the options change it while the popup
		// is drawn.
		class SpellSource final : public FormPickerSource
		{
		public:
			explicit SpellSource(State& a_state) :
				state(a_state)
			{}

			std::size_t Count() const override { return OfferedSpells(state).size(); }

			std::string_view Name(std::size_t a_entry) const override { return OfferedSpells(state)[a_entry].spell.ref.name; }

			PickerRow Row(std::size_t a_entry) const override
			{
				const auto& choice = OfferedSpells(state)[a_entry];
				const auto* row = FormRow(state, SituationRules::Kind::kSpell);
				return { .name = choice.spell.ref.name.c_str(),
					.icon = IconOf(choice),
					.held = row && HoldsSpell(row->spells, choice.spell),
					.ticked = HoldsSpell(state.situationForm.spellPicks, choice.spell) };
			}

			std::string Tip(std::size_t a_entry) const override
			{
				const auto& choice = OfferedSpells(state)[a_entry];
				return SpellTip(choice.spell, choice.effectLines);
			}

			void Toggle(std::size_t a_entry, bool a_ticked) override
			{
				auto&       picks = state.situationForm.spellPicks;
				const auto& spell = OfferedSpells(state)[a_entry].spell;
				if (a_ticked) {
					picks.push_back(spell);
					return;
				}
				const auto pick = std::ranges::find_if(picks, [&spell](const SituationRules::Spell& a_pick) {
					return SituationRules::SameForm(a_pick.ref, spell.ref);
				});
				if (pick != picks.end()) {
					picks.erase(pick);
				}
			}

			std::size_t Picked() const override { return state.situationForm.spellPicks.size(); }

			void ClearPicks() override { state.situationForm.spellPicks.clear(); }

			// Both checkboxes, each guessed a frame height wide (the skins draw it at most about
			// that); none in the player's own window, where Show all spells alone never widens it.
			float OptionsWidthGuess() const override
			{
				if (state.request.actorIsPlayer) {
					return 0.0f;
				}
				const auto& style = ImGui::GetStyle();
				float       width = 0.0f;
				for (const auto text : { Text::kShowAllSpells, Text::kShowPlayerSpells }) {
					width += ImGui::GetFrameHeight() + style.ItemInnerSpacing.x + ImGui::CalcTextSize(Strings::Get(text)).x;
				}
				return width + style.ItemSpacing.x;
			}

			bool DrawOptions() override
			{
				auto& form = state.situationForm;
				bool  changed = false;
				if (Theme::Checkbox(Strings::Get(Text::kShowAllSpells), &form.spellShowAll)) {
					QueueMenuSound(kFocusSound);
					changed = true;
				}
				if (ImGui::IsItemHovered()) {
					Theme::Tooltip(Strings::Format(Text::kShowAllSpellsTip, state.request.actorName).c_str());
				}
				if (!state.request.actorIsPlayer && DrawShowPlayerSpells(state, Strings::Get(Text::kShowPlayerSpells))) {
					QueueMenuSound(kFocusSound);
					changed = true;
				}
				return changed;
			}

			bool NeedsSearch() const override { return state.situationForm.spellShowAll; }  // Show all spells lists every one

			bool HasIcons() const override { return true; }  // SkyUI's icons before the spells

		private:
			State& state;
		};

		// Whether the Add place or Add spell popup is for a row of `a_kind`: the one to come
		// (SituationForm::formNewKind) or FormRow's.
		bool AddsTo(State& a_state, SituationRules::Kind a_kind)
		{
			const auto& form = a_state.situationForm;
			return form.formNewKind ? *form.formNewKind == a_kind : FormRow(a_state, a_kind) != nullptr;
		}

		// Opens the popup of the row SituationForm::formRow names, or of the one to come
		// (AddsTo): Add place on its first choice (This Location, or This Cell outside any
		// location), or Add spell on the actor's spells with nothing typed or ticked.
		// Contract: inside the Edit situation popup, as the popups are drawn there
		// (DrawAddFormPopups).
		void OpenAddFormPopup(State& a_state)
		{
			auto& form = a_state.situationForm;
			if (AddsTo(a_state, SituationRules::Kind::kPlace)) {
				form.placePick = 0;
				ImGui::OpenPopup(kAddPlacePopup);
			} else if (AddsTo(a_state, SituationRules::Kind::kSpell)) {
				form.spellShowAll = false;
				form.spellShowPlayer = false;
				form.spellPicks.clear();
				OpenFormPicker(a_state, form.spellPicker, SpellSource(a_state), kAddSpellPopup);
			}
		}

		// The Add place popup (docs/custom-situations.md §7): This Location, each Parent Location
		// and This Cell, each with the place's name and a (?) saying what it covers; Add, greyed
		// for a place the row has already, / Cancel (Escape). Returns the place to add on Add.
		std::optional<SituationRules::Place> DrawAddPlacePopup(State& a_state)
		{
			if (!BeginModal(kAddPlacePopup)) {
				return std::nullopt;
			}
			auto&       form = a_state.situationForm;
			const auto& places = a_state.request.places;
			const auto& name = a_state.request.actorName;
			int         shown = 0;  // the choices drawn so far, in request.places.At's order
			const auto  radio = [&form, &shown](const char* a_kind, const SituationRules::Place& a_place, const std::string& a_help) {
				const int  pick = shown++;
				const auto label = Strings::Format(Text::kPlaceChoice, a_kind, SituationRules::FormName(a_place));
				ImGui::PushID(pick);
				if (Theme::RadioButton(label.c_str(), form.placePick == pick)) {
					form.placePick = pick;
					QueueMenuSound(kFocusSound);
				}
				ImGui::SameLine();
				ImGui::TextDisabled("(?)");
				const bool helpHovered = ImGui::IsItemHovered();
				if (FocusStandIn("##placeHelp") || helpHovered) {
					DrawHelpTooltip(a_help);
				}
				ImGui::PopID();
			};
			ImGui::TextUnformatted(Strings::Format(Text::kAddPlaceLead, name).c_str());
			if (places.location) {
				radio(Strings::Get(Text::kThisLocation), *places.location, Strings::Format(Text::kThisLocationTip, name));
				const auto here = SituationRules::FormName(*places.location);
				for (const auto& parent : places.parents) {
					radio(Strings::Get(Text::kParentLocation), parent, Strings::Format(Text::kParentLocationTip, here));
				}
			}
			if (places.cell) {
				radio(Strings::Get(Text::kThisCell), *places.cell, Strings::Format(Text::kThisCellTip, name));
			}
			const auto* picked = places.At(form.placePick);
			const auto* row = FormRow(a_state, SituationRules::Kind::kPlace);
			const bool  listed = picked && row && std::ranges::any_of(row->places, [&picked](const SituationRules::Place& a_place) {
				return SituationRules::SameForm(a_place.ref, picked->ref);
			});
			BeginButtonRow({ Strings::Get(Text::kAdd), Strings::Get(Text::kCancel) });
			const char* reason = !picked ? Strings::Get(Text::kNothingToAdd) : ReasonIf(listed, Strings::Get(Text::kAlreadyListed));
			const bool  add = ReasonButton(Strings::Get(Text::kAdd), reason);
			ImGui::SameLine();
			const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (add || cancel) {
				QueueMenuSound(add ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
			return add && picked ? std::optional{ *picked } : std::nullopt;
		}

		// The Add spell popup (docs/custom-situations.md §7): a picker (DrawFormPicker) over the
		// spells (SpellSource), with Show all spells and Show player spells; Add greyed with none
		// ticked. Returns the ticked spells on Add, in the order they were ticked; none otherwise.
		std::vector<SituationRules::Spell> DrawAddSpellPopup(State& a_state)
		{
			auto&                 form = a_state.situationForm;
			SpellSource           source(a_state);
			const FormPickerTexts texts{ .popup = kAddSpellPopup,
				.lead = ChecksPlayer(a_state) ? std::string{ Strings::Get(Text::kAddSpellLeadYou) } : Strings::Format(Text::kAddSpellLead, a_state.request.actorName),
				.oneSelected = Text::kOneSpellSelected,
				.selected = Text::kSpellsSelected,
				.more = Text::kMoreSpells,
				.needPick = Text::kSelectSpell };
			const bool            add = DrawFormPicker(a_state, form.spellPicker, source, texts);
			return add ? std::exchange(form.spellPicks, {}) : std::vector<SituationRules::Spell>{};
		}

		// Hands the page's edits to onSituationsSave: the names that changed, every row
		// when any changed, and the outfit selected, which stays on
		// the preview; with `a_reroll`, a die's click on that situation's heading
		// (SituationSave::reroll); with `a_refresh`, Refresh (SituationSave::refresh). Until the
		// handler ends with SetOutfits or SetError the page takes no input.
		// Contract: the handler writes situations.json first and changes no row for a refused
		// or failed write (CLAUDE.md §2.1).
		void RequestSituationsSave(State& a_state, std::optional<Situations::Situation> a_reroll = std::nullopt, bool a_refresh = false)
		{
			const auto&                  form = a_state.situationForm;
			const auto&                  request = a_state.request;
			CaptureWindow::SituationSave save;
			for (std::size_t i = 0; i < form.entries.size(); ++i) {
				const auto& saved = request.situations[i];
				auto        name = Trimmed(form.entries[i].name.data());
				const bool  rules = RulesChanged(a_state, i);
				const bool  color = ColorChanged(a_state, i);
				if (name != saved.name || rules || color) {
					save.edits.push_back({ .situation = saved.situation,
						.name = std::move(name),
						.rules = rules ? std::optional{ form.entries[i].rules } : std::nullopt,
						.color = color ? std::optional{ form.entries[i].color } : std::nullopt });
				}
			}
			if (OrderChanged(form)) {
				for (const auto entry : form.order) {
					save.order.push_back(request.situations[entry].situation);
				}
			}
			if (RowsChanged(a_state)) {
				for (std::size_t i = 0; i < form.entries.size(); ++i) {
					save.rows.push_back({ .situation = request.situations[i].situation, .row = form.entries[i].row });
				}
			}
			if (IndexOfOutfit(a_state, form.viewedOutfit) >= 0) {
				save.previewPieces = ViewedOutfitPieces(a_state);
			}
			save.reroll = a_reroll;
			save.refresh = a_refresh;
			a_state.status = Status::kSaving;
			a_state.error.clear();
			a_state.autosaveAt = 0.0;
			a_state.quietSave = true;
			auto onSave = request.onSituationsSave;
			SKSE::GetTaskInterface()->AddTask([onSave, save = std::move(save)] { onSave(save); });
		}

		// Hands the selected situation to onSituationRemove; the page is greyed until the
		// handler ends with SetOutfits or SetError.
		// Contract: the handler writes situations.json first and changes no row for a refused
		// or failed write (CLAUDE.md §2.1).
		// A die's click on entry `a_entry`'s heading (DiceOf): the page's edits are saved with it,
		// then that row's picks are made again and go on. An outfit's details close and the outfit
		// is deselected, without a preview of its own: the redress begins the preview again on
		// what they wear. On a group the draw may give the same outfit, which moves nothing, so the
		// preview goes back to the Dress page's ticks first, as for Refresh.
		void RequestReroll(State& a_state, std::size_t a_entry)
		{
			auto& form = a_state.situationForm;
			EndNameEditing(a_state);
			if (a_state.request.groupTarget) {
				DeselectOutfit(a_state);
			}
			form.viewedOutfit = 0;
			form.viewedRow = -1;
			form.detailsOpen = false;
			RequestSituationsSave(a_state, a_state.request.situations[a_entry].situation);
		}

		// Refresh: the page's edits are saved with it, then the actor is dressed anew for the
		// situations that apply now, a random row's pick kept. The details and the selection go as
		// with a die's click. On a group nobody is dressed: the save's handler previews the actor
		// in view anew as the group's member, and moves nothing while they would wear the same, so
		// the preview goes back to the Dress page's ticks first, queued before the save.
		void RequestRefresh(State& a_state)
		{
			auto& form = a_state.situationForm;
			EndNameEditing(a_state);
			if (a_state.request.groupTarget) {
				DeselectOutfit(a_state);
			}
			form.viewedOutfit = 0;
			form.viewedRow = -1;
			form.detailsOpen = false;
			RequestSituationsSave(a_state, std::nullopt, true);
		}

		void RequestSituationRemove(State& a_state)
		{
			a_state.status = Status::kSaving;
			a_state.error.clear();
			auto onRemove = a_state.request.onSituationRemove;
			SKSE::GetTaskInterface()->AddTask(
				[onRemove, situation = a_state.request.situations[static_cast<std::size_t>(a_state.situationForm.selected)].situation] { onRemove(situation); });
		}

		// Hands the New situation popup's name to onSituationCreate; the page is greyed until the
		// handler ends with SetOutfits or SetError.
		// Contract: the handler writes situations.json first and changes nothing for a refused
		// or failed write (CLAUDE.md §2.1).
		void RequestSituationCreate(State& a_state)
		{
			a_state.status = Status::kSaving;
			a_state.error.clear();
			auto onCreate = a_state.request.onSituationCreate;
			SKSE::GetTaskInterface()->AddTask([onCreate, name = Trimmed(a_state.situationForm.newName.data())] { onCreate(name); });
		}

		// Hands the selected situation and its copy's name (CopyName among the names as saved,
		// short enough for a name field) to onSituationDuplicate; the page is greyed until the
		// handler ends with SetOutfits or SetError.
		// Contract: the handler writes situations.json first and changes nothing for a refused
		// or failed write (CLAUDE.md §2.1).
		void RequestSituationDuplicate(State& a_state)
		{
			const auto& form = a_state.situationForm;
			if (form.selected <= 0 || static_cast<std::size_t>(form.selected) >= form.entries.size()) {
				return;
			}
			const auto selected = static_cast<std::size_t>(form.selected);
			const auto taken = [&form](const std::string& a_name) {
				return std::ranges::any_of(form.entries, [&a_name](const SituationEntry& a_entry) { return ExampleMod::CaseInsensitiveEqual(Trimmed(a_entry.name.data()), a_name); });
			};
			auto name = ExampleMod::CopyName(Trimmed(form.entries[selected].name.data()), kNameCapacity - 1, Strings::Get(Text::kCopyName),
				Strings::Get(Text::kCopyNameNumbered), taken);
			a_state.status = Status::kSaving;
			a_state.error.clear();
			auto onDuplicate = a_state.request.onSituationDuplicate;
			SKSE::GetTaskInterface()->AddTask(
				[onDuplicate, source = a_state.request.situations[selected].situation, name = std::move(name)] { onDuplicate(source, name); });
		}

		void RequestRestorePresets(State& a_state)
		{
			a_state.status = Status::kSaving;
			a_state.error.clear();
			auto onRestore = a_state.request.onRestorePresets;
			SKSE::GetTaskInterface()->AddTask([onRestore] { onRestore(); });
		}

		// Opens `a_popup` over what is saved: at once with nothing to save, else once the save
		// took (DrawSituationPage); a refused save opens nothing and shows its error.
		// Contract: in the page's ID scope, as the popups are drawn there.
		void OpenAfterSave(State& a_state, const char* a_popup)
		{
			if (SaveSituationEdits(a_state)) {
				a_state.popupAfterSave = a_popup;
			} else {
				ImGui::OpenPopup(a_popup);
			}
		}

		// The row the popup's Add adds to: the one to come (SituationForm::formNewKind), put last
		// in the selected entry's rules now, else FormRow's; nullptr once that is gone.
		SituationRules::Row* RowToAddTo(State& a_state, SituationRules::Kind a_kind)
		{
			auto& form = a_state.situationForm;
			if (!std::exchange(form.formNewKind, std::nullopt)) {
				return FormRow(a_state, a_kind);
			}
			if (form.selected < 0 || static_cast<std::size_t>(form.selected) >= form.entries.size()) {
				return nullptr;
			}
			auto& rows = form.entries[static_cast<std::size_t>(form.selected)].rules.rows;
			rows.push_back({ .kind = a_kind });
			form.formRow = static_cast<int>(rows.size() - 1);
			return &rows.back();
		}

		// The Add place and Add spell popups over the Edit situation popup, and what they add: a
		// row to come joins the conditions on Add alone, and is dropped as they close without it.
		// An edit, saved as the others are (the autosave waits while a popup is open).
		// Contract: inside the Edit situation popup, where OpenAddFormPopup opens them.
		void DrawAddFormPopups(State& a_state)
		{
			auto& form = a_state.situationForm;
			if (auto place = DrawAddPlacePopup(a_state)) {
				if (auto* row = RowToAddTo(a_state, SituationRules::Kind::kPlace)) {
					row->places.push_back(std::move(*place));
					form.neverWornStale = true;
					ScheduleAutosave(a_state);
				}
			}
			if (auto spells = DrawAddSpellPopup(a_state); !spells.empty()) {
				if (auto* row = RowToAddTo(a_state, SituationRules::Kind::kSpell)) {
					for (auto& spell : spells) {
						row->spells.push_back(std::move(spell));
					}
					form.neverWornStale = true;
					ScheduleAutosave(a_state);
				}
			}
			if (form.formNewKind && !ImGui::IsPopupOpen(kAddPlacePopup) && !ImGui::IsPopupOpen(kAddSpellPopup)) {
				form.formNewKind.reset();
			}
		}

		// The Edit situation popup's right column: `Conditions` (with the Applies help) over the
		// condition editor (DrawConditionEditor) in an area that scrolls to keep the whole popup within
		// kMaxWindowHeightRatio of the screen (EditorAreaCap). Sets `a_addForm` as
		// DrawConditionEditor does.
		void DrawConditionsColumn(State& a_state, SituationRules::Rules& a_rules, bool& a_addForm)
		{
			auto& form = a_state.situationForm;
			Theme::LabelText(Strings::Get(Text::kConditions));
			if (Theme::LabelHelpMark()) {
				DrawHelpTooltip(Strings::Get(Text::kConditionsHelp));
			}
			if (Theme::BeginScrollArea("conditions", (std::max)(ImGui::GetFrameHeight(), EditorAreaCap(form)))) {
				if (DrawConditionEditor(a_state, a_rules, a_addForm)) {
					form.neverWornStale = true;
					ScheduleAutosave(a_state);
				}
			}
			Theme::EndScrollArea();
		}

		// The colour popup over the Edit situation popup: the star in the colour under the mouse
		// last frame (the choice when none was), then the outfit colours, then OK / Cancel. OK
		// keeps the choice and saves it as any edit is. Hover writes nothing. Escape closes this
		// popup alone.
		void DrawSituationColorPopup(State& a_state)
		{
			constexpr int   kColumns = 10;
			constexpr float kTileGap = 2.0f;             // pixels at 1080p, as Choose icon's colours
			constexpr float kSwatchHeightRatio = 0.75f;  // of the frame height
			static_assert(OutfitIcons::kColors.size() % kColumns == 0);

			if (!BeginModal(kSituationColorPopup)) {
				return;
			}
			auto&       form = a_state.situationForm;
			const float gap = kTileGap * Theme::Scale();
			const float width = static_cast<float>(kColumns) * Theme::IconTileSide() + static_cast<float>(kColumns - 1) * gap;
			const auto  preview = SituationStar(form.colorHover.empty() ? form.colorPick : form.colorHover);
			const float field = Theme::IconFieldWidth();
			const float left = ImGui::GetCursorPosX();
			ImGui::SetCursorPosX(left + (std::max)(0.0f, (width - field) * 0.5f));
			Theme::IconField("##situationColorPreview", preview, false);
			ImGui::SetCursorPosX(left);

			form.colorHover.clear();
			const float padding = gap * 0.5f;
			const float swatch = (width + gap) / static_cast<float>(kColumns);
			const float swatchHeight = ImGui::GetFrameHeight() * kSwatchHeightRatio + gap;
			Theme::SectionGap();
			const float rowX = ImGui::GetCursorPosX() - padding;
			for (std::size_t i = 0; i < OutfitIcons::kColors.size(); ++i) {
				if (i % kColumns != 0) {
					ImGui::SameLine(0.0f, 0.0f);
				} else {
					if (i > 0) {
						ImGui::SetCursorPosY(ImGui::GetCursorPosY() - ImGui::GetStyle().ItemSpacing.y);
					}
					ImGui::SetCursorPosX(rowX);
				}
				const auto& color = OutfitIcons::kColors[i];
				ImGui::PushID(static_cast<int>(i));
				if (Theme::ColorSwatch("##color", color.rgb, form.colorPick == color.key, swatch, swatchHeight, padding)) {
					QueueMenuSound(kFocusSound);
					form.colorPick = color.key;
				}
				if (ImGui::IsItemHovered()) {
					form.colorHover = color.key;
					Theme::Tooltip(Strings::Get(color.name));
				}
				ImGui::PopID();
			}

			BeginButtonRow({ Strings::Get(Text::kOk), Strings::Get(Text::kCancel) });
			const bool ok = Theme::Button(Strings::Get(Text::kOk));
			ImGui::SameLine();
			const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			EndButtonRow();
			if (ok && form.selected > 0 && static_cast<std::size_t>(form.selected) < form.entries.size()) {
				auto& kept = form.entries[static_cast<std::size_t>(form.selected)].color;
				if (kept != form.colorPick) {
					kept = form.colorPick;
					ScheduleAutosave(a_state);
				}
			}
			if (ok || cancel) {
				QueueMenuSound(ok ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}

		// The Edit situation popup (docs/situation-management-ui.md §5, docs/custom-situations.md
		// §7), centred as its height changes until dragged: `Edit` and the situation's name as its
		// heading (the name as last entered, not while it is typed); the situation's settings
		// (DrawSituationSettings) as wide as a column of the page, or wider for the whole of a long
		// name in its Random Outfit line, and while the page offers the
		// editor (Request::customSituations), for every situation but the Default, the conditions
		// (DrawConditionsColumn) in a column of their own beside them, as wide as the editor's
		// widest row (EditorContentWidth); then Done, with Remove Situation at the row's
		// right end (not for the Default) and, beside the conditions, Duplicate at its left end. A
		// condition clicked in the Applies text is lit and scrolled to in the editor. Escape is
		// Done unless it closed a dropdown or a popup over it. Its edits are saved once it closes
		// (TakeAutosaveDue waits for it). Returns kRemove or kDuplicate when that link was
		// pressed, which closes it.
		EditAction DrawEditSituationPopup(State& a_state)
		{
			if (!ImGui::IsPopupOpen(kEditSituationPopup)) {
				return EditAction::kNone;
			}
			auto&      form = a_state.situationForm;
			const bool conditions = form.selected > 0 && a_state.request.customSituations;  // the editor's column
			// Contract: randomLineWidth is last frame's; the popup stays hidden its first frames
			// (HiddenFramesCannotSkipItems below), so it is shown at the width this frame measures.
			const float settings = (std::max)(form.paneWidth, form.randomLineWidth);
			const float columns = conditions ? settings + form.columnGap + EditorContentWidth(a_state.request) : settings;
			const float windowWidth = columns + ImGui::GetStyle().WindowPadding.x * 2.0f;
			ImGui::SetNextWindowSizeConstraints(ImVec2(windowWidth, 0.0f), ImVec2(windowWidth, FLT_MAX));
			if (!BeginModal(kEditSituationPopup, &form.editorCentred)) {
				return EditAction::kNone;
			}
			if (form.selected < 0 || static_cast<std::size_t>(form.selected) >= form.entries.size()) {
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return EditAction::kNone;
			}
			if (ImGui::IsWindowAppearing()) {
				form.editorFocus = -1;
				form.editorFocusFrom = ImGui::GetTime();
				form.editorScroll = 0;
				form.editorFocusHeight = 0.0f;
				form.editorPopupAbove = false;
				form.editorCentred = true;
				form.editorBelow = 0.0f;
				form.chancesOpen = 0;
				form.randomLineWidth = 0.0f;  // measured again for this target's name
				form.checkedRows.clear();     // asked again at once, nothing coloured until answered
				form.conditionsHeld.clear();
				// Contract: ImGui 1.92.7 centres the popup (BeginModal's pivot) at the first frame
				// it is shown, at the size its content had the frame before. The scroll area learns
				// its height a frame after it is made, so the popup stays hidden one frame more
				// than ImGui's own, or the first opening is centred too short and grows downwards.
				ImGui::GetCurrentWindow()->HiddenFramesCannotSkipItems = 2;
			}
			// Before anything is drawn: a dropdown that Escape closed is gone by now.
			const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !form.editorPopupAbove && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);

			const auto selected = static_cast<std::size_t>(form.selected);
			auto&      entry = form.entries[selected];
			if (selected > 0) {
				CheckConditions(a_state, entry.rules);
			}
			const auto title = Trimmed(form.nameEditing == form.selected ? entry.nameBefore.c_str() : entry.name.data());
			Theme::HeadingRunText(RunsOf(Text::kEditHeading, { SituationRun(title.c_str(), selected == 0, entry.color) }).Parts());
			ImGui::PushID(form.selected);
			bool  addForm = false;
			bool  colorClicked = false;
			float columnsBottom = 0.0f;  // the lower column's content's bottom, screen Y; 0 while not laid out
			if (!conditions) {
				DrawSituationSettings(a_state, selected, colorClicked);  // no link to click: the Default's, or greyed
				columnsBottom = LaidOutBottom();
			} else if (BeginColumns("edit", 2, settings)) {
				NextColumn();
				if (const int clicked = DrawSituationSettings(a_state, selected, colorClicked); clicked >= 0) {
					QueueMenuSound(kFocusSound);
					form.editorFocus = clicked;
					form.editorFocusFrom = ImGui::GetTime();
					form.editorScroll = 1;
				}
				columnsBottom = LaidOutBottom();
				NextColumn();
				ResetCellBaseline();
				DrawConditionsColumn(a_state, entry.rules, addForm);
				columnsBottom = (std::max)(columnsBottom, LaidOutBottom());
				EndColumns();
			}
			// Contract: opened outside the columns, in the ID scope it is drawn in; a table's ID
			// scope (BeginColumns) would give it another ID.
			if (colorClicked) {
				ImGui::OpenPopup(kSituationColorPopup);
			}
			DrawSituationColorPopup(a_state);
			ImGui::PopID();
			if (addForm) {
				QueueMenuSound(kOkSound);
				OpenAddFormPopup(a_state);
			}
			DrawAddFormPopups(a_state);

			BeginButtonRow({ Strings::Get(Text::kDone) });
			const auto nameProblem = NameEditProblem(a_state, selected);
			const bool done = ReasonButton(Strings::Get(Text::kDone), nameProblem.empty() ? nullptr : nameProblem.c_str());
			const bool remove = selected > 0 && Theme::LineLink(Theme::LinkIcon::kMinus, Strings::Get(Text::kRemoveSituation));
			bool       duplicate = false;
			if (conditions) {
				BeginItemDisabled(a_state, !a_state.request.onSituationDuplicate);
				duplicate = Theme::LeftLineLink(Theme::LinkIcon::kCopy, Strings::Get(Text::kDuplicateSituation));
				EndItemDisabled();
			}
			EndButtonRow();
			if (done || escape) {
				QueueMenuSound(done ? kOkSound : kCancelSound);
			}
			if (done || escape || remove || duplicate) {
				ImGui::CloseCurrentPopup();
			}
			form.editorPopupAbove = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
			// The popup fits its content: its bottom is the content's and the padding under it.
			if (columnsBottom > 0.0f) {
				const auto* window = ImGui::GetCurrentWindow();
				form.editorBelow = window->DC.CursorMaxPos.y + ImGui::GetStyle().WindowPadding.y - columnsBottom;
			}
			ImGui::EndPopup();
			return remove ? EditAction::kRemove : duplicate ? EditAction::kDuplicate :
			                                                  EditAction::kNone;
		}

		// The page's popups, each opened by the page in its own ID scope. Returns what the Edit
		// situation popup's links asked for: Remove Situation, which the page answers with Remove's
		// popup, or Duplicate.
		EditAction DrawSituationPopups(State& a_state)
		{
			if (DrawRemoveSituationPopup(a_state)) {
				RequestSituationRemove(a_state);
			}
			if (DrawRestorePresetsPopup(a_state)) {
				RequestRestorePresets(a_state);
			}
			if (DrawNewSituationPopup(a_state)) {
				RequestSituationCreate(a_state);
			}
			DrawReplaceItemsPopup(a_state);
			return DrawEditSituationPopup(a_state);
		}
	}

	void FillSituationForm(State& a_state, const std::vector<CaptureWindow::SituationInfo>& a_before)
	{
		auto&       form = a_state.situationForm;
		const auto& request = a_state.request;
		const auto  keyOf = [&a_before](int a_index) -> std::optional<Situations::Situation> {
			if (a_index < 0 || static_cast<std::size_t>(a_index) >= a_before.size()) {
				return std::nullopt;
			}
			return a_before[static_cast<std::size_t>(a_index)].situation;
		};
		const auto selected = keyOf(form.selected);
		const auto viewedFrom = keyOf(form.viewedRow);

		std::vector<SituationEntry> entries(request.situations.size());
		form.selected = -1;
		form.viewedRow = -1;
		for (std::size_t i = 0; i < entries.size(); ++i) {
			const auto& info = request.situations[i];
			auto&       entry = entries[i];
			CopyToField(entry.name, info.name);
			entry.color = info.color;
			entry.row = request.assigned[i].row;
			entry.rules = info.rules;
			for (std::size_t j = 0; j < a_before.size() && j < form.entries.size(); ++j) {
				if (a_before[j].situation == info.situation) {
					entry.folded = form.entries[j].folded;
				}
			}
			if (selected && info.situation == *selected) {
				form.selected = static_cast<int>(i);
			}
			if (viewedFrom && info.situation == *viewedFrom) {
				form.viewedRow = static_cast<int>(i);
			}
		}
		form.entries = std::move(entries);
		form.order.clear();
		for (std::size_t i = 1; i < form.entries.size(); ++i) {
			form.order.push_back(i);  // as saved: request.situations' order
		}
		form.neverWornStale = true;
		form.nameEditing = -1;
		form.dragHover = -1;
		// A drop held for Replace items? (DropOrAsk) outlives a refill while the Default still has
		// the items it asks about: the popup reads the rows anew.
		if (form.heldDrop && (form.entries.empty() || form.entries[0].row.pieces.empty())) {
			form.heldDrop.reset();
		}
	}

	void SelectSituation(State& a_state, Situations::Situation a_situation)
	{
		auto&       form = a_state.situationForm;
		const auto& situations = a_state.request.situations;
		for (std::size_t i = 0; i < situations.size() && i < form.entries.size(); ++i) {
			if (situations[i].situation == a_situation) {
				form.selected = static_cast<int>(i);
				form.scrollToSelected = true;
				a_state.popupAfterSave = kEditSituationPopup;  // DrawSituationPage opens it
				return;
			}
		}
	}

	bool HasSituationEdits(const State& a_state)
	{
		for (std::size_t i = 0; i < a_state.situationForm.entries.size(); ++i) {
			if (RulesChanged(a_state, i) || ColorChanged(a_state, i)) {
				return true;
			}
		}
		return NamesChanged(a_state) || RowsChanged(a_state) || OrderChanged(a_state.situationForm);
	}

	bool SaveSituationEdits(State& a_state)
	{
		EndNameEditing(a_state);
		if (!a_state.request.onSituationsSave || !HasSituationEdits(a_state)) {
			return false;
		}
		RequestSituationsSave(a_state);
		return true;
	}

	std::string EditedSituationsText(const State& a_state, std::uint32_t a_outfit)
	{
		const auto& form = a_state.situationForm;
		std::string names;
		for (const auto i : form.order) {
			if (OutfitRows::Holds(form.entries[i].row, a_outfit)) {
				names += std::format("{}{}", names.empty() ? "" : Strings::Get(Text::kListSeparator), Trimmed(form.entries[i].name.data()));
			}
		}
		return names.empty() ? names : Strings::Format(Text::kForSituations, names);
	}

	std::vector<std::size_t> ViewedOutfitPieces(const State& a_state)
	{
		const auto& form = a_state.situationForm;
		const int   viewed = IndexOfOutfit(a_state, form.viewedOutfit);
		if (viewed < 0) {
			return {};
		}
		const auto& outfit = OutfitAt(a_state, viewed);
		const auto& pieces = outfit.pieces;
		const auto  edited = EditedRow(form);
		auto        worn = edited >= 0 ? WornOf(a_state, pieces, OutfitRows::ExcludedOf(form.entries[static_cast<std::size_t>(edited)].row, form.viewedOutfit)) : pieces;
		// A layer shows over what they wear now.
		return outfit.layer ? OverWorn(a_state, pieces, worn, outfit.keepBeneath) : worn;
	}

	Theme::RowChevron OutfitChevron(const State& a_state, bool a_selected)
	{
		return a_selected && a_state.situationForm.detailsOpen ? Theme::RowChevron::kLeft : Theme::RowChevron::kRight;
	}

	void OfferOutfitDrag(const OutfitPayload& a_payload, const char* a_label, Theme::Grip a_grip, const OutfitIcons::Icon* a_icon, bool a_layer)
	{
		if (!ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
			return;
		}
		ImGui::SetDragDropPayload(kOutfitPayload, &a_payload, sizeof(a_payload));
		const auto icon = a_icon ? RowIconOf(*a_icon, a_layer) : Theme::RowIcon{};
		Theme::OutfitDragGhost(a_label, a_grip, a_icon ? &icon : nullptr);
		ImGui::EndDragDropSource();
	}

	void DrawInsertLine(float a_y)
	{
		constexpr float kLineWidth = 2.0f;  // pixels at 1080p

		const float left = ImGui::GetWindowPos().x;
		ImGui::GetWindowDrawList()->AddLine(ImVec2(left, a_y), ImVec2(left + ImGui::GetWindowWidth(), a_y), ImGui::GetColorU32(ImGuiCol_CheckMark),
			(std::max)(1.0f, kLineWidth * Theme::Scale()));
	}

	void DrawDropFrame(ImVec2 a_min, ImVec2 a_max)
	{
		constexpr float kFrameWidth = 2.0f;  // pixels at 1080p

		ImGui::GetWindowDrawList()->AddRect(a_min, a_max, ImGui::GetColorU32(ImGuiCol_CheckMark), 0.0f, ImDrawFlags_None, (std::max)(1.0f, kFrameWidth * Theme::Scale()));
	}

	// The Situation List on the left, the outfit list beside it, and while they are open the
	// selected outfit's details in a third column (SituationForm::detailsShown); a situation's
	// settings in the Edit situation popup, opened by its heading's Edit. The details close as a
	// popup opens; the selection stays. Escape steps back one at a time: the outfit list's search,
	// the details, the selection, then the window.
	// Every change is an edit, saved shortly after the last one, as the page is left, or once
	// that popup closes; Remove and Restore Presets save them, then write after their popups.
	// The preview shows the Dress page's ticks, or the outfit selected.
	void DrawSituationPage(State& a_state)
	{
		auto& form = a_state.situationForm;
		if (a_state.popupAfterSave && a_state.status == Status::kEditing) {
			if (a_state.error.empty()) {
				ImGui::OpenPopup(a_state.popupAfterSave);
			}
			a_state.popupAfterSave = nullptr;
		}
		if (form.duplicateAfterSave && a_state.status == Status::kEditing) {
			form.duplicateAfterSave = false;
			if (a_state.error.empty()) {
				RequestSituationDuplicate(a_state);
			}
		}
		form.editing = ImGui::IsPopupOpen(kEditSituationPopup);
		EndInactiveNameEdit(a_state);
		BeginPageDisabled(a_state);
		bool       escapeTaken = false;
		ListClick  list;
		auto       outfitView = OutfitViewAction::kNone;
		const auto pageWidth = ImGui::GetContentRegionAvail().x;
		if (!a_state.request.situationsEnabled) {
			DrawError(Strings::Get(Text::kSituationsDisabled));  // the rows stay editable but dress no one
		}
		// The same table either way, so the columns' items keep their IDs (and the focus) as the
		// third opens and closes.
		const int columns = form.detailsShown ? 3 : 2;  // as Draw widened the window this frame
		if (BeginColumns("situations", columns)) {
			NextColumn();
			list = DrawSituationList(a_state);
			NextColumn();
			ResetCellBaseline();
			form.paneWidth = ImGui::GetContentRegionAvail().x;
			form.columnGap = (pageWidth - form.paneWidth * static_cast<float>(columns)) / static_cast<float>(columns - 1);
			const auto pane = DrawOutfitPane(a_state, IndexOfOutfit(a_state, form.viewedOutfit));  // after the Situation List, whose clicks change it
			escapeTaken = pane.escapeTaken;
			ImRect takeOff = pane.rect;
			if (form.detailsShown) {
				NextColumn();
				ResetCellBaseline();
				const ImVec2 top = ImGui::GetCursorScreenPos();
				const float  width = ImGui::GetContentRegionAvail().x;
				// None for a frame once a click closed them; they open a frame after the click.
				if (const int viewed = IndexOfOutfit(a_state, form.viewedOutfit); viewed >= 0) {
					outfitView = DrawOutfitView(a_state, viewed, escapeTaken);
				}
				takeOff.Add(ImVec2(top.x + width, ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y));
			}
			AcceptTakeOff(a_state, takeOff);
			EndColumns(columns);
		}
		// Past the search and the details (which took it while open), Escape deselects the outfit.
		const bool deselect = !escapeTaken && form.viewedOutfit != 0 && ImGui::IsKeyPressed(ImGuiKey_Escape, false) &&
		                      !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		escapeTaken = escapeTaken || deselect;
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		const auto action = DrawSituationButtons(a_state, escapeTaken);
		EndButtonRow();
		EndPageDisabled();
		// A drop held for its confirmation (DropOrAsk) opens the popup here, in the page's ID scope.
		if (form.heldDrop && !ImGui::IsPopupOpen(kReplaceItemsPopup)) {
			ImGui::OpenPopup(kReplaceItemsPopup);
		}
		// While a write runs (Status::kSaving) only Escape, closing the details, deselecting or
		// closing the window, gets past BeginDisabled; it does nothing then, as the greyed buttons do nothing.
		if (a_state.status != Status::kEditing) {
			DrawSituationPopups(a_state);
			return;
		}

		if (list.dice >= 0) {
			QueueMenuSound(kOkSound);
			RequestReroll(a_state, static_cast<std::size_t>(list.dice));
			DrawSituationPopups(a_state);
			return;
		}
		if (outfitView == OutfitViewAction::kClose) {
			QueueMenuSound(kCancelSound);
			form.detailsOpen = false;
		} else if (outfitView == OutfitViewAction::kOpenWardrobe) {
			QueueMenuSound(kOkSound);
			RequestLeave(a_state, { .page = Page::kManage, .manageOutfit = form.viewedOutfit });
		}
		if (deselect) {
			QueueMenuSound(kCancelSound);
			DeselectOutfit(a_state);
		}
		if (list.edit >= 0) {
			QueueMenuSound(kOkSound);
			form.detailsOpen = false;
			form.selected = list.edit;
			OpenAfterSave(a_state, kEditSituationPopup);
		}
		switch (action) {
		case SituationAction::kNew:
			QueueMenuSound(kOkSound);
			form.detailsOpen = false;
			form.newName.fill('\0');
			a_state.error.clear();
			a_state.focusNameField = true;
			OpenAfterSave(a_state, kNewSituationPopup);
			break;
		case SituationAction::kRestore:
			QueueMenuSound(kOkSound);
			form.detailsOpen = false;
			OpenAfterSave(a_state, kRestorePresetsPopup);
			break;
		case SituationAction::kRefresh:
			QueueMenuSound(kOkSound);
			RequestRefresh(a_state);
			break;
		case SituationAction::kExit:
			RequestLeave(a_state, { .exit = true });
			break;
		case SituationAction::kNone:
			break;
		}
		// The edits made in the popup are saved first.
		switch (DrawSituationPopups(a_state)) {
		case EditAction::kRemove:
			QueueMenuSound(kOkSound);
			OpenAfterSave(a_state, kRemoveSituationPopup);
			break;
		case EditAction::kDuplicate:
			QueueMenuSound(kOkSound);
			if (SaveSituationEdits(a_state)) {
				form.duplicateAfterSave = true;
			} else {
				RequestSituationDuplicate(a_state);
			}
			break;
		case EditAction::kNone:
			break;
		}
		// Contract: not while a name is typed: a save would write it half typed, and SetOutfits
		// would replace the field being typed in.
		if (form.nameEditing < 0 && TakeAutosaveDue(a_state)) {
			SaveSituationEdits(a_state);
		}
	}
}
