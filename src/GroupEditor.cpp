// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Groups page's Edit group popup (docs/npc-groups.md §9; see GroupPages.cpp for the page,
// CaptureWindowInternal.h for the state): a group's name and its conditions on who an NPC is
// (GroupRules), drawn with the condition editor's parts (ConditionParts.cpp), and the Add faction
// and Add race pickers (FormPicker.cpp).
//
// FILE MAP
//   Constants - the pickers' popups
//   Kinds     - each kind's name, help and first words; the operators; a row's width
//   Labels    - a form's label and tip from the request's choices
//   Rows      - a condition's box: its kind's name with (?) and Remove, a line that reads as a
//               sentence (the subject, an operator dropdown, Sex's values), the factions or races
//               listed under it with a × each, then Add Faction... or Add Race...
//   Editor    - the conditions in their boxes, then Add Condition... (Sex and Race once each)
//   Pickers   - Add faction / Add race over the request's choices of that kind
//   Popup     - Edit {name}: its edits filled as it appears, the name, the conditions in an area
//               that scrolls, Done (Escape); the edit handed back when anything changed
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "Utils.h"
#include "sarrai/Theme.h"

#include <imgui.h>
#include <imgui_internal.h>  // GetCurrentWindow

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace CaptureWindow::Internal
{
	namespace
	{
		using GroupRules::Kind;

		// --- Constants --------------------------------------------------------

		constexpr const char* kAddFactionPopup = "Add faction";
		constexpr const char* kAddRacePopup = "Add race";

		// --- Kinds ------------------------------------------------------------

		// A kind as the editor words it: its name, its help on the (?) (none for one the name
		// says enough of), the words its row starts with.
		struct KindText
		{
			Kind                kind;
			Text                label;
			std::optional<Text> tip;
			Text                subject;
		};

		// In Add Condition...'s order.
		constexpr std::array<KindText, 3> kKinds{ {
			{ Kind::kFaction, Text::kKindFaction, Text::kTipFaction, Text::kSubjectNpc },
			{ Kind::kSex, Text::kKindSex, std::nullopt, Text::kSubjectNpc },
			{ Kind::kRace, Text::kKindRace, std::nullopt, Text::kSubjectRace },
		} };

		const KindText& TextOf(Kind a_kind)
		{
			return *std::ranges::find(kKinds, a_kind, &KindText::kind);
		}

		// Sex's values as a values dropdown offers them.
		std::array<ValueOption, 2> SexOptions()
		{
			return { { { .label = Strings::Get(Text::kValueMale), .bit = GroupRules::kMale },
				{ .label = Strings::Get(Text::kValueFemale), .bit = GroupRules::kFemale } } };
		}

		// The operator a row reads with: a Faction row "is in" / "is not in", or "is in any of" /
		// "is in none of" with several listed; a Sex or Race row "is" / "is not", or "is any of" /
		// "is none of".
		Text OperatorText(Kind a_kind, bool a_several, bool a_negated)
		{
			if (a_kind == Kind::kFaction) {
				if (a_several) {
					return a_negated ? Text::kOperatorInNoneOf : Text::kOperatorInAnyOf;
				}
				return a_negated ? Text::kOperatorNotIn : Text::kOperatorIn;
			}
			if (a_several) {
				return a_negated ? Text::kOperatorIsNoneOf : Text::kOperatorIsAnyOf;
			}
			return a_negated ? Text::kOperatorIsNot : Text::kOperatorIs;
		}

		// The row's operator as it stands, or negated.
		const char* OperatorLabel(const GroupRules::Row& a_row, bool a_negated)
		{
			const auto count = a_row.kind == Kind::kSex ? static_cast<std::size_t>(std::popcount(a_row.values)) : a_row.forms.size();
			return Strings::Get(OperatorText(a_row.kind, count > 1, a_negated));
		}

		// A row's operator dropdown is as wide as its widest wording, so a second value never
		// widens it.
		float OperatorWidth(Kind a_kind)
		{
			return WidestDropdown({ Strings::Get(OperatorText(a_kind, false, false)), Strings::Get(OperatorText(a_kind, false, true)),
				Strings::Get(OperatorText(a_kind, true, false)), Strings::Get(OperatorText(a_kind, true, true)) });
		}

		// How wide a row's line is with every value on it: the subject, the operator, Sex's values.
		// A Faction or Race row lists its forms under it.
		float RowWidth(Kind a_kind)
		{
			const float gap = ImGui::GetStyle().ItemSpacing.x;
			float       width = ImGui::CalcTextSize(Strings::Get(TextOf(a_kind).subject)).x + gap + OperatorWidth(a_kind);
			if (a_kind == Kind::kSex) {
				width += gap + ValuesDropdownWidth(SexOptions()).most;
			}
			return width;
		}

		// --- Labels -----------------------------------------------------------

		const std::vector<CaptureWindow::GroupFormChoice>& ChoicesOf(const State& a_state, Kind a_kind)
		{
			return a_kind == Kind::kRace ? a_state.request.groupRaces : a_state.request.groupFactions;
		}

		// The choice of `a_kind` that names `a_form`, or nullptr.
		const CaptureWindow::GroupFormChoice* ChoiceOf(const State& a_state, Kind a_kind, const GroupRules::Form& a_form)
		{
			const auto& choices = ChoicesOf(a_state, a_kind);
			const auto  found = std::ranges::find(choices, a_form, &CaptureWindow::GroupFormChoice::form);
			return found != choices.end() ? &*found : nullptr;
		}

		// What `a_form` shows: its choice's label, else its name as groups.json keeps it, else its
		// plugin and FormID.
		std::string LabelOf(const State& a_state, Kind a_kind, const GroupRules::Form& a_form)
		{
			if (const auto* choice = ChoiceOf(a_state, a_kind, a_form)) {
				return choice->label;
			}
			return a_form.ref.name.empty() ? std::format("{} {:06X}", a_form.ref.plugin, a_form.ref.localID) : a_form.ref.name;
		}

		// --- Rows -------------------------------------------------------------

		enum class ConditionEdit
		{
			kNone,
			kChanged,
			kRemove,
			kAddForm  // a Faction or Race row's Add link pressed
		};

		// Whether `a_width` more fits on the line just laid out, before `a_right`.
		bool FitsOnLine(float a_width, float a_right)
		{
			return ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + a_width <= a_right;
		}

		// The hover of a form's row: over its ×, what the × removes; over the rest, that its plugin
		// is not loaded, or its choice's tip.
		void ShowFormTip(const State& a_state, Kind a_kind, const GroupRules::Form& a_form, Theme::RemovableRowPart a_hovered)
		{
			if (a_hovered == Theme::RemovableRowPart::kRemove) {
				Theme::Tooltip(Strings::Get(a_kind == Kind::kRace ? Text::kRemoveThisRace : Text::kRemoveThisFaction));
			} else if (a_hovered == Theme::RemovableRowPart::kRow) {
				if (a_form.formID == 0) {
					Theme::Tooltip(Strings::Format(Text::kPluginNotLoaded, a_form.ref.plugin).c_str());
				} else if (const auto* choice = ChoiceOf(a_state, a_kind, a_form)) {
					Theme::Tooltip(choice->tip.c_str());
				}
			}
		}

		// A Faction or Race row's forms as a list inside its box, a row each with a × at its right
		// end (Theme::RemovableRow), one whose plugin is not loaded greyed; no list while it has
		// none. Then Add Faction... or Add Race.... Returns true when one was removed; sets `a_add`
		// when the Add link was pressed.
		bool DrawFormList(const State& a_state, GroupCondition& a_condition, bool& a_add)
		{
			auto&                      forms = a_condition.row.forms;
			std::optional<std::size_t> removed;
			if (!forms.empty()) {
				if (BeginFormList(forms.size())) {
					for (std::size_t i = 0; i < forms.size(); ++i) {
						auto hovered = Theme::RemovableRowPart::kNone;
						ImGui::PushID(static_cast<int>(i));
						if (Theme::RemovableRow(a_condition.labels[i].c_str(), { .greyed = forms[i].formID == 0 }, &hovered)) {
							removed = i;
						}
						ImGui::PopID();
						ShowFormTip(a_state, a_condition.row.kind, forms[i], hovered);
					}
				}
				EndFormList();
			}
			if (removed) {
				forms.erase(forms.begin() + static_cast<std::ptrdiff_t>(*removed));
				a_condition.labels.erase(a_condition.labels.begin() + static_cast<std::ptrdiff_t>(*removed));
			}
			a_add = Theme::LabelLink(Strings::Get(a_condition.row.kind == Kind::kRace ? Text::kAddRace : Text::kAddFaction), Theme::LinkLine::kNextLeft);
			return removed.has_value();
		}

		// One condition: its heading (the kind's name, its help on the (?), a Remove link at the
		// line's right end, `a_lineRight`), then its line: the subject, the operator and a Sex
		// row's values, which go under the line when they do not fit it; a Faction or Race row
		// lists its forms under the line (DrawFormList).
		ConditionEdit DrawConditionRow(const State& a_state, GroupCondition& a_condition, float a_lineRight)
		{
			constexpr float kListIndent = 16.0f;  // pixels at 1080p, what sits under the line in from its left

			auto&       row = a_condition.row;
			const auto& text = TextOf(row.kind);
			Theme::LabelText(Strings::Get(text.label), Theme::HeadingIcon::kNone, false);  // the box sets the conditions apart
			if (text.tip && Theme::LabelHelpMark()) {
				Theme::Tooltip(Strings::Get(*text.tip));
			}
			const bool removed = Theme::LabelLineLink(Strings::Get(Text::kRemove));  // a word, not a ×, apart from the forms' ×s under it

			AlignTextToField();
			ImGui::TextUnformatted(Strings::Get(text.subject));
			ImGui::SameLine();
			bool        ignored = false;
			bool        changed = DrawNegationDropdown("##operator", OperatorLabel(row, false), OperatorLabel(row, true), OperatorWidth(row.kind), row.negated, ignored);
			const float indent = kListIndent * Theme::Scale();
			bool        addForm = false;
			if (row.kind == Kind::kSex) {
				const auto options = SexOptions();
				const auto width = ValuesDropdownWidth(options);
				const bool under = !FitsOnLine(width.least, a_lineRight);
				if (under) {
					ImGui::Indent(indent);
				} else {
					ImGui::SameLine();
				}
				changed = DrawValuesDropdown(options, row.values, (std::min)(width.most, a_lineRight - ImGui::GetCursorScreenPos().x)) || changed;
				if (under) {
					ImGui::Unindent(indent);
				}
			} else {
				ImGui::Indent(indent);
				changed = DrawFormList(a_state, a_condition, addForm) || changed;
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

		// --- Editor -----------------------------------------------------------

		// Add Condition...: a dropdown of the kinds in kKinds' order, closed by a choice; returns
		// the one chosen. Sex and Race are greyed once a condition has them, as a group has one of
		// each at most (GroupRules::ParseRows). As wide as its widest kind needs.
		std::optional<Kind> DrawAddCondition(const std::vector<GroupCondition>& a_conditions)
		{
			const char*             label = Strings::Get(Text::kAddCondition);
			const Theme::FieldStyle style{ .icon = Theme::FieldIcon::kAdd, .previewIsHint = true };
			float                   width = Theme::DropdownWidth(label, style);
			for (const auto& text : kKinds) {
				width = (std::max)(width, Theme::DropdownWidth(Strings::Get(text.label), style));
			}
			ImGui::SetNextItemWidth(width);
			const bool          open = Theme::BeginCombo("##addCondition", ImGuiComboFlags_HeightLargest, style);
			std::optional<Kind> added;
			if (open) {
				for (const auto& text : kKinds) {
					const bool held = text.kind != Kind::kFaction && std::ranges::any_of(a_conditions, [&text](const GroupCondition& a_condition) {
						return a_condition.row.kind == text.kind;
					});
					bool       chosen = false;
					ImGui::BeginDisabled(held);
					if (Theme::DropdownRow(Strings::Get(text.label), &chosen, false)) {
						added = text.kind;
						ImGui::CloseCurrentPopup();
					}
					const bool hovered = held && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
					ImGui::EndDisabled();
					// After EndDisabled, so the tooltip is not drawn faded.
					if (hovered) {
						Theme::Tooltip(Strings::Get(Text::kAlreadyListed));
					}
				}
			}
			Theme::EndCombo(open, label, style);
			return added;
		}

		// The conditions as edited, each in a box of a 1px rule-coloured line with round corners
		// (DrawConditionRow), then Add Condition.... Sets `a_addForm` and GroupForm::pickerRow when
		// a Faction or Race row's Add link was pressed, or such a row was just added: its picker
		// opens.
		void DrawConditionEditor(State& a_state, bool& a_addForm)
		{
			auto&                      form = a_state.groupForm;
			const float                boxRight = std::round(ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x);
			bool                       changed = false;
			std::optional<std::size_t> removed;
			for (std::size_t i = 0; i < form.conditions.size(); ++i) {
				const auto box = BeginConditionBox(boxRight);
				ImGui::PushID(static_cast<int>(i));
				const auto edit = DrawConditionRow(a_state, form.conditions[i], boxRight - box.padding.x);
				ImGui::PopID();
				EndConditionBox(box);
				if (edit == ConditionEdit::kAddForm) {
					form.pickerRow = static_cast<int>(i);
					a_addForm = true;
					continue;
				}
				changed = changed || edit != ConditionEdit::kNone;
				if (edit == ConditionEdit::kRemove) {
					removed = i;
				}
			}
			if (removed) {
				form.conditions.erase(form.conditions.begin() + static_cast<std::ptrdiff_t>(*removed));
			}
			if (const auto kind = DrawAddCondition(form.conditions)) {
				form.conditions.push_back({ .row = { .kind = *kind } });
				changed = true;
				// A Faction or Race row starts empty, so its Add link is pressed for the user.
				if (*kind != Kind::kSex) {
					form.pickerRow = static_cast<int>(form.conditions.size() - 1);
					a_addForm = true;
				}
			}
			if (changed) {
				QueueMenuSound(kFocusSound);
			}
		}

		// --- Pickers ----------------------------------------------------------

		// The Faction or Race condition GroupForm::pickerRow names, or nullptr.
		GroupCondition* PickerCondition(State& a_state)
		{
			auto& form = a_state.groupForm;
			if (form.pickerRow < 0 || static_cast<std::size_t>(form.pickerRow) >= form.conditions.size()) {
				return nullptr;
			}
			auto& condition = form.conditions[static_cast<std::size_t>(form.pickerRow)];
			return condition.row.kind == Kind::kSex ? nullptr : &condition;
		}

		const char* PickerPopupOf(Kind a_kind)
		{
			return a_kind == Kind::kRace ? kAddRacePopup : kAddFactionPopup;
		}

		// The Add faction or Add race popup's entries (FormPickerSource): the choices of the
		// condition's kind that are offered (GroupForm::pickerEntries); one the condition lists
		// already is held, those ticked in GroupForm::picks. A hover gives the choice's tip. The
		// factions the window's NPC is in come first in the request, and are listed first.
		class ChoiceSource final : public FormPickerSource
		{
		public:
			ChoiceSource(State& a_state, Kind a_kind) :
				state(a_state), choices(ChoicesOf(a_state, a_kind))
			{}

			std::size_t Count() const override { return state.groupForm.pickerEntries.size(); }

			std::string_view Name(std::size_t a_entry) const override { return ChoiceAt(a_entry).label; }

			PickerRow Row(std::size_t a_entry) const override
			{
				const auto& choice = ChoiceAt(a_entry);
				const auto* condition = PickerCondition(state);
				const auto& picks = state.groupForm.picks;
				return { .name = choice.label.c_str(),
					.held = condition && std::ranges::find(condition->row.forms, choice.form) != condition->row.forms.end(),
					.ticked = std::ranges::find(picks, state.groupForm.pickerEntries[a_entry]) != picks.end() };
			}

			std::string Tip(std::size_t a_entry) const override { return ChoiceAt(a_entry).tip; }

			void Toggle(std::size_t a_entry, bool a_ticked) override
			{
				auto&      picks = state.groupForm.picks;
				const auto choice = state.groupForm.pickerEntries[a_entry];
				if (a_ticked) {
					picks.push_back(choice);
				} else {
					std::erase(picks, choice);
				}
			}

			std::size_t Picked() const override { return state.groupForm.picks.size(); }

			void ClearPicks() override { state.groupForm.picks.clear(); }

			bool ListedFirst(std::size_t a_entry) const override { return ChoiceAt(a_entry).npc; }

			int Section(std::size_t a_entry) const override { return ChoiceAt(a_entry).section; }

		private:
			const CaptureWindow::GroupFormChoice& ChoiceAt(std::size_t a_entry) const { return choices[state.groupForm.pickerEntries[a_entry]]; }

			State&                                             state;
			const std::vector<CaptureWindow::GroupFormChoice>& choices;
		};

		// Opens the picker of the condition GroupForm::pickerRow names, over the offered choices
		// of its kind, with nothing typed or ticked.
		// Contract: inside the Edit group popup, where the picker is drawn (DrawPicker).
		void OpenPicker(State& a_state)
		{
			const auto* condition = PickerCondition(a_state);
			if (!condition) {
				return;
			}
			auto&       form = a_state.groupForm;
			const auto  kind = condition->row.kind;
			const auto& choices = ChoicesOf(a_state, kind);
			form.pickerEntries.clear();
			for (std::size_t i = 0; i < choices.size(); ++i) {
				if (choices[i].offered) {
					form.pickerEntries.push_back(i);
				}
			}
			form.picks.clear();
			OpenFormPicker(a_state, form.picker, ChoiceSource(a_state, kind), PickerPopupOf(kind));
		}

		// The picker over the condition GroupForm::pickerRow names (DrawFormPicker). On Add the
		// choices ticked join its forms, in the order they were ticked, each once.
		void DrawPicker(State& a_state)
		{
			auto* condition = PickerCondition(a_state);
			if (!condition || !ImGui::IsPopupOpen(PickerPopupOf(condition->row.kind))) {
				return;
			}
			const auto            kind = condition->row.kind;
			const bool            race = kind == Kind::kRace;
			ChoiceSource          source(a_state, kind);
			const FormPickerTexts texts{ .popup = PickerPopupOf(kind),
				.lead = Strings::Get(race ? Text::kAddRaceLead : Text::kAddFactionLead),
				.oneSelected = race ? Text::kOneRaceSelected : Text::kOneFactionSelected,
				.selected = race ? Text::kRacesSelected : Text::kFactionsSelected,
				.more = Text::kMoreSpells,
				.needPick = race ? Text::kSelectRace : Text::kSelectFaction };
			if (!DrawFormPicker(a_state, a_state.groupForm.picker, source, texts)) {
				return;
			}
			const auto& choices = ChoicesOf(a_state, kind);
			auto&       forms = condition->row.forms;
			for (const auto pick : std::exchange(a_state.groupForm.picks, {})) {
				const auto& choice = choices[pick];
				if (std::ranges::find(forms, choice.form) == forms.end()) {
					forms.push_back(choice.form);
					condition->labels.push_back(choice.label);
				}
			}
		}

		// --- Popup ------------------------------------------------------------

		// The group the popup edits (GroupForm::editKey), or nullptr when it is gone.
		const CaptureWindow::GroupInfo* EditedGroup(const State& a_state)
		{
			const auto& groups = a_state.request.groups;
			const auto  found = std::ranges::find(groups, a_state.groupForm.editKey, &CaptureWindow::GroupInfo::key);
			return found != groups.end() ? &*found : nullptr;
		}

		// The edits from `a_group` as it is, each form labelled (LabelOf); the popup's place, the
		// room under its scroll area and the picker's condition forgotten.
		void FillEdits(State& a_state, const CaptureWindow::GroupInfo& a_group)
		{
			auto& form = a_state.groupForm;
			form.editName.fill('\0');
			std::strncpy(form.editName.data(), a_group.name.c_str(), kNameCapacity - 1);
			form.conditions.clear();
			for (const auto& row : a_group.conditions) {
				GroupCondition condition{ .row = row };
				for (const auto& item : row.forms) {
					condition.labels.push_back(LabelOf(a_state, row.kind, item));
				}
				form.conditions.push_back(std::move(condition));
			}
			form.editPopupAbove = false;
			form.editCentred = true;
			form.editBelow = 0.0f;
			form.pickerRow = -1;
		}

		// Why the trimmed name `a_name` cannot be kept for `a_group`, or empty (GroupNameProblem):
		// its own name, ASCII case ignored, always can, so a name the file holds stays.
		std::string NameProblem(const State& a_state, const CaptureWindow::GroupInfo& a_group, const std::string& a_name)
		{
			return ExampleMod::CaseInsensitiveEqual(a_name, a_group.name) ? std::string{} : GroupNameProblem(a_state, a_name, a_group.key);
		}

		// What closing the popup saves: the name as typed, or the group's own while that cannot be
		// given, and the conditions when they changed; nullopt when neither changed.
		std::optional<GroupEdit> EditOf(const State& a_state, const CaptureWindow::GroupInfo& a_group)
		{
			auto name = Trimmed(a_state.groupForm.editName.data());
			if (name.empty() || !NameProblem(a_state, a_group, name).empty()) {
				name = a_group.name;
			}
			std::vector<GroupRules::Row> rows;
			for (const auto& condition : a_state.groupForm.conditions) {
				rows.push_back(condition.row);
			}
			const bool ruled = rows != a_group.conditions;
			if (name == a_group.name && !ruled) {
				return std::nullopt;
			}
			return GroupEdit{ .key = a_group.key, .name = std::move(name), .conditions = ruled ? std::optional{ std::move(rows) } : std::nullopt };
		}

		// `Name` over the name's field, red with the reason under it while the name typed cannot
		// be kept. Returns that reason, or empty.
		std::string DrawGroupNameField(State& a_state, const CaptureWindow::GroupInfo& a_group)
		{
			auto& name = a_state.groupForm.editName;
			Theme::LabelText(Strings::Get(Text::kNameLabel));
			ImGui::SetNextItemWidth(-FLT_MIN);
			auto                    problem = NameProblem(a_state, a_group, Trimmed(name.data()));
			const Theme::FieldStyle style{ .look = problem.empty() ? Theme::FieldLook::kNormal : Theme::FieldLook::kError };
			Theme::InputText("##name", name.data(), name.size(), ImGuiInputTextFlags_None, kNeedName, style);
			if (!problem.empty()) {
				DrawError(problem);
			}
			return problem;
		}

		// The popup's content width: the widest line a condition can have in its box, and no less
		// than a width of its own, which a list's labels and the name take.
		float EditorWidth()
		{
			constexpr float kLeastInFonts = 22.0f;  // the least content width, in font sizes

			float widest = 0.0f;
			for (const auto& text : kKinds) {
				widest = (std::max)(widest, RowWidth(text.kind));
			}
			return (std::max)(ConditionBoxWidth(widest), ImGui::GetFontSize() * kLeastInFonts);
		}
	}

	// `Edit` and the group's name as its heading; its name, then `Conditions` (?) over the
	// conditions (DrawConditionEditor) in an area that scrolls to keep the popup within
	// kMaxWindowHeightRatio of the screen; then Done, greyed while the name cannot be kept.
	// Escape is Done unless it closed a dropdown or a popup over it, and keeps the group's own
	// name when the one typed cannot be. Centred as its height changes until dragged.
	std::optional<GroupEdit> DrawEditGroupPopup(State& a_state)
	{
		if (!ImGui::IsPopupOpen(kEditGroupPopup)) {
			return std::nullopt;
		}
		auto&       form = a_state.groupForm;
		const float windowWidth = EditorWidth() + ImGui::GetStyle().WindowPadding.x * 2.0f;
		ImGui::SetNextWindowSizeConstraints(ImVec2(windowWidth, 0.0f), ImVec2(windowWidth, FLT_MAX));
		if (!BeginModal(kEditGroupPopup, &form.editCentred)) {
			return std::nullopt;
		}
		const auto* group = EditedGroup(a_state);
		if (!group) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return std::nullopt;
		}
		if (ImGui::IsWindowAppearing()) {
			FillEdits(a_state, *group);
			// Contract: as the Edit situation popup's: the scroll area learns its height a frame
			// after it is made, so the popup stays hidden one frame more than ImGui's own, or its
			// first opening is centred too short.
			ImGui::GetCurrentWindow()->HiddenFramesCannotSkipItems = 2;
		}
		// Before anything is drawn: a dropdown that Escape closed is gone by now.
		const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !form.editPopupAbove && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);

		Theme::HeadingRunText(RunsOf(Text::kEditHeading, { { .text = group->name.c_str(), .icon = Theme::HeadingIcon::kPeople } }).Parts());
		const auto problem = DrawGroupNameField(a_state, *group);
		Theme::LabelText(Strings::Get(Text::kConditions));
		if (Theme::LabelHelpMark()) {
			DrawHelpTooltip(Strings::Get(Text::kGroupConditionsHelp));
		}
		bool        addForm = false;
		const float top = ImGui::GetCursorScreenPos().y - ImGui::GetWindowPos().y;
		const float cap = ImGui::GetIO().DisplaySize.y * kMaxWindowHeightRatio - top - form.editBelow;
		if (Theme::BeginScrollArea("conditions", (std::max)(ImGui::GetFrameHeight(), cap))) {
			DrawConditionEditor(a_state, addForm);
		}
		Theme::EndScrollArea();
		const float areaBottom = ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y;
		if (addForm) {
			QueueMenuSound(kOkSound);
			OpenPicker(a_state);
		}
		DrawPicker(a_state);

		BeginButtonRow({ Strings::Get(Text::kDone) });
		const bool  named = !Trimmed(form.editName.data()).empty();
		const char* reason = !named ? Strings::Get(Text::kNeedName) : (problem.empty() ? nullptr : problem.c_str());
		const bool  done = ReasonButton(Strings::Get(Text::kDone), reason);
		EndButtonRow();
		std::optional<GroupEdit> edit;
		if (done || escape) {
			QueueMenuSound(done ? kOkSound : kCancelSound);
			edit = EditOf(a_state, *group);
			ImGui::CloseCurrentPopup();
		}
		form.editPopupAbove = ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		// The popup fits its content: its bottom is the content's and the padding under it.
		form.editBelow = ImGui::GetCurrentWindow()->DC.CursorMaxPos.y + ImGui::GetStyle().WindowPadding.y - areaBottom;
		ImGui::EndPopup();
		return edit;
	}
}
