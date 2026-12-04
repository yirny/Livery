// SPDX-License-Identifier: GPL-3.0-or-later
//
// The parts a condition editor draws its rows with (see CaptureWindowInternal.h): the Situations
// page's (SituationPage.cpp), and the Groups page's editor's (docs/npc-groups.md §9). They
// know no kind of condition; each editor words its own rows.
//
// FILE MAP
//   Constants - a condition's box: its padding, the gap under it, its corners
//   Dropdowns - the widest of some labels, a row's operator (two choices), a row's values (a
//               multi-choice over bits); a line's plain text level with them
//   Form list - the list of a row's forms, as tall as its rows
//   Box       - a condition's box: a 1px rule-coloured line with round corners, padded inside
//   Applies   - the conditions as one sentence of runs, each phrase as its editor words and
//               colours it
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "sarrai/Theme.h"

#include <imgui.h>
#include <imgui_internal.h>  // GetCurrentWindow

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace CaptureWindow::Internal
{
	namespace
	{
		// --- Constants --------------------------------------------------------

		// A condition's box in the editor, in every skin (pixels at 1080p): its padding inside,
		// the gap under it, its corners' radius.
		constexpr ImVec2 kConditionBoxPadding{ 12.0f, 8.0f };
		constexpr float  kConditionBoxGap = 8.0f;
		constexpr float  kConditionBoxRounding = 4.0f;

		// The box's padding, whole pixels at the window's scale.
		ImVec2 BoxPadding()
		{
			const float scale = Theme::Scale();
			return { std::round(kConditionBoxPadding.x * scale), std::round(kConditionBoxPadding.y * scale) };
		}

		// A values dropdown's preview: the ticked values' labels ("Rain, Snow"); "" for none.
		std::string TickedLabels(std::span<const ValueOption> a_options, std::uint32_t a_values)
		{
			std::string preview;
			for (const auto& option : a_options) {
				if (a_values & option.bit) {
					preview += (preview.empty() ? "" : Strings::Get(Text::kListSeparator)) + std::string(option.label);
				}
			}
			return preview;
		}
	}

	// --- Dropdowns ------------------------------------------------------------

	// The widest of `a_labels` as a dropdown's preview and row (Theme::DropdownWidth).
	float WidestDropdown(std::initializer_list<const char*> a_labels)
	{
		const Theme::FieldStyle style{ .filled = true };
		float                   widest = 0.0f;
		for (const char* label : a_labels) {
			widest = (std::max)(widest, Theme::DropdownWidth(label, style));
		}
		return widest;
	}

	// A dropdown of two choices, `a_positive` while `a_negated` is off and `a_negative` on: a
	// row's operator, `a_width` wide. Returns true when switched; `a_hovered` tells the caller to
	// show the kind's help (never while open).
	bool DrawNegationDropdown(const char* a_id, const char* a_positive, const char* a_negative, float a_width, bool& a_negated, bool& a_hovered)
	{
		const Theme::FieldStyle style{ .filled = true };
		ImGui::SetNextItemWidth(a_width);
		const bool open = Theme::BeginCombo(a_id, ImGuiComboFlags_None, style);
		a_hovered = !open && ImGui::IsItemHovered();
		bool changed = false;
		if (open) {
			for (const bool negative : { false, true }) {
				bool chosen = negative == a_negated;
				if (Theme::DropdownRow(negative ? a_negative : a_positive, &chosen, false) && negative != a_negated) {
					a_negated = negative;
					changed = true;
				}
			}
		}
		Theme::EndCombo(open, a_negated ? a_negative : a_positive, style);
		return changed;
	}

	// `a_options` as a multi-choice dropdown over the bits of `a_values`, the ticked ones its
	// preview ("Rain, Snow"), a greyed Select... with none; a rule above an option that ends a
	// group, its tip on hover. `a_width` is the room it takes. Returns true when one was ticked
	// or unticked.
	bool DrawValuesDropdown(std::span<const ValueOption> a_options, std::uint32_t& a_values, float a_width)
	{
		const auto              preview = TickedLabels(a_options, a_values);
		const Theme::FieldStyle style{ .previewIsHint = preview.empty(), .filled = true };
		ImGui::SetNextItemWidth(a_width);
		const bool open = Theme::BeginCombo("##values", ImGuiComboFlags_HeightLargest, style);
		bool       changed = false;
		if (open) {
			for (const auto& option : a_options) {
				if (option.ruleAbove) {
					ImGui::Separator();
				}
				bool ticked = (a_values & option.bit) != 0;
				if (Theme::DropdownRow(option.label, &ticked, true)) {  // ticks keep it open for more
					changed = true;
					a_values ^= option.bit;
				}
				if (option.tip && ImGui::IsItemHovered()) {
					Theme::Tooltip(option.tip);
				}
			}
		}
		Theme::EndCombo(open, preview.empty() ? Strings::Get(Text::kSelectValues) : preview.c_str(), style);
		return changed;
	}

	ValuesWidth ValuesDropdownWidth(std::span<const ValueOption> a_options)
	{
		const Theme::FieldStyle style{ .filled = true };
		std::string             all;
		float                   least = 0.0f;
		for (const auto& option : a_options) {
			least = (std::max)(least, Theme::DropdownWidth(option.label, style));
			all += (all.empty() ? "" : Strings::Get(Text::kListSeparator)) + std::string(option.label);
		}
		return { least, Theme::ComboWidth(all.c_str(), style) };
	}

	// AlignTextToFramePadding for a condition's line: its plain text level with its dropdowns'
	// text, which sits by the field's own padding (Theme::FieldHeight), not the skin's frame
	// padding (Vanilla's and Nordic's underlined fields).
	void AlignTextToField()
	{
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, (Theme::FieldHeight({}) - ImGui::GetFontSize()) * 0.5f));
		ImGui::AlignTextToFramePadding();
		ImGui::PopStyleVar();
	}

	// --- Form list ------------------------------------------------------------

	bool BeginFormList(std::size_t a_rows)
	{
		// Contract: as tall as its rows, so it never scrolls and the mouse wheel reaches the
		// conditions' scroll area around it. The rows are a tick row's height and gap apart, as
		// the piece list's (Theme::RemovableRow).
		PushListRowSpacing();  // popped before EndList (EndFormList), so the gap below the list is the normal one
		const float rows = static_cast<float>(a_rows);
		const float gap = ImGui::GetStyle().ItemSpacing.y;
		const float height = std::ceil(rows * ImGui::GetFrameHeight() + (rows - 1.0f) * gap + Theme::ListPaddingY() * 2.0f);
		return Theme::BeginList("forms", height, true);
	}

	void EndFormList()
	{
		ImGui::PopStyleVar();
		Theme::EndList();
	}

	// --- Box ------------------------------------------------------------------

	float ConditionBoxWidth(float a_content)
	{
		return a_content + BoxPadding().x * 2.0f;
	}

	ConditionBox BeginConditionBox(float a_right)
	{
		const ImVec2       cursor = ImGui::GetCursorScreenPos();
		const ConditionBox box{ .topLeft = ImVec2(std::round(cursor.x), std::round(cursor.y)),
			.right = a_right,
			.padding = BoxPadding(),
			.rounding = kConditionBoxRounding * Theme::Scale() };
		ImGui::SetCursorScreenPos(ImVec2(box.topLeft.x, box.topLeft.y + box.padding.y));
		ImGui::Indent(box.padding.x);
		// The padding on the right too, for what aligns to the content's right edge (the
		// heading's Remove, Theme::LabelLineLink). Contract: inside the scroll area, a child window
		// with no table, whose content region GetContentRegionAvail reads.
		auto* window = ImGui::GetCurrentWindow();
		window->ContentRegionRect.Max.x -= box.padding.x;
		window->WorkRect.Max.x -= box.padding.x;
		return box;
	}

	float EndConditionBox(const ConditionBox& a_box)
	{
		// Under the last line, on top of the padding: the heading's line keeps a gap above its
		// capitals that the last control has not below it, which reads as less room at the foot.
		constexpr float kBottomExtra = 4.0f;  // pixels at 1080p

		auto* window = ImGui::GetCurrentWindow();
		window->WorkRect.Max.x += a_box.padding.x;
		window->ContentRegionRect.Max.x += a_box.padding.x;
		ImGui::Unindent(a_box.padding.x);
		const float bottom = std::round(ImGui::GetCursorScreenPos().y - ImGui::GetStyle().ItemSpacing.y + a_box.padding.y + kBottomExtra * Theme::Scale());
		ImGui::GetWindowDrawList()->AddRect(a_box.topLeft, ImVec2(a_box.right, bottom), ImGui::GetColorU32(ImGuiCol_Border), a_box.rounding, ImDrawFlags_None, 1.0f);
		ImGui::SetCursorScreenPos(ImVec2(a_box.topLeft.x, bottom + std::round(kConditionBoxGap * Theme::Scale())));
		return bottom - a_box.topLeft.y;
	}

	// --- Applies ----------------------------------------------------------------

	std::vector<Theme::LinkRun> AppliesSentenceRuns(std::vector<AppliesPhrase>& a_phrases, bool a_links)
	{
		SituationRules::CapitalizeFirst(a_phrases.front().text);
		const auto                  grey = ImGui::GetColorU32(ImGuiCol_TextDisabled);
		std::vector<Theme::LinkRun> runs;
		runs.reserve(a_phrases.size() * 2);
		for (std::size_t i = 0; i < a_phrases.size(); ++i) {
			if (i > 0) {
				runs.push_back({ Strings::Get(Strings::Text::kListSeparator), false });
			}
			const auto& phrase = a_phrases[i];
			runs.push_back({ .text = phrase.text.c_str(), .link = a_links, .color = phrase.leftOut ? grey : phrase.color, .warning = phrase.leftOut });
		}
		runs.push_back({ Strings::Get(Strings::Text::kAppliesEnd), false });
		return runs;
	}
}
