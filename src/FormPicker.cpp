// SPDX-License-Identifier: GPL-3.0-or-later
//
// A picker popup over a FormPickerSource (see CaptureWindowInternal.h): the Add spell popup's
// structure, kept apart from the spells (SituationPage.cpp) so other lists use it
// (docs/npc-groups.md §9).
//
// FILE MAP
//   List  - the entries that match the search; a tick row each, how many are ticked
//   Popup - the search and how many entries match, the source's options, the list, Add / Cancel
#include "PCH.h"

#include "CaptureWindowInternal.h"

#include "Utils.h"
#include "sarrai/Theme.h"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace CaptureWindow::Internal
{
	namespace
	{
		// --- List -------------------------------------------------------------

		// The entries the picker lists (FormPickerState::shown): those whose name holds the
		// search, ASCII case ignored; with FormPickerSource::NeedsSearch and nothing typed, none.
		void RefreshPickerList(FormPickerState& a_picker, const FormPickerSource& a_source)
		{
			const std::string_view search = a_picker.search.data();
			a_picker.shown.clear();
			if (a_source.NeedsSearch() && search.empty()) {
				return;
			}
			for (std::size_t i = 0; i < a_source.Count(); ++i) {
				if (ExampleMod::ContainsIgnoringCase(a_source.Name(i), search)) {
					a_picker.shown.push_back(i);
				}
			}
		}

		// The search field, underlined with a magnifying glass as the outfit search, `a_width`
		// wide, a clear button on its right end while text is typed. Returns true when the search
		// changed; sets `a_escapeTaken` when Escape cleared it, so it does not also cancel.
		bool DrawPickerSearch(State& a_state, FormPickerState& a_picker, float a_width, bool& a_escapeTaken)
		{
			auto&      search = a_picker.search;
			const bool searching = search[0] != '\0';
			a_escapeTaken = searching && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
			const Theme::FieldStyle style{ .look = searching ? Theme::FieldLook::kHighlighted : Theme::FieldLook::kNormal,
				.shape = Theme::FieldShape::kUnderlined,
				.icon = Theme::FieldIcon::kSearch };
			if (a_state.focusNameField) {
				ImGui::SetKeyboardFocusHere();
				a_state.focusNameField = false;
			}
			ImGui::SetNextItemWidth(a_width);
			ImGui::SetNextItemAllowOverlap();  // the clear button sits on its right end
			bool changed = Theme::InputText("##search", search.data(), search.size(), ImGuiInputTextFlags_EscapeClearsAll, Strings::Get(Text::kSearchByName), style);
			bool clear = a_escapeTaken;
			if (search[0] != '\0') {
				const ImVec2 fieldMin = ImGui::GetItemRectMin();
				const ImVec2 fieldMax = ImGui::GetItemRectMax();
				const float  side = fieldMax.y - fieldMin.y;
				ImGui::SetCursorScreenPos(ImVec2(fieldMax.x - side, fieldMin.y));
				if (Theme::ClearButton("##clearSearch", side)) {
					QueueMenuSound(kFocusSound);
					clear = true;
				}
			}
			if (clear) {
				search.fill('\0');
				changed = true;
			}
			return changed;
		}

		// A row of the list: a tick row of the entry, after its icon's room in a source with icons
		// (FormPickerSource::HasIcons), a click ticking or unticking it (FormPickerSource::Toggle);
		// one the row it adds to has already is ticked, greyed and takes no click. Its tip on
		// hover, and for one held, that it is listed.
		void DrawPickerRow(FormPickerSource& a_source, std::size_t a_entry)
		{
			const auto                       row = a_source.Row(a_entry);
			bool                             ticked = row.held || row.ticked;
			const std::array<const char*, 1> cells{ row.name };
			const std::array<float, 1>       columnX{ a_source.HasIcons() ? Theme::RowIconRoom() : 0.0f };
			ImGui::BeginDisabled(row.held);
			const bool toggled = Theme::TickRow(cells, columnX, &ticked, row.icon);
			const bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
			ImGui::EndDisabled();
			// The keyboard still reaches a greyed row, so the list scrolls.
			const bool focused = row.held && FocusStandIn("##row");
			// After EndDisabled, so the tooltip is not drawn faded; the name first when it is cut short.
			if (hovered || focused) {
				const auto tip = a_source.Tip(a_entry);
				Theme::Tooltip(AfterClippedText(row.held ? tip + "\n\n" + Strings::Get(Text::kAlreadyListed) : tip, focused).c_str());
			}
			if (toggled) {
				QueueMenuSound(kFocusSound);
				a_source.Toggle(a_entry, ticked);
			}
		}

		// The count line under the list: how many entries are ticked, those the search hides
		// counted too, and Clear All at its right end, greyed with none, which unticks them all.
		void DrawPickerCount(FormPickerSource& a_source, const FormPickerTexts& a_texts)
		{
			const auto count = a_source.Picked();
			Theme::CountText((count == 1 ? std::string{ Strings::Get(a_texts.oneSelected) } : Strings::Format(a_texts.selected, count)).c_str(), false);
			ImGui::BeginDisabled(count == 0);
			if (Theme::LineLink(Strings::Get(Text::kClearAll))) {
				a_source.ClearPicks();
				QueueMenuSound(kFocusSound);
			}
			ImGui::EndDisabled();
		}

		// The list: the entries FormPickerState::shown names, a tick row each (DrawPickerRow), a
		// line under those listed first (FormPickerSource::ListedFirst) when others follow, and
		// with nothing typed a gap between two sections of the others (FormPickerSource::Section);
		// under it the count line (DrawPickerCount), then past the most it lists, a line saying
		// how many more.
		void DrawPickerList(const FormPickerState& a_picker, FormPickerSource& a_source, const FormPickerTexts& a_texts)
		{
			constexpr std::size_t kMaxListed = 100;    // rows listed; more need a longer search
			constexpr float       kRowsTall = 10.0f;   // the list's height in rows, kept as the search narrows
			constexpr float       kGapInRows = 0.25f;  // the gap between two sections, in rows

			const bool  searching = a_picker.search[0] != '\0';
			const auto  listed = (std::min)(a_picker.shown.size(), kMaxListed);
			const char* hint = a_source.NeedsSearch() && a_picker.search[0] == '\0' ? Strings::Get(Text::kTypeToSearch) : Strings::Get(Text::kNothingFound);
			PushListRowSpacing();
			const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;  // Theme::TickRow's
			if (Theme::BeginList("entries", FittedListHeight(rowHeight * kRowsTall, rowHeight))) {
				if (listed == 0) {
					ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
					Theme::TextRow(hint);
					ImGui::PopStyleColor();
				}
				for (std::size_t i = 0; i < listed; ++i) {
					// Contract: an index past the entries is skipped: a refresh of the window
					// (SetOutfits) may read the source's list again while the popup is open.
					if (a_picker.shown[i] >= a_source.Count()) {
						continue;
					}
					if (i > 0 && !a_source.ListedFirst(a_picker.shown[i])) {
						if (a_source.ListedFirst(a_picker.shown[i - 1])) {
							ImGui::Separator();
						} else if (!searching && a_source.Section(a_picker.shown[i - 1]) != a_source.Section(a_picker.shown[i])) {
							ImGui::SetCursorPosY(ImGui::GetCursorPosY() + rowHeight * kGapInRows);  // a row follows
						}
					}
					ImGui::PushID(static_cast<int>(i));
					DrawPickerRow(a_source, a_picker.shown[i]);
					ImGui::PopID();
				}
			}
			ImGui::PopStyleVar();
			Theme::EndList();
			DrawPickerCount(a_source, a_texts);
			if (a_picker.shown.size() > kMaxListed) {
				Theme::CountText(Strings::Format(a_texts.more, a_picker.shown.size() - kMaxListed).c_str(), false);
			}
		}
	}

	// --- Popup ----------------------------------------------------------------

	void OpenFormPicker(State& a_state, FormPickerState& a_picker, const FormPickerSource& a_source, const char* a_popup)
	{
		a_picker.search.fill('\0');
		RefreshPickerList(a_picker, a_source);
		a_state.focusNameField = true;  // the search field
		ImGui::OpenPopup(a_popup);
	}

	// The lead, the search, the source's options, the entries that match, each with a tick, and
	// how many are ticked; Add, greyed with none ticked, / Cancel (Escape, unless it clears the
	// search).
	bool DrawFormPicker(State& a_state, FormPickerState& a_picker, FormPickerSource& a_source, const FormPickerTexts& a_texts)
	{
		constexpr float kWidthInFonts = 18.0f;  // the popup's content width, in font sizes

		// The width is set before the popup begins, the line above and the options widening it:
		// the list runs past the content into the window's padding in Vanilla and Nordic
		// (Theme::BeginList), which a popup fitted to its content would take in and grow by at
		// every frame. The options' row is as last drawn, or before that the source's guess.
		const auto& style = ImGui::GetStyle();
		const float guess = a_source.OptionsWidthGuess();
		const float options = guess <= 0.0f ? 0.0f : (a_picker.optionsWidth > 0.0f ? a_picker.optionsWidth : guess);
		const float width = (std::max)({ ImGui::CalcTextSize(a_texts.lead.c_str()).x, ImGui::GetFontSize() * kWidthInFonts, options });
		const float windowWidth = width + style.WindowPadding.x * 2.0f;
		ImGui::SetNextWindowSizeConstraints(ImVec2(windowWidth, 0.0f), ImVec2(windowWidth, FLT_MAX));
		if (!BeginModal(a_texts.popup)) {
			return false;
		}
		ImGui::TextUnformatted(a_texts.lead.c_str());
		bool escapeTaken = false;
		// Contract: the ticks stay as the list changes, so entries of several searches are added
		// at once; a ticked entry may not be listed, and only the count line tells of it.
		// The list follows a new search before the line under it counts the matches; an option's
		// change reaches that line a frame later.
		if (DrawPickerSearch(a_state, a_picker, width, escapeTaken)) {
			RefreshPickerList(a_picker, a_source);
		}
		DrawSearchFound(a_picker.search[0] != '\0', a_picker.shown.size());
		const float rowLeft = ImGui::GetCursorScreenPos().x;
		const bool  optionsChanged = a_source.DrawOptions();
		if (guess > 0.0f) {
			a_picker.optionsWidth = ImGui::GetItemRectMax().x - rowLeft;
		}
		if (optionsChanged) {
			RefreshPickerList(a_picker, a_source);
		}
		DrawPickerList(a_picker, a_source, a_texts);

		BeginButtonRow({ Strings::Get(Text::kAdd), Strings::Get(Text::kCancel) });
		const bool add = ReasonButton(Strings::Get(Text::kAdd), ReasonIf(a_source.Picked() == 0, Strings::Get(a_texts.needPick)));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !escapeTaken);
		EndButtonRow();
		if (add || cancel) {
			QueueMenuSound(add ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return add;
	}
}
