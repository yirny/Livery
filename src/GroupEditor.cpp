// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Groups page's group editor, its right column (docs/npc-groups.md §9; see GroupPages.cpp for
// the page, CaptureWindowInternal.h for the state): the selected group's name and its conditions
// on who an NPC is (GroupRules), drawn with the condition editor's parts (ConditionParts.cpp), and
// the Add faction and Add race pickers (FormPicker.cpp).
//
// FILE MAP
//   Constants - the pickers' popups
//   Kinds     - each kind's name, help and first words; the operators
//   Labels    - a form's label and tip from the request's choices
//   Applies   - the conditions as one sentence
//   Rows      - a condition's box: its kind's name with (?), a warning while nothing is selected,
//               and Remove, a line that reads as a sentence (the subject, an operator dropdown,
//               Sex's values or Level's range), the factions or races listed under it with a ×
//               each, then Add Faction... or Add Race...
//   Editor    - the conditions in their boxes, then Add Condition... (Sex, Race and Level once
//               each; a Faction or Race condition joins once its picker adds to it)
//   Pickers   - Add faction / Add race over the request's choices of that kind
//   Edits     - the selected group's edits: filled from the request, what of them is to save, a
//               name that cannot be kept
//   Column    - the name, the Applies text, the conditions in an area that scrolls, Clear Group
//               Outfits, Dress and Set Situations with Duplicate and Remove at the line's ends; a
//               hint with no group selected
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "Utils.h"
#include "sarrai/Theme.h"

#include <imgui.h>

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
		// Clear Group Outfits' line sits this much closer to the conditions above it and to Dress
		// and Set Situations below it than the item spacing and ButtonRowGap would put it.
		constexpr float kClearLineTrim = 4.0f;  // pixels at 1080p, each side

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
		constexpr std::array<KindText, 4> kKinds{ {
			{ Kind::kFaction, Text::kKindFaction, Text::kTipFaction, Text::kSubjectNpc },
			{ Kind::kSex, Text::kKindSex, std::nullopt, Text::kSubjectNpc },
			{ Kind::kRace, Text::kKindRace, std::nullopt, Text::kSubjectRace },
			{ Kind::kLevel, Text::kKindLevel, Text::kTipLevel, Text::kSubjectLevel },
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
		// "is none of"; a Level row "between" / "not between".
		Text OperatorText(Kind a_kind, bool a_several, bool a_negated)
		{
			if (a_kind == Kind::kLevel) {
				return a_negated ? Text::kOperatorNotBetween : Text::kOperatorBetween;
			}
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

		// --- Applies ----------------------------------------------------------

		// The condition's clause in the Applies text: "in Guards or Stormcloaks", "not in
		// Thalmor", "female", "Nord or Imperial", "level 10 to 30", "below level 10"; "Faction
		// (nothing selected)" for one GroupRules leaves out.
		std::string ClauseOf(const GroupCondition& a_condition)
		{
			const auto& row = a_condition.row;
			if (GroupRules::NothingSelected(row)) {
				return Strings::Format(Text::kNothingSelected, Strings::Get(TextOf(row.kind).label));
			}
			switch (row.kind) {
			case Kind::kFaction:
				return Strings::Format(row.negated ? Text::kGroupClauseNotFaction : Text::kGroupClauseFaction, SituationRules::JoinWithOr(a_condition.labels));
			case Kind::kRace:
				return Strings::Format(row.negated ? Text::kGroupClauseNotRace : Text::kGroupClauseRace, SituationRules::JoinWithOr(a_condition.labels));
			case Kind::kSex:
				{
					std::vector<std::string> sexes;
					for (const auto& [bit, phrase] : { std::pair{ GroupRules::kMale, Text::kPhraseMale }, std::pair{ GroupRules::kFemale, Text::kPhraseFemale } }) {
						if (row.values & bit) {
							sexes.emplace_back(Strings::Get(phrase));
						}
					}
					return Strings::Format(row.negated ? Text::kGroupClauseNotSex : Text::kGroupClauseSex, SituationRules::JoinWithOr(sexes));
				}
			case Kind::kLevel:
				if (row.maxLevel == GroupRules::kNoMaxLevel) {
					return Strings::Format(row.negated ? Text::kGroupClauseNotLevelUp : Text::kGroupClauseLevelUp, row.minLevel);
				}
				return Strings::Format(row.negated ? Text::kGroupClauseNotLevel : Text::kGroupClauseLevel, row.minLevel, row.maxLevel);
			}
			return {};
		}

		// The conditions as edited in one sentence, a clause each (ClauseOf) in their order, an
		// ASCII first letter in upper case, ended by AppliesEnd; one GroupRules leaves out greyed
		// after a warning mark; "-" with none. Plain text where a field's text sits
		// (DrawFieldText), no links.
		void DrawGroupApplies(const State& a_state)
		{
			const auto& conditions = a_state.groupForm.conditions;
			if (conditions.empty()) {
				DrawFieldText(Strings::Get(Text::kNeverApplies));
				return;
			}
			std::vector<std::string> phrases;
			phrases.reserve(conditions.size());
			for (const auto& condition : conditions) {
				phrases.push_back(ClauseOf(condition));
			}
			auto& first = phrases.front();
			if (!first.empty() && first[0] >= 'a' && first[0] <= 'z') {
				first[0] = static_cast<char>(first[0] - 'a' + 'A');
			}
			const auto                  grey = ImGui::GetColorU32(ImGuiCol_TextDisabled);
			std::vector<Theme::LinkRun> runs;
			runs.reserve(phrases.size() * 2);
			for (std::size_t i = 0; i < phrases.size(); ++i) {
				if (i > 0) {
					runs.push_back({ Strings::Get(Text::kListSeparator), false });
				}
				const bool left = GroupRules::NothingSelected(conditions[i].row);
				runs.push_back({ .text = phrases[i].c_str(), .link = false, .color = left ? grey : 0u, .warning = left });
			}
			runs.push_back({ Strings::Get(Text::kAppliesEnd), false });
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().FramePadding.y);
			Theme::RunLinks(runs, false);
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

		// What a Level dropdown shows for `a_level`: the number, or Max for no maximum.
		std::string LevelText(std::uint16_t a_level)
		{
			return a_level == GroupRules::kNoMaxLevel ? Strings::Get(Text::kLevelNoMax) : std::to_string(a_level);
		}

		// How wide a Level dropdown is: as its widest choice, the highest level or Max.
		float LevelDropdownWidth()
		{
			const Theme::FieldStyle style{ .filled = true };
			return (std::max)(Theme::DropdownWidth(LevelText(GroupRules::kMaxLevel).c_str(), style),
				Theme::DropdownWidth(LevelText(GroupRules::kNoMaxLevel).c_str(), style));
		}

		// A dropdown of the levels 1 to GroupRules::kMaxLevel, `a_level` its choice; with
		// `a_offerNoMax`, Max (GroupRules::kNoMaxLevel) first. Returns true when another was chosen.
		bool DrawLevelDropdown(const char* a_id, std::uint16_t& a_level, bool a_offerNoMax)
		{
			const Theme::FieldStyle style{ .filled = true };
			ImGui::SetNextItemWidth(LevelDropdownWidth());
			const bool open = Theme::BeginCombo(a_id, ImGuiComboFlags_HeightLarge, style);
			bool       changed = false;
			const auto offer = [&a_level, &changed](std::uint16_t a_choice) {
				bool chosen = a_choice == a_level;
				if (Theme::DropdownRow(LevelText(a_choice).c_str(), &chosen, false) && a_choice != a_level) {
					a_level = a_choice;
					changed = true;
				}
			};
			if (open) {
				if (a_offerNoMax) {
					offer(GroupRules::kNoMaxLevel);
				}
				for (std::uint16_t level = 1; level <= GroupRules::kMaxLevel; ++level) {
					offer(level);
				}
			}
			Theme::EndCombo(open, LevelText(a_level).c_str(), style);
			return changed;
		}

		// `[10] and [30]`, a Level row's range; a bound chosen past the other takes it along, so
		// the minimum never goes above the maximum. Returns true when a bound was changed.
		bool DrawLevelRange(GroupRules::Row& a_row)
		{
			const auto crossed = [&a_row] { return a_row.maxLevel != GroupRules::kNoMaxLevel && a_row.maxLevel < a_row.minLevel; };
			bool       changed = false;
			if (DrawLevelDropdown("##min", a_row.minLevel, false)) {
				if (crossed()) {
					a_row.maxLevel = a_row.minLevel;
				}
				changed = true;
			}
			ImGui::SameLine();
			AlignTextToField();
			ImGui::TextUnformatted(Strings::Get(Text::kTimeRangeAnd));
			ImGui::SameLine();
			if (DrawLevelDropdown("##max", a_row.maxLevel, true)) {
				if (crossed()) {
					a_row.minLevel = a_row.maxLevel;
				}
				changed = true;
			}
			return changed;
		}

		float LevelRangeWidth()
		{
			const float spacing = ImGui::GetStyle().ItemSpacing.x;
			return LevelDropdownWidth() * 2.0f + ImGui::CalcTextSize(Strings::Get(Text::kTimeRangeAnd)).x + spacing * 2.0f;
		}

		// The hover of a form's row: over its ×, what the × removes; over the rest, that its plugin
		// is not loaded, or its choice's tip.
		void ShowFormTip(const State& a_state, Kind a_kind, const GroupRules::Form& a_form, Theme::RemovableRowPart a_hovered)
		{
			if (a_hovered == Theme::RemovableRowPart::kRemove) {
				Theme::Tooltip(Strings::Get(a_kind == Kind::kRace ? Text::kRemoveThisRace : Text::kRemoveThisFaction));
			} else if (a_hovered == Theme::RemovableRowPart::kRow) {
				if (a_form.formID == 0) {
					Theme::Tooltip(AfterClippedText(Strings::Format(Text::kPluginNotLoaded, a_form.ref.plugin)).c_str());
				} else if (const auto* choice = ChoiceOf(a_state, a_kind, a_form)) {
					Theme::Tooltip(AfterClippedText(choice->tip).c_str());
				} else {
					ShowClippedTip();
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

		// One condition: its heading (the kind's name, its help on the (?), a warning mark while
		// nothing is selected, a Remove link at the line's right end, `a_lineRight`), then its
		// line: the subject, the operator and a Sex row's values or a Level row's range, which go
		// under the line when they do not fit it; a Faction or Race row lists its forms under the
		// line (DrawFormList).
		ConditionEdit DrawConditionRow(const State& a_state, GroupCondition& a_condition, float a_lineRight)
		{
			constexpr float kListIndent = 16.0f;  // pixels at 1080p, what sits under the line in from its left

			auto&       row = a_condition.row;
			const auto& text = TextOf(row.kind);
			Theme::LabelText(Strings::Get(text.label), Theme::HeadingIcon::kNone, false);  // the box sets the conditions apart
			if (text.tip && Theme::LabelHelpMark()) {
				Theme::Tooltip(Strings::Get(*text.tip));
			}
			// After the (?), so it stays put as the mark comes and goes.
			if (GroupRules::NothingSelected(row) && Theme::LabelWarningMark()) {
				Theme::Tooltip(Strings::Get(Text::kNothingSelectedTip));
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
			} else if (row.kind == Kind::kLevel) {
				const bool under = !FitsOnLine(LevelRangeWidth(), a_lineRight);
				if (under) {
					ImGui::Indent(indent);
				} else {
					ImGui::SameLine();
				}
				changed = DrawLevelRange(row) || changed;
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
		// the one chosen. Sex, Race and Level are greyed once a condition has them, as a group has
		// one of each at most (GroupRules::ParseRows). As wide as its widest kind needs.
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
		// a Faction or Race row's Add link was pressed, or GroupForm::pickerNewKind when Add
		// Condition... chose Faction or Race: its picker opens, and the condition joins on its Add
		// alone (DrawPicker). Returns true when a condition changed, was added or removed.
		bool DrawConditionEditor(State& a_state, bool& a_addForm)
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
					form.pickerNewKind.reset();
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
				// A Faction or Race row would start empty: its picker opens for the user instead.
				if (GroupRules::HasForms(*kind)) {
					form.pickerRow = -1;
					form.pickerNewKind = *kind;
					a_addForm = true;
				} else {
					form.conditions.push_back({ .row = { .kind = *kind } });
					changed = true;
				}
			}
			if (changed) {
				QueueMenuSound(kFocusSound);
			}
			return changed;
		}

		// --- Pickers ----------------------------------------------------------

		// The Faction or Race condition GroupForm::pickerRow names, or nullptr (also while the
		// picker is for a condition to come, GroupForm::pickerNewKind).
		GroupCondition* PickerCondition(State& a_state)
		{
			auto& form = a_state.groupForm;
			if (form.pickerNewKind || form.pickerRow < 0 || static_cast<std::size_t>(form.pickerRow) >= form.conditions.size()) {
				return nullptr;
			}
			auto& condition = form.conditions[static_cast<std::size_t>(form.pickerRow)];
			return GroupRules::HasForms(condition.row.kind) ? &condition : nullptr;
		}

		// The kind the picker adds: the condition to come's, else PickerCondition's; nullopt for
		// none.
		std::optional<Kind> PickerKind(State& a_state)
		{
			if (a_state.groupForm.pickerNewKind) {
				return a_state.groupForm.pickerNewKind;
			}
			const auto* condition = PickerCondition(a_state);
			return condition ? std::optional{ condition->row.kind } : std::nullopt;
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

		// Opens the picker of the condition GroupForm::pickerRow names, or of the one to come
		// (PickerKind), over the offered choices of its kind, with nothing typed or ticked.
		// Contract: in the ID scope the picker is drawn in (DrawPicker).
		void OpenPicker(State& a_state)
		{
			const auto picked = PickerKind(a_state);
			if (!picked) {
				return;
			}
			auto&       form = a_state.groupForm;
			const auto  kind = *picked;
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

		// The picker over the condition GroupForm::pickerRow names, or the one to come
		// (DrawFormPicker). On Add the choices ticked join its forms, in the order they were
		// ticked, each once; the one to come joins the conditions last with them. Closed without
		// Add, nothing joins. Returns true when any joined.
		bool DrawPicker(State& a_state)
		{
			auto&      form = a_state.groupForm;
			const auto picked = PickerKind(a_state);
			if (!picked || !ImGui::IsPopupOpen(PickerPopupOf(*picked))) {
				form.pickerNewKind.reset();
				return false;
			}
			const auto            kind = *picked;
			const bool            race = kind == Kind::kRace;
			ChoiceSource          source(a_state, kind);
			const FormPickerTexts texts{ .popup = PickerPopupOf(kind),
				.lead = Strings::Get(race ? Text::kAddRaceLead : Text::kAddFactionLead),
				.oneSelected = race ? Text::kOneRaceSelected : Text::kOneFactionSelected,
				.selected = race ? Text::kRacesSelected : Text::kFactionsSelected,
				.more = Text::kMoreSpells,
				.needPick = race ? Text::kSelectRace : Text::kSelectFaction };
			if (!DrawFormPicker(a_state, form.picker, source, texts)) {
				return false;
			}
			if (std::exchange(form.pickerNewKind, std::nullopt)) {
				form.conditions.push_back({ .row = { .kind = kind } });
				form.pickerRow = static_cast<int>(form.conditions.size() - 1);
			}
			auto* condition = PickerCondition(a_state);
			if (!condition) {
				return false;
			}
			const auto& choices = ChoicesOf(a_state, kind);
			auto&       forms = condition->row.forms;
			bool        added = false;
			for (const auto pick : std::exchange(a_state.groupForm.picks, {})) {
				const auto& choice = choices[pick];
				if (std::ranges::find(forms, choice.form) == forms.end()) {
					forms.push_back(choice.form);
					condition->labels.push_back(choice.label);
					added = true;
				}
			}
			return added;
		}

		// --- Edits -----------------------------------------------------------

		// The selected group (GroupForm::selected), or nullptr for none.
		const CaptureWindow::GroupInfo* SelectedGroup(const State& a_state)
		{
			const auto& groups = a_state.request.groups;
			const auto  found = std::ranges::find(groups, a_state.groupForm.selected, &CaptureWindow::GroupInfo::key);
			return !a_state.groupForm.selected.empty() && found != groups.end() ? &*found : nullptr;
		}

		// Why the trimmed name `a_name` cannot be kept for `a_group`, or empty (GroupNameProblem):
		// its own name, ASCII case ignored, always can, so a name the file holds stays.
		std::string NameProblem(const State& a_state, const CaptureWindow::GroupInfo& a_group, const std::string& a_name)
		{
			return ExampleMod::CaseInsensitiveEqual(a_name, a_group.name) ? std::string{} : GroupNameProblem(a_state, a_name, a_group.key);
		}

		// Whether the name typed can be kept for `a_group`: not empty, and no other group's.
		bool NameKeeps(const State& a_state, const CaptureWindow::GroupInfo& a_group)
		{
			const auto name = Trimmed(a_state.groupForm.editName.data());
			return !name.empty() && NameProblem(a_state, a_group, name).empty();
		}

		void SetEditName(State& a_state, const std::string& a_name)
		{
			auto& name = a_state.groupForm.editName;
			name.fill('\0');
			std::strncpy(name.data(), a_name.c_str(), kNameCapacity - 1);
		}

		// --- Column -----------------------------------------------------------

		// `Name` over the name's field, red with the reason under it while the name typed cannot
		// be kept. Sets `a_result`'s `changed` as it is typed in, and `holdsSave` while it is being
		// typed or cannot be kept.
		void DrawGroupNameField(State& a_state, const CaptureWindow::GroupInfo& a_group, GroupEditorResult& a_result)
		{
			auto& name = a_state.groupForm.editName;
			Theme::LabelText(Strings::Get(Text::kNameLabel));
			ImGui::SetNextItemWidth(-FLT_MIN);
			const auto              problem = NameProblem(a_state, a_group, Trimmed(name.data()));
			const Theme::FieldStyle style{ .look = problem.empty() ? Theme::FieldLook::kNormal : Theme::FieldLook::kError };
			a_result.changed = Theme::InputText("##name", name.data(), name.size(), ImGuiInputTextFlags_None, kNeedName, style) || a_result.changed;
			a_result.holdsSave = ImGui::IsItemActive() || !NameKeeps(a_state, a_group);
			if (!problem.empty()) {
				DrawError(problem);
			}
		}

		// Height of Clear Group Outfits' line with the item spacing under it, less the trim on
		// either side (kClearLineTrim), which the editor keeps free under its conditions.
		float GroupClearLineHeight()
		{
			Theme::PushSmallFont();
			const float height = ImGui::GetTextLineHeightWithSpacing();
			Theme::PopSmallFont();
			return height - 2.0f * kClearLineTrim * Theme::Scale();
		}

		// Under the conditions, Clear Group Outfits at the right end of a line of its own, as tall
		// as GroupClearLineHeight, greyed while the group has no outfit; then Dress and Set
		// Situations centred, each greyed while the window cannot switch to the group, Duplicate at
		// that line's left end and Remove at its right end. Sets `a_result`'s clicks.
		void DrawGroupLinks(const State& a_state, const CaptureWindow::GroupInfo& a_group, GroupEditorResult& a_result)
		{
			const RowButton dress{ Strings::Get(Text::kPageDress), Theme::HeadingIcon::kBareForm };
			const RowButton situations{ Strings::Get(Text::kSetSituations), Theme::HeadingIcon::kStar };
			const auto&     request = a_state.request;
			const bool      target = request.groupTarget && request.targetGroup == a_group.key;
			const float     trim = kClearLineTrim * Theme::Scale();
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - trim);
			Theme::PushSmallFont();
			ImGui::Dummy(ImVec2(0.0f, ImGui::GetTextLineHeight()));  // the line LineLink ends
			Theme::PopSmallFont();
			BeginItemDisabled(a_state, !a_group.hasOutfit || !request.onClearGroup);
			a_result.clear = Theme::LineLink(Strings::Get(Text::kClearGroupOutfits));
			EndItemDisabled();
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - trim);
			BeginButtonRow({ dress, situations });
			BeginItemDisabled(a_state, !target && !request.onSwitchTarget);
			const bool toDress = ReasonButton(dress.label, nullptr, Strings::Get(Text::kGroupDressTip), dress.icon);
			ImGui::SameLine();
			const bool toSituations = ReasonButton(situations.label, nullptr, Strings::Get(Text::kGroupSituationsTip), situations.icon);
			EndItemDisabled();
			BeginItemDisabled(a_state, !request.onGroupRemove);
			a_result.remove = Theme::LineLink(Strings::Get(Text::kRemove));
			EndItemDisabled();
			BeginItemDisabled(a_state, !request.onGroupDuplicate);
			a_result.duplicate = Theme::LeftLineLink(Strings::Get(Text::kDuplicateGroup));
			EndItemDisabled();
			if (ImGui::IsItemHovered()) {
				Theme::Tooltip(Strings::Get(Text::kDuplicateGroupTip));
			}
			if (toDress) {
				a_result.go = Page::kCapture;
			} else if (toSituations) {
				a_result.go = Page::kSituations;
			}
		}
	}

	void FillGroupEdits(State& a_state)
	{
		auto& form = a_state.groupForm;
		form.editName.fill('\0');
		form.conditions.clear();
		form.pickerRow = -1;
		form.pickerNewKind.reset();
		const auto* group = SelectedGroup(a_state);
		if (!group) {
			return;
		}
		SetEditName(a_state, group->name);
		for (const auto& row : group->conditions) {
			GroupCondition condition{ .row = row };
			for (const auto& item : row.forms) {
				condition.labels.push_back(LabelOf(a_state, row.kind, item));
			}
			form.conditions.push_back(std::move(condition));
		}
	}

	void SettleGroupName(State& a_state)
	{
		const auto* group = SelectedGroup(a_state);
		if (group && !NameKeeps(a_state, *group)) {
			SetEditName(a_state, group->name);
		}
	}

	std::optional<CaptureWindow::GroupEdit> GroupEditOf(const State& a_state)
	{
		const auto* group = SelectedGroup(a_state);
		if (!group) {
			return std::nullopt;
		}
		auto                         name = NameKeeps(a_state, *group) ? Trimmed(a_state.groupForm.editName.data()) : group->name;
		std::vector<GroupRules::Row> rows;
		for (const auto& condition : a_state.groupForm.conditions) {
			rows.push_back(condition.row);
		}
		const bool ruled = rows != group->conditions;
		if (name == group->name && !ruled) {
			return std::nullopt;
		}
		return CaptureWindow::GroupEdit{ .key = group->key, .name = std::move(name), .conditions = ruled ? std::optional{ std::move(rows) } : std::nullopt };
	}

	// The selected group's name, `Applies` over the conditions in a sentence (DrawGroupApplies),
	// then `Conditions` (?) over the conditions (DrawConditionEditor)
	// in an area that scrolls to keep the window within kMaxWindowHeightRatio of the screen
	// (ListBottom), then Clear Group Outfits, Dress and Set Situations, Duplicate and Remove
	// (DrawGroupLinks); with no group selected, a line that says to select one.
	GroupEditorResult DrawGroupEditor(State& a_state)
	{
		GroupEditorResult result;
		const auto*       group = SelectedGroup(a_state);
		if (!group) {
			ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
			ImGui::TextWrapped("%s", Strings::Get(Text::kSelectGroupToEdit));
			ImGui::PopStyleColor();
			return result;
		}
		ImGui::PushID("groupEditor");
		DrawGroupNameField(a_state, *group, result);
		Theme::LabelText(Strings::Get(Text::kApplies));
		DrawGroupApplies(a_state);
		Theme::LabelText(Strings::Get(Text::kConditions));
		if (Theme::LabelHelpMark()) {
			DrawHelpTooltip(Strings::Get(Text::kGroupConditionsHelp));
		}
		// Under the area: the item spacing, Clear Group Outfits' line, then the buttons' line
		// (BeginButtonRow).
		const float under = ImGui::GetStyle().ItemSpacing.y + GroupClearLineHeight() + ButtonRowGap() + Theme::ButtonHeight();
		const float cap = ListBottom() - ImGui::GetCursorScreenPos().y - under;
		if (Theme::BeginScrollArea("conditions", (std::max)(ImGui::GetFrameHeight(), cap))) {
			result.changed = DrawConditionEditor(a_state, result.addForm) || result.changed;
		}
		Theme::EndScrollArea();
		DrawGroupLinks(a_state, *group, result);
		ImGui::PopID();
		return result;
	}

	bool DrawGroupPicker(State& a_state, bool a_open)
	{
		if (a_open) {
			QueueMenuSound(kOkSound);
			OpenPicker(a_state);
		}
		return DrawPicker(a_state);
	}
}
