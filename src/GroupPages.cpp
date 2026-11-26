// SPDX-License-Identifier: GPL-3.0-or-later
//
// The capture window's Groups page (docs/npc-groups.md §9; see CaptureWindow.cpp for the window,
// GroupEditor.cpp for its Edit group popup, CaptureWindowInternal.h for the state).
//
// FILE MAP
//   Constants - the page's popups and the drag's payload
//   Form      - the page's order and selection from the request, what differs from it, why a
//               name cannot be given
//   List      - the Group List (?) label, then the groups top to bottom, each with why it
//               dresses no one at its right end, greyed; a click selects one, a drag by its grip
//               moves it (the order, saved shortly after the drop, or as the page is left)
//   Popups    - New group (a name, then Create / Cancel), Remove group? (how many NPCs it
//               dresses, what Restore Presets brings back), Restore presets? (what it changes)
//   Page      - the list, New Group... / Edit / Exit, Remove at the row's left end, Restore
//               Presets (?) at its right end; each write handed to the Request's handler, the
//               order saved first
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "GroupTable.h"
#include "Utils.h"
#include "sarrai/Theme.h"

#include <imgui.h>
#include <imgui_internal.h>  // BeginDragDropTargetCustom, ImRect

#include <algorithm>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	namespace
	{
		// --- Constants --------------------------------------------------------

		constexpr const char*    kNewGroupPopup = "New group";
		constexpr const char*    kRemoveGroupPopup = "Remove group?";
		constexpr const char*    kRestoreGroupsPopup = "Restore preset groups?";
		constexpr const char*    kGroupPayload = "LiveryGroup";  // a group dragged by its grip
		constexpr Theme::RowIcon kGroupIcon{ .line = Theme::HeadingIcon::kPeople };

		// --- Form -------------------------------------------------------------

		// The selected group: its index into request.groups, or nullopt for none.
		std::optional<std::size_t> SelectedGroup(const State& a_state)
		{
			const auto& groups = a_state.request.groups;
			const auto  found = std::ranges::find(groups, a_state.groupForm.selected, &CaptureWindow::GroupInfo::key);
			return !a_state.groupForm.selected.empty() && found != groups.end() ? std::optional{ static_cast<std::size_t>(found - groups.begin()) } : std::nullopt;
		}

		// --- List -------------------------------------------------------------

		struct GroupPayload
		{
			std::size_t group = 0;  // index into request.groups
		};

		// The group the drag on now carries; nullptr for none.
		const GroupPayload* DraggedGroup()
		{
			const auto* payload = ImGui::GetDragDropPayload();
			return payload && payload->IsDataType(kGroupPayload) ? static_cast<const GroupPayload*>(payload->Data) : nullptr;
		}

		// Where a drop puts the group: a line across the list at `a_y`, as the Situation List's.
		void DrawInsertLine(float a_y)
		{
			constexpr float kLineWidth = 2.0f;  // pixels at 1080p

			const float left = ImGui::GetWindowPos().x;
			ImGui::GetWindowDrawList()->AddLine(ImVec2(left, a_y), ImVec2(left + ImGui::GetWindowWidth(), a_y), ImGui::GetColorU32(ImGuiCol_CheckMark),
				(std::max)(1.0f, kLineWidth * Theme::Scale()));
		}

		// Group `a_group` dropped before the one at `a_place` in the order (its end with
		// order.size()).
		void DropGroup(State& a_state, std::size_t a_group, std::size_t a_place)
		{
			auto&      order = a_state.groupForm.order;
			const auto from = std::ranges::find(order, a_group);
			if (from == order.end()) {
				return;
			}
			const auto index = static_cast<std::size_t>(from - order.begin());
			const auto place = a_place > index ? a_place - 1 : a_place;  // the place once it is out
			if (place == index) {
				return;
			}
			order.erase(from);
			order.insert(order.begin() + static_cast<std::ptrdiff_t>(place), a_group);
			ScheduleAutosave(a_state);
		}

		// The group at place `a_place` of the order: its row, a drag from it, and a group dropped
		// on it, before it over its upper half, after it over its lower. Returns true when clicked.
		bool DrawGroupRow(State& a_state, std::size_t a_place)
		{
			const auto  index = a_state.groupForm.order[a_place];
			const auto& group = a_state.request.groups[index];
			ImGui::PushID(group.key.c_str());
			const float top = ImGui::GetCursorScreenPos().y;
			const bool  clicked = Theme::OutfitRow(group.name.c_str(), group.key == a_state.groupForm.selected,
				{ .trailing = group.unable.empty() ? nullptr : group.unable.c_str(), .trailingDim = true }, a_place % 2 == 1, Theme::Grip::kEdge, &kGroupIcon);
			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
				const GroupPayload payload{ .group = index };
				ImGui::SetDragDropPayload(kGroupPayload, &payload, sizeof(payload));
				Theme::OutfitDragGhost(group.name.c_str(), Theme::Grip::kEdge, &kGroupIcon);
				ImGui::EndDragDropSource();
			}
			const float  bottom = ImGui::GetCursorScreenPos().y;
			const float  left = ImGui::GetWindowPos().x;
			const ImRect row(ImVec2(left, top), ImVec2(left + ImGui::GetWindowWidth(), bottom));
			if (DraggedGroup() && ImGui::BeginDragDropTargetCustom(row, ImGui::GetID("groupDrop"))) {
				const bool before = ImGui::GetMousePos().y < (top + bottom) * 0.5f;
				if (const auto* payload = ImGui::AcceptDragDropPayload(kGroupPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
					DrawInsertLine(before ? top : bottom);
					if (payload->IsDelivery()) {
						DropGroup(a_state, static_cast<const GroupPayload*>(payload->Data)->group, before ? a_place : a_place + 1);
					}
				}
				ImGui::EndDragDropTarget();
			}
			ImGui::PopID();
			return clicked;
		}

		// The Group List (?) label, then the groups in the page's order over their count line. A
		// click selects a group, or another click on it lets it go.
		void DrawGroupList(State& a_state)
		{
			auto& form = a_state.groupForm;
			Theme::LabelText(Strings::Get(Text::kGroupList));
			const bool helpHovered = Theme::LabelHelpMark();
			if (FocusStandIn("##listHelp") || helpHovered) {
				DrawHelpTooltip(Strings::Get(Text::kGroupListHelp));
			}
			// No gap between rows, as the chest list's; popped before EndList.
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 0.0f));
			std::optional<std::size_t> clicked;
			if (Theme::BeginList("groups", RowListHeight(form.order.size(), 0.0f))) {
				if (form.order.empty()) {
					Theme::HintRow(Strings::Get(Text::kNoGroups), Theme::Grip::kEdge);
				}
				// A drop reorders form.order, so the places are walked by count, not by iterator.
				for (std::size_t p = 0; p < form.order.size(); ++p) {
					if (DrawGroupRow(a_state, p)) {
						clicked = form.order[p];
					}
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
			Theme::CountText(Strings::Format(Text::kGroupsCount, form.order.size()).c_str(), false);
			if (clicked && a_state.status == Status::kEditing) {
				QueueMenuSound(kFocusSound);
				const auto& key = a_state.request.groups[*clicked].key;
				form.selected = form.selected == key ? std::string{} : key;
			}
		}

		// --- Popups -----------------------------------------------------------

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

		// The New group popup: the name, then Create (Enter with a name typed that no group has)
		// / Cancel (Escape). Returns true on Create; the name is GroupForm::newName.
		bool DrawNewGroupPopup(State& a_state)
		{
			if (!BeginModal(kNewGroupPopup)) {
				return false;
			}
			auto& name = a_state.groupForm.newName;
			ImGui::TextUnformatted(Strings::Get(Text::kNameNewGroup));
			const auto problem = GroupNameProblem(a_state, ExampleMod::TrimWhitespace(name.data()));
			const bool enter = DrawNameField(a_state, name, nullptr, nullptr, Strings::Get(Text::kGroupNameHint), false, problem);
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

		// `Remove Bandits?` (the name after its mark), how many NPCs it dresses now, and for a
		// preset what Restore Presets brings back; Remove / Cancel. Returns true on Remove.
		bool DrawRemoveGroupPopup(const State& a_state)
		{
			if (!BeginModal(kRemoveGroupPopup)) {
				return false;
			}
			const auto selected = SelectedGroup(a_state);
			if (!selected) {
				ImGui::CloseCurrentPopup();
				ImGui::EndPopup();
				return false;
			}
			const auto& group = a_state.request.groups[*selected];
			RunLine(Text::kRemoveGroupQuestion, { { .text = group.name.c_str(), .icon = Theme::HeadingIcon::kPeople } });
			if (group.members > 0) {
				ImGui::TextUnformatted(Strings::Format(Text::kGroupWornBy, group.members).c_str());
			}
			if (group.preset) {
				ImGui::TextUnformatted(Strings::Get(group.hasOutfit ? Text::kRestoreGroupBringsBack : Text::kRestoreBringsBack));
			}
			const bool remove = DrawPopupButtons(Strings::Get(Text::kRemove));
			ImGui::EndPopup();
			return remove;
		}

		// What Restore Presets changes, one line per group; Restore / Cancel. Returns true on
		// Restore.
		bool DrawRestoreGroupsPopup(const State& a_state)
		{
			if (!BeginModal(kRestoreGroupsPopup)) {
				return false;
			}
			ImGui::TextUnformatted(Strings::Get(Text::kRestoreGroupsQuestion));
			for (const auto& line : a_state.request.groupRestoreChanges) {
				ImGui::BulletText("%s", line.c_str());
			}
			const bool restore = DrawPopupButtons(Strings::Get(Text::kRestore));
			ImGui::EndPopup();
			return restore;
		}

		// --- Page -------------------------------------------------------------

		// Every write greys the page until its handler ends with SetOutfits or SetError.
		// Contract: the handlers write groups.json first and change nothing on a refused or
		// failed write (CLAUDE.md §2.1).
		void BeginWrite(State& a_state)
		{
			a_state.status = Status::kSaving;
			a_state.error.clear();
		}

		void RequestGroupCreate(State& a_state)
		{
			BeginWrite(a_state);
			auto onCreate = a_state.request.onGroupCreate;
			SKSE::GetTaskInterface()->AddTask([onCreate, name = Trimmed(a_state.groupForm.newName.data())] { onCreate(name); });
		}

		void RequestGroupEdit(State& a_state, GroupEdit a_edit)
		{
			BeginWrite(a_state);
			auto onEdit = a_state.request.onGroupEdit;
			SKSE::GetTaskInterface()->AddTask([onEdit, edit = std::move(a_edit)] { onEdit(edit.key, edit.name, edit.conditions); });
		}

		void RequestGroupRemove(State& a_state, std::string a_key)
		{
			BeginWrite(a_state);
			auto onRemove = a_state.request.onGroupRemove;
			SKSE::GetTaskInterface()->AddTask([onRemove, key = std::move(a_key)] { onRemove(key); });
		}

		void RequestGroupRestore(State& a_state)
		{
			BeginWrite(a_state);
			auto onRestore = a_state.request.onGroupRestorePresets;
			SKSE::GetTaskInterface()->AddTask([onRestore] { onRestore(); });
		}

		// Opens `a_popup` once the order as dragged is saved, at once when there is nothing to
		// save: its handler's SetOutfits would start the order again from the request.
		void OpenAfterSave(State& a_state, const char* a_popup)
		{
			if (SaveGroupEdits(a_state)) {
				a_state.popupAfterSave = a_popup;
			} else {
				ImGui::OpenPopup(a_popup);
			}
		}

		enum class GroupAction
		{
			kNone,
			kNew,
			kEdit,
			kRemove,
			kRestore,
			kExit
		};

		// New Group..., Edit (greyed with no group selected, saying why) and Exit centred;
		// Restore Presets (?) at the row's right end, greyed while every preset is as installed;
		// Remove at its left end, greyed with no group selected.
		GroupAction DrawGroupButtons(const State& a_state)
		{
			constexpr Strings::Ref kNewGroup{ Text::kNewGroup };

			const auto& request = a_state.request;
			const bool  selected = SelectedGroup(a_state).has_value();
			BeginButtonRow({ { kNewGroup, Theme::HeadingIcon::kPeople }, Strings::Get(Text::kEdit), Strings::Get(Text::kExit) });
			BeginItemDisabled(a_state, !request.onGroupCreate);
			const bool create = Theme::Button(Theme::HeadingIcon::kPeople, kNewGroup);
			EndItemDisabled();
			ImGui::SameLine();
			BeginItemDisabled(a_state, !selected || !request.onGroupEdit);
			const bool edit = ReasonButton(Strings::Get(Text::kEdit), ReasonIf(!selected, Strings::Get(Text::kSelectGroupToEdit)));
			EndItemDisabled();
			ImGui::SameLine();
			const bool exit = Theme::Button(Strings::Get(Text::kExit)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));

			const bool installed = request.groupRestoreChanges.empty();
			BeginItemDisabled(a_state, installed || !request.onGroupRestorePresets);
			bool       helpHovered = false;
			const bool restore = Theme::LineHelpLink(Strings::Get(Text::kRestorePresets), &helpHovered);
			bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			EndItemDisabled();
			if (installed && FocusStandIn("##restoreGroups")) {
				hovered = true;
			}
			// After EndDisabled, so the tooltip is not drawn faded.
			if (installed && hovered) {
				Theme::Tooltip(Strings::Get(Text::kGroupPresetsAsInstalled));
			} else if (helpHovered) {
				DrawHelpTooltip(Strings::Get(Text::kRestoreGroupsHelp));
			}
			BeginItemDisabled(a_state, !selected || !request.onGroupRemove);
			const bool remove = Theme::LeftLineLink(Strings::Get(Text::kRemove));
			EndItemDisabled();

			if (create) {
				return GroupAction::kNew;
			}
			if (edit) {
				return GroupAction::kEdit;
			}
			if (remove) {
				return GroupAction::kRemove;
			}
			if (restore) {
				return GroupAction::kRestore;
			}
			return exit ? GroupAction::kExit : GroupAction::kNone;
		}

		// What a button asks of the page; the popups open once the order as dragged is saved.
		void TakeGroupAction(State& a_state, GroupAction a_action)
		{
			switch (a_action) {
			case GroupAction::kNew:
				QueueMenuSound(kOkSound);
				a_state.groupForm.newName.fill('\0');
				a_state.error.clear();
				a_state.focusNameField = true;
				OpenAfterSave(a_state, kNewGroupPopup);
				break;
			case GroupAction::kEdit:
				QueueMenuSound(kOkSound);
				a_state.groupForm.editKey = a_state.groupForm.selected;
				OpenAfterSave(a_state, kEditGroupPopup);
				break;
			case GroupAction::kRemove:
				QueueMenuSound(kOkSound);
				OpenAfterSave(a_state, kRemoveGroupPopup);
				break;
			case GroupAction::kRestore:
				QueueMenuSound(kOkSound);
				OpenAfterSave(a_state, kRestoreGroupsPopup);
				break;
			case GroupAction::kExit:
				RequestLeave(a_state, { .exit = true });
				break;
			case GroupAction::kNone:
				break;
			}
		}
	}

	std::string GroupNameProblem(const State& a_state, std::string_view a_name, std::string_view a_self)
	{
		if (a_name.empty()) {
			return {};
		}
		for (const auto& group : a_state.request.groups) {
			if (group.key != a_self && ExampleMod::CaseInsensitiveEqual(group.name, a_name)) {
				return Strings::Format(Text::kGroupNameTaken, a_name);
			}
		}
		if (GroupTable::IsReservedName(a_self, a_name)) {
			return Strings::Format(Text::kGroupPresetNameReserved, a_name);
		}
		return {};
	}

	void FillGroupForm(State& a_state, const std::vector<CaptureWindow::GroupInfo>& a_before)
	{
		auto&       form = a_state.groupForm;
		const auto& groups = a_state.request.groups;
		// The order as dragged, by key: kept while the request lists exactly those groups.
		std::vector<std::size_t> kept;
		if (form.order.size() == a_before.size() && a_before.size() == groups.size()) {
			for (const auto before : form.order) {
				const auto found = std::ranges::find(groups, a_before[before].key, &CaptureWindow::GroupInfo::key);
				if (found == groups.end()) {
					break;
				}
				kept.push_back(static_cast<std::size_t>(found - groups.begin()));
			}
		}
		if (kept.size() == groups.size() && !groups.empty()) {
			form.order = std::move(kept);
		} else {
			form.order.resize(groups.size());
			for (std::size_t i = 0; i < groups.size(); ++i) {
				form.order[i] = i;
			}
		}
		if (!SelectedGroup(a_state)) {
			form.selected.clear();
		}
	}

	bool HasGroupEdits(const State& a_state)
	{
		const auto& order = a_state.groupForm.order;
		for (std::size_t i = 0; i < order.size(); ++i) {
			if (order[i] != i) {
				return true;
			}
		}
		return false;
	}

	bool SaveGroupEdits(State& a_state)
	{
		if (!a_state.request.onGroupsOrder || !HasGroupEdits(a_state)) {
			return false;
		}
		std::vector<std::string> keys;
		for (const auto index : a_state.groupForm.order) {
			keys.push_back(a_state.request.groups[index].key);
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		a_state.quietSave = true;
		auto onOrder = a_state.request.onGroupsOrder;
		SKSE::GetTaskInterface()->AddTask([onOrder, keys = std::move(keys)] { onOrder(keys); });
		return true;
	}

	// The list, then New Group... / Edit / Exit with Remove and Restore Presets at the row's ends.
	// A drag moves a group; the order is saved shortly after the last drop, as the page is left,
	// or before a popup opens.
	void DrawGroupsPage(State& a_state)
	{
		if (a_state.popupAfterSave && a_state.status == Status::kEditing) {
			if (a_state.error.empty()) {
				ImGui::OpenPopup(a_state.popupAfterSave);
			}
			a_state.popupAfterSave = nullptr;
		}
		BeginPageDisabled(a_state);
		DrawGroupList(a_state);
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		const auto action = DrawGroupButtons(a_state);
		EndButtonRow();
		EndPageDisabled();
		// While a write runs only Escape gets past BeginDisabled; it does nothing then, as the
		// greyed buttons do nothing.
		if (a_state.status != Status::kEditing) {
			return;
		}

		TakeGroupAction(a_state, action);
		if (DrawNewGroupPopup(a_state)) {
			RequestGroupCreate(a_state);
		}
		if (DrawRemoveGroupPopup(a_state)) {
			RequestGroupRemove(a_state, a_state.groupForm.selected);
		}
		if (DrawRestoreGroupsPopup(a_state)) {
			RequestGroupRestore(a_state);
		}
		if (auto edit = DrawEditGroupPopup(a_state)) {
			RequestGroupEdit(a_state, std::move(*edit));
		}
		if (a_state.page == Page::kGroups && TakeAutosaveDue(a_state)) {
			SaveGroupEdits(a_state);
		}
	}
}
