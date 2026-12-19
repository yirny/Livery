// SPDX-License-Identifier: GPL-3.0-or-later
//
// The capture window's Groups page (docs/npc-groups.md §9; see CaptureWindow.cpp for the window,
// GroupEditor.cpp for its right column, CaptureWindowInternal.h for the state).
//
// FILE MAP
//   Constants - the page's popups and the drag's payload
//   Form      - the page's order, selection and edits from the request, what differs from it,
//               why a name cannot be given
//   List      - the Group List (?) label, then the groups top to bottom, each with why it
//               dresses no one at its right end, greyed; a click selects one, once the edits of
//               the one before are saved; a drag by its grip moves it
//   Popups    - New group (a name, then Create / Cancel), Remove group? (how many NPCs it
//               dresses, what Restore Presets brings back), Restore presets? (what it changes),
//               Clear group outfits? (DrawClearGroupPopup) on the selected group
//   Page      - the list beside the selected group's editor (its Clear Group Outfits, Duplicate
//               and Remove), then New Group... with Restore Presets (?) at the row's right end;
//               the edits saved shortly after the last one, each other write handed to the
//               Request's handler once they are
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
		constexpr const char* kGroupPayload = "LiveryGroup";  // a group dragged by its grip
		constexpr const char* kGroupColorPopup = "Group color";  // the colour picker; its title is not shown

		// --- Form -------------------------------------------------------------

		// The selected group: its index into request.groups, or nullopt for none.
		std::optional<std::size_t> SelectedGroup(const State& a_state)
		{
			const auto& groups = a_state.request.groups;
			const auto  found = std::ranges::find(groups, a_state.groupForm.selected, &CaptureWindow::GroupInfo::key);
			return !a_state.groupForm.selected.empty() && found != groups.end() ? std::optional{ static_cast<std::size_t>(found - groups.begin()) } : std::nullopt;
		}

		// Whether the order as dragged differs from the request's.
		bool OrderChanged(const State& a_state)
		{
			const auto& order = a_state.groupForm.order;
			for (std::size_t i = 0; i < order.size(); ++i) {
				if (order[i] != i) {
					return true;
				}
			}
			return false;
		}

		// Selects the group with `a_key` ("" for none) once the edits of the one selected are
		// saved, at once when there is nothing to save; after a refused write, gives the edits up,
		// but saves an edit made since first (a save still waiting), as RequestLeave does.
		void SelectGroup(State& a_state, std::string a_key)
		{
			auto& form = a_state.groupForm;
			if (!a_state.error.empty() && a_state.autosaveAt <= 0.0) {
				FillGroupForm(a_state, {});
				a_state.error.clear();
			} else if (SaveGroupEdits(a_state)) {
				form.selectAfterSave = std::move(a_key);
				return;
			}
			form.selected = std::move(a_key);
			FillGroupEdits(a_state);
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
			const auto  icon = GroupRowIcon(group.color);
			const bool  clicked = Theme::OutfitRow(group.name.c_str(), group.key == a_state.groupForm.selected,
				{ .trailing = group.unable.empty() ? nullptr : group.unable.c_str(), .trailingDim = true }, Theme::Grip::kEdge, &icon);
			ShowClippedTip();
			if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoPreviewTooltip)) {
				const GroupPayload payload{ .group = index };
				ImGui::SetDragDropPayload(kGroupPayload, &payload, sizeof(payload));
				Theme::OutfitDragGhost(group.name.c_str(), Theme::Grip::kEdge, &icon);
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
				SelectGroup(a_state, form.selected == key ? std::string{} : key);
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

		// The New group popup: the colour and the name, then Create (Enter with a name typed that no
		// group has) / Cancel (Escape). Returns true on Create; the name is GroupForm::newName and
		// the colour GroupForm::newColor. Escape over the colour popup closes that alone.
		bool DrawNewGroupPopup(State& a_state)
		{
			if (!BeginModal(kNewGroupPopup)) {
				return false;
			}
			auto& name = a_state.groupForm.newName;
			ImGui::TextUnformatted(Strings::Get(Text::kNameNewGroup));
			const auto problem = GroupNameProblem(a_state, ExampleMod::TrimWhitespace(name.data()));
			const auto icon = GroupRowIcon(a_state.groupForm.newColor);
			bool       iconClicked = false;
			const bool enter = DrawNameField(a_state, name, nullptr, &iconClicked, Strings::Get(Text::kGroupNameHint), false, problem,
				Strings::Get(Text::kGroupColor), false, &icon);
			BeginButtonRow({ Strings::Get(Text::kCreate), Strings::Get(Text::kCancel) });
			const bool  typed = !Trimmed(name.data()).empty();
			const char* reason = problem.empty() ? nullptr : problem.c_str();
			const bool  create = ReasonButton(Strings::Get(Text::kCreate), typed ? reason : kNeedName) || enter;
			ImGui::SameLine();
			const bool picking = ImGui::IsPopupOpen(kGroupColorPopup);
			const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || (!picking && ImGui::IsKeyPressed(ImGuiKey_Escape, false));
			EndButtonRow();
			if (create || cancel) {
				QueueMenuSound(create ? kOkSound : kCancelSound);
				ImGui::CloseCurrentPopup();
			}
			if (iconClicked) {
				QueueMenuSound(kOkSound);
				OpenGroupColor(a_state, true);
			}
			DrawGroupColorPopup(a_state);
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
			RunLine(Text::kRemoveGroupQuestion, { GroupRun(group.name, group.color) });
			if (group.members > 0) {
				ImGui::TextUnformatted(Strings::Format(group.members == 1 ? Text::kGroupWornByOne : Text::kGroupWornBy, group.members).c_str());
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
		// Contract: the handlers write groups.json first (Duplicate and Remove group-rows.json after
		// it) and change nothing on a refused or failed write (CLAUDE.md §2.1).
		void BeginWrite(State& a_state)
		{
			a_state.status = Status::kSaving;
			a_state.error.clear();
		}

		void RequestGroupCreate(State& a_state)
		{
			BeginWrite(a_state);
			auto onCreate = a_state.request.onGroupCreate;
			SKSE::GetTaskInterface()->AddTask([onCreate, name = Trimmed(a_state.groupForm.newName.data()), color = a_state.groupForm.newColor] { onCreate(name, color); });
		}

		// Hands the selected group and its copy's name (CopyName among the names shown, short
		// enough for a name field; never a preset's as installed) to onGroupDuplicate.
		// Contract: after the page's edits were saved, so the copy is of the group as written.
		void RequestGroupDuplicate(State& a_state)
		{
			const auto selected = SelectedGroup(a_state);
			if (!selected) {
				return;
			}
			const auto& groups = a_state.request.groups;
			const auto  taken = [&groups](const std::string& a_name) {
				return GroupTable::IsReservedName({}, a_name) ||
				       std::ranges::any_of(groups, [&a_name](const CaptureWindow::GroupInfo& a_group) { return ExampleMod::CaseInsensitiveEqual(a_group.name, a_name); });
			};
			auto name = ExampleMod::CopyName(groups[*selected].name, kNameCapacity - 1, Strings::Get(Text::kCopyName), Strings::Get(Text::kCopyNameNumbered), taken);
			BeginWrite(a_state);
			auto onDuplicate = a_state.request.onGroupDuplicate;
			SKSE::GetTaskInterface()->AddTask([onDuplicate, key = groups[*selected].key, name = std::move(name)] { onDuplicate(key, name); });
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

		// Opens `a_popup` once the page's edits are saved, at once when there is nothing to
		// save: its handler's SetOutfits would start them again from the request.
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
			kDuplicate,
			kRemove,
			kClear,
			kRestore,
			kExit
		};

		// Restore Presets (?) at the right end of the button row's line, greyed while every preset
		// is as installed. Returns true when it is clicked.
		// Contract: right after the row's buttons, on their line.
		bool DrawGroupRestoreLink(const State& a_state)
		{
			const auto& request = a_state.request;
			const bool  installed = request.groupRestoreChanges.empty();
			BeginItemDisabled(a_state, installed || !request.onGroupRestorePresets);
			bool       helpHovered = false;
			const bool restore = Theme::LineHelpLink(Theme::LinkIcon::kTurnBack, Strings::Get(Text::kRestorePresets), &helpHovered);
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
			return restore;
		}

		// New Group... centred, Restore Presets (?) at the row's right end (DrawGroupRestoreLink);
		// Escape closes the window.
		GroupAction DrawGroupButtons(const State& a_state)
		{
			constexpr Strings::Ref kNewGroup{ Text::kNewGroup };

			const auto& request = a_state.request;
			BeginButtonRow({ { kNewGroup, Theme::HeadingIcon::kPeople } });
			BeginItemDisabled(a_state, !request.onGroupCreate);
			const bool create = Theme::Button(Theme::HeadingIcon::kPeople, kNewGroup);
			EndItemDisabled();
			const bool exit = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
			const bool restore = DrawGroupRestoreLink(a_state);

			if (create) {
				return GroupAction::kNew;
			}
			if (restore) {
				return GroupAction::kRestore;
			}
			return exit ? GroupAction::kExit : GroupAction::kNone;
		}

		// The editor's Clear Group Outfits, Duplicate or Remove when one was pressed, else the
		// button row's `a_row`.
		GroupAction EditorAction(const GroupEditorResult& a_editor, GroupAction a_row)
		{
			if (a_editor.clear) {
				return GroupAction::kClear;
			}
			if (a_editor.duplicate) {
				return GroupAction::kDuplicate;
			}
			return a_editor.remove ? GroupAction::kRemove : a_row;
		}

		// What a button asks of the page; the popups open once the page's edits are saved.
		void TakeGroupAction(State& a_state, GroupAction a_action)
		{
			switch (a_action) {
			case GroupAction::kNew:
				QueueMenuSound(kOkSound);
				a_state.groupForm.newName.fill('\0');
				a_state.groupForm.newColor = std::string{ OutfitIcons::kDefaultColor };
				a_state.error.clear();
				a_state.focusNameField = true;
				OpenAfterSave(a_state, kNewGroupPopup);
				break;
			case GroupAction::kDuplicate:
				QueueMenuSound(kOkSound);
				if (SaveGroupEdits(a_state)) {
					a_state.groupForm.duplicateAfterSave = true;
				} else {
					RequestGroupDuplicate(a_state);
				}
				break;
			case GroupAction::kRemove:
				QueueMenuSound(kOkSound);
				OpenAfterSave(a_state, kRemoveGroupPopup);
				break;
			case GroupAction::kClear:
				QueueMenuSound(kOkSound);
				OpenAfterSave(a_state, kClearGroupPopup);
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

		// Dress or Set Situations pressed for the selected group: the window goes to `a_page` with
		// that group its target, switching to it first unless it is the target already; the page's
		// edits are saved before either (RequestLeave).
		void GoToGroupPage(State& a_state, Page a_page)
		{
			const auto selected = SelectedGroup(a_state);
			if (!selected) {
				return;
			}
			QueueMenuSound(kOkSound);
			const auto& group = a_state.request.groups[*selected];
			if (a_state.request.groupTarget && a_state.request.targetGroup == group.key) {
				RequestLeave(a_state, { .page = a_page });
			} else {
				RequestLeave(a_state, { .switchTo = CaptureWindow::TargetChoice{ .group = group.key, .name = group.name }, .pageAfterSwitch = a_page });
			}
		}
	}

	void OpenGroupColor(State& a_state, bool a_forNew)
	{
		auto& form = a_state.groupForm;
		form.colorForNew = a_forNew;
		form.colorPick = a_forNew ? form.newColor : form.color;
		form.colorHover.clear();
		ImGui::OpenPopup("Group color");
	}

	// The colour popup: the figures in the colour under the mouse last frame (the choice when none
	// was), then the outfit colours, then OK / Cancel. OK keeps the choice; a change in the editor
	// is saved as any edit is. Hover writes nothing. Escape closes this popup alone.
	void DrawGroupColorPopup(State& a_state)
	{
		constexpr int   kColumns = 10;
		constexpr float kTileGap = 2.0f;             // pixels at 1080p, as Choose icon's colours
		constexpr float kSwatchHeightRatio = 0.75f;  // of the frame height
		static_assert(OutfitIcons::kColors.size() % kColumns == 0);

		if (!BeginModal("Group color")) {
			return;
		}
		auto&       form = a_state.groupForm;
		const float gap = kTileGap * Theme::Scale();
		const float width = static_cast<float>(kColumns) * Theme::IconTileSide() + static_cast<float>(kColumns - 1) * gap;
		const auto  preview = GroupRowIcon(form.colorHover.empty() ? form.colorPick : form.colorHover);
		const float field = Theme::IconFieldWidth();
		const float left = ImGui::GetCursorPosX();
		ImGui::SetCursorPosX(left + (std::max)(0.0f, (width - field) * 0.5f));
		Theme::IconField("##groupColor", preview, false);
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
				form.colorPick = std::string{ color.key };
			}
			if (ImGui::IsItemHovered()) {
				form.colorHover = std::string{ color.key };
				Theme::Tooltip(Strings::Get(color.name));
			}
			ImGui::PopID();
		}

		BeginButtonRow({ Strings::Get(Text::kOk), Strings::Get(Text::kCancel) });
		const bool ok = Theme::Button(Strings::Get(Text::kOk));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (ok) {
			std::string& kept = form.colorForNew ? form.newColor : form.color;
			const bool   changed = kept != form.colorPick;
			kept = form.colorPick;
			if (changed && !form.colorForNew) {
				ScheduleAutosave(a_state);
			}
		}
		if (ok || cancel) {
			QueueMenuSound(ok ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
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
		const auto selected = SelectedGroup(a_state);
		if (!selected) {
			form.selected.clear();
			FillGroupEdits(a_state);
			return;
		}
		// The editor's edits: kept while the request has the selected group as `a_before` had it.
		const auto& group = groups[*selected];
		const auto  before = std::ranges::find(a_before, group.key, &CaptureWindow::GroupInfo::key);
		if (before == a_before.end() || before->name != group.name || before->color != group.color || before->conditions != group.conditions) {
			FillGroupEdits(a_state);
		}
	}

	// Contract: the handler writes groups.json first, the name, the conditions and the order in
	// one write, and changes nothing on a refused or failed one (CLAUDE.md §2.1).
	bool SaveGroupEdits(State& a_state)
	{
		if (!a_state.request.onGroupsSave) {
			return false;
		}
		SettleGroupName(a_state);
		auto                     edit = GroupEditOf(a_state);
		std::vector<std::string> keys;
		if (OrderChanged(a_state)) {
			for (const auto index : a_state.groupForm.order) {
				keys.push_back(a_state.request.groups[index].key);
			}
		}
		if (!edit && keys.empty()) {
			return false;
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.autosaveAt = 0.0;
		a_state.quietSave = true;
		auto onSave = a_state.request.onGroupsSave;
		SKSE::GetTaskInterface()->AddTask([onSave, edit = std::move(edit), keys = std::move(keys)] { onSave(edit, keys); });
		return true;
	}

	// The Group List on the left, the selected group's editor on the right (DrawGroupEditor), then
	// New Group... with Restore Presets (?) at the row's right end. A drag
	// moves a group and the editor edits the selected one; both are saved shortly after the last
	// edit, as another group is selected, as the page is left, or before a popup opens. No save
	// is made while the name is typed or cannot be kept.
	void DrawGroupsPage(State& a_state)
	{
		auto& form = a_state.groupForm;
		if (a_state.popupAfterSave && a_state.status == Status::kEditing) {
			if (a_state.error.empty()) {
				ImGui::OpenPopup(a_state.popupAfterSave);
			}
			a_state.popupAfterSave = nullptr;
		}
		if (form.selectAfterSave && a_state.status == Status::kEditing) {
			if (a_state.error.empty()) {
				form.selected = std::move(*form.selectAfterSave);
				FillGroupEdits(a_state);
			}
			form.selectAfterSave.reset();
		}
		if (form.duplicateAfterSave && a_state.status == Status::kEditing) {
			form.duplicateAfterSave = false;
			if (a_state.error.empty()) {
				RequestGroupDuplicate(a_state);
			}
		}
		BeginPageDisabled(a_state);
		GroupEditorResult editor;
		if (BeginColumns("groups", 2, GroupListWidth())) {
			NextColumn();
			DrawGroupList(a_state);
			NextColumn();
			ResetCellBaseline();
			editor = DrawGroupEditor(a_state);
			EndColumns();
		}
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

		// Outside the columns: the picker and the colour popup open and are drawn in the page's own
		// ID scope.
		if (DrawGroupPicker(a_state, editor.addForm) || editor.changed) {
			ScheduleAutosave(a_state);
		}
		if (editor.color) {
			QueueMenuSound(kOkSound);
			OpenGroupColor(a_state, false);
		}
		if (editor.go) {
			GoToGroupPage(a_state, *editor.go);
			return;
		}
		TakeGroupAction(a_state, EditorAction(editor, action));
		if (DrawNewGroupPopup(a_state)) {
			RequestGroupCreate(a_state);
		}
		if (DrawRemoveGroupPopup(a_state)) {
			RequestGroupRemove(a_state, a_state.groupForm.selected);
		}
		if (DrawRestoreGroupsPopup(a_state)) {
			RequestGroupRestore(a_state);
		}
		if (const auto selected = SelectedGroup(a_state); selected && DrawClearGroupPopup(a_state.request.groups[*selected].name, a_state.request.groups[*selected].color)) {
			RequestClearGroup(a_state, a_state.groupForm.selected);
		}
		if (a_state.page == Page::kGroups && !editor.holdsSave && TakeAutosaveDue(a_state)) {
			SaveGroupEdits(a_state);
		}
		// The New group popup draws the colour popup itself, nested in it.
		if (!ImGui::IsPopupOpen(kNewGroupPopup)) {
			DrawGroupColorPopup(a_state);
		}
	}
}
