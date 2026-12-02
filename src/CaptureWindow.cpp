// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   State        - the one State (CaptureWindowInternal.h, with the constants), the game freeze,
//                  the cursor diagnostics logged at Close, menu sounds, text trimming
//   Game thread  - Open / Switch / Close / SetError (also freeze and unfreeze the game while Live
//                  Preview is off), SetTargets
//   Input        - QueueInput translates engine events (typed bytes in the ANSI code page into
//                  UTF-16, RecordChar) and moves the game's cursor (the
//                  mouse or the right stick); the controller works the window as the keyboard
//                  does (RecordPadButton); FeedInput hands them and the cursor position to
//                  ImGui, with keyboard navigation on
//   Draw         - page switching, shared list and button-row helpers; the tab column
//                  (the Dress page, the Wardrobe page, the Situations page, the Groups page while
//                  Request::offersGroups, the Chests page while Request::offersChests,
//                  Appearance) and its rule beside those pages; leaving a
//                  page with unsaved edits through the unsaved-changes alert (Save Changes,
//                  Discard Changes, Back); mouse and key input over the game goes to onViewInput
//   Capture page - the Dress page: its title, the target dropdown (the Situations page's too),
//                  which turns the window to another actor or a group once the page is left
//                  (onListTargets, onSwitchTarget); the actor's pieces under a heading per
//                  group (their Livery outfit, other worn, carried, the player's, the loaded
//                  outfit's or chest's), in Name / Type / Slot (Settings) columns sorted by a click on a
//                  column label (the piece list the Edit page shows too, PieceList), each tick
//                  handed to onPieceToggled; under the list the count line, ending in Add from
//                  Wardrobe..., with Add from Chest... on the line below (the Load page; each
//                  greyed while it has nothing to offer); the
//                  Live Preview tick, handed to onPreviewOn / onPreviewOff in an SKSE task that
//                  also freezes or unfreezes the game, with Restore Outfit at its line's right
//                  end while Livery dresses the actor; Apply / Save to Wardrobe... / Exit; Apply leaves off
//                  the unticked pieces of the library outfit Livery has on the actor, and asks
//                  first when the ticks hold others (Update updates it, Missing items first for
//                  an outfit holding items that are not loaded); Apply and Restore hand
//                  over to onApply / onRestore
//   Save page    - Create New Outfit / Update Existing Outfit tabs, each with its own name:
//                  Create shows the ticked pieces read only and an icon they suggest until
//                  one is chosen (CreateIcon, Choose icon); with Apply Now ticked (on at Open)
//                  Create also gives the new outfit the row the Wardrobe page's Apply would (its
//                  popup first when that asks);
//                  Update shows the wardrobe's outfits, the chosen one's pieces and the ticked
//                  ones in three columns (ChooseOutfit), its confirm popup before the write
//                  (Missing items before that for an outfit holding items that are not loaded);
//                  both tabs hand over to onSave, and a save that took goes back to the Dress
//                  page, the window open (SetOutfits)
//   Appearance   - Window skin, Restore Original Palette and Play menu sounds, written to the
//                  INI at once (Settings); the window is drawn in a new skin from the next frame
//   Outfit pages - the outfit browser and lists, the Load, the Wardrobe page and Edit pages:
//                  OutfitPages.cpp; the Situations page: SituationPage.cpp; the Chests page and
//                  the chest editor: ChestPages.cpp; the Groups page: GroupPages.cpp
//   Menu sounds  - the game's menu sounds on Open and on clicks, unless turned off in Settings
#include "PCH.h"

#include "CaptureWindow.h"

#include "CaptureWindowInternal.h"
#include "OutfitBrowser.h"
#include "Settings.h"
#include "Strings.h"
#include "Utils.h"
#include "sarrai/Overlay.h"
#include "sarrai/Theme.h"

#include <imgui.h>
#include <imgui_internal.h>  // ClosePopupsExceptModals, ImGuiContext::MovingWindow

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <utility>

namespace CaptureWindow::Internal
{
	// --- Constants ------------------------------------------------------------

	// The Save page's tabs, Create first, then Update: its heading (DrawSaveTabs), which sets its
	// least width.
	std::array<const char*, 2> SaveTabs()
	{
		return { Strings::Get(Text::kCreateNewOutfit), Strings::Get(Text::kUpdateExistingOutfit) };
	}

	constexpr float kBottomGap = 12.0f;  // pixels at 1080p, under the last button row on top of the window padding (EndButtonRow)
	constexpr float kColumnGap = 36.0f;  // pixels at 1080p, between a page's columns (BeginColumns)
	// Of the screen height: what the Groups page is wider than the other two-column pages by, all
	// of it its editor's, so a Sex condition's values fit on its line.
	constexpr float kGroupsExtraWidthRatio = 0.11f;

	constexpr const char* kGroupApplyPopup = "Apply outfit?###groupApply";   // the Dress page's Apply on a group (BeginGroupApply)
	constexpr const char* kNothingApplyPopup = "Apply outfit?###nothing";    // its Apply with no item ticked (BeginNothingApply)
	constexpr const char* kLoadedApplyPopup = "Apply outfit?###loaded";      // its Apply of the loaded outfit (BeginApply)
	constexpr const char* kOverNothingPopup = "Apply items?###overNothing";  // its Apply of other items over Nothing (BeginApply)

	// --- State ----------------------------------------------------------------

	float g_pageSpacingY = 0.0f;  // the style's item spacing as the window begins, before any push (ListBottom)

	State& GetState()
	{
		static State state;
		return state;
	}

	std::atomic_bool g_open = false;  // mirrors status != kClosed for lock-free IsOpen()

	void SetGameFrozen(bool a_frozen)
	{
		if (auto* main = RE::Main::GetSingleton()) {
			main->GetRuntimeData().freezeTime = a_frozen;
		}
	}

	// Diagnostics for a cursor that does not show or move while the window is open (it went
	// within a second on a first open after launch; reported on Wine): the game's Cursor Menu, the
	// mouse moves meant for it, where MenuCursor stands, and the menus open. The window's menu is
	// among them unless the game closed it first.
	// Contract: game thread, as the window closes, before its menu is hidden.
	void LogCursorState(std::uint32_t a_moves, std::uint32_t a_lost, float a_openX, float a_openY)
	{
		auto* ui = RE::UI::GetSingleton();
		auto* cursor = RE::MenuCursor::GetSingleton();
		if (!ui || !cursor) {
			return;
		}
		const auto  cursorMenu = ui->GetMenu(RE::CursorMenu::MENU_NAME);
		const char* movie = "no menu";
		if (cursorMenu && !cursorMenu->uiMovie) {
			movie = "no movie";
		} else if (cursorMenu) {
			movie = cursorMenu->uiMovie->GetVisible() ? "movie visible" : "movie hidden";
		}
		std::string menus;
		for (const auto& [name, entry] : ui->menuMap) {
			if (entry.menu && entry.menu->OnStack()) {
				menus += std::format("{}{} (depth {}, flags {:#x})", menus.empty() ? "" : ", ", name.c_str(), entry.menu->depthPriority, entry.menu->menuFlags.underlying());
			}
		}
		const auto& position = cursor->GetRuntimeData();
		logger::info("Cursor at close: Cursor Menu {}, {}; {} mouse move(s), {} with no Cursor Menu; MenuCursor ({:.0f}, {:.0f}) -> ({:.0f}, {:.0f}) of {:.0f}x{:.0f}, showCursorCount {}; open menus: {}",
			cursorMenu && cursorMenu->OnStack() ? "open" : "not open", movie, a_moves, a_lost, a_openX, a_openY,
			position.cursorPosX, position.cursorPosY, position.screenWidthX, position.screenWidthY, position.showCursorCount, menus);
	}

	// Contract: safe from any thread; the sound plays in an SKSE task on the game thread.
	void QueueMenuSound(RE::FormID a_sound)
	{
		if (!Settings::MenuSounds()) {
			return;
		}
		SKSE::GetTaskInterface()->AddTask([a_sound] {
			if (auto* audio = RE::BSAudioManager::GetSingleton()) {
				audio->Play(a_sound);
			}
		});
	}

	std::string Trimmed(const char* a_text)
	{
		std::string text = a_text;
		const auto  first = text.find_first_not_of(" \t");
		if (first == std::string::npos) {
			return {};
		}
		const auto last = text.find_last_not_of(" \t");
		return text.substr(first, last - first + 1);
	}

	// --- Input ----------------------------------------------------------------

	// DirectInput scan code -> ImGuiKey, for the keys a text field needs.
	// Printable characters arrive as CharEvents, so letters are only mapped
	// where ImGui uses them as shortcuts (select all, copy, paste, undo).
	ImGuiKey ToImGuiKey(std::uint32_t a_scanCode)
	{
		using Key = RE::BSKeyboardDevice::Key;
		switch (a_scanCode) {
		case Key::kEscape:
			return ImGuiKey_Escape;
		case Key::kEnter:
			return ImGuiKey_Enter;
		case Key::kKP_Enter:
			return ImGuiKey_KeypadEnter;
		case Key::kTab:
			return ImGuiKey_Tab;
		case Key::kBackspace:
			return ImGuiKey_Backspace;
		case Key::kDelete:
			return ImGuiKey_Delete;
		case Key::kLeft:
			return ImGuiKey_LeftArrow;
		case Key::kRight:
			return ImGuiKey_RightArrow;
		case Key::kUp:
			return ImGuiKey_UpArrow;
		case Key::kDown:
			return ImGuiKey_DownArrow;
		case Key::kHome:
			return ImGuiKey_Home;
		case Key::kEnd:
			return ImGuiKey_End;
		case Key::kSpacebar:
			return ImGuiKey_Space;
		case Key::kLeftShift:
		case Key::kRightShift:
			return ImGuiMod_Shift;
		case Key::kLeftControl:
		case Key::kRightControl:
			return ImGuiMod_Ctrl;
		case Key::kLeftAlt:
		case Key::kRightAlt:
			return ImGuiMod_Alt;
		case Key::kA:
			return ImGuiKey_A;
		case Key::kC:
			return ImGuiKey_C;
		case Key::kD:
			return ImGuiKey_D;
		case Key::kS:
			return ImGuiKey_S;
		case Key::kW:
			return ImGuiKey_W;
		case Key::kV:
			return ImGuiKey_V;
		case Key::kX:
			return ImGuiKey_X;
		case Key::kY:
			return ImGuiKey_Y;
		case Key::kZ:
			return ImGuiKey_Z;
		default:
			return ImGuiKey_None;
		}
	}

	void RecordButton(std::vector<InputRecord>& a_out, const RE::ButtonEvent& a_button)
	{
		using MouseKey = RE::BSWin32MouseDevice::Key;
		const auto code = a_button.GetIDCode();

		switch (a_button.GetDevice()) {
		case RE::INPUT_DEVICE::kKeyboard:
			// Any zero value is a release, as for the mouse below: a tap released in the frame
			// it was pressed has no held time, and a lost release leaves the key held.
			if (const auto key = ToImGuiKey(code); key != ImGuiKey_None && (a_button.IsDown() || !a_button.IsPressed())) {
				a_out.push_back({ InputRecord::Kind::kKey, key, a_button.IsDown(), 0.0f });
			}
			break;
		case RE::INPUT_DEVICE::kMouse:
			if (code == MouseKey::kWheelUp || code == MouseKey::kWheelDown) {
				if (a_button.IsDown()) {
					a_out.push_back({ InputRecord::Kind::kMouseWheel, 0, true, code == MouseKey::kWheelUp ? 1.0f : -1.0f });
				}
			} else if (code <= MouseKey::kMiddleButton && (a_button.IsDown() || !a_button.IsPressed())) {
				// Any zero value is a release: IsUp() also needs a held time above
				// zero, which a quick click may not have. ImGui drops repeated states.
				a_out.push_back({ InputRecord::Kind::kMouseButton, static_cast<int>(code), a_button.IsDown(), 0.0f });
			}
			break;
		default:
			break;
		}
	}

	// The controller works the window as the keyboard does: the D-pad is the arrow keys, which
	// move the focus, and B is Escape. A presses the focused item (Space) after a D-pad press,
	// and clicks under the cursor after the right stick moved it (QueueInput); its release lets
	// go of what its press held, so a drag started under the cursor drops as a mouse drag does.
	void RecordPadButton(State& a_state, const RE::ButtonEvent& a_button)
	{
		using Pad = RE::BSWin32GamepadDevice::Key;
		const bool down = a_button.IsDown();
		if (!down && a_button.IsPressed()) {
			return;  // still held: ImGui repeats a held key itself
		}

		ImGuiKey key = ImGuiKey_None;
		switch (a_button.GetIDCode()) {
		case Pad::kUp:
			key = ImGuiKey_UpArrow;
			break;
		case Pad::kDown:
			key = ImGuiKey_DownArrow;
			break;
		case Pad::kLeft:
			key = ImGuiKey_LeftArrow;
			break;
		case Pad::kRight:
			key = ImGuiKey_RightArrow;
			break;
		case Pad::kB:
			key = ImGuiKey_Escape;
			break;
		case Pad::kA:
			if (down) {
				a_state.padClicks = !a_state.padNav;
			}
			if (a_state.padClicks) {
				a_state.pending.push_back({ InputRecord::Kind::kMouseButton, ImGuiMouseButton_Left, down, 0.0f });
				return;
			}
			key = ImGuiKey_Space;
			break;
		default:
			return;
		}
		if (key != ImGuiKey_Escape && key != ImGuiKey_Space) {
			a_state.padNav = true;
		}
		a_state.pending.push_back({ InputRecord::Kind::kKey, key, down, 0.0f });
	}

	// Contract: the game's window is an ANSI one, so a char event carries a byte in the ANSI
	// code page, and a character of a double-byte code page (Japanese, Chinese, Korean) or of
	// UTF-8 as the code page arrives as several events. The bytes wait in State::charBytes until
	// they make a whole character; a control character drops them. A value above a byte is
	// taken as UTF-16 already.
	void RecordChar(State& a_state, std::uint32_t a_code)
	{
		constexpr std::uint32_t kAnsiCodePage = 0;       // CP_ACP
		constexpr std::uint32_t kErrorOnInvalid = 0x08;  // MB_ERR_INVALID_CHARS: a partial character fails
		auto&                   bytes = a_state.charBytes;
		auto&                   held = a_state.charByteCount;
		const auto              pushUnit = [&a_state](std::uint32_t a_unit) {
			a_state.pending.push_back({ InputRecord::Kind::kChar, static_cast<int>(a_unit), true, 0.0f });
		};

		if (a_code < 0x20 || a_code == 0x7F || a_code > 0xFF) {
			held = 0;
			if (a_code > 0xFF && a_code <= 0xFFFF) {
				pushUnit(a_code);
			}
			return;
		}
		if (held == 0 && a_code < 0x80) {
			pushUnit(a_code);  // ASCII is the same in every ANSI code page
			return;
		}
		bytes[held++] = static_cast<char>(a_code);
		std::array<wchar_t, 4> units{};
		const auto             count = REX::W32::MultiByteToWideChar(kAnsiCodePage, kErrorOnInvalid, bytes.data(), held, units.data(), static_cast<std::int32_t>(units.size()));
		if (count > 0) {
			for (std::int32_t i = 0; i < count; ++i) {
				pushUnit(units[i]);
			}
			held = 0;
		} else if (static_cast<std::size_t>(held) == bytes.size()) {
			held = 0;  // no character takes this many bytes
		}
	}

	// Contract: the cursor position is queued just before these (FeedInput):
	// ImGui stops moving the cursor after a button change in a frame, so a
	// position queued after a click would put the click elsewhere.
	void FlushInput(State& a_state, ImGuiIO& a_io)
	{
		for (const auto& record : a_state.pending) {
			switch (record.kind) {
			case InputRecord::Kind::kKey:
				a_io.AddKeyEvent(static_cast<ImGuiKey>(record.code), record.down);
				break;
			case InputRecord::Kind::kMouseButton:
				a_io.AddMouseButtonEvent(record.code, record.down);
				break;
			case InputRecord::Kind::kMouseWheel:
				a_io.AddMouseWheelEvent(0.0f, record.wheel);
				break;
			case InputRecord::Kind::kChar:
				a_io.AddInputCharacterUTF16(static_cast<ImWchar16>(record.code));  // pairs surrogates itself
				break;
			}
		}
		a_state.pending.clear();
	}

	// No ImGui frame runs while the window is closed, so ImGui still holds what
	// it had at closing time: queued events, held keys and buttons, open popups
	// (the confirm popup included), a keyboard move going on into this frame
	// (RetryNavMoveWide).
	// Contract: render thread, inside the frame (after ImGui::NewFrame).
	void ResetImGuiState(ImGuiIO& a_io)
	{
		a_io.ClearEventsQueue();
		a_io.ClearInputKeys();
		a_io.ClearInputMouse();
		ImGui::NavMoveRequestCancel();
		// ClosePopupToLevel needs at least one open popup.
		if (ImGui::GetCurrentContext()->OpenPopupStack.Size > 0) {
			ImGui::ClosePopupToLevel(0, false);
		}
		ImGui::SetNavCursorVisible(false);  // no focus frame left from the last open
	}

	// With keyboard navigation on (FeedInput), ImGui spends Escape in NewFrame on closing a combo;
	// the page must not take that same Escape as Back, Exit or Cancel. A list is no child window
	// to leave (Theme::BeginList flattens it), and a text field being edited keeps its Escape
	// from ImGui's navigation (its own shortcut). On a page or in a popup, that Escape only ends
	// the edit: the field owns it for the frame, so Back, Exit or Cancel waits for the next one,
	// in a popup whose name field took the focus as it opened too. A search field clears itself
	// instead (EscapeClearsAll), which its page reads.
	// Contract: render thread, after ImGui::NewFrame and before any page reads Escape; FeedInput
	// counted the open popups before NewFrame.
	void HoldNavEscape(const State& a_state)
	{
		if (!ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
			return;
		}
		const auto& context = *ImGui::GetCurrentContext();
		if (context.OpenPopupStack.Size < a_state.popupsBefore) {
			ImGui::SetKeyOwner(ImGuiKey_Escape, ImGuiKeyOwner_Any, ImGuiInputFlags_LockThisFrame);
			return;
		}
		const auto& field = context.InputTextState;
		if (context.ActiveId != 0 && context.ActiveId == field.ID && !(field.Flags & ImGuiInputTextFlags_EscapeClearsAll)) {
			ImGui::SetKeyOwner(ImGuiKey_Escape, context.ActiveId, ImGuiInputFlags_LockThisFrame);
		}
	}

	// A field that takes the focus itself (SetKeyboardFocusHere: a name field, the spell search)
	// activates in the frame after it asks, and ImGui then shows the focus frame as for an arrow
	// key; a popup closing would leave it on the item under the popup. Unless the frame was
	// shown already, ImGui does not show it for that activation; FeedInput turns that back on.
	// Contract: render thread, after ImGui::NewFrame and before the page draws; FeedInput read
	// the focus frame before NewFrame.
	void KeepFocusFrameHidden(const State& a_state)
	{
		const auto& g = *ImGui::GetCurrentContext();
		if (!a_state.navShown && g.NavActivateId != 0 && (g.NavActivateFlags & ImGuiActivateFlags_FromFocusApi)) {
			ImGui::GetIO().ConfigNavCursorVisibleAuto = false;
		}
	}

	// ImGui reaches with Left or Right only an item level with the focus: one above or below
	// counts as Up or Down. So a Left or Right move in this window, or in a modal popup opened
	// from it, that found nothing goes again in the next frame (NavMoveRequestForward), scored
	// from just past the focus's edge with the screen's whole height in reach (WidenNavMove): the
	// nearest part that way wins, its item nearest in height first. Not a move in a dropdown's
	// list or another popup that is no modal, nor one already widened.
	// Contract: render thread, in the window after every item of the frame, its popups' included.
	void RetryNavMoveWide(State& a_state)
	{
		const auto& g = *ImGui::GetCurrentContext();
		const bool  horizontal = g.NavMoveScoringItems && (g.NavMoveDir == ImGuiDir_Left || g.NavMoveDir == ImGuiDir_Right);
		const auto* focusRoot = g.NavWindow ? g.NavWindow->RootWindowForNav : nullptr;
		const bool  focusHere = focusRoot && (focusRoot == g.CurrentWindow->RootWindowForNav ||
												 ((focusRoot->Flags & ImGuiWindowFlags_Modal) && focusRoot->RootWindowPopupTree == g.CurrentWindow->RootWindowPopupTree));
		// With no focus yet ImGui focuses the first item instead (NavInitRequestFromMove).
		if (!horizontal || !focusHere || g.NavId == 0 || (g.NavMoveFlags & ImGuiNavMoveFlags_Forwarded) || g.NavMoveForwardToNextFrame ||
			g.NavMoveResultLocal.ID != 0 || g.NavMoveResultOther.ID != 0) {
			return;
		}
		ImGui::NavMoveRequestForward(g.NavMoveDir, g.NavMoveClipDir, g.NavMoveFlags, g.NavMoveScrollFlags);
		a_state.navMoveWide = true;
	}

	// While a modal popup shows, the windows under it (the main window, a modal it was opened
	// over) are drawn at half opacity: the alpha of every vertex they drew this frame is halved,
	// as ImGuiStyleVar_Alpha halves it. The popup's own dropdowns come after it in the display
	// order. Tooltips are kept wherever they are in it: ImGui draws them on a layer above every
	// window, and none shows for a window under a modal.
	// Contract: render thread, after the frame's last window and before ImGui::Render; only the
	// windows begun this frame (Active), whose draw lists hold this frame's vertices alone.
	void FadeBehindModal()
	{
		constexpr float kBehindModalAlpha = 0.5f;

		auto* modal = ImGui::GetTopMostAndVisiblePopupModal();
		if (!modal) {
			return;
		}
		const int modalOrder = ImGui::FindWindowDisplayIndex(modal);
		for (auto* window : ImGui::GetCurrentContext()->Windows) {
			if (!window->Active || window->Hidden || (window->RootWindow->Flags & ImGuiWindowFlags_Tooltip) ||
				ImGui::FindWindowDisplayIndex(window->RootWindow) >= modalOrder) {
				continue;
			}
			for (auto& vertex : window->DrawList->VtxBuffer) {
				const auto alpha = static_cast<ImU32>(static_cast<float>((vertex.col & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT) * kBehindModalAlpha);
				vertex.col = (vertex.col & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
			}
		}
	}

	// Contract: render thread, after ImGui::NewFrame and before any item (RetryNavMoveWide).
	void WidenNavMove(State& a_state)
	{
		constexpr float kReachScreens = 2.0f;  // screen heights above and below the focus: ImGui scores from the middle 60 % of that, which then spans the screen
		constexpr float kPastEdge = 1.0f;      // pixels past the focus's edge, so an item overlapping the focus sideways is not beside it

		auto& g = *ImGui::GetCurrentContext();
		if (!std::exchange(a_state.navMoveWide, false) || !g.NavMoveScoringItems || !(g.NavMoveFlags & ImGuiNavMoveFlags_Forwarded)) {
			return;
		}
		// For Left or Right, ImGui's scoring rect is the focus's width at one height.
		auto&       rect = g.NavScoringRect;
		const float x = g.NavMoveDir == ImGuiDir_Left ? rect.Min.x - kPastEdge : rect.Max.x + kPastEdge;
		const float y = rect.GetCenter().y;
		const float reach = g.IO.DisplaySize.y * kReachScreens;
		rect = ImRect(x, y - reach, x, y + reach);
	}

	// --- Draw -----------------------------------------------------------------

	// The window's next size is centred where the current one is (the user may have moved
	// it); PlaceWindow keeps it inside the screen.
	void HoldCentre(State& a_state)
	{
		a_state.placeCentre = ImVec2(a_state.windowPos.x + a_state.windowSize.x * 0.5f, a_state.windowPos.y + a_state.windowSize.y * 0.5f);
		a_state.recentreFrames = kRecentreFrames;
	}

	void GoToPage(State& a_state, Page a_page)
	{
		a_state.page = a_page;
		a_state.error.clear();
		a_state.focusNameField = a_page == Page::kSave;
		a_state.createApplyRow.reset();  // set again by the Apply popup that opens the Save page
		HoldCentre(a_state);
	}

	// While pinned, centres the window on placeCentre, or on its start place:
	// vertically centred, beside the character in the middle of the view, with
	// its right edge kPreviewGapRatio left of the screen's middle, Live Preview
	// on or off. The gap follows the screen height, as the NPC in front does (the view
	// widens sideways on a wider screen, so ultrawide keeps the same gap). The centre is kept so the page's width and the last frame's
	// height fit the screen; one taller than the screen keeps its top edge on
	// it. Unpinned, the window stays where the user left it until its height
	// changes, which pins it again on its centre (Draw). Returns whether
	// it was pinned this frame.
	bool PlaceWindow(State& a_state, const ImGuiIO& a_io, float a_width)
	{
		constexpr float kPreviewGapRatio = 0.20f;  // of the screen height, from the screen's middle to the window's right edge

		if (a_state.recentreFrames == 0) {
			return false;
		}
		--a_state.recentreFrames;
		const auto&  screen = a_io.DisplaySize;
		const ImVec2 start(screen.x * 0.5f - screen.y * kPreviewGapRatio - a_width * 0.5f, screen.y * 0.5f);
		const ImVec2 centre = a_state.placeCentre.value_or(start);
		const auto   inside = [](float a_centre, float a_extent, float a_limit) {
			return (std::max)(a_extent * 0.5f, (std::min)(a_centre, a_limit - a_extent * 0.5f));
		};
		const ImVec2 fitted(inside(centre.x, a_width, screen.x), inside(centre.y, a_state.windowSize.y, screen.y));
		ImGui::SetNextWindowPos(fitted, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
		return true;
	}

	const CaptureWindow::ExistingOutfit& OutfitAt(const State& a_state, int a_index)
	{
		return a_state.request.existingOutfits[static_cast<std::size_t>(a_index)];
	}

	std::string OutfitNameProblem(const State& a_state, const std::array<char, kNameCapacity>& a_name, int a_self)
	{
		const auto  name = ExampleMod::TrimWhitespace(a_name.data());
		const auto& outfits = a_state.request.existingOutfits;
		for (std::size_t i = 0; i < outfits.size() && !name.empty(); ++i) {
			if (static_cast<int>(i) != a_self && ExampleMod::CaseInsensitiveEqual(outfits[i].name, name)) {
				return Strings::Format(Text::kOutfitNameTaken, name);
			}
		}
		return {};
	}

	std::string NpcOnlyProblem(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		const auto& pieces = a_state.request.pieces;
		const auto  found = std::ranges::find_if(a_pieces, [&pieces](std::size_t a_piece) { return pieces[a_piece].npcOnly; });
		return found != a_pieces.end() ? Strings::Format(Text::kNpcOnlyItem, pieces[*found].name) : std::string{};
	}

	bool HasPiece(const CaptureWindow::ExistingOutfit& a_outfit, std::size_t a_piece)
	{
		return std::ranges::binary_search(a_outfit.pieces, a_piece);
	}

	// Index into request.existingOutfits of library outfit `a_id`; -1 for none or 0.
	int IndexOfOutfit(const State& a_state, std::uint32_t a_id)
	{
		const auto& outfits = a_state.request.existingOutfits;
		const auto  found = std::ranges::find(outfits, a_id, &CaptureWindow::ExistingOutfit::id);
		return a_id != 0 && found != outfits.end() ? static_cast<int>(found - outfits.begin()) : -1;
	}

	bool IsLayerOutfit(const State& a_state, std::uint32_t a_id)
	{
		const int index = IndexOfOutfit(a_state, a_id);
		return index >= 0 && OutfitAt(a_state, index).layer;
	}

	// No icon: its key is empty, so a line naming it shows its name alone, in the names' colour
	// (OutfitRun), and its rows and drag draw none (DrawOutfitRowOf).
	// Contract: first called once Strings is loaded (the window draws only after kDataLoaded); the
	// language does not change in a session.
	const CaptureWindow::ExistingOutfit& NothingOutfit()
	{
		static const CaptureWindow::ExistingOutfit nothing{ .name = Strings::Get(Text::kNothing), .icon = { .key = {} }, .id = OutfitRows::kNothing };
		return nothing;
	}

	const CaptureWindow::ExistingOutfit* KnownOutfit(const State& a_state, std::uint32_t a_id)
	{
		if (a_id == OutfitRows::kNothing) {
			return &NothingOutfit();
		}
		const int index = IndexOfOutfit(a_state, a_id);
		return index >= 0 ? &OutfitAt(a_state, index) : nullptr;
	}

	// The Dress page's list: its ticks, the pieces nobody carries that a Load listed
	// (State::inventoryShown) under the heading naming where they came from, with the chest
	// icon while a chest was loaded last.
	PieceList InventoryPieces(const State& a_state)
	{
		return { a_state.pieceTicked.get(), &a_state.inventoryShown, &a_state.headings[GroupIndex(CaptureWindow::PieceGroup::kNotCarried)],
			!a_state.inventorySources.empty() && a_state.inventorySources.back().chest ? Theme::HeadingIcon::kChest : Theme::HeadingIcon::kBareForm };
	}

	void SetInventoryShown(State& a_state)
	{
		auto&                    shown = a_state.inventoryShown;
		std::vector<std::string> names;
		shown.clear();
		for (const auto& source : a_state.inventorySources) {
			shown.insert(shown.end(), source.pieces.begin(), source.pieces.end());
			names.push_back(source.name);
		}
		std::ranges::sort(shown);
		shown.erase(std::ranges::unique(shown).begin(), shown.end());
		a_state.headings[GroupIndex(CaptureWindow::PieceGroup::kNotCarried)] = EditShownHeading(names);
	}

	std::vector<std::size_t> Ticked(const State& a_state, const PieceList& a_list)
	{
		std::vector<std::size_t> ticked;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (a_list.ticked[i]) {
				ticked.push_back(i);
			}
		}
		return ticked;
	}

	// The Dress page's ticks, which Save and Apply act on.
	std::vector<std::size_t> TickedPieces(const State& a_state)
	{
		return Ticked(a_state, InventoryPieces(a_state));
	}

	std::size_t CountTickedPieces(const State& a_state)
	{
		return TickedPieces(a_state).size();
	}

	// Whether Apply could give the Dress page's ticks and they are not those last dressed or given
	// (State::appliedTicks): Exit or a switch of the target asks first then, from any page. Never
	// where the ticks dress the actor (Request::onDressTicks). On a group, which the ticks give
	// nothing (docs/memo-realtime-dress.md), any change from those shown: the alert offers to
	// discard it.
	bool HasUnappliedTicks(const State& a_state)
	{
		if (a_state.request.saveOnly) {
			return false;
		}
		const auto ticked = TickedPieces(a_state);
		if (a_state.request.groupTarget) {
			return ticked != a_state.appliedTicks;
		}
		if (!a_state.request.onApply || a_state.request.onDressTicks) {
			return false;
		}
		return !ticked.empty() && ticked != a_state.appliedTicks;
	}

	// Hands the Dress page's ticks to Request::onDressTicks once they changed since the last
	// hand-over (State::handedTicks): nullopt when they are what the actor wears.
	void HandOverTicks(State& a_state)
	{
		const auto& onTicks = a_state.request.onDressTicks;
		if (!onTicks) {
			return;
		}
		auto ticked = TickedPieces(a_state);
		if (ticked == a_state.handedTicks) {
			return;
		}
		a_state.handedTicks = ticked;
		std::optional<CaptureWindow::DressTicks> ticks;
		if (ticked != a_state.wornPieces) {
			auto fromPlayer = ticked;
			std::erase_if(fromPlayer, [&a_state](std::size_t a_piece) { return a_state.request.pieces[a_piece].group != CaptureWindow::PieceGroup::kPlayer; });
			ticks = CaptureWindow::DressTicks{ .pieces = std::move(ticked), .fromPlayer = std::move(fromPlayer) };
		}
		SKSE::GetTaskInterface()->AddTask([onTicks, ticks = std::move(ticks)] { onTicks(ticks); });
	}

	// Pieces someone carries, and the list's other ones.
	bool IsListed(const State& a_state, const PieceList& a_list, std::size_t a_piece)
	{
		return a_state.request.pieces[a_piece].group != CaptureWindow::PieceGroup::kNotCarried ||
		       (a_list.shown && std::ranges::binary_search(*a_list.shown, a_piece));
	}

	std::size_t CountListedPieces(const State& a_state, const PieceList& a_list)
	{
		std::size_t listed = 0;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			listed += IsListed(a_state, a_list, i) ? 1 : 0;
		}
		return listed;
	}

	void QueuePreview(const State& a_state, std::vector<std::size_t> a_pieces)
	{
		if (const auto& onPreview = a_state.request.onPreviewPieces) {
			SKSE::GetTaskInterface()->AddTask([onPreview, pieces = std::move(a_pieces)] { onPreview(pieces); });
		}
	}

	// The outfit pages keep their selected outfit (index into
	// request.existingOutfits) on the preview, and the ticks while none is selected.
	void PreviewOutfitOrTicks(const State& a_state, int a_outfit)
	{
		QueuePreview(a_state, a_outfit >= 0 ? OutfitAt(a_state, a_outfit).pieces : TickedPieces(a_state));
	}

	// The lowest screen Y a list may reach: the window (or the popup) it is in kept within
	// kMaxWindowHeightRatio of the screen's height, with a button row under the list
	// (BeginButtonRow, EndButtonRow) and the window's padding.
	// Contract: in the window that begins as DrawWindow's, or a popup of it.
	float ListBottom()
	{
		const auto* window = ImGui::GetCurrentWindow()->RootWindow;
		const float buttons = g_pageSpacingY + ButtonRowGap() + Theme::ButtonHeight() + (std::max)(g_pageSpacingY, kBottomGap * Theme::Scale());
		return window->Pos.y + ImGui::GetIO().DisplaySize.y * kMaxWindowHeightRatio - buttons - window->WindowPadding.y;
	}

	// Height of a Theme::BeginList list exactly as tall as its rows, which take
	// `a_rowsHeight` pixels with the spacing under each, so it does not scroll,
	// capped to end by ListBottom less `a_reserved` pixels of other content under it. It is
	// at least `a_minHeight`: a child of height zero would fill the window. Whole pixels,
	// rounded up: ImGui truncates the child's inner height but not its padding, so a fractional
	// height (Modern's row gap above 1080p) a third of a pixel short of the rows shows a scroll
	// bar.
	// Contract: called with the cursor at the list's top and the item spacing the rows will be
	// laid out with.
	float FittedListHeight(float a_rowsHeight, float a_minHeight, float a_reserved)
	{
		const float fullHeight = a_rowsHeight - ImGui::GetStyle().ItemSpacing.y + Theme::ListPaddingY() * 2.0f;
		const float cap = ListBottom() - ImGui::GetCursorScreenPos().y - a_reserved;
		return std::ceil((std::max)(a_minHeight, (std::min)(fullHeight, cap)));
	}

	// FittedListHeight for rows of one height; an empty list keeps one row.
	float ListHeight(std::size_t a_rows, float a_rowHeight, float a_reserved)
	{
		return FittedListHeight(static_cast<float>((std::max)(a_rows, std::size_t{ 1 })) * a_rowHeight, a_rowHeight, a_reserved);
	}

	// Item spacing for a list's rows: the skin's row gap below each one.
	void PushListRowSpacing()
	{
		const auto& spacing = ImGui::GetStyle().ItemSpacing;
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(spacing.x, Theme::ListRowGap(spacing.y)));
	}

	void DrawError(std::string_view a_message)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
		ImGui::TextWrapped("%.*s", static_cast<int>(a_message.size()), a_message.data());
		ImGui::PopStyleColor();
	}

	// A stop for keyboard navigation over the last item, which ImGui gives none: a greyed one
	// (BeginDisabled) or text such as a "(?)" or a read-only row. The arrow keys reach it, the
	// list scrolls to it, and the caller shows the item's tooltip while it has the focus.
	// Pressing it does nothing, and the mouse is not affected. `a_id` names it in the current ID
	// scope. Returns whether it has the keyboard focus.
	// Contract: render thread, right after the item and outside its BeginDisabled (the page's
	// own, while a write runs, keeps the stop out too).
	bool FocusStandIn(const char* a_id)
	{
		const auto&  g = *ImGui::GetCurrentContext();
		const ImRect rect = g.LastItemData.Rect;
		ImGui::PushID("##standIn");
		const ImGuiID id = ImGui::GetID(a_id);
		ImGui::PopID();
		if (!ImGui::ItemAdd(rect, id, nullptr, ImGuiItemFlags_NoNavDefaultFocus)) {
			return false;
		}
		ImGui::RenderNavCursor(rect, id);
		return ImGui::IsItemFocused() && g.NavCursorVisible && g.NavHighlightItemUnderNav;
	}

	// A list row's text cut short in full, as a tooltip of its own once the mouse or the focus has
	// rested on it for ImGui's short delay: the cell under the mouse (Theme::RowClippedText), or
	// with `a_standIn` the row's name while its FocusStandIn has the focus. Nothing for text
	// shown whole. Called where the row shows no other tooltip: a mark's or a reason's stands alone.
	// Contract: right after the row, or with `a_standIn` right after its FocusStandIn, which
	// returned true and is the last item.
	void ShowClippedTip(bool a_standIn)
	{
		if (!a_standIn) {
			if (const char* text = Theme::RowClippedText(true)) {
				Theme::Tooltip(text);
			}
		} else if (const char* name = Theme::RowClippedName(); name && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) {
			Theme::Tooltip(name);
		}
	}

	// A row's own tooltip `a_tip` after its text cut short and a blank line, as ShowClippedTip
	// finds that text, but at once; `a_tip` alone for text shown whole, the text alone for an
	// empty `a_tip`.
	// Contract: as ShowClippedTip's.
	std::string AfterClippedText(const std::string& a_tip, bool a_standIn)
	{
		const char* text = a_standIn ? Theme::RowClippedName() : Theme::RowClippedText();
		if (!text) {
			return a_tip;
		}
		return a_tip.empty() ? std::string(text) : std::format("{}\n\n{}", text, a_tip);
	}

	std::string AfterClippedText(const char* a_tip, bool a_standIn)
	{
		return AfterClippedText(std::string(a_tip), a_standIn);
	}

	// A button greyed out while `a_reason` is set, which shows on hover or keyboard focus
	// (FocusStandIn); a plain Theme::Button otherwise, with `a_tooltip` (if any) on hover and
	// `a_icon` (if any) before its label, or the outfit icon `a_after` (if any) after it.
	// Returns true when clicked while enabled.
	bool ReasonButton(const char* a_label, const char* a_reason, const char* a_tooltip, Theme::HeadingIcon a_icon, const Theme::RowIcon* a_after)
	{
		ImGui::BeginDisabled(a_reason != nullptr);
		const bool clicked = a_after ? Theme::Button(a_label, *a_after) : Theme::Button(a_icon, a_label);
		bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		ImGui::EndDisabled();
		if (a_reason && FocusStandIn(a_label)) {
			hovered = true;
		}
		// After EndDisabled, so the tooltip is not drawn faded.
		const char* tooltip = a_reason ? a_reason : a_tooltip;
		if (tooltip && hovered) {
			Theme::Tooltip(tooltip);
		}
		return clicked && !a_reason;
	}

	// Read-only text under a field label, where a field's text sits (its frame padding lower):
	// Theme::LabelText leaves less than the item spacing below it, for a field's frame.
	void DrawFieldText(const char* a_text)
	{
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ImGui::GetStyle().FramePadding.y);
		ImGui::TextWrapped("%s", a_text);
	}

	// Width of a row of these buttons (Theme::Button, one item spacing apart).
	float ButtonRowWidth(std::initializer_list<RowButton> a_buttons)
	{
		float width = ImGui::GetStyle().ItemSpacing.x * static_cast<float>(a_buttons.size() - 1);
		for (const auto& button : a_buttons) {
			width += button.after ? Theme::ButtonWidth(button.label, *button.after) : Theme::ButtonWidth(button.icon, button.label);
		}
		return width;
	}

	// The cursor placed so a row of these buttons is centred in the room left on the line.
	void CentreButtonRow(std::initializer_list<RowButton> a_buttons)
	{
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (std::max)(0.0f, (ImGui::GetContentRegionAvail().x - ButtonRowWidth(a_buttons)) * 0.5f));
	}

	// The room BeginButtonRow adds above every button row, a page's or a column's, on top of
	// the item spacing under the item before it.
	float ButtonRowGap()
	{
		constexpr float kGap = 17.0f;  // pixels at 1080p, on top of one extra item spacing

		return ImGui::GetStyle().ItemSpacing.y + kGap * Theme::Scale();
	}

	// ButtonRowGap, then the cursor placed so a row of these buttons is centred.
	void BeginButtonRow(std::initializer_list<RowButton> a_buttons)
	{
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ButtonRowGap());
		CentreButtonRow(a_buttons);
	}

	// Room between the last button row (and any status line under it) and the
	// window's bottom edge, on top of the window padding. The item spacing
	// below the last item already counts toward it.
	void EndButtonRow()
	{
		ImGui::Dummy(ImVec2(0.0f, (std::max)(0.0f, kBottomGap * Theme::Scale() - ImGui::GetStyle().ItemSpacing.y)));
	}

	// A table hands the next cell the text baseline of the previous cell's last
	// line (a frame's padding), which would push the cell's first label down.
	void ResetCellBaseline()
	{
		ImGui::GetCurrentWindow()->DC.CurrLineTextBaseOffset = 0.0f;
	}

	// ImGui scores an Up or Down move by vertical distance nearly alone (an item beside the focus
	// counts as a pixel further), so a move could jump from a tab to the page, or from one of
	// BeginColumns' columns into the next. During such a move in this window, a part the focus is
	// not in (`a_holdsFocus` false) takes no part: NoNav for that frame. Left and Right still cross.
	// A focus in a popup or combo is left alone.
	// Contract: render thread, inside the window; pop it with ImGui::PopItemFlag.
	void PushNavPart(bool a_holdsFocus)
	{
		const auto& g = *ImGui::GetCurrentContext();
		const bool  vertical = g.NavMoveScoringItems && (g.NavMoveDir == ImGuiDir_Up || g.NavMoveDir == ImGuiDir_Down);
		const bool  focusHere = g.NavWindow && g.NavWindow->RootWindowForNav == g.CurrentWindow->RootWindowForNav;
		const bool  noNav = (g.CurrentItemFlags & ImGuiItemFlags_NoNav) != 0;  // an outer part's
		ImGui::PushItemFlag(ImGuiItemFlags_NoNav, noNav || (vertical && focusHere && !a_holdsFocus));
	}

	// The outfit pages' `a_count` equal columns; every table of them on a page lines up, each
	// with its own `a_id`. With `a_firstWidth`, the first column is that wide (its content) and
	// the others share the rest. When it returns true, fill the cells, each begun with
	// NextColumn, and call EndColumns with the same count, which draws the rules between them
	// (Theme::ColumnRule).
	bool BeginColumns(const char* a_id, int a_count, float a_firstWidth)
	{
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(kColumnGap * 0.5f * Theme::Scale(), ImGui::GetStyle().CellPadding.y));
		// NoClip lets the lists reach the window's edges (Theme::BeginList).
		if (!ImGui::BeginTable(a_id, a_count, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoClip)) {
			ImGui::PopStyleVar();
			return false;
		}
		for (int column = 0; column < a_count; ++column) {
			if (column == 0 && a_firstWidth > 0.0f) {
				ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthFixed, a_firstWidth);
			} else {
				ImGui::TableSetupColumn(nullptr, ImGuiTableColumnFlags_WidthStretch);
			}
		}
		return true;
	}

	// The Group List's column, BeginColumns' `a_firstWidth` on the Groups page: as wide as a
	// column of the other two-column pages, the page's extra width left to the editor.
	// Contract: called where the columns begin, the page's whole width still free.
	float GroupListWidth()
	{
		const float extra = ImGui::GetIO().DisplaySize.y * kGroupsExtraWidthRatio;
		return (ImGui::GetContentRegionAvail().x - extra - kColumnGap * Theme::Scale()) * 0.5f;
	}

	// The next cell of BeginColumns, in place of ImGui::TableNextColumn: an Up or Down move
	// enters it only from inside it (PushNavPart). A column holds the focus when the x the move
	// keeps (ImGui's scoring rect) falls in it; the outer columns reach out to either side, as a
	// list in the first one reaches the window's edge.
	void NextColumn()
	{
		auto* table = ImGui::GetCurrentTable();
		if (table->CurrentColumn >= 0) {
			ImGui::PopItemFlag();  // the previous cell's PushNavPart
		}
		ImGui::TableNextColumn();
		const auto& column = table->Columns[table->CurrentColumn];
		const float focusX = ImGui::GetCurrentContext()->NavScoringRect.GetCenter().x;
		const bool  first = table->CurrentColumn == 0;
		const bool  last = table->CurrentColumn == table->ColumnsCount - 1;
		PushNavPart((first || focusX >= column.MinX) && (last || focusX < column.MaxX));
	}

	void EndColumns(int a_count)
	{
		const auto* table = ImGui::GetCurrentTable();
		if (table->CurrentColumn >= 0) {
			ImGui::PopItemFlag();  // the last cell's PushNavPart (NextColumn)
		}
		ImGui::EndTable();
		ImGui::PopStyleVar();
		// The table is the last item: its rect spans the columns' height. A rule goes in the middle
		// of the gap between two columns.
		// Contract: ImGui keeps the table, with its columns' layout, in its pool after EndTable.
		const float top = ImGui::GetItemRectMin().y;
		const float bottom = ImGui::GetItemRectMax().y;
		for (int rule = 1; rule < a_count; ++rule) {
			Theme::ColumnRule((table->Columns[rule - 1].WorkMaxX + table->Columns[rule].WorkMinX) * 0.5f, top, bottom);
		}
	}

	void RequestCancel()
	{
		SKSE::GetTaskInterface()->AddTask([] { CaptureWindow::Close(); });
	}

	// The Dress page, the Wardrobe page, the Situations page, the Groups page, the Chests page and
	// Appearance have the tab column at the window's left edge; the pages they lead to do not.
	bool HasTabs(Page a_page)
	{
		return a_page == Page::kCapture || a_page == Page::kManage || a_page == Page::kSituations || a_page == Page::kGroups || a_page == Page::kChests ||
		       a_page == Page::kAppearance;
	}

	// The Dress page, the Wardrobe page, the Situations page, the Groups page
	// (Request::offersGroups), the Chests page (Request::offersChests), then Appearance, each
	// centred between the window's left edge and the rule. A click on another tab leaves the page
	// for it (RequestLeave). Returns whether the keyboard focus is on a tab, which keeps an Up or
	// Down move in the column (PushNavPart).
	bool DrawTabColumn(State& a_state)
	{
		struct TabOption
		{
			Theme::TabIcon icon;
			Strings::Text  name;
			Page           page;
		};
		constexpr std::array<TabOption, 6> kTabs{ {
			{ Theme::TabIcon::kDress, Strings::Text::kPageDress, Page::kCapture },
			{ Theme::TabIcon::kWardrobe, Strings::Text::kPageWardrobe, Page::kManage },
			{ Theme::TabIcon::kSituations, Strings::Text::kPageSituations, Page::kSituations },
			{ Theme::TabIcon::kGroups, Strings::Text::kPageGroups, Page::kGroups },
			{ Theme::TabIcon::kChests, Strings::Text::kPageChests, Page::kChests },
			{ Theme::TabIcon::kAppearance, Strings::Text::kPageAppearance, Page::kAppearance },
		} };

		// A tab's ID is its name's (Theme::Tab), in this scope; the language stays for the game.
		const ImGuiID focus = ImGui::GetCurrentContext()->NavId;
		const bool    focusOnTab = std::ranges::any_of(kTabs, [focus](const TabOption& a_tab) { return ImGui::GetID(Strings::Get(a_tab.name)) == focus; });

		const ImVec2 origin = ImGui::GetCursorScreenPos();
		const float  left = origin.x + Theme::TabOffsetX();
		BeginPageDisabled(a_state);
		PushNavPart(focusOnTab);
		ImGui::SetCursorScreenPos(ImVec2(left, origin.y + Theme::TabTopGap()));
		for (const auto& tab : kTabs) {
			if (a_state.request.saveOnly && (tab.page == Page::kManage || tab.page == Page::kSituations)) {
				continue;
			}
			if ((tab.page == Page::kChests && !a_state.request.offersChests) || (tab.page == Page::kGroups && !a_state.request.offersGroups)) {
				continue;
			}
			const bool selected = a_state.page == tab.page;
			if (Theme::Tab(tab.icon, Strings::Get(tab.name), selected) && !selected) {
				QueueMenuSound(kFocusSound);
				RequestLeave(a_state, { .page = tab.page });
			}
			ImGui::SetCursorScreenPos(ImVec2(left, ImGui::GetCursorScreenPos().y));  // a new line starts at the content's left edge
		}
		ImGui::PopItemFlag();
		EndPageDisabled();
		return focusOnTab;
	}

	// A pick in the target dropdown, once the page it was made on is left: the page waits,
	// greyed, while onSwitchTarget leaves the target and builds the window for `a_target`
	// (Switch), or says why it cannot (SetError).
	void RequestSwitch(State& a_state, const CaptureWindow::TargetChoice& a_target)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		SKSE::GetTaskInterface()->AddTask([onSwitch = a_state.request.onSwitchTarget, actor = a_target.actor, group = a_target.group, previewOn = a_state.previewOn] {
			onSwitch(actor, group, previewOn);
		});
	}

	// Whether `a_leave` closes the window or turns it to another target while the Dress page's
	// ticks are not applied.
	bool LeavesTicksUnapplied(const State& a_state, const PendingLeave& a_leave)
	{
		return (a_leave.exit || a_leave.switchTo) && HasUnappliedTicks(a_state);
	}

	void RequestLeave(State& a_state, PendingLeave a_leave)
	{
		const bool unapplied = LeavesTicksUnapplied(a_state, a_leave);
		if ((a_state.page == Page::kManage && HasManageEdits(a_state)) || (a_state.page == Page::kCapture && unapplied)) {
			a_state.leave = a_leave;
			a_state.openLeave = true;  // the page opens the alert in its own ID scope
			return;
		}
		if (a_leave.exit && !unapplied) {
			QueueMenuSound(kCancelSound);
		}
		const bool situations = a_state.page == Page::kSituations;
		const bool chest = a_state.page == Page::kChestEdit;
		const bool groups = a_state.page == Page::kGroups;
		if (!a_state.error.empty() && a_state.autosaveAt <= 0.0) {
			// The last write was refused, and leaving again gives its edits up. An edit made
			// since (a save still waiting) is saved first: the error may be another's (a refused
			// switch of the target).
			if (situations) {
				FillSituationForm(a_state, a_state.request.situations);
			} else if (chest) {
				FillChestForm(a_state, a_state.chest.chest);
			} else if (groups) {
				FillGroupForm(a_state, {});
			}
		} else if ((situations && SaveSituationEdits(a_state)) || (chest && SaveChestEdits(a_state)) || (groups && SaveGroupEdits(a_state))) {
			a_state.leave = a_leave;
			a_state.leaveAfterSave = true;  // FinishLeave goes once the write took
			return;
		}
		Leave(a_state, a_leave);
	}

	// The pieces a tab page keeps on the preview in place of the Dress page's ticks:
	// the Wardrobe page's selected outfit (ManagedPreview), the Situations page's selected outfit
	// (ViewedOutfitPieces); nullopt while it shows the ticks. A page that gets a
	// preview of its own adds it here.
	std::optional<std::vector<std::size_t>> PagePreview(const State& a_state, Page a_page)
	{
		if (a_page == Page::kManage && a_state.manage.outfit >= 0) {
			return ManagedPreview(a_state);
		}
		if (a_page == Page::kSituations && IndexOfOutfit(a_state, a_state.situationForm.viewedOutfit) >= 0) {
			return ViewedOutfitPieces(a_state);
		}
		return std::nullopt;
	}

	// Every heading of the Situations page is open when its tab opens, and an outfit's details
	// there close as it goes. The preview shows the opened page's own pieces (PagePreview), or
	// the ticks again when only the page left had its own.
	void Leave(State& a_state, const PendingLeave& a_leave)
	{
		if (a_state.page != Page::kCapture && LeavesTicksUnapplied(a_state, a_leave)) {
			// Another page's own edits are saved or dropped by now: the Dress page asks about its
			// ticks. Its alert's Exit or Discard Changes comes back here from the Dress page and goes.
			const PendingLeave pending = a_leave;  // a_leave may be State::leave's own
			Leave(a_state, { .page = Page::kCapture });
			a_state.leave = pending;
			a_state.openLeave = true;
			return;
		}
		if (a_leave.exit) {
			RequestCancel();
			return;
		}
		if (a_leave.switchTo) {
			a_state.pageAfterSwitch = a_leave.pageAfterSwitch;
			RequestSwitch(a_state, *a_leave.switchTo);  // Switch builds every page anew
			return;
		}
		// A tab leaves the Dress page's ticks dressed for real first (Request::onDressCommit), so
		// the page opened writes to the rows and the library as that dressing left them. With ticks
		// to go on, the page's own preview waits for that dressing's SetOutfits (previewAfterRedress),
		// which refreshes what it shows (the Wardrobe page's left-off items).
		bool committing = false;
		if (a_state.page == Page::kCapture && a_leave.page != Page::kCapture && a_state.request.onDressCommit) {
			HandOverTicks(a_state);
			committing = a_state.handedTicks != a_state.wornPieces;
			SKSE::GetTaskInterface()->AddTask([onCommit = a_state.request.onDressCommit] { onCommit(); });
		}
		const bool ownPreview = PagePreview(a_state, a_state.page).has_value();
		a_state.situationForm.viewedOutfit = 0;
		a_state.situationForm.viewedRow = -1;
		a_state.situationForm.detailsOpen = false;
		a_state.situationForm.detailsShown = false;  // so Draw keeps GoToPage's centre, not the left edge
		const int target = a_leave.page == Page::kManage ? IndexOfOutfit(a_state, a_leave.manageOutfit) : -1;
		if (target >= 0) {
			// Contract: the Wardrobe page has no unsaved edits now: leaving it with any went through
			// the unsaved-changes alert, which saved or dropped them.
			FillManageForm(a_state, target);
		}
		// By id: the chest editor's save before the leave may have moved the chests (SetOutfits).
		if (const int chest = IndexOfChest(a_state, a_leave.loadChest); chest >= 0 && !ChestAt(a_state, chest).pieces.empty()) {
			LoadChest(a_state, chest);
		}
		if (auto pieces = PagePreview(a_state, a_leave.page)) {
			if (committing) {
				a_state.previewAfterRedress = true;
			} else {
				QueuePreview(a_state, std::move(*pieces));
			}
		} else if (ownPreview) {
			QueuePreview(a_state, TickedPieces(a_state));
		}
		if (a_leave.page == Page::kSituations) {
			for (auto& entry : a_state.situationForm.entries) {
				entry.folded = false;
			}
		}
		GoToPage(a_state, a_leave.page);
	}

	LeaveChoice DrawLeavePopup(State& a_state, void (*a_drawText)(const State&), const char* a_noSave, void (*a_drawDetails)(const State&))
	{
		if (!BeginModal(kLeavePopup)) {
			return LeaveChoice::kNone;
		}
		if (!a_state.leave) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return LeaveChoice::kNone;
		}
		a_drawText(a_state);
		if (a_drawDetails) {
			a_drawDetails(a_state);
		}
		BeginButtonRow({ Strings::Get(Text::kSaveChanges), Strings::Get(Text::kDiscardChanges), Strings::Get(Text::kBack) });
		const bool save = ReasonButton(Strings::Get(Text::kSaveChanges), a_noSave);
		ImGui::SameLine();
		const bool discard = Theme::Button(Strings::Get(Text::kDiscardChanges));
		ImGui::SameLine();
		const bool back = Theme::Button(Strings::Get(Text::kBack)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = LeaveChoice::kNone;
		if (save) {
			choice = LeaveChoice::kSave;
		} else if (discard) {
			choice = LeaveChoice::kDiscard;
		} else if (back) {
			choice = LeaveChoice::kBack;
			a_state.leave.reset();
		}
		if (choice != LeaveChoice::kNone) {
			QueueMenuSound(choice == LeaveChoice::kBack ? kCancelSound : kOkSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return choice;
	}

	// A save a leave waits for: once it is over, the leave follows when it took; a refused save
	// stays, with its error.
	void FinishLeave(State& a_state)
	{
		if (!a_state.leaveAfterSave || a_state.status != Status::kEditing) {
			return;
		}
		a_state.leaveAfterSave = false;
		const auto leave = std::exchange(a_state.leave, std::nullopt);
		if (leave && a_state.error.empty()) {
			Leave(a_state, *leave);
		}
	}

	// The actor's summary line that names the outfit and the situation (`a_summary.outfit` set).
	TextRuns SummaryRuns(const CaptureWindow::ActorSummary& a_summary)
	{
		const Theme::SubtitleRun outfit{ .text = a_summary.outfit.c_str(), .rowIconKey = a_summary.iconKey, .badge = a_summary.iconBadge, .rgb = a_summary.iconBadge ? kLayerNameRgb : 0, .iconTooltip = a_summary.iconBadge ? Strings::Get(Text::kLayerIconTip) : nullptr, .isName = true };  // Nothing, with no icon, is a name too
		return RunsOf(a_summary.text, { outfit, SituationRun(a_summary.situation.c_str(), a_summary.situationIsDefault), TextRun(a_summary.gaps.c_str()) });
	}

	// Calls `a_draw` with the actor's summary line as a heading's subtitle: its plain lead, or
	// the parts naming the outfit and the situation. Returns what `a_draw` returns.
	template <class Draw>
	auto WithSummary(const CaptureWindow::ActorSummary& a_summary, Draw&& a_draw)
	{
		if (a_summary.outfit.empty()) {
			return a_draw(a_summary.lead.c_str());
		}
		const auto runs = SummaryRuns(a_summary);
		return a_draw(runs.Parts());
	}

	// `a_title` over the actor's summary line.
	void DrawSummaryHeading(const char* a_title, const CaptureWindow::ActorSummary& a_summary)
	{
		WithSummary(a_summary, [a_title](auto a_subtitle) { Theme::HeadingText(Theme::HeadingIcon::kBareForm, a_title, a_subtitle); });
	}

	// The number of the last ask handed to Request::onListTargets, never reset, so an answer
	// to an ask made before a switch or a close is never taken for a later one.
	std::uint32_t g_targetAsks = 0;

	// The title DrawTargetTitle makes a dropdown: the Dress page's over the actor's summary line,
	// the Situations page's alone; a group's name after the Groups tab's icon. A group's member
	// has the group named under the Dress page's line and as the Situations page's subtitle. With
	// `a_dropdownId` the title is a dropdown (Theme::BeginHeadingDropdown, its rows `a_rowsWidth`
	// wide): returns whether its popup is open, which the caller fills and ends
	// (Theme::EndHeadingDropdown).
	bool DrawTargetHeading(const State& a_state, const char* a_dropdownId = nullptr, float a_rowsWidth = 0.0f)
	{
		const auto& request = a_state.request;
		const auto& summary = request.actorSummary;
		const bool  situations = a_state.page == Page::kSituations;
		const auto  icon = situations ? Theme::HeadingIcon::kStar : Theme::HeadingIcon::kBareForm;
		if (!a_dropdownId) {
			// A group target always has the dropdown (OpenGroupWindow attaches its handlers), so
			// the plain title names an actor. Every window has it (AttachTargets), so the plain
			// title has no member line.
			if (situations) {
				Theme::HeadingText(icon, a_state.situationsTitle.c_str());
			} else {
				DrawSummaryHeading(a_state.dressTitle.c_str(), summary);
			}
			return false;
		}
		const auto               name = request.groupTarget ? Theme::SubtitleRun{ .text = request.actorName.c_str(), .icon = Theme::HeadingIcon::kPeople } : TextRun(request.actorName.c_str());
		const auto               title = RunsOf(situations ? Text::kSituationalOutfits : Text::kDressFor, { name });
		const Theme::SubtitleRun group{ .text = summary.memberOf.c_str(), .icon = Theme::HeadingIcon::kPeople };
		const auto               memberLine = RunsOf(Text::kSummaryMemberOf, { group });
		const bool               member = !summary.memberOf.empty() && !summary.outfit.empty();
		if (situations) {
			return member ? Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), memberLine.Parts(), a_rowsWidth) :
			                Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), nullptr, a_rowsWidth);
		}
		if (member) {
			// Ticks changed since the last dressing or Apply: an Apply would make the actor the
			// user's (Assignments' LeaveGroups), so the group's line goes. Its room stays, so the
			// list does not move under the mouse. Ticks that dress them keep them a member
			// (Request::onDressTicks).
			const bool asApplied = request.onDressTicks || TickedPieces(a_state) == a_state.appliedTicks;
			const auto line = SummaryRuns(summary);
			return Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), line.Parts(), asApplied ? memberLine.Parts() : std::span<const Theme::SubtitleRun>{},
				a_rowsWidth);
		}
		return WithSummary(summary, [&](auto a_subtitle) { return Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), a_subtitle, a_rowsWidth); });
	}

	// The title of the Dress page and of the Situations page as the target dropdown
	// (docs/target-switching.md §3): each time it opens it asks Request::onListTargets for the
	// actors and groups, listing the window's target alone until the answer comes, a line between
	// the actors and the groups; a pick of another leaves the page as a tab does (RequestLeave),
	// so the Situations page's edits are saved first, then goes to RequestSwitch. Greyed while a
	// write or a Live Preview tick runs; a save made as the Situations page is edited keeps its
	// look (BeginPageDisabled). Plain without the handlers.
	void DrawTargetTitle(State& a_state)
	{
		const auto& request = a_state.request;
		if (!request.onListTargets || !request.onSwitchTarget) {
			DrawTargetHeading(a_state);
			return;
		}
		const CaptureWindow::TargetChoice                  own{ .name = request.actorName, .current = true };
		const std::span<const CaptureWindow::TargetChoice> rows = a_state.targetsAnswered ? std::span(a_state.targets) : std::span(&own, 1);
		// A group's row has the Groups tab's icon; the window's target is a group with groupTarget.
		const auto iconOf = [&request](const CaptureWindow::TargetChoice& a_row) {
			return !a_row.group.empty() || (a_row.current && request.groupTarget) ? Theme::HeadingIcon::kPeople : Theme::HeadingIcon::kNone;
		};
		float rowsWidth = 0.0f;
		for (const auto& row : rows) {
			rowsWidth = (std::max)(rowsWidth, Theme::DropdownRowWidth(row.name.c_str(), false, iconOf(row)));
		}

		BeginPageDisabled(a_state);
		BeginItemDisabled(a_state, a_state.previewBusy);
		const bool                                 open = DrawTargetHeading(a_state, "##target", rowsWidth);
		std::optional<CaptureWindow::TargetChoice> picked;
		if (open) {
			if (!a_state.targetsOpen) {
				a_state.targetsAsk = ++g_targetAsks;
				a_state.targetsAnswered = false;
				SKSE::GetTaskInterface()->AddTask([onList = request.onListTargets, ask = a_state.targetsAsk] { onList(ask); });
			}
			for (std::size_t i = 0; i < rows.size(); ++i) {
				if (i > 0 && !rows[i].group.empty() && rows[i - 1].group.empty()) {
					ImGui::Separator();
				}
				ImGui::PushID(static_cast<int>(i));
				bool chosen = rows[i].current;
				if (Theme::DropdownRow(rows[i].name.c_str(), &chosen, false, iconOf(rows[i])) && !rows[i].current) {
					picked = rows[i];
					ImGui::CloseCurrentPopup();
				}
				ImGui::PopID();
			}
		}
		a_state.targetsOpen = open;
		Theme::EndHeadingDropdown(open);
		EndItemDisabled();
		EndPageDisabled();
		if (picked) {
			QueueMenuSound(kOkSound);
			RequestLeave(a_state, { .switchTo = *picked });
		}
	}

	// The page's heading: the Dress page's own title over the summary line and the Situations
	// page's, each the target dropdown (DrawTargetTitle); Manage Wardrobe's and the Edit page's
	// with no summary line; the Load page's the actor's name over the summary line; Appearance's
	// over where the other settings are. The Save page's tabs are its heading (DrawSaveTabs).
	void DrawTitle(State& a_state)
	{
		switch (a_state.page) {
		case Page::kCapture:
		case Page::kSituations:
			DrawTargetTitle(a_state);
			break;
		case Page::kManage:
			Theme::HeadingText(Theme::HeadingIcon::kWardrobe, Strings::Get(Text::kPageWardrobe));
			break;
		case Page::kEdit:
			Theme::HeadingRunText(RunsOf(Text::kEditHeading, { OutfitRun(a_state.editTitle, a_state.manage.icon, a_state.manage.layer) }).Parts());
			break;
		case Page::kGroups:
			Theme::HeadingText(Theme::HeadingIcon::kPeople, Strings::Get(Text::kPageGroups), Strings::Get(Text::kGroupsSubtitle));
			break;
		case Page::kChests:
			{
				const Theme::SubtitleRun dress{ .text = Strings::Get(Text::kPageDress), .icon = Theme::HeadingIcon::kBareForm };
				Theme::HeadingText(Theme::HeadingIcon::kChest, Strings::Get(Text::kPageChests), RunsOf(Text::kChestsSubtitle, { dress }).Parts());
				break;
			}
		case Page::kChestEdit:
			Theme::HeadingRunText(RunsOf(Text::kEditHeading, { ChestRun(a_state.chest.titleName) }).Parts());
			break;
		case Page::kLoad:
			DrawSummaryHeading(a_state.request.actorName.c_str(), a_state.request.actorSummary);
			break;
		case Page::kAppearance:
			Theme::HeadingText(Theme::HeadingIcon::kPalette, Strings::Get(Text::kPageAppearance), Strings::Get(Text::kAppearanceSubtitle));
			break;
		case Page::kSave:
			break;
		}
	}

	// Input over the game goes to onViewInput, in one SKSE task per frame that
	// has any, and in one each frame while the preview camera glides
	// (FreeCamera::Gliding), empty when there is none. A drag is a button held
	// since a press the window did not own; the mouse moves of the frame it was
	// held (collected by QueueInput) are a look for the left button and a pan
	// for the right. Keys count while no item is active and no popup is open
	// (WantCaptureKeyboard), the wheel while the cursor is over the game. Live
	// Preview on or off: the camera moves in the frozen game too.
	void ForwardViewInput(State& a_state)
	{
		const auto& onViewInput = a_state.request.onViewInput;
		if (!onViewInput) {
			return;
		}
		const auto&              io = ImGui::GetIO();
		CaptureWindow::ViewInput input;
		if (a_state.viewDragButton == ImGuiMouseButton_Left) {
			input.lookX = a_state.viewDragX;
			input.lookY = a_state.viewDragY;
		} else if (a_state.viewDragButton == ImGuiMouseButton_Right) {
			input.panX = a_state.viewDragX;
			input.panY = a_state.viewDragY;
		}
		a_state.viewDragX = 0.0f;
		a_state.viewDragY = 0.0f;
		a_state.viewDragButton = -1;
		for (const int button : { ImGuiMouseButton_Left, ImGuiMouseButton_Right }) {
			if (ImGui::IsMouseDown(button) && !io.MouseDownOwned[button]) {
				a_state.viewDragButton = button;
				break;
			}
		}
		if (!io.WantCaptureMouse) {
			input.zoomSteps = io.MouseWheel;
		}
		if (!io.WantCaptureKeyboard) {
			input.moveForward = (ImGui::IsKeyDown(ImGuiKey_W) ? 1.0f : 0.0f) - (ImGui::IsKeyDown(ImGuiKey_S) ? 1.0f : 0.0f);
			input.moveRight = (ImGui::IsKeyDown(ImGuiKey_D) ? 1.0f : 0.0f) - (ImGui::IsKeyDown(ImGuiKey_A) ? 1.0f : 0.0f);
			input.slow = io.KeyShift;
		}
		input.seconds = io.DeltaTime;
		const bool any = input.lookX != 0.0f || input.lookY != 0.0f || input.panX != 0.0f || input.panY != 0.0f ||
		                 input.moveForward != 0.0f || input.moveRight != 0.0f || input.zoomSteps != 0.0f;
		if (any || FreeCamera::Gliding()) {
			SKSE::GetTaskInterface()->AddTask([onViewInput, input] { onViewInput(input); });
		}
	}

	// A help text in a tooltip, wrapped to a readable width.
	void DrawHelpTooltip(const std::string& a_text)
	{
		BeginHelpTooltip();
		ImGui::TextUnformatted(a_text.c_str());
		EndHelpTooltip();
	}

	void BeginHelpTooltip()
	{
		constexpr float kWrapEms = 28.0f;  // the tooltip's text width, in font sizes

		Theme::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * kWrapEms);
	}

	void EndHelpTooltip()
	{
		ImGui::PopTextWrapPos();
		Theme::EndTooltip();
	}

	// Opens a modal popup centred on the screen, dressed as the main window (Theme::PushModalStyle,
	// DecorateWindow) and moved as it is, by a drag on its background; never with ImGui's own
	// scroll bar (one that scrolls keeps within the screen itself). With `a_centred` true it is
	// centred again at every frame, so a change of height keeps it in the middle, until a drag
	// moves it, which sets `a_centred` false. When it returns true, fill it and call
	// ImGui::EndPopup.
	// Contract: called every frame on the page that opens it: a modal that is open but not
	// submitted stays invisible and still blocks the window.
	bool BeginModal(const char* a_id, bool* a_centred)
	{
		const auto& io = ImGui::GetIO();
		const auto  centring = a_centred && *a_centred ? ImGuiCond_Always : ImGuiCond_Appearing;
		ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), centring, ImVec2(0.5f, 0.5f));
		constexpr auto flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar;
		Theme::PushModalStyle();
		const bool open = ImGui::BeginPopupModal(a_id, nullptr, flags);
		Theme::PopModalStyle();
		if (!open) {
			return false;
		}
		// A press on the background moves the window at once, which the centring undoes until
		// the press becomes a drag.
		const auto* moving = ImGui::GetCurrentContext()->MovingWindow;
		if (a_centred && moving && moving->RootWindow == ImGui::GetCurrentWindow() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
			*a_centred = false;
		}
		Theme::DecorateWindow(true);
		return true;
	}

	// --- Capture page ---------------------------------------------------------

	bool FadesNotCarried(const State& a_state, std::size_t a_piece)
	{
		return a_state.request.carriedOnly && a_state.request.pieces[a_piece].group == CaptureWindow::PieceGroup::kNotCarried;
	}

	// A blue lightning bolt on an enchanted piece, as SkyUI marks one, then a pale orange hammer
	// on a tempered one; none on others. The texts point into `a_piece`.
	PieceMarks PieceMarksOf(const CaptureWindow::Piece& a_piece)
	{
		constexpr std::uint32_t kEnchantedColor = 0xA2BEFF;  // SkyUI's enchantment mark's
		constexpr std::uint32_t kTemperedColor = 0xF2B880;   // Livery's own: SkyUI marks no tempering

		PieceMarks marks;
		const auto add = [&marks](Theme::HeadingIcon a_icon, std::uint32_t a_rgb, const std::string& a_text) {
			if (!a_text.empty()) {
				marks.marks[marks.count] = { a_icon, a_rgb };
				marks.texts[marks.count] = &a_text;
				++marks.count;
			}
		};
		add(Theme::HeadingIcon::kLightning, kEnchantedColor, a_piece.enchantment);
		add(Theme::HeadingIcon::kHammer, kTemperedColor, a_piece.temper);
		return marks;
	}

	const std::string* HoveredMarkText(const PieceMarks& a_marks)
	{
		for (std::size_t i = 0; i < a_marks.count; ++i) {
			if (Theme::RowMarkHovered(i)) {
				return a_marks.texts[i];
			}
		}
		return nullptr;
	}

	std::size_t GroupIndex(CaptureWindow::PieceGroup a_group)
	{
		return static_cast<std::size_t>(a_group);
	}

	// The headings over the groups the actor's own pieces fall in; the loaded outfit's
	// (PieceGroup::kNotCarried) follows each Load (LoadOutfit).
	void SetGroupHeadings(State& a_state)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto& request = a_state.request;
		auto&       headings = a_state.headings;
		headings[GroupIndex(Group::kLiveryOutfit)] = Strings::Format(Text::kGroupWornOutfit, request.outfitName);
		headings[GroupIndex(Group::kLiveryLayer)] = Strings::Format(Text::kGroupWornLayer, request.layerName);
		headings[GroupIndex(Group::kNotInLibrary)] = Strings::Get(Text::kGroupNotInWardrobe);
		headings[GroupIndex(Group::kUnmanaged)] = Strings::Get(Text::kGroupUnmanaged);
		headings[GroupIndex(Group::kCarried)] = request.inventoryOwner.empty() ? std::string{ Strings::Get(Text::kGroupInventory) } :
		                                                                         Strings::Format(Text::kGroupPlayerInventory, request.inventoryOwner);
		// Theme::ListHeadingHelp adds its "(?)".
		const std::string player = request.playerName.empty() ? Strings::Get(Text::kPlayer) : request.playerName;
		headings[GroupIndex(Group::kPlayer)] = Strings::Format(Text::kGroupPlayerInventory, player);
		headings[GroupIndex(Group::kNotCarried)].clear();
	}

	// The column's order of two pieces: negative, zero or positive.
	int CompareColumn(const CaptureWindow::Piece& a_left, const CaptureWindow::Piece& a_right, int a_column)
	{
		switch (a_column) {
		case kTypeColumn:
			return a_left.typeOrder - a_right.typeOrder;
		case kSlotColumn:
			return a_left.slotOrder - a_right.slotOrder;
		default:
			return 0;  // the name decides below
		}
	}

	// Orders the pieces for the list: by group, as the headings go, then by the sorted
	// column (Type in SkyUI's order, Slot by the lowest slot), the name breaking ties, all of it reversed
	// while descending. Run at Open and on a click on a column label, never per frame.
	void SortPieces(State& a_state)
	{
		const auto& pieces = a_state.request.pieces;
		auto&       order = a_state.pieceOrder;
		order.resize(pieces.size());
		for (std::size_t i = 0; i < order.size(); ++i) {
			order[i] = i;
		}
		std::ranges::sort(order, [&](std::size_t a_left, std::size_t a_right) {
			const auto& left = pieces[a_left];
			const auto& right = pieces[a_right];
			if (left.group != right.group) {
				return left.group < right.group;
			}
			int compared = CompareColumn(left, right, a_state.sortColumn);
			if (compared == 0) {
				compared = _stricmp(left.name.c_str(), right.name.c_str());
			}
			if (compared == 0) {
				return a_left < a_right;
			}
			return a_state.sortDescending ? compared > 0 : compared < 0;
		});
	}

	// SetOutfits after the captured actor was redressed with the window open:
	// the Dress page lists their pieces as they are now, ticks the ones they wear and lets
	// the loaded outfit go, as if the window had just opened.
	// Contract: `a_pieces.groups` has one group per request.pieces.
	void FollowActorPieces(State& a_state, const CaptureWindow::ActorPieces& a_pieces)
	{
		auto& request = a_state.request;
		for (std::size_t i = 0; i < request.pieces.size(); ++i) {
			request.pieces[i].group = a_pieces.groups[i];
			a_state.pieceTicked[i] = false;
		}
		for (const auto index : a_pieces.ticked) {
			a_state.pieceTicked[index] = true;
		}
		a_state.wornPieces = a_pieces.ticked;
		request.outfitName = a_pieces.outfitName;
		request.wornOutfit = a_pieces.wornOutfit;
		request.wornSituation = a_pieces.wornSituation;
		request.wornFor = a_pieces.wornFor;
		request.wornLayer = a_pieces.wornLayer;
		request.layerName = a_pieces.layerName;
		request.wornLayerFor = a_pieces.wornLayerFor;
		a_state.memberLayer = a_pieces.memberLayer;
		a_state.loadedOutfit = -1;
		a_state.inventorySources.clear();
		SetInventoryShown(a_state);
		SortPieces(a_state);
	}

	// After SetOutfits: what the Dress page has loaded follows the library and the chests.
	// A whole one brings its pieces as they are now, one a later Load narrowed those it still
	// has; one that is gone or brings nothing leaves, its name with it.
	void FollowInventorySources(State& a_state)
	{
		auto& sources = a_state.inventorySources;
		for (auto& source : sources) {
			const int index = source.chest ? IndexOfChest(a_state, source.id) : IndexOfOutfit(a_state, source.id);
			if (index < 0) {
				source.pieces.clear();
				continue;
			}
			const auto& pieces = source.chest ? ChestAt(a_state, index).pieces : OutfitAt(a_state, index).pieces;
			source.name = source.chest ? ChestAt(a_state, index).name : OutfitAt(a_state, index).name;
			if (source.whole) {
				source.pieces = pieces;
			} else {
				std::erase_if(source.pieces, [&pieces](std::size_t a_piece) { return !std::ranges::binary_search(pieces, a_piece); });
			}
		}
		std::erase_if(sources, [](const ShownSource& a_source) { return a_source.pieces.empty(); });
		SetInventoryShown(a_state);
	}

	// After SetOutfits: the pieces Livery put on from Request::wornOutfit keep their heading
	// under the outfit's name now. When it has left the library they move under the
	// Not in Wardrobe heading, and Apply no longer offers to update it.
	void FollowWornOutfit(State& a_state)
	{
		auto& request = a_state.request;
		// The layer over it likewise: its name now, or no layer named once it has left.
		if (const int layer = IndexOfOutfit(a_state, request.wornLayer); layer >= 0) {
			request.layerName = OutfitAt(a_state, layer).name;
		} else if (request.wornLayer != 0) {
			request.wornLayer = 0;
			request.layerName.clear();
			for (auto& piece : request.pieces) {
				if (piece.group == CaptureWindow::PieceGroup::kLiveryLayer) {
					piece.group = CaptureWindow::PieceGroup::kNotInLibrary;
				}
			}
			SortPieces(a_state);
		}
		if (request.wornOutfit == 0 || request.wornOutfit == OutfitRows::kNothing) {
			return;  // Nothing is no library outfit to leave the library
		}
		if (const int index = IndexOfOutfit(a_state, request.wornOutfit); index >= 0) {
			request.outfitName = OutfitAt(a_state, index).name;
			return;
		}
		request.wornOutfit = 0;
		request.wornSituation.clear();
		request.wornFor = Situations::Situation::kDefault;
		request.outfitName.clear();
		for (auto& piece : request.pieces) {
			if (piece.group == CaptureWindow::PieceGroup::kLiveryOutfit) {
				piece.group = CaptureWindow::PieceGroup::kNotInLibrary;
			}
		}
		SortPieces(a_state);
	}

	// Name takes what Type and Slot leave at the list's right end, each of them as wide
	// as its widest text, or its label with room for the sort arrow; Slot no wider than four
	// slots, a longer list ending in an ellipsis. Without Slot (State::showSlots), Type ends at
	// the right end. Name starts past the pieces' icons.
	std::array<float, 3> ColumnPositions(const State& a_state)
	{
		constexpr const char* kWidestSlots = "00, 00, 00, 00";  // the Slot column's widest

		const float labelRoom = ImGui::GetFontSize();  // the small-font label's arrow and its gap fit in a body-font em
		const float slotLabel = ImGui::CalcTextSize(Strings::Get(Text::kColumnSlot)).x + labelRoom;
		float       typeWidth = ImGui::CalcTextSize(Strings::Get(Text::kColumnType)).x + labelRoom;
		float       slotWidth = slotLabel;
		for (const auto& piece : a_state.request.pieces) {
			typeWidth = (std::max)(typeWidth, ImGui::CalcTextSize(piece.type.c_str()).x);
			slotWidth = (std::max)(slotWidth, ImGui::CalcTextSize(piece.slotText.c_str()).x);
		}
		slotWidth = (std::min)(slotWidth, (std::max)(slotLabel, ImGui::CalcTextSize(kWidestSlots).x));
		const float slotX = (std::max)(0.0f, Theme::ColumnsWidth() - slotWidth);
		const float nameX = Theme::RowIconRoom();
		const float typeRight = a_state.showSlots ? slotX - Theme::ColumnGap() : Theme::ColumnsWidth();
		const float typeX = (std::max)(nameX, typeRight - typeWidth);
		return { nameX, typeX, slotX };
	}

	// Ticking a piece unticks the ticked ones sharing a body slot with it, as
	// equipping it takes them off; their onPieceToggled tasks go first.
	void UntickSharingSlots(State& a_state, const PieceList& a_list, std::size_t a_index)
	{
		const auto& pieces = a_state.request.pieces;
		const auto& onToggled = a_state.request.onPieceToggled;
		for (std::size_t j = 0; j < pieces.size(); ++j) {
			if (j == a_index || !a_list.ticked[j] || (pieces[j].slots & pieces[a_index].slots) == 0) {
				continue;
			}
			a_list.ticked[j] = false;
			if (onToggled) {
				SKSE::GetTaskInterface()->AddTask([onToggled, j] { onToggled(j, false); });
			}
		}
	}

	// The groups that have a listed piece, so their headings show.
	std::size_t CountListedGroups(const State& a_state, const PieceList& a_list)
	{
		std::array<bool, kPieceGroupCount> listed{};
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (IsListed(a_state, a_list, i)) {
				listed[GroupIndex(a_state.request.pieces[i].group)] = true;
			}
		}
		return static_cast<std::size_t>(std::ranges::count(listed, true));
	}

	// A group's icon: a backpack over carried pieces, a dressed form over worn
	// ones, the layer badge's diamonds over a worn layer's, a bare form over a loaded outfit's.
	Theme::HeadingIcon GroupIcon(CaptureWindow::PieceGroup a_group)
	{
		using Group = CaptureWindow::PieceGroup;
		switch (a_group) {
		case Group::kCarried:
		case Group::kPlayer:
			return Theme::HeadingIcon::kBackpack;
		case Group::kNotCarried:
			return Theme::HeadingIcon::kBareForm;
		case Group::kLiveryLayer:
			return Theme::HeadingIcon::kLayers;
		default:
			return Theme::HeadingIcon::kDressedForm;
		}
	}

	// The Dress page's ticks Reset gives (docs/memo-realtime-dress.md): the listed pieces of the
	// library outfit they wear and of the layer over it, as they are worn together (LayeredOver);
	// nullopt where Reset is not offered: another list, ticks that do not dress the actor
	// (Request::onDressTicks), no library outfit as their base, or those ticks already.
	std::optional<std::vector<std::size_t>> ResetTicks(const State& a_state, const PieceList& a_list)
	{
		const auto& request = a_state.request;
		const int   base = IndexOfOutfit(a_state, request.wornOutfit);
		if (a_list.ticked != a_state.pieceTicked.get() || !request.onDressTicks || request.saveOnly || base < 0) {
			return std::nullopt;
		}
		const auto listed = [&](std::vector<std::size_t> a_pieces) {
			std::erase_if(a_pieces, [&](std::size_t a_piece) { return !IsListed(a_state, a_list, a_piece); });
			return a_pieces;
		};
		const int  layer = IndexOfOutfit(a_state, request.wornLayer);
		const auto layerPieces = layer >= 0 ? listed(OutfitAt(a_state, layer).pieces) : std::vector<std::size_t>{};
		auto       worn = LayeredOver(a_state, listed(OutfitAt(a_state, base).pieces), layerPieces, layer >= 0 && OutfitAt(a_state, layer).keepBeneath);
		return worn == Ticked(a_state, a_list) ? std::nullopt : std::optional{ std::move(worn) };
	}

	// Reset: the list's ticks become `a_ticks`, each change to onPieceToggled (the live preview) in
	// its own SKSE task, the unticks first, so no piece goes on over another in its slot.
	void ResetTicksTo(const State& a_state, const PieceList& a_list, const std::vector<std::size_t>& a_ticks)
	{
		const auto& onToggled = a_state.request.onPieceToggled;
		for (const bool on : { false, true }) {
			for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
				if (a_list.ticked[i] == on || std::ranges::binary_search(a_ticks, i) != on) {
					continue;
				}
				a_list.ticked[i] = on;
				if (onToggled) {
					SKSE::GetTaskInterface()->AddTask([onToggled, i, on] { onToggled(i, on); });
				}
			}
		}
	}

	// A group's heading inside the list: greyed, in the label font, left of the names, its icon
	// first (GroupIcon). The player's group explains, on hover of its "(?)" or with the heading
	// in the keyboard focus, what Apply does with its pieces and what it leaves out. The worn
	// outfit's ends in Reset while `a_reset` (ResetTicks) offers it, which names the outfit on
	// hover. Returns true when Reset is clicked.
	bool DrawGroupHeading(const State& a_state, const PieceList& a_list, CaptureWindow::PieceGroup a_group, bool a_reset)
	{
		const bool  notCarried = a_group == CaptureWindow::PieceGroup::kNotCarried;
		const auto& heading = notCarried ? *a_list.heading : a_state.headings[GroupIndex(a_group)];
		const auto  icon = notCarried ? a_list.shownIcon : GroupIcon(a_group);
		if (a_group == CaptureWindow::PieceGroup::kLiveryOutfit && a_reset) {
			bool       hovered = false;
			const bool reset = Theme::ListHeadingLink(heading.c_str(), icon, Strings::Get(Text::kReset), &hovered);
			if (hovered) {
				Theme::BeginTooltip();
				RunLine(Text::kResetTip, { OutfitRun(OutfitAt(a_state, IndexOfOutfit(a_state, a_state.request.wornOutfit))) });
				ImGui::TextUnformatted(Strings::Get(Text::kResetTipAdded));
				Theme::EndTooltip();
			}
			return reset;
		}
		if (a_group != CaptureWindow::PieceGroup::kPlayer) {
			Theme::ListHeading(heading.c_str(), icon);
			return false;
		}
		const bool hovered = Theme::ListHeadingHelp(heading.c_str(), icon);
		if (!FocusStandIn("##playerHelp") && !hovered) {
			return false;
		}
		const auto& name = a_state.request.actorName;
		const auto  apply = Strings::Format(a_state.request.movesFromPlayer ? Text::kPlayerHelpMove : Text::kPlayerHelpCopy, name);
		const auto* notListed = Strings::Get(a_state.request.protectsFavorites ? Text::kPlayerHelpNotListedFavorites : Text::kPlayerHelpNotListed);
		DrawHelpTooltip(apply + "\n" + notListed);
		return false;
	}

	// Height of the piece list with every listed piece and heading in view, capped as
	// ListHeight caps it with what the Dress and Edit pages have under it: the count line, the
	// Add from Chest... line and the Live Preview line, and on the Edit page the Keep items
	// beneath line, a frame's height each at most.
	// Contract: called with the list's row spacing pushed.
	float PieceListHeight(const State& a_state, const PieceList& a_list)
	{
		// And on a far target the Preview on #{Name} line (DrawInViewToggle).
		const float linesUnder = (a_state.page == Page::kEdit ? 4.0f : 3.0f) + (a_state.request.inViewName.empty() ? 0.0f : 1.0f);

		const float spacing = ImGui::GetStyle().ItemSpacing.y;
		const float rowsHeight = static_cast<float>(CountListedPieces(a_state, a_list)) * (ImGui::GetFrameHeight() + spacing) +
		                         static_cast<float>(CountListedGroups(a_state, a_list)) * (Theme::ListHeadingHeight() + spacing);
		return FittedListHeight(rowsHeight, ImGui::GetFrameHeightWithSpacing(), linesUnder * (ImGui::GetFrameHeight() + g_pageSpacingY));
	}

	// The column labels, then the listed pieces under their groups' headings, a tick row
	// each; unticked pieces are left out of the outfit. A click on a label sorts by its
	// column, a second one reverses the order (both pages share the order). Each tick goes
	// to onPieceToggled (the live preview) in its own SKSE task, queued in click order; so does
	// each change of Reset on the worn outfit's heading (ResetTicks), which counts as a toggle.
	// Contract: a piece that is not listed is never ticked: on the Dress page only Load
	// ticks a piece nobody carries, and the next Load sets every tick again; the Edit page
	// lists every edited piece it opened with.
	bool DrawPieceRows(State& a_state, const PieceList& a_list, bool a_eachPiece)
	{
		bool              anyToggled = false;
		const auto&       pieces = a_state.request.pieces;
		const auto&       onToggled = a_state.request.onPieceToggled;
		const bool        locked = a_state.request.saveOnly;
		const auto        positions = ColumnPositions(a_state);
		const auto        columnLabels = ColumnLabels();
		const std::size_t columns = a_state.showSlots ? columnLabels.size() : static_cast<std::size_t>(kSlotColumn);  // Slot is the last
		const auto        labels = std::span(columnLabels).first(columns);
		const auto        columnX = std::span<const float>(positions).first(columns);
		if (const int clicked = Theme::HeaderRow(labels, columnX, a_state.sortColumn, a_state.sortDescending); clicked >= 0) {
			QueueMenuSound(kFocusSound);
			a_state.sortDescending = clicked == a_state.sortColumn && !a_state.sortDescending;
			a_state.sortColumn = clicked;
			SortPieces(a_state);
			Settings::SetItemSort({ a_state.sortColumn, a_state.sortDescending });
		}
		const auto reset = ResetTicks(a_state, a_list);
		bool       resetClicked = false;
		PushListRowSpacing();  // popped before EndList, so the gap below the list is the normal one
		if (Theme::BeginList("pieces", PieceListHeight(a_state, a_list))) {
			std::size_t group = kPieceGroupCount;  // none drawn yet
			for (const auto i : a_state.pieceOrder) {
				if (!IsListed(a_state, a_list, i)) {
					continue;
				}
				if (GroupIndex(pieces[i].group) != group) {
					group = GroupIndex(pieces[i].group);
					resetClicked = DrawGroupHeading(a_state, a_list, pieces[i].group, reset.has_value()) || resetClicked;
				}
				ImGui::PushID(static_cast<int>(i));
				const std::array<const char*, 3> cells{ pieces[i].name.c_str(), pieces[i].type.c_str(), pieces[i].slotText.c_str() };
				// Save only: the row takes no click and shows no hover, yet does not grey (DisabledAlpha 1).
				ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, locked ? 1.0f : ImGui::GetStyle().DisabledAlpha);
				ImGui::BeginDisabled(locked);
				// Times the current alpha: a page greyed by BeginDisabled stays greyer still.
				const bool faded = FadesNotCarried(a_state, i);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				const auto marks = PieceMarksOf(pieces[i]);
				const bool toggled =
					Theme::TickRow(std::span(cells).first(columns), columnX, &a_list.ticked[i], { pieces[i].icon, pieces[i].iconColor }, marks.Shown());
				if (faded) {
					ImGui::PopStyleVar();
				}
				if (const auto* hint = HoveredMarkText(marks)) {
					Theme::Tooltip(hint->c_str());
				} else if (faded && ImGui::IsItemHovered()) {
					Theme::Tooltip(AfterClippedText(kNotCarriedHint).c_str());
				} else {
					ShowClippedTip();
				}
				ImGui::EndDisabled();
				ImGui::PopStyleVar();
				// Save only: the keyboard still reaches the row, so the list scrolls.
				if (locked && FocusStandIn("##row")) {
					if (faded) {
						Theme::Tooltip(AfterClippedText(kNotCarriedHint, true).c_str());
					} else {
						ShowClippedTip(true);
					}
				}
				if (toggled) {
					QueueMenuSound(kFocusSound);
					anyToggled = true;
					if (a_list.ticked[i]) {
						UntickSharingSlots(a_state, a_list, i);
					}
					if (onToggled && a_eachPiece) {
						SKSE::GetTaskInterface()->AddTask([onToggled, i, ticked = a_list.ticked[i]] { onToggled(i, ticked); });
					}
				}
				ImGui::PopID();
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		if (resetClicked && reset) {
			QueueMenuSound(kFocusSound);
			ResetTicksTo(a_state, a_list, *reset);
			anyToggled = true;
		}
		return anyToggled;
	}

	// A link of the count line, greyed with `a_reason` (shown on hover or keyboard focus), else
	// with `a_tip` on hover. Returns true when clicked.
	bool DrawCountLink(const State& a_state, const char* a_name, const char* a_reason, const char* a_tip, Theme::HeadingIcon a_icon, Theme::LinkLine a_line)
	{
		BeginItemDisabled(a_state, a_reason != nullptr);
		const bool clicked = Theme::LabelLink(kAddFrom, a_line, a_icon, a_name);
		bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		EndItemDisabled();
		if (a_reason && FocusStandIn(a_name)) {
			hovered = true;
		}
		// After EndDisabled, so the tooltip is not drawn faded.
		if (hovered) {
			Theme::Tooltip(a_reason ? a_reason : a_tip);
		}
		return clicked;
	}

	// The count line under the list; on the Dress and Edit pages (`a_withLinks`) it ends in
	// `Add from Wardrobe...`, which opens the Load page and is greyed while the library is
	// empty, with Request::offersChests `Add from Chest...` on the line below it, greyed while
	// there is no chest. With `a_unequipAll` (the Dress page), `Unequip All` at the left end of
	// that line, or of a line of its own without it. Returns which link was clicked.
	CountLinks DrawPieceCount(const State& a_state, const PieceList& a_list, bool a_withLinks, bool a_unequipAll)
	{
		const auto ticked = Ticked(a_state, a_list).size();
		Theme::CountText(Strings::Format(Text::kItemsSelected, ticked, CountListedPieces(a_state, a_list)).c_str(), false);
		CountLinks links;
		bool       chestLine = false;
		if (a_withLinks) {
			const auto* noOutfits = ReasonIf(a_state.request.existingOutfits.empty(), kNoOutfits);
			links.wardrobe = DrawCountLink(a_state, Strings::Get(Text::kAddFromWardrobe), noOutfits, Strings::Get(Text::kAddFromWardrobeTip), Theme::HeadingIcon::kWardrobe);
			if (a_state.request.offersChests) {
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + kLinkRowGap * Theme::Scale());
				const auto* noChests = ReasonIf(a_state.request.chests.empty(), kNoChests);
				links.chest = DrawCountLink(a_state, Strings::Get(Text::kAddFromChest), noChests, Strings::Get(Text::kAddFromChestTip), Theme::HeadingIcon::kChest,
					Theme::LinkLine::kNext);
				chestLine = true;
			}
		}
		if (a_unequipAll) {
			if (!chestLine) {
				// A line of its own, as the chest link's would be, for LeftLineLink to sit on.
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + kLinkRowGap * Theme::Scale());
				ImGui::Dummy(ImVec2(0.0f, 0.0f));
			}
			links.unequipAll = Theme::LeftLineLink(Strings::Get(Text::kUnequipAll));
			if (ImGui::IsItemHovered()) {
				Theme::Tooltip(Strings::Get(Text::kUnequipAllTip));
			}
		}
		return links;
	}

	// Unequip All: unticks every item of the list, each untick to onPieceToggled (the live
	// preview) in its own SKSE task, as a click on its tick would.
	void UntickAll(const State& a_state, const PieceList& a_list)
	{
		const auto& onToggled = a_state.request.onPieceToggled;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (!a_list.ticked[i]) {
				continue;
			}
			a_list.ticked[i] = false;
			if (onToggled) {
				SKSE::GetTaskInterface()->AddTask([onToggled, i] { onToggled(i, false); });
			}
		}
	}

	// Restore Outfit and its "(?)" at the right end of the Live Preview line, while Livery dresses
	// the character (Request::dressed, Request::onRestore). Returns true when it is clicked.
	// Contract: right after DrawPreviewToggle, on its line.
	bool DrawRestoreLink(const State& a_state)
	{
		if (!a_state.request.onRestore || !a_state.request.dressed) {
			return false;
		}
		bool       hovered = false;
		const bool restore = Theme::LineHelpLink(Strings::Get(Text::kRestoreOutfit), &hovered);
		if (hovered) {
			DrawHelpTooltip(a_state.request.actorIsPlayer ? Strings::Get(Text::kRestoreOutfitHelpYou) :
															Strings::Format(Text::kRestoreOutfitHelp, a_state.request.actorName));
		}
		return restore;
	}

	// Where a refusal of the preview is told: over the greyed Live Preview tick, or on a far
	// target over the greyed Preview on #{Name} tick, Live Preview keeping its own reason.
	// Contract: under the window state's mutex.
	std::string& PreviewNoteOf(State& a_state)
	{
		return a_state.request.inViewName.empty() ? a_state.request.previewNote : a_state.inViewNote;
	}

	// Turns the live preview on or off and the game's freeze the other way; the
	// camera and the window's place stay. A refusal greys the tick with the reason.
	// Contract: game thread (SKSE task queued by DrawPreviewToggle or DrawInViewToggle). Open and
	// Close run only there too, so the session cannot change between the two
	// locks; the handlers run outside the lock, as they dress the actor.
	void ApplyPreviewToggle(unsigned a_session, bool a_on, const std::vector<std::size_t>& a_pieces)
	{
		auto&                                                       state = GetState();
		std::function<std::string(const std::vector<std::size_t>&)> onPreviewOn;
		std::function<void()>                                       onPreviewOff;
		{
			const std::scoped_lock lock(state.mutex);
			if (state.status == Status::kClosed || state.session != a_session) {
				return;
			}
			onPreviewOn = state.request.onPreviewOn;
			onPreviewOff = state.request.onPreviewOff;
		}
		std::string reason;
		if (a_on) {
			reason = onPreviewOn(a_pieces);
		} else {
			onPreviewOff();
		}
		const bool on = a_on && reason.empty();
		{
			const std::scoped_lock lock(state.mutex);
			state.previewBusy = false;
			state.previewOn = on;
			PreviewNoteOf(state) = std::move(reason);
			state.frozeGame = !on;
		}
		SetGameFrozen(!on);
	}

	// The Live Preview help on hover of its "(?)": what the preview does, then
	// the camera controls. One item per line, so the gaps between lines can be
	// set: a newline inside one text keeps the font's own line height.
	void DrawPreviewHelpTooltip()
	{
		constexpr std::array<Text, 5> kControls{ Text::kPreviewCamera, Text::kPreviewLeftDrag, Text::kPreviewRightDrag, Text::kPreviewWheel, Text::kPreviewMove };
		constexpr float               kLineGap = 2.0f;     // pixels at 1080p, between lines
		constexpr float               kSummaryGap = 8.0f;  // pixels at 1080p, between the summary and the controls

		Theme::BeginTooltip();
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, kLineGap * Theme::Scale()));
		ImGui::TextUnformatted(Strings::Get(Text::kPreviewSummary));
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (kSummaryGap - kLineGap) * Theme::Scale());
		for (const auto line : kControls) {
			ImGui::TextUnformatted(Strings::Get(line));
		}
		ImGui::PopStyleVar();
		Theme::EndTooltip();
	}

	// The Live Preview tick: greyed, with the reason on hover, when the preview
	// cannot be on; each click queues ApplyPreviewToggle with the list's ticked (or `a_shown`'s)
	// pieces of that moment, so the piece clicks queued after it apply on top. A
	// "(?)" beside it explains the preview and its camera controls on hover.
	void DrawPreviewToggle(State& a_state, const PieceList& a_list, std::vector<std::size_t> (*a_shown)(const State&))
	{
		const auto& note = a_state.request.previewNote;
		const bool  available = note.empty() && a_state.request.onPreviewOn && a_state.request.onPreviewOff;
		bool        on = a_state.previewOn && a_state.request.inViewName.empty();  // a far target's preview is DrawInViewToggle's
		ImGui::BeginDisabled(!available || a_state.previewBusy);
		Theme::SectionGap();  // a field of its own, with no label
		const bool clicked = Theme::Checkbox(Strings::Get(Text::kLivePreview), &on);
		bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		ImGui::EndDisabled();
		if (!note.empty() && FocusStandIn("Live Preview")) {
			hovered = true;
		}
		// After EndDisabled, so the tooltip is not drawn faded.
		if (hovered && !note.empty()) {
			Theme::Tooltip(note.c_str());
		}
		// Outside BeginDisabled, so the help stays readable while the tick is greyed.
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		const bool helpHovered = ImGui::IsItemHovered();
		if (FocusStandIn("##previewHelp") || helpHovered) {
			DrawPreviewHelpTooltip();
		}
		if (clicked && available && !a_state.previewBusy) {
			QueueMenuSound(kFocusSound);
			a_state.previewBusy = true;
			SKSE::GetTaskInterface()->AddTask(
				[session = a_state.session, on, pieces = a_shown ? a_shown(a_state) : Ticked(a_state, a_list)] { ApplyPreviewToggle(session, on, pieces); });
		}
	}

	// The far target's preview on the actor in view (docs/target-switching.md §6): the tick turns it
	// on and off as Live Preview's does, the game running while it is on. Greyed, with the reason
	// on hover, when it cannot be on; else its tooltip says what it does.
	void DrawInViewToggle(State& a_state, const PieceList& a_list, std::vector<std::size_t> (*a_shown)(const State&))
	{
		if (a_state.request.inViewName.empty()) {
			return;
		}
		const auto& note = a_state.inViewNote;
		const bool  available = note.empty() && a_state.request.onPreviewOn && a_state.request.onPreviewOff;
		bool        on = a_state.previewOn;
		ImGui::BeginDisabled(!available || a_state.previewBusy);
		const bool clicked = Theme::Checkbox(a_state.inViewLabel.c_str(), &on);
		bool       hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		ImGui::EndDisabled();
		if (!note.empty() && FocusStandIn("##inViewPreview")) {
			hovered = true;
		}
		// After EndDisabled, so the tooltip is not drawn faded.
		if (hovered) {
			Theme::Tooltip(note.empty() ? a_state.inViewTip.c_str() : note.c_str());
		}
		if (clicked && available && !a_state.previewBusy) {
			QueueMenuSound(kFocusSound);
			a_state.previewBusy = true;
			SKSE::GetTaskInterface()->AddTask(
				[session = a_state.session, on, pieces = a_shown ? a_shown(a_state) : Ticked(a_state, a_list)] { ApplyPreviewToggle(session, on, pieces); });
		}
	}

	// The library outfit Livery has on the actor: index into request.existingOutfits, -1 for none.
	int WornOutfitIndex(const State& a_state)
	{
		const auto& outfits = a_state.request.existingOutfits;
		const auto  found = std::ranges::find(outfits, a_state.request.wornOutfit, &CaptureWindow::ExistingOutfit::id);
		return a_state.request.wornOutfit != 0 && found != outfits.end() ? static_cast<int>(found - outfits.begin()) : -1;
	}

	// The loaded pieces of the layer the actor wears (Request::wornLayer), which the Dress page
	// lists and applies apart from the rest (docs/ui-redesign.md §5); none with no layer worn.
	const std::vector<std::size_t>& WornLayerPieces(const State& a_state)
	{
		static const std::vector<std::size_t> none;
		const int                             layer = IndexOfOutfit(a_state, a_state.request.wornLayer);
		return layer >= 0 ? OutfitAt(a_state, layer).pieces : none;
	}

	// `a_pieces` less the pieces of the layer they wear: what Apply takes as their outfit.
	std::vector<std::size_t> WithoutLayer(const State& a_state, std::vector<std::size_t> a_pieces)
	{
		const auto& layer = WornLayerPieces(a_state);
		std::erase_if(a_pieces, [&layer](std::size_t a_piece) { return std::ranges::binary_search(layer, a_piece); });
		return a_pieces;
	}

	// The ticks less the pieces of the layer they wear.
	std::vector<std::size_t> BaseTicks(const State& a_state)
	{
		return WithoutLayer(a_state, TickedPieces(a_state));
	}

	// The ticked pieces of the layer they wear.
	std::vector<std::size_t> TickedLayer(const State& a_state)
	{
		auto pieces = WornLayerPieces(a_state);
		std::erase_if(pieces, [&a_state](std::size_t a_piece) { return !a_state.pieceTicked[a_piece]; });
		return pieces;
	}

	// Whether the layer they wear keeps the items beneath (ExistingOutfit::keepBeneath).
	bool WornLayerKeepsBeneath(const State& a_state)
	{
		const int layer = IndexOfOutfit(a_state, a_state.request.wornLayer);
		return layer >= 0 && OutfitAt(a_state, layer).keepBeneath;
	}

	// The armor (FormIDs) row `a_row` (an id of request.situations, nullopt for none) has
	// library outfit `a_outfit` leave off.
	std::vector<std::uint32_t> LeftOffOn(const State& a_state, std::optional<Situations::Situation> a_row, std::uint32_t a_outfit)
	{
		const auto& rows = a_state.request.assigned;
		const auto  found = a_row ? std::ranges::find(a_state.request.situations, *a_row, &CaptureWindow::SituationInfo::situation) : a_state.request.situations.end();
		const auto  row = static_cast<std::size_t>(found - a_state.request.situations.begin());
		return row < rows.size() ? OutfitRows::ExcludedOf(rows[row].row, a_outfit) : std::vector<std::uint32_t>{};
	}

	// What the ticks of the layer's pieces ask (CaptureWindow::LayerApply): the armor of those
	// left unticked, or that the layer comes off with none of them ticked and one unticked the
	// row did not leave off already (or every one); nothing with no layer. A piece the ticked
	// pieces beneath keep off (LayerPieces) is not left unticked, unless the row leaves it off
	// already, so Apply keeps a layer whose pieces they all keep off.
	// `only` with no library outfit under it and the other ticks as they wear them.
	CaptureWindow::LayerApply LayerApplyOf(const State& a_state)
	{
		CaptureWindow::LayerApply apply;
		const auto&               layer = WornLayerPieces(a_state);
		if (layer.empty()) {
			return apply;
		}
		const auto                 beneath = BaseTicks(a_state);
		const auto                 ticked = TickedLayer(a_state);
		const bool                 keeps = WornLayerKeepsBeneath(a_state);
		const auto                 leftOff = LeftOffOn(a_state, a_state.request.wornLayerFor, a_state.request.wornLayer);
		std::vector<std::uint32_t> unticked;
		bool                       newlyUnticked = false;
		for (const auto piece : layer) {
			if (a_state.pieceTicked[piece]) {
				continue;
			}
			const auto armor = a_state.request.pieces[piece].armor;
			const bool wasLeftOff = std::ranges::find(leftOff, armor) != leftOff.end();
			auto       with = ticked;
			with.push_back(piece);
			const auto worn = LayerPieces(a_state, beneath, with, keeps).layer;
			const bool keptOff = std::ranges::find(worn, piece) == worn.end();
			if (!keptOff || wasLeftOff) {
				unticked.push_back(armor);
				newlyUnticked = newlyUnticked || !wasLeftOff;
			}
		}
		if (ticked.empty() && (newlyUnticked || unticked.size() == layer.size())) {
			apply.takeOff = true;
		} else {
			apply.excluded = std::move(unticked);
		}
		apply.only = WornOutfitIndex(a_state) < 0 && BaseTicks(a_state) == WithoutLayer(a_state, a_state.wornPieces);
		return apply;
	}

	// The id of the outfit last loaded when the ticks, less the layer's, are exactly its pieces;
	// 0 otherwise.
	std::uint32_t TickedOutfitId(const State& a_state)
	{
		const int loaded = a_state.loadedOutfit;
		return loaded >= 0 && BaseTicks(a_state) == OutfitAt(a_state, loaded).pieces ? OutfitAt(a_state, loaded).id : 0;
	}

	// When the ticks, less the layer's, are all or some of the pieces of `a_worn`
	// (WornOutfitIndex) and nothing else: the armor (FormIDs) of its pieces left unticked, empty
	// for none. nullopt otherwise. A piece the ticked pieces of the layer keep off (LayerPieces)
	// is not left unticked, unless the row leaves it off already.
	std::optional<std::vector<std::uint32_t>> UntickedOfWorn(const State& a_state, int a_worn)
	{
		const auto& outfit = OutfitAt(a_state, a_worn);
		const auto& pieces = outfit.pieces;
		const auto  ticked = BaseTicks(a_state);
		const auto  inOutfit = [&pieces](std::size_t a_piece) { return std::ranges::binary_search(pieces, a_piece); };
		if (!std::ranges::all_of(ticked, inOutfit)) {
			return std::nullopt;
		}
		const auto                 layer = TickedLayer(a_state);
		const bool                 keeps = WornLayerKeepsBeneath(a_state);
		const auto                 leftOff = LeftOffOn(a_state, a_state.request.wornFor, outfit.id);
		std::vector<std::uint32_t> unticked;
		for (const auto piece : pieces) {
			if (std::ranges::binary_search(ticked, piece)) {
				continue;
			}
			const auto& listed = a_state.request.pieces[piece];
			auto        with = ticked;
			with.push_back(piece);
			const auto worn = LayerPieces(a_state, with, layer, keeps).base;
			const bool under = std::ranges::find(worn, piece) == worn.end() && std::ranges::find(leftOff, listed.armor) == leftOff.end();
			if (!under) {
				unticked.push_back(listed.armor);
			}
		}
		return unticked;
	}

	constexpr Strings::Ref kSaveToWardrobe{ Text::kSaveToWardrobe };

	// The widest button row of the Capture page, which sets the page's least width, whatever
	// the font or screen.
	float CaptureButtonsWidth()
	{
		return ButtonRowWidth({ { Strings::Get(Text::kApply), Theme::HeadingIcon::kDressedForm }, { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe }, Strings::Get(Text::kExit) });
	}

	enum class CaptureAction
	{
		kNone,
		kLoadPage,
		kSavePage,
		kApply,
		kUpdate,
		kRestore,
		kExit
	};

	// The ticked pieces under Player's Inventory, as the list shows them now: those Apply moves.
	std::vector<std::size_t> TickedFromPlayer(const State& a_state)
	{
		auto pieces = TickedPieces(a_state);
		std::erase_if(pieces, [&a_state](std::size_t a_piece) { return a_state.request.pieces[a_piece].group != CaptureWindow::PieceGroup::kPlayer; });
		return pieces;
	}

	// Whether the actor wears Nothing with no layer and nothing else on them: an Apply with no
	// item ticked would change nothing.
	bool WearsNothingAsIs(const State& a_state)
	{
		const auto& request = a_state.request;
		return request.wornOutfit == OutfitRows::kNothing && request.wornLayer == 0 && request.extraWorn == 0;
	}

	// Why the Dress page's Update is greyed, or nullptr: no library outfit worn, no item ticked but
	// the layer's, an item no outfit may hold (NpcOnlyProblem, its text in `a_problem`), or the
	// ticks less the layer's are the outfit's items already.
	const char* UpdateReason(const State& a_state, std::string& a_problem)
	{
		const int worn = WornOutfitIndex(a_state);
		if (worn < 0) {
			return Strings::Get(Text::kNoOutfitToUpdate);
		}
		const auto ticked = BaseTicks(a_state);
		if (ticked.empty()) {
			return kNeedPiece;
		}
		a_problem = NpcOnlyProblem(a_state, ticked);
		if (!a_problem.empty()) {
			return a_problem.c_str();
		}
		return ReasonIf(ticked == OutfitAt(a_state, worn).pieces, Strings::Get(Text::kNoChanges));
	}

	// The icon after the Dress page's Update: that of the library outfit they wear, none while
	// they wear no library outfit.
	std::optional<Theme::RowIcon> UpdateIcon(const State& a_state)
	{
		const int worn = WornOutfitIndex(a_state);
		return worn < 0 ? std::nullopt : std::optional(RowIconOf(OutfitAt(a_state, worn)));
	}

	// The Dress page's Update, where Apply is for a target the ticks dress (Request::onDressTicks),
	// with `a_icon` (UpdateIcon) after its label: greyed with its reason (UpdateReason), else
	// `Update X with the equipped items.` on hover, X the outfit they wear. Returns true when
	// pressed.
	bool DrawUpdateButton(const State& a_state, const Theme::RowIcon* a_icon)
	{
		const char* label = Strings::Get(Text::kUpdate);
		std::string problem;
		const char* reason = UpdateReason(a_state, problem);
		const bool  update = ReasonButton(label, reason, nullptr, Theme::HeadingIcon::kNone, a_icon);
		if (!reason && ImGui::IsItemHovered()) {
			Theme::BeginTooltip();
			RunLine(Text::kUpdateWornTooltip, { OutfitRun(OutfitAt(a_state, WornOutfitIndex(a_state))) });
			Theme::EndTooltip();
		}
		return update;
	}

	// Apply, Save to Wardrobe... and Exit centred below a gap. Apply and Save to Wardrobe... act
	// on the ticked pieces, so Save to Wardrobe... needs at least one; Apply with none puts
	// Nothing on them, but on a group. Apply's tooltip says what it does, and what happens to the
	// player's items among the ticks, read only while it is hovered. Where the ticks dress the
	// actor (Request::onDressTicks) Update takes Apply's place (DrawUpdateButton); on a group,
	// which the ticks give nothing (docs/memo-realtime-dress.md), neither shows. `a_load`: Add
	// from Wardrobe... or Add from Chest... was clicked under the list. `a_restore`:
	// DrawRestoreLink was clicked.
	CaptureAction DrawCaptureButtons(const State& a_state, bool a_load, bool a_restore)
	{
		const char* applyLabel = Strings::Get(Text::kApply);
		const char* exitLabel = Strings::Get(Text::kExit);
		const bool  saveOnly = a_state.request.saveOnly || a_state.request.groupTarget;  // Save to Wardrobe... and Exit alone
		const bool  updates = !saveOnly && a_state.request.onDressTicks && a_state.request.onUpdateWorn;
		const auto  updateIcon = updates ? UpdateIcon(a_state) : std::nullopt;
		const auto* afterUpdate = updateIcon ? &*updateIcon : nullptr;
		if (saveOnly) {
			BeginButtonRow({ { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe }, exitLabel });
		} else if (updates) {
			BeginButtonRow({ { Strings::Get(Text::kUpdate), afterUpdate }, { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe }, exitLabel });
		} else {
			BeginButtonRow({ { applyLabel, Theme::HeadingIcon::kDressedForm }, { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe }, exitLabel });
		}
		const bool  none = CountTickedPieces(a_state) == 0;
		const char* noPiece = ReasonIf(none, kNeedPiece);
		// With no item ticked Apply puts Nothing on them (BeginNothingApply); a group gets none here.
		const bool  nothing = none && !a_state.request.groupTarget;
		const char* applyReason = nothing ? ReasonIf(WearsNothingAsIs(a_state), kWornAlready) : noPiece;
		bool        apply = false;
		bool        update = false;
		if (updates) {
			update = DrawUpdateButton(a_state, afterUpdate);
			ImGui::SameLine();
		} else if (!saveOnly) {
			ImGui::BeginDisabled(!a_state.request.onApply);
			apply = ReasonButton(applyLabel, applyReason, nullptr, Theme::HeadingIcon::kDressedForm);
			if (!applyReason && a_state.request.onApply && ImGui::IsItemHovered()) {
				const auto& tooltip = nothing                           ? a_state.applyNothingTooltip :
				                      TickedFromPlayer(a_state).empty() ? a_state.applyTooltip :
				                                                          a_state.applyFromPlayerTooltip;
				Theme::Tooltip(tooltip.c_str());
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
		}
		const bool save = ReasonButton(kSaveToWardrobe, noPiece, Strings::Get(Text::kSaveToWardrobeTooltip), Theme::HeadingIcon::kWardrobe);
		ImGui::SameLine();
		// While the Apply or Restore popup is open, Escape is its own Cancel.
		const bool exitPressed = Theme::Button(exitLabel) || (ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId));

		if (a_state.status != Status::kEditing) {
			ImGui::TextDisabled("%s", Strings::Get(Text::kApplying));
			return CaptureAction::kNone;
		}
		if (a_load) {
			return CaptureAction::kLoadPage;
		}
		if (save) {
			return CaptureAction::kSavePage;
		}
		if (apply) {
			return CaptureAction::kApply;
		}
		if (update) {
			return CaptureAction::kUpdate;
		}
		if (a_restore) {
			return CaptureAction::kRestore;
		}
		return exitPressed ? CaptureAction::kExit : CaptureAction::kNone;
	}

	// Hands the Update to onUpdateWorn: the worn library outfit takes the ticks less the layer's,
	// past the Missing items popup when it has pieces that are not loaded (State::removeMissing),
	// then the actor is dressed in the ticks; until SetOutfits or SetError the page is greyed.
	void RequestUpdateWorn(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		const bool                removeMissing = std::exchange(a_state.removeMissing, false);
		CaptureWindow::DressTicks ticks{ .pieces = TickedPieces(a_state), .fromPlayer = TickedFromPlayer(a_state) };
		SKSE::GetTaskInterface()->AddTask([onUpdate = a_state.request.onUpdateWorn, outfit = a_state.request.wornOutfit, outfitPieces = BaseTicks(a_state), ticks = std::move(ticks),
											  removeMissing] { onUpdate(outfit, outfitPieces, ticks, removeMissing); });
	}

	// `a_updateWorn`: Update in the Apply popup, so `a_outfit` is the worn library outfit, which
	// the handler updates with the ticks before it dresses the actor, past the Missing items
	// popup when it has pieces that are not loaded (State::removeMissing). The ticked pieces under
	// Player's Inventory, as the list shows them now, are those that move. `a_excluded`: the
	// armor of the worn outfit `a_outfit` left unticked (UntickedOfWorn). `a_row`: the row the
	// loaded outfit `a_outfit` goes to (Request::onApply).
	void RequestApply(State& a_state, std::uint32_t a_outfit, bool a_updateWorn, std::vector<std::uint32_t> a_excluded = {}, std::optional<std::size_t> a_row = std::nullopt)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.applying = true;
		const bool removeMissing = std::exchange(a_state.removeMissing, false) && a_updateWorn;
		// Started by the alert's Apply: its leave follows once this took (FinishLeave).
		if (std::exchange(a_state.applyThenLeave, false) && a_state.leave) {
			a_state.leaveAfterSave = true;
		}
		auto pieces = BaseTicks(a_state);
		auto fromPlayer = TickedFromPlayer(a_state);
		auto layer = LayerApplyOf(a_state);
		auto onApply = a_state.request.onApply;
		SKSE::GetTaskInterface()->AddTask(
			[onApply, pieces = std::move(pieces), fromPlayer = std::move(fromPlayer), a_outfit, a_updateWorn, removeMissing, excluded = std::move(a_excluded),
				layer = std::move(layer), a_row] { onApply(pieces, fromPlayer, a_outfit, a_updateWorn, removeMissing, excluded, layer, a_row); });
	}

	// Whether the row the base the actor wears is from (DirectApplyRow) is random: its Apply popup
	// then offers no Apply Only, which would take every outfit off that row's list
	// (OutfitRows::GivePieces), and Save to Wardrobe... adds the new outfit to that list.
	bool WornRowRandom(const State& a_state)
	{
		const auto  row = DirectApplyRow(a_state, false);
		const auto& rows = a_state.request.assigned;
		return row < rows.size() && rows[row].row.random;
	}

	// Apply: when Livery has a library outfit on the actor, the ticks all or some of its pieces
	// and nothing else go on at once as that outfit, the unticked ones left off (as Manage
	// Wardrobe's Apply leaves them); ticks that are exactly the loaded outfit (Load, or the
	// Save page's Create) go to the row the Wardrobe page's Apply would give it, after its popup
	// when that asks first (ApplyAsksFirst). Other ticks become items not in the Wardrobe on the
	// row the base is worn from (Plugin.cpp PiecesRow): over a library outfit or Nothing after the
	// popup that offers its Update or Save to Wardrobe... first (from a random row those alone),
	// over items or their own clothes at once.
	// Contract: called in the window's own ID scope, as the popups are.
	void BeginApply(State& a_state)
	{
		const int worn = WornOutfitIndex(a_state);
		if (worn >= 0) {
			if (auto unticked = UntickedOfWorn(a_state, worn)) {
				RequestApply(a_state, a_state.request.wornOutfit, false, std::move(*unticked));
				return;
			}
		}
		if (const auto loaded = TickedOutfitId(a_state)) {
			const bool layer = IsLayerOutfit(a_state, loaded);
			if (ApplyAsksFirst(a_state, loaded, layer)) {
				ImGui::OpenPopup(kLoadedApplyPopup);
			} else {
				RequestApply(a_state, loaded, false, {}, DirectApplyRow(a_state, layer));
			}
			return;
		}
		// With nothing ticked but the layer's items, there is no outfit to update either.
		if (BaseTicks(a_state).empty()) {
			RequestApply(a_state, 0, false);
		} else if (worn >= 0) {
			ImGui::OpenPopup(kApplyPopup);
		} else if (a_state.request.wornOutfit == OutfitRows::kNothing) {
			ImGui::OpenPopup(kOverNothingPopup);
		} else {
			RequestApply(a_state, 0, false);
		}
	}

	// BeginApply's popup for the loaded outfit, the Wardrobe page's Apply popup for it. Returns the
	// row the user applies it to, or nullopt.
	std::optional<std::size_t> DrawLoadedApplyPopup(const State& a_state)
	{
		if (!BeginModal(kLoadedApplyPopup)) {
			return std::nullopt;
		}
		const int index = IndexOfOutfit(a_state, TickedOutfitId(a_state));
		if (index < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return std::nullopt;
		}
		const auto& outfit = OutfitAt(a_state, index);
		const auto  row = DrawApplyPopupBody(a_state, { .name = outfit.name, .icon = outfit.icon, .id = outfit.id, .applyLabel = Strings::Get(Text::kApply), .layer = outfit.layer });
		ImGui::EndPopup();
		return row;
	}

	enum class ApplyChoice
	{
		kNone,
		kUpdate,
		kJustApply,
		kSave,
		kCancel
	};

	// What Apply Only does, for its "(?)": the ticks go on in the base's place on the row it is
	// worn from (random off: WornRowRandom), and library outfit `a_replaced` (nullptr for Nothing)
	// stays in the Wardrobe.
	std::string ApplyOnlyHelp(const State& a_state, const CaptureWindow::ExistingOutfit* a_replaced)
	{
		const auto& name = a_state.request.actorName;
		auto        help = Strings::Format(Text::kApplyOnlyHelpRow, name);
		if (a_replaced) {
			const auto outfit = Strings::Format(Text::kQuotedName, a_replaced->name);
			const auto row = DirectApplyRow(a_state, false);
			help += "\n";
			help += row == 0 ? Strings::Format(Text::kApplyOnlyReplacesDefault, name, outfit) : Strings::Format(Text::kApplyOnlyReplacesFor, name, outfit, RowName(a_state, row));
		}
		return help;
	}

	// The Apply Only button with its "(?)" inside (Theme::HelpButton), the help on hover.
	bool ApplyOnlyButton(const State& a_state, const CaptureWindow::ExistingOutfit* a_replaced)
	{
		bool       helpHovered = false;
		const bool clicked = Theme::HelpButton(Strings::Get(Text::kApplyOnly), &helpHovered);
		if (helpHovered) {
			DrawHelpTooltip(ApplyOnlyHelp(a_state, a_replaced));
		}
		return clicked;
	}

	// What the button row's width is measured on for Apply Only (Theme::HelpButton).
	std::string ApplyOnlyWidth()
	{
		return std::format("{} (?)", Strings::Get(Text::kApplyOnly));
	}

	// Closes the popup on a choice, with its sound.
	ApplyChoice EndApplyChoice(ApplyChoice a_choice)
	{
		if (a_choice != ApplyChoice::kNone) {
			QueueMenuSound(a_choice == ApplyChoice::kCancel ? kCancelSound : kOkSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return a_choice;
	}

	// `Update X with the selected items?`, naming the situation X is worn for, then Update,
	// Apply Only (ApplyOnlyButton) or Cancel; X picked from a random row offers Save to
	// Wardrobe... (the Save page's Create tab, AutoApplyRow) in Apply Only's place.
	ApplyChoice DrawApplyPopup(const State& a_state)
	{
		if (!BeginModal(kApplyPopup)) {
			return ApplyChoice::kNone;
		}
		const int worn = WornOutfitIndex(a_state);
		if (worn < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return ApplyChoice::kNone;
		}
		const auto& request = a_state.request;
		const auto& outfit = OutfitAt(a_state, worn);
		RunLine(Text::kUpdateWithSelected, { OutfitRun(outfit) });
		if (!request.wornSituation.empty()) {
			RunLine(Text::kWornForSituation, { TextRun(request.actorName.c_str()), SituationRun(request.wornSituation.c_str()) });
		}
		const bool  random = WornRowRandom(a_state);
		const auto  justApplyWidth = ApplyOnlyWidth();
		const char* middle = random ? kSaveToWardrobe : justApplyWidth.c_str();
		BeginButtonRow({ Strings::Get(Text::kUpdate), middle, Strings::Get(Text::kCancel) });
		const bool update = Theme::Button(Strings::Get(Text::kUpdate));
		ImGui::SameLine();
		const bool save = random && Theme::Button(kSaveToWardrobe);
		const bool justApply = !random && ApplyOnlyButton(a_state, &outfit);
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = ApplyChoice::kNone;
		if (update) {
			choice = ApplyChoice::kUpdate;
		} else if (justApply) {
			choice = ApplyChoice::kJustApply;
		} else if (save) {
			choice = ApplyChoice::kSave;
		} else if (cancel) {
			choice = ApplyChoice::kCancel;
		}
		return EndApplyChoice(choice);
	}

	// BeginApply's popup over Nothing: `Dress Lydia in the selected items instead of Nothing?`,
	// naming the situation Nothing is worn for, then Apply Only (ApplyOnlyButton; not for Nothing
	// picked from a random row), Save to Wardrobe... (the Save page's Create tab, AutoApplyRow) or
	// Cancel.
	ApplyChoice DrawOverNothingPopup(const State& a_state)
	{
		if (!BeginModal(kOverNothingPopup)) {
			return ApplyChoice::kNone;
		}
		const auto& request = a_state.request;
		RunLine(Text::kApplyInsteadOf, { TextRun(request.actorName.c_str()), OutfitRun(NothingOutfit()) });
		if (!request.wornSituation.empty()) {
			RunLine(Text::kWornForSituation, { TextRun(request.actorName.c_str()), SituationRun(request.wornSituation.c_str()) });
		}
		const bool  random = WornRowRandom(a_state);
		const auto  justApplyWidth = ApplyOnlyWidth();
		const char* saveLabel = kSaveToWardrobe;
		if (random) {
			BeginButtonRow({ saveLabel, Strings::Get(Text::kCancel) });
		} else {
			BeginButtonRow({ justApplyWidth.c_str(), saveLabel, Strings::Get(Text::kCancel) });
		}
		bool justApply = false;
		if (!random) {
			justApply = ApplyOnlyButton(a_state, nullptr);
			ImGui::SameLine();
		}
		const bool save = Theme::Button(saveLabel);
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = ApplyChoice::kNone;
		if (justApply) {
			choice = ApplyChoice::kJustApply;
		} else if (save) {
			choice = ApplyChoice::kSave;
		} else if (cancel) {
			choice = ApplyChoice::kCancel;
		}
		return EndApplyChoice(choice);
	}

	void RequestRestore(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onRestore = a_state.request.onRestore;
		SKSE::GetTaskInterface()->AddTask([onRestore] { onRestore(); });
	}

	// `Restore #{Name}'s original outfit?` (the player: `Stop Livery from dressing you?`), what
	// it forgets, then Restore / Cancel. Returns true on Restore.
	bool DrawRestorePopup(const State& a_state)
	{
		if (!BeginModal(kRestorePopup)) {
			return false;
		}
		if (a_state.request.actorIsPlayer) {
			ImGui::TextUnformatted(Strings::Get(Text::kStopDressingYou));
			ImGui::TextUnformatted(Strings::Get(Text::kYourSituationalOutfitsCleared));
		} else {
			ImGui::TextUnformatted(Strings::Format(Text::kRestoreOriginalOutfit, a_state.request.actorName).c_str());
			ImGui::TextUnformatted(Strings::Get(Text::kSituationalOutfitsCleared));
		}
		BeginButtonRow({ Strings::Get(Text::kRestore), Strings::Get(Text::kCancel) });
		const bool restore = Theme::Button(Strings::Get(Text::kRestore));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (restore || cancel) {
			QueueMenuSound(restore ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return restore;
	}

	// The Save page's ticks (State::saveTicked) start as the Dress page's each time it opens.
	void StartSaveTicks(State& a_state)
	{
		a_state.saveShown = TickedPieces(a_state);
		std::fill_n(a_state.saveTicked.get(), a_state.request.pieces.size(), false);
		for (const auto piece : a_state.saveShown) {
			a_state.saveTicked[piece] = true;
		}
	}

	// Save to Wardrobe... in BeginApply's popups: the Save page's Create tab, whose Create and
	// Apply gives the new outfit the row the base the actor wears is from (State::createApplyRow).
	void SaveFromApplyPopup(State& a_state)
	{
		a_state.updateTab = false;
		StartSaveTicks(a_state);
		GoToPage(a_state, Page::kSave);
		a_state.createApplyRow = DirectApplyRow(a_state, false);  // after GoToPage, which forgets it
	}

	// --- Apply on a group (docs/target-switching.md §7) ---------------------------

	// The library outfit whose loaded pieces the ticks are exactly: the one last loaded, else the
	// first in the list; 0 for none. A group wears no layer (BaseTicks leaves nothing out), but
	// the items of the layer the preview as its member shows are left out (State::memberLayer).
	std::uint32_t GroupTickedOutfit(const State& a_state)
	{
		if (const auto loaded = TickedOutfitId(a_state)) {
			return loaded;
		}
		auto ticked = BaseTicks(a_state);
		if (const int layer = IndexOfOutfit(a_state, a_state.memberLayer); layer >= 0) {
			const auto& pieces = OutfitAt(a_state, layer).pieces;
			std::erase_if(ticked, [&pieces](std::size_t a_piece) { return std::ranges::binary_search(pieces, a_piece); });
		}
		const auto found = std::ranges::find(a_state.request.existingOutfits, ticked, &CaptureWindow::ExistingOutfit::pieces);
		return found != a_state.request.existingOutfits.end() ? found->id : 0;
	}

	// Apply on a group: ticks that are exactly a library outfit's items give it to the group's
	// Default, after the popup when the Default holds another of its kind (ApplyAsksFirst names
	// it); any other ticks open the Save page's Create tab, whose Create and Apply saves them and
	// gives the new outfit to the Default.
	// Contract: called in the window's own ID scope, as DrawGroupApplyPopup is.
	void BeginGroupApply(State& a_state)
	{
		const auto outfit = GroupTickedOutfit(a_state);
		if (outfit == 0) {
			a_state.updateTab = false;
			StartSaveTicks(a_state);
			GoToPage(a_state, Page::kSave);
			return;
		}
		if (ApplyAsksFirst(a_state, outfit, IsLayerOutfit(a_state, outfit))) {
			ImGui::OpenPopup(kGroupApplyPopup);
			return;
		}
		RequestApply(a_state, outfit, false);
	}

	// BeginGroupApply's popup, the Wardrobe page's Apply popup for the outfit the ticks are
	// (`Apply A as this group's Default?`, `This replaces B.`). Returns that outfit on Apply, 0
	// otherwise.
	std::uint32_t DrawGroupApplyPopup(const State& a_state)
	{
		if (!BeginModal(kGroupApplyPopup)) {
			return 0;
		}
		const int index = IndexOfOutfit(a_state, GroupTickedOutfit(a_state));
		if (index < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return 0;
		}
		const auto& outfit = OutfitAt(a_state, index);
		const auto  row = DrawApplyPopupBody(a_state, { .name = outfit.name, .icon = outfit.icon, .id = outfit.id, .applyLabel = Strings::Get(Text::kApply), .layer = outfit.layer });
		ImGui::EndPopup();
		return row ? outfit.id : 0;
	}

	// --- Apply with no item ticked: Nothing ------------------------------------

	// Hands Nothing and window row `a_row` to onManageApply, as the Wardrobe page's Apply hands an
	// outfit, which dresses the actor, the layer they wear taken off too, and ends with SetOutfits,
	// or ends with SetError; until then the page is greyed.
	void RequestNothingApply(State& a_state, std::size_t a_row)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		a_state.applying = true;
		// Started by the alert's Apply: its leave follows once this took (FinishLeave).
		if (std::exchange(a_state.applyThenLeave, false) && a_state.leave) {
			a_state.leaveAfterSave = true;
		}
		auto onApply = a_state.request.onManageApply;
		SKSE::GetTaskInterface()->AddTask([onApply, a_row] { onApply(OutfitRows::kNothing, a_row, {}); });
	}

	// Apply with no item ticked: Nothing goes on the row the Wardrobe page's Apply would give an
	// outfit (DirectApplyRow), after its popup when that would ask first (ApplyAsksFirst): the
	// situation they wear another outfit for now is offered, or the outfit the Default holds is
	// named before it is replaced (CLAUDE.md §2.1).
	// Contract: called in the window's own ID scope, as DrawNothingApplyPopup is.
	void BeginNothingApply(State& a_state)
	{
		if (!a_state.request.onManageApply) {
			return;
		}
		if (ApplyAsksFirst(a_state, OutfitRows::kNothing, false)) {
			ImGui::OpenPopup(kNothingApplyPopup);
			return;
		}
		RequestNothingApply(a_state, DirectApplyRow(a_state, false));
	}

	// BeginNothingApply's popup, the Wardrobe page's Apply popup for Nothing. Returns the row the
	// user applies it to, or nullopt.
	std::optional<std::size_t> DrawNothingApplyPopup(const State& a_state)
	{
		if (!BeginModal(kNothingApplyPopup)) {
			return std::nullopt;
		}
		const auto& nothing = NothingOutfit();
		const auto  row = DrawApplyPopupBody(a_state, { .name = nothing.name, .icon = nothing.icon, .id = nothing.id, .applyLabel = Strings::Get(Text::kApply) });
		ImGui::EndPopup();
		return row;
	}

	// The alert's change list: `a_pieces` under the heading `a_heading`, each after its icon as
	// the Dress page shows it; nothing for none.
	void DrawChangedPieces(const State& a_state, Text a_heading, const std::vector<std::size_t>& a_pieces)
	{
		if (a_pieces.empty()) {
			return;
		}
		Theme::LabelText(Strings::Get(a_heading), false);
		for (const auto index : a_pieces) {
			const auto& piece = a_state.request.pieces[index];
			Theme::IconText(piece.name.c_str(), { piece.icon, piece.iconColor });
		}
	}

	// What Apply would change: the pieces unticked since the ticks last applied
	// (State::appliedTicks) under Removed, those ticked since under Added.
	void DrawTickChanges(const State& a_state)
	{
		const auto               ticked = TickedPieces(a_state);  // ascending, as appliedTicks
		std::vector<std::size_t> removed;
		std::vector<std::size_t> added;
		std::ranges::set_difference(a_state.appliedTicks, ticked, std::back_inserter(removed));
		std::ranges::set_difference(ticked, a_state.appliedTicks, std::back_inserter(added));
		DrawChangedPieces(a_state, Text::kChangesRemoved, removed);
		DrawChangedPieces(a_state, Text::kChangesAdded, added);
	}

	// The Dress page's alert, as RequestLeave opens it: `Apply your changes?`, its changes
	// (DrawTickChanges), then Apply (LeaveChoice::kSave), Discard Changes and Back; on a group,
	// which the ticks give nothing, `Discard your changes?` with no Apply.
	// Back and Escape forget the leave; the page acts on the other two. Apply plays no sound:
	// the page's Apply it starts plays its own.
	LeaveChoice DrawApplyChangesPopup(State& a_state)
	{
		if (!BeginModal(kApplyChangesPopup)) {
			return LeaveChoice::kNone;
		}
		if (!a_state.leave) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return LeaveChoice::kNone;
		}
		const bool  group = a_state.request.groupTarget;
		const char* applyLabel = Strings::Get(Text::kApply);
		const char* leaveLabel = Strings::Get(Text::kDiscardChanges);
		const char* backLabel = Strings::Get(Text::kBack);
		ImGui::TextUnformatted(Strings::Get(group ? Text::kDiscardYourChanges : Text::kApplyYourChanges));
		DrawTickChanges(a_state);
		if (group) {
			BeginButtonRow({ leaveLabel, backLabel });
		} else {
			BeginButtonRow({ applyLabel, leaveLabel, backLabel });
		}
		bool apply = false;
		if (!group) {
			apply = Theme::Button(applyLabel);
			ImGui::SameLine();
		}
		const bool leave = Theme::Button(leaveLabel);
		ImGui::SameLine();
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = LeaveChoice::kNone;
		if (apply) {
			choice = LeaveChoice::kSave;
		} else if (leave) {
			choice = LeaveChoice::kDiscard;
			QueueMenuSound(kOkSound);
		} else if (back) {
			choice = LeaveChoice::kBack;
			QueueMenuSound(kCancelSound);
			a_state.leave.reset();
		}
		if (choice != LeaveChoice::kNone) {
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return choice;
	}

	void DrawCapturePage(State& a_state)
	{
		if (std::exchange(a_state.openLeave, false)) {
			ImGui::OpenPopup(kApplyChangesPopup);
		}
		ImGui::BeginDisabled(a_state.status != Status::kEditing);
		const auto list = InventoryPieces(a_state);
		DrawPieceRows(a_state, list);
		const auto links = DrawPieceCount(a_state, list, a_state.request.offersWardrobe, !a_state.request.saveOnly && !a_state.request.groupTarget);
		if (links.unequipAll) {
			QueueMenuSound(kFocusSound);
			UntickAll(a_state, list);
		}
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		DrawPreviewToggle(a_state, list);
		const bool restore = DrawRestoreLink(a_state);
		DrawInViewToggle(a_state, list);
		auto action = DrawCaptureButtons(a_state, links.wardrobe || links.chest, restore);
		EndButtonRow();
		ImGui::EndDisabled();

		switch (DrawApplyPopup(a_state)) {
		case ApplyChoice::kUpdate:
			if (!OpenMissingItems(a_state, WornOutfitIndex(a_state))) {
				RequestApply(a_state, a_state.request.wornOutfit, true);
			}
			break;
		case ApplyChoice::kJustApply:
			RequestApply(a_state, 0, false);
			break;
		case ApplyChoice::kSave:
			SaveFromApplyPopup(a_state);
			break;
		case ApplyChoice::kCancel:
		case ApplyChoice::kNone:
			break;
		}
		switch (DrawOverNothingPopup(a_state)) {
		case ApplyChoice::kJustApply:
			RequestApply(a_state, 0, false);
			break;
		case ApplyChoice::kSave:
			SaveFromApplyPopup(a_state);
			break;
		case ApplyChoice::kUpdate:
		case ApplyChoice::kCancel:
		case ApplyChoice::kNone:
			break;
		}
		if (const auto row = DrawLoadedApplyPopup(a_state)) {
			RequestApply(a_state, TickedOutfitId(a_state), false, {}, row);
		}
		if (DrawMissingItemsPopup(a_state, WornOutfitIndex(a_state)) == MissingChoice::kGoOn) {
			if (a_state.request.onUpdateWorn) {
				RequestUpdateWorn(a_state);  // opened by Update (CaptureAction::kUpdate)
			} else {
				RequestApply(a_state, a_state.request.wornOutfit, true);
			}
		}
		if (const auto outfit = DrawGroupApplyPopup(a_state)) {
			RequestApply(a_state, outfit, false);
		}
		if (const auto row = DrawNothingApplyPopup(a_state)) {
			RequestNothingApply(a_state, *row);
		}
		if (DrawRestorePopup(a_state)) {
			RequestRestore(a_state);
		}
		switch (DrawApplyChangesPopup(a_state)) {
		case LeaveChoice::kSave:
			a_state.applyThenLeave = true;
			action = CaptureAction::kApply;
			break;
		case LeaveChoice::kDiscard:
			Leave(a_state, *std::exchange(a_state.leave, std::nullopt));
			break;
		case LeaveChoice::kBack:
		case LeaveChoice::kNone:
			break;
		}

		switch (action) {
		case CaptureAction::kLoadPage:
			QueueMenuSound(kOkSound);
			a_state.previewedOutfit = -1;
			a_state.previewedChest = -1;
			a_state.loadTarget = LoadTarget::kInventory;
			a_state.loadSource = links.chest ? LoadSource::kChests : LoadSource::kOutfits;
			GoToPage(a_state, Page::kLoad);
			break;
		case CaptureAction::kSavePage:
			QueueMenuSound(kOkSound);
			StartSaveTicks(a_state);
			if (a_state.updateTab) {
				PreviewOutfitOrTicks(a_state, a_state.chosenOutfit);  // the tab shows its outfit again
			}
			GoToPage(a_state, Page::kSave);
			break;
		case CaptureAction::kApply:
			QueueMenuSound(kOkSound);
			if (a_state.request.groupTarget) {
				BeginGroupApply(a_state);
			} else if (CountTickedPieces(a_state) == 0) {
				BeginNothingApply(a_state);
			} else {
				BeginApply(a_state);
			}
			break;
		case CaptureAction::kUpdate:
			QueueMenuSound(kOkSound);
			if (!OpenMissingItems(a_state, WornOutfitIndex(a_state))) {
				RequestUpdateWorn(a_state);
			}
			break;
		case CaptureAction::kRestore:
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRestorePopup);
			break;
		case CaptureAction::kExit:
			RequestLeave(a_state, { .exit = true });
			break;
		case CaptureAction::kNone:
			break;
		}
		// An Apply the alert started takes its leave (RequestApply) at once or from its popup
		// (DrawApplyPopup and Missing items after its Update, DrawOverNothingPopup,
		// DrawLoadedApplyPopup, DrawGroupApplyPopup, DrawNothingApplyPopup); cancelled or backed
		// out of there, or gone to the Save page instead (BeginGroupApply, DrawOverNothingPopup),
		// it leaves nothing to follow.
		if (a_state.applyThenLeave && !ImGui::IsPopupOpen(kApplyPopup) && !ImGui::IsPopupOpen(kMissingItemsPopup) && !ImGui::IsPopupOpen(kGroupApplyPopup) &&
			!ImGui::IsPopupOpen(kNothingApplyPopup) && !ImGui::IsPopupOpen(kOverNothingPopup) && !ImGui::IsPopupOpen(kLoadedApplyPopup)) {
			a_state.applyThenLeave = false;
			a_state.leave.reset();
		}
	}

	// --- Save page ------------------------------------------------------------

	// One full-width option row of a dropdown (Theme::DropdownRow): with `a_showMark` a row of
	// a multi-choice dropdown, with its checkbox. It does not close the combo popup, so the
	// user can tick several rows in one go. Plays the focus sound and returns true when
	// toggled.
	// Contract: the label is shown as is, so it must not use "##" IDs.
	bool DrawCategoryRow(const char* a_label, bool& a_ticked, bool a_showMark)
	{
		if (!Theme::DropdownRow(a_label, &a_ticked, a_showMark)) {
			return false;
		}
		QueueMenuSound(kFocusSound);
		return true;
	}

	// The actor's rows (request.assigned): the Default, then the situations not removed, named
	// as request.situations names them.
	std::size_t RowCount(const State& a_state)
	{
		return a_state.request.assigned.size();
	}

	const char* RowName(const State& a_state, std::size_t a_row)
	{
		return a_state.request.situations[a_row].name.c_str();
	}

	// The name field of the tab the Save page shows.
	std::array<char, kNameCapacity>& ActiveName(State& a_state)
	{
		return a_state.updateTab ? a_state.updateName : a_state.createName;
	}

	const std::array<char, kNameCapacity>& ActiveName(const State& a_state)
	{
		return a_state.updateTab ? a_state.updateName : a_state.createName;
	}

	// The pieces the Save page lists that are ticked there, ascending: what Create and Update
	// save, which leaves the Dress page's ticks as they are.
	std::vector<std::size_t> SavePieces(const State& a_state)
	{
		auto pieces = a_state.saveShown;
		std::erase_if(pieces, [&a_state](std::size_t a_piece) { return !a_state.saveTicked[a_piece]; });
		return pieces;
	}

	// Under its count line, the pieces the Save page lists, in the Dress page's order, a tick row
	// each with the Dress page's icon; one nobody carries is faded as there, and a ticked
	// Piece::npcOnly one, which greys Create and Update (NpcOnlyProblem), is in the error colour.
	// A tick changes only what Create and Update save (SavePieces): never the preview or the
	// Dress page's ticks.
	void DrawSaveTicks(State& a_state)
	{
		const auto& shown = a_state.saveShown;
		Theme::CountText(Strings::Format(Text::kItemsSelected, SavePieces(a_state).size(), shown.size()).c_str());
		PushListRowSpacing();  // as the outfit list beside it
		const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
		if (Theme::BeginList("savePieces", ListHeight(shown.size(), rowHeight))) {
			const float columnX[] = { Theme::RowIconRoom() };
			for (const auto index : a_state.pieceOrder) {
				if (!std::ranges::binary_search(shown, index)) {
					continue;
				}
				const auto& piece = a_state.request.pieces[index];
				const bool  faded = FadesNotCarried(a_state, index);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				ImGui::PushID(static_cast<int>(index));
				const bool refused = piece.npcOnly && a_state.saveTicked[index];
				if (refused) {
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
				}
				const char* cells[] = { piece.name.c_str() };
				if (Theme::TickRow(cells, columnX, &a_state.saveTicked[index], { piece.icon, piece.iconColor })) {
					QueueMenuSound(kFocusSound);
				}
				if (refused) {
					ImGui::PopStyleColor();
					if (ImGui::IsItemHovered()) {
						Theme::Tooltip(Strings::Format(Text::kNpcOnlyItem, piece.name).c_str());
					}
				}
				ImGui::PopID();
				if (faded) {
					ImGui::PopStyleVar();
					if (ImGui::IsItemHovered()) {
						Theme::Tooltip(AfterClippedText(kNotCarriedHint).c_str());
					}
				} else if (!refused) {
					ShowClippedTip();
				}
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
	}

	// The Create tab's icon for the ticked pieces `a_ticked`: the one chosen in Choose icon,
	// else the one they suggest (OutfitIcons::SuggestKey) in white, which follows the ticks.
	OutfitIcons::Icon CreateIcon(const State& a_state, const std::vector<std::size_t>& a_ticked)
	{
		if (a_state.createIcon) {
			return *a_state.createIcon;
		}
		std::vector<OutfitIcons::PieceKey> pieces;
		pieces.reserve(a_ticked.size());
		for (const auto index : a_ticked) {
			const auto& piece = a_state.request.pieces[index];
			pieces.push_back({ .slots = piece.slots, .key = piece.icon });
		}
		return { .key = std::string{ OutfitIcons::SuggestKey(pieces, Theme::HasOutfitIcon) } };
	}

	// The library outfit the Save page writes: the Update tab's, or 0 for a new one.
	std::uint32_t TargetOutfit(const State& a_state)
	{
		return a_state.updateTab && a_state.chosenOutfit >= 0 ? OutfitAt(a_state, a_state.chosenOutfit).id : 0;
	}

	// Whether row `a_row` of the actor holds library outfit `a_outfit` now (OutfitRows::Holds).
	bool HoldsOutfit(const State& a_state, std::size_t a_row, std::uint32_t a_outfit)
	{
		return OutfitRows::Holds(a_state.request.assigned[a_row].row, a_outfit);
	}

	// The outfit of one kind row `a_row` wears with random off (OutfitRows::ChosenOf); 0 for none.
	std::uint32_t ChosenOnRow(const State& a_state, std::size_t a_row, bool a_layer)
	{
		return OutfitRows::ChosenOf(a_state.request.assigned[a_row].row, a_layer, [&a_state](std::uint32_t a_outfit) { return IsLayerOutfit(a_state, a_outfit); });
	}

	bool IsTaken(const State& a_state, std::size_t a_row, std::uint32_t a_outfit, bool a_layer)
	{
		const auto& row = a_state.request.assigned[a_row].row;
		if (!a_layer && !row.pieces.empty()) {
			return true;  // a base drops the row's pieces, random on or off
		}
		if (row.random) {
			return false;  // the outfit joins the list
		}
		const auto chosen = ChosenOnRow(a_state, a_row, a_layer);
		return chosen != 0 && chosen != a_outfit;  // a layer goes over the row's pieces, if any
	}

	// A library outfit, or Nothing, as a tooltip names it, quoted, or says it is gone.
	std::string QuotedOutfitName(const State& a_state, std::uint32_t a_outfit)
	{
		const auto* found = KnownOutfit(a_state, a_outfit);
		return found ? Strings::Format(Text::kQuotedName, found->name) : std::string(Strings::Get(Text::kOutfitGone));
	}

	// What row `a_row` wears now with random off, as Apply as Default's help names it.
	std::string HeldOutfitName(const State& a_state, std::size_t a_row, bool a_layer)
	{
		const auto outfit = ChosenOnRow(a_state, a_row, a_layer);
		return outfit ? QuotedOutfitName(a_state, outfit) : std::string(Strings::Get(Text::kItemsNotSaved));
	}

	Theme::SubtitleRun HeldOutfitRun(const State& a_state, std::size_t a_row, bool a_layer)
	{
		const auto outfit = ChosenOnRow(a_state, a_row, a_layer);
		if (outfit == 0) {
			return TextRun(Strings::Get(Text::kItemsNotSaved));
		}
		const auto* found = KnownOutfit(a_state, outfit);
		return found ? OutfitRun(*found) : TextRun(Strings::Get(Text::kOutfitGone));
	}

	Theme::SubtitleRun WornOutfitRun(const State& a_state, bool a_layer)
	{
		if (const int layer = a_layer ? IndexOfOutfit(a_state, a_state.request.wornLayer) : -1; layer >= 0) {
			const auto& outfit = OutfitAt(a_state, layer);
			return OutfitRun(outfit);
		}
		if (a_state.request.wornOutfit == 0) {
			return TextRun(Strings::Get(Text::kItemsNotSaved));  // a row's items (Request::wornFor)
		}
		if (const auto* worn = KnownOutfit(a_state, a_state.request.wornOutfit)) {
			return OutfitRun(*worn);
		}
		return { .text = a_state.request.outfitName.c_str(), .rowIconKey = OutfitIcons::kDefaultKey };
	}

	// "Create New Outfit / Update Existing Outfit" as the page's heading, in the heading
	// font; the second is greyed while the library is empty. Returns 0 or 1 for the tab
	// clicked, else -1.
	int DrawSaveTabs(const State& a_state)
	{
		const auto tabs = SaveTabs();
		Theme::BeginHeadingTabs(tabs);
		int clicked = Theme::TextTab(tabs[0], !a_state.updateTab) ? 0 : -1;
		Theme::HeadingTabSeparator();
		const bool noOutfits = a_state.request.existingOutfits.empty();
		ImGui::BeginDisabled(noOutfits);
		if (Theme::TextTab(tabs[1], a_state.updateTab) && !noOutfits) {
			clicked = 1;
		}
		bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
		ImGui::EndDisabled();
		if (noOutfits && FocusStandIn(tabs[1])) {
			hovered = true;
		}
		Theme::EndHeadingTabs();
		// After EndDisabled and EndHeadingTabs, so the tooltip is neither faded nor in the
		// heading font.
		if (noOutfits && hovered) {
			Theme::Tooltip(kNoOutfits);
		}
		return clicked;
	}

	// A name field with no label (an outfit's, a chest's, the New situation popup's): hovered while
	// not being typed in, it says `a_hint`. Returns true when the user pressed Enter with a name
	// typed that `a_problem` does not refuse. The empty field shows kNeedName. `a_problem`, why
	// the name typed cannot be taken (a name another has, checked by the caller as it is typed),
	// turns it red with the message under it; a failed save turns it red with the message on
	// hover instead, until the name is edited. With `a_icon`, its icon field comes first on the
	// line: with `a_iconClicked` (the Wardrobe page, the Create tab) it says `Outfit Icon` on
	// hover and `*a_iconClicked` says whether it was clicked; without (the Update tab, which
	// keeps the outfit's icon) it only shows the icon.
	bool DrawNameField(State& a_state, std::array<char, kNameCapacity>& a_name, const OutfitIcons::Icon* a_icon, bool* a_iconClicked, const char* a_hint, bool a_layer,
		std::string_view a_problem)
	{
		Theme::SectionGap();  // a field with no label
		if (a_icon) {
			auto icon = RowIconOf(*a_icon, a_layer);
			if (a_iconClicked) {
				icon.tooltip = nullptr;  // a field that opens Choose icon keeps its own tooltip
			}
			const bool clicked = Theme::IconField("##outfitIcon", icon, a_iconClicked != nullptr);
			if (a_iconClicked) {
				if (ImGui::IsItemHovered()) {
					Theme::Tooltip(Strings::Get(Text::kOutfitIcon));
				}
				*a_iconClicked = clicked;
			}
			ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		}
		ImGui::SetNextItemWidth(-FLT_MIN);
		if (a_state.focusNameField) {
			ImGui::SetKeyboardFocusHere();
			a_state.focusNameField = false;
		}
		const bool              failed = !a_state.error.empty();
		const bool              refused = !a_problem.empty();
		const Theme::FieldStyle style{ .look = failed || refused ? Theme::FieldLook::kError : Theme::FieldLook::kNormal };
		const bool              enter = Theme::InputText("##name", a_name.data(), a_name.size(), ImGuiInputTextFlags_EnterReturnsTrue, kNeedName, style);
		if (failed) {
			if (ImGui::IsItemEdited()) {
				a_state.error.clear();
			} else if (ImGui::IsItemHovered()) {
				Theme::Tooltip(a_state.error.c_str());
			}
		} else if (ImGui::IsItemHovered() && !ImGui::IsItemActive()) {
			Theme::Tooltip(a_hint);
		}
		if (refused) {
			DrawError(a_problem);
		}
		return enter && !refused && !Trimmed(a_name.data()).empty();
	}

	// Makes outfit `a_index` (-1 for none) the Update tab's and shows it on the preview, or the
	// ticks with none; its name fills the tab's field. Choosing the outfit already chosen keeps
	// the name the user typed.
	void ChooseOutfit(State& a_state, int a_index)
	{
		a_state.error.clear();
		if (a_state.chosenOutfit != a_index) {
			a_state.chosenOutfit = a_index;
			a_state.updateName.fill('\0');
			if (a_index >= 0) {
				std::strncpy(a_state.updateName.data(), OutfitAt(a_state, a_index).name.c_str(), kNameCapacity - 1);
			}
		}
		PreviewOutfitOrTicks(a_state, a_index);
	}

	// The Create tab, and the preview back on the ticks; the page's width changes, so its
	// centre is kept.
	void ShowCreateTab(State& a_state)
	{
		a_state.updateTab = false;
		a_state.error.clear();
		if (a_state.chosenOutfit >= 0) {
			QueuePreview(a_state, TickedPieces(a_state));
		}
		HoldCentre(a_state);
	}

	// The Update tab with its outfit, or else the one last loaded, or else the library outfit
	// Livery has on the actor, chosen and on the preview; its centre kept as ShowCreateTab's.
	void ShowUpdateTab(State& a_state)
	{
		a_state.updateTab = true;
		int index = a_state.chosenOutfit;
		if (index < 0) {
			index = a_state.loadedOutfit;
		}
		if (index < 0) {
			index = WornOutfitIndex(a_state);
		}
		ChooseOutfit(a_state, index);
		HoldCentre(a_state);
	}

	struct CreateTabInput
	{
		bool enter = false;        // the name field's Enter
		bool iconClicked = false;  // the icon field, which opens Choose icon
	};

	// Whether Create also gives the new outfit a row (BeginCreateAndApply): the Apply Now tick is
	// on, and the window may dress the target (Request::onApply; docs/target-switching.md §7).
	bool CreateApplies(const State& a_state)
	{
		return !a_state.updateTab && !a_state.request.saveOnly && a_state.request.onApply && a_state.createApplyNow;
	}

	// The Create tab's Apply Now tick under its items, none in a Save only window; greyed and off
	// while the window may not dress the target (CreateApplies).
	void DrawApplyNowTick(State& a_state)
	{
		if (a_state.request.saveOnly) {
			return;
		}
		const bool offered = static_cast<bool>(a_state.request.onApply);
		bool       on = offered && a_state.createApplyNow;
		ImGui::BeginDisabled(!offered);
		if (Theme::Checkbox(Strings::Get(Text::kApplyNow), &on)) {
			QueueMenuSound(kFocusSound);
			a_state.createApplyNow = on;
		}
		ImGui::EndDisabled();
	}

	// The Create tab's fields: the icon (CreateIcon) and name, as the Wardrobe page's, then the
	// Save page's ticks under their count line (DrawSaveTicks) and the Apply Now tick.
	CreateTabInput DrawCreateTab(State& a_state)
	{
		CreateTabInput input;
		ImGui::PushID("create");
		const auto icon = CreateIcon(a_state, SavePieces(a_state));
		input.enter = DrawNameField(a_state, a_state.createName, &icon, &input.iconClicked, Strings::Get(Text::kOutfitName), a_state.createLayer,
			OutfitNameProblem(a_state, a_state.createName, -1));
		Theme::AfterFieldGap();
		float layerLabelX = 0.0f;
		DrawLayerTick(a_state.createLayer, layerLabelX);
		DrawKeepBeneathTick(a_state.createKeepBeneath, a_state.createLayer, layerLabelX);
		Theme::AfterFieldGap();
		DrawSaveTicks(a_state);
		DrawApplyNowTick(a_state);
		ImGui::PopID();
		return input;
	}

	struct UpdateTabInput
	{
		bool enter = false;        // the name field's Enter
		bool escapeTaken = false;  // Escape cleared the outfit search, so it is not also Back
		int  clicked = -1;         // the outfit clicked: index into request.existingOutfits, -1 for none
	};

	// One piece column of the Update tab: `a_label` where the outfit search is beside it, then
	// the outfit's pieces under their count line, as the Load page's details lay them out.
	void DrawPieceColumn(const State& a_state, const char* a_label, const CaptureWindow::ExistingOutfit& a_outfit)
	{
		NextColumn();
		ResetCellBaseline();
		ImGui::PushID(a_label);
		Theme::LabelText(a_label);
		Theme::AfterFieldGap();
		DrawCountLine(PieceCountText(a_outfit.pieces.size(), a_outfit.unloadedPieces).c_str(), a_outfit.unloaded);
		DrawPieceNames(a_state, a_outfit.pieces);
		ImGui::PopID();
	}

	// The Update tab's fields: the chosen outfit's icon, shown only, and the name (both greyed,
	// the icon the default one, while no outfit is chosen), then three columns: the wardrobe's
	// outfits with their search and Sort, the chosen outfit's pieces as the library has them,
	// and the Save page's ticks, whose ticked pieces replace them (DrawSaveTicks).
	UpdateTabInput DrawUpdateTab(State& a_state)
	{
		UpdateTabInput input;
		const bool     chosen = a_state.chosenOutfit >= 0;
		ImGui::PushID("update");
		if (!chosen) {
			a_state.focusNameField = false;  // a greyed field takes no focus
		}
		const OutfitIcons::Icon icon = chosen ? OutfitAt(a_state, a_state.chosenOutfit).icon : OutfitIcons::Icon{};
		const bool              layer = chosen && OutfitAt(a_state, a_state.chosenOutfit).layer;
		ImGui::BeginDisabled(!chosen);
		input.enter = DrawNameField(a_state, a_state.updateName, &icon, nullptr, Strings::Get(Text::kOutfitName), layer,
			chosen ? OutfitNameProblem(a_state, a_state.updateName, a_state.chosenOutfit) : std::string{});
		ImGui::EndDisabled();
		Theme::AfterFieldGap();
		if (BeginColumns("columns", 3)) {
			NextColumn();
			const auto controls = DrawBrowserControls(a_state, a_state.updateBrowser);
			input.escapeTaken = controls.escapeTaken;
			input.clicked = DrawOutfitList(a_state, a_state.updateBrowser, a_state.chosenOutfit);
			if (chosen) {
				DrawPieceColumn(a_state, Strings::Get(Text::kCurrentItems), OutfitAt(a_state, a_state.chosenOutfit));
			} else {
				NextColumn();
				ResetCellBaseline();
				Theme::LabelText(Strings::Get(Text::kSelectOutfitToUpdate));
			}
			NextColumn();
			ResetCellBaseline();
			Theme::LabelText(Strings::Get(Text::kNewItems));
			Theme::AfterFieldGap();
			DrawSaveTicks(a_state);
			EndColumns(3);
		}
		ImGui::PopID();
		return input;
	}

	enum class SaveAction
	{
		kNone,
		kSave,
		kSaveAndApply,
		kBack
	};

	// The row Create with Apply Now on gives the new outfit at once, with no popup
	// (State::createApplyRow), or nullopt: none, the Update tab, or the Layer tick on, which
	// leaves it to ask as usual (BeginCreateAndApply).
	std::optional<std::size_t> AutoApplyRow(const State& a_state)
	{
		return a_state.updateTab || a_state.createLayer ? std::nullopt : a_state.createApplyRow;
	}

	// Create, or Update #{Outfit} on the Update tab, and Back, centred below a gap; `a_enter` is
	// the name field's Enter, which is Create or Update. Create with Apply Now on
	// (CreateApplies) is Create and Apply. Escape is Back unless a popup is open, which has its
	// own, or the outfit search took it (`a_escapeTaken`).
	SaveAction DrawSaveButtons(const State& a_state, bool a_enter, bool a_escapeTaken)
	{
		const char* backLabel = Strings::Get(Text::kBack);

		const bool  chosen = a_state.chosenOutfit >= 0;
		std::string save = Strings::Get(Text::kCreate);
		if (a_state.updateTab) {
			save = chosen ? Strings::Format(Text::kUpdateOutfit, OutfitAt(a_state, a_state.chosenOutfit).name) : std::string(Strings::Get(Text::kUpdate));
		}
		BeginButtonRow({ save.c_str(), backLabel });
		const auto  nameProblem = OutfitNameProblem(a_state, ActiveName(a_state), a_state.updateTab ? a_state.chosenOutfit : -1);
		const auto  saved = SavePieces(a_state);
		const auto  itemProblem = NpcOnlyProblem(a_state, saved);
		const char* reason = nullptr;
		if (a_state.updateTab && !chosen) {
			reason = kNeedOutfit;
		} else if (saved.empty()) {
			reason = kNeedPiece;
		} else if (!itemProblem.empty()) {
			reason = itemProblem.c_str();
		} else if (Trimmed(ActiveName(a_state).data()).empty()) {
			reason = kNeedName;
		} else if (!nameProblem.empty()) {
			reason = nameProblem.c_str();
		}
		const bool pressed = ReasonButton(save.c_str(), reason) || a_enter;
		ImGui::SameLine();
		const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !a_escapeTaken && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		const bool back = Theme::Button(backLabel) || escape;

		if (a_state.status != Status::kEditing) {
			ImGui::TextDisabled("%s", Strings::Get(Text::kSaving));
			return SaveAction::kNone;
		}
		if (pressed && !reason) {
			return CreateApplies(a_state) ? SaveAction::kSaveAndApply : SaveAction::kSave;
		}
		return back ? SaveAction::kBack : SaveAction::kNone;
	}

	// The popup of Create with Apply Now on, opened when it asks first (ApplyAsksFirst): the Wardrobe page's
	// Apply popup for the outfit Create makes first (`Create A, then ...?`, A after the icon
	// Create gives it). Returns the row the user applies it to, or nullopt; Cancel saves nothing.
	std::optional<std::size_t> DrawCreateApplyPopup(const State& a_state)
	{
		if (!BeginModal(kCreateApplyPopup)) {
			return std::nullopt;
		}
		const auto name = Trimmed(a_state.createName.data());
		const auto row = DrawApplyPopupBody(a_state, { .name = name, .icon = CreateIcon(a_state, SavePieces(a_state)), .applyLabel = Strings::Get(Text::kCreateAndApply), .saveFirst = ApplySubject::SaveFirst::kCreate, .layer = a_state.createLayer });
		ImGui::EndPopup();
		return row;
	}

	// Update tab: returns true when the user confirmed replacing the outfit's pieces with
	// the ticked ones, and its name with the tab's. No row changes.
	bool DrawConfirmPopup(const State& a_state)
	{
		if (!BeginModal(kConfirmPopup)) {
			return false;
		}
		if (!a_state.updateTab || a_state.chosenOutfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return false;
		}
		const auto& outfit = OutfitAt(a_state, a_state.chosenOutfit);
		const auto  current = std::to_string(outfit.pieces.size());
		const auto  selected = std::to_string(SavePieces(a_state).size());
		RunLine(Text::kReplaceItems, { OutfitRun(outfit), TextRun(current.c_str()), TextRun(selected.c_str()) });
		if (const auto name = Trimmed(a_state.updateName.data()); name != outfit.name) {
			RunLine(Text::kNewName, { OutfitRun(name, outfit.icon, outfit.layer) });
		}
		BeginButtonRow({ Strings::Get(Text::kConfirm), Strings::Get(Text::kCancel) });
		const bool confirm = Theme::Button(Strings::Get(Text::kConfirm));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (confirm || cancel) {
			QueueMenuSound(confirm ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return confirm;
	}

	// Starts the Create tab again, as the window opens and after a Create: its name from
	// request.suggestedName, its icon following the ticks.
	void RestartCreateTab(State& a_state)
	{
		a_state.createName.fill('\0');
		std::strncpy(a_state.createName.data(), a_state.request.suggestedName.c_str(), kNameCapacity - 1);
		a_state.createIcon.reset();
		a_state.createLayer = false;
		a_state.createKeepBeneath = false;
	}

	// Hands the save to onSave; `a_applyRow` (Apply Now) is the row the new outfit goes
	// to and is worn for, the saved pieces under Player's Inventory moving first. An update of
	// an outfit with pieces that are not loaded was asked about first (State::removeMissing).
	// Contract: the onSave handler writes the library before it assigns anything, and a
	// refused or failed write assigns nothing (CLAUDE.md §2.1).
	void RequestSave(State& a_state, std::optional<std::size_t> a_applyRow)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		CaptureWindow::SaveRequest save{ .outfit = TargetOutfit(a_state),
			.name = Trimmed(ActiveName(a_state).data()),
			.pieces = SavePieces(a_state),
			.applyRow = a_applyRow };
		save.removeMissing = std::exchange(a_state.removeMissing, false) && save.outfit != 0;
		if (!a_state.updateTab) {
			save.icon = CreateIcon(a_state, save.pieces);
			save.layer = a_state.createLayer;
			save.keepBeneath = a_state.createLayer && a_state.createKeepBeneath;
		}
		if (a_applyRow) {
			save.fromPlayer = save.pieces;
			std::erase_if(save.fromPlayer, [&a_state](std::size_t a_piece) { return a_state.request.pieces[a_piece].group != CaptureWindow::PieceGroup::kPlayer; });
		}
		auto onSave = a_state.request.onSave;
		SKSE::GetTaskInterface()->AddTask([onSave, save = std::move(save)] { onSave(save); });
	}

	// Create with Apply Now on gives the new outfit the row the Wardrobe page's Apply would: it
	// asks first when that offers a situation or replaces the Default (ApplyAsksFirst), else
	// saves at once for the Default. Opened from the Dress page's Apply popup (AutoApplyRow), it
	// saves at once for the row the base the actor wears is from, which that popup named.
	// Contract: called in the window's own ID scope, as DrawCreateApplyPopup is.
	void BeginCreateAndApply(State& a_state)
	{
		if (const auto row = AutoApplyRow(a_state)) {
			RequestSave(a_state, *row);
			return;
		}
		if (ApplyAsksFirst(a_state, 0, a_state.createLayer)) {
			ImGui::OpenPopup(kCreateApplyPopup);
			return;
		}
		RequestSave(a_state, DirectApplyRow(a_state, a_state.createLayer));
	}

	// Contract: its own ticks (StartSaveTicks) are all Create and Update save, and both are greyed
	// while none is ticked, which onSave relies on (CLAUDE.md §2.1: no empty outfit); the Dress
	// page's ticks and the preview never change for a tick. Each tab keeps its name while the
	// window is open, the Update tab its outfit, the Create tab an icon chosen in Choose icon,
	// until a Create starts that tab again (SetOutfits). Create saves at once (with Apply Now on,
	// after its popup when it asks first, BeginCreateAndApply); Update asks in its
	// confirm popup first, and before that about the outfit's pieces that are not loaded
	// (Missing items). A save that took goes back to the Dress page (SetOutfits).
	void DrawSavePage(State& a_state)
	{
		ImGui::BeginDisabled(a_state.status != Status::kEditing);
		const int      tab = DrawSaveTabs(a_state);
		UpdateTabInput input;
		bool           iconClicked = false;
		if (a_state.updateTab) {
			input = DrawUpdateTab(a_state);
		} else {
			const auto create = DrawCreateTab(a_state);
			input.enter = create.enter;
			iconClicked = create.iconClicked;
		}
		if (!a_state.error.empty()) {
			DrawError(a_state.error);
		}
		const auto action = DrawSaveButtons(a_state, input.enter, input.escapeTaken);
		EndButtonRow();
		ImGui::EndDisabled();

		if (const auto row = DrawCreateApplyPopup(a_state)) {
			RequestSave(a_state, *row);
		}
		if (DrawMissingItemsPopup(a_state, a_state.updateTab ? a_state.chosenOutfit : -1) == MissingChoice::kGoOn) {
			ImGui::OpenPopup(kConfirmPopup);
		}
		if (DrawConfirmPopup(a_state)) {
			RequestSave(a_state, std::nullopt);
		}
		if (const auto icon = DrawIconPopup(a_state, true)) {
			a_state.createIcon = *icon;
		}

		if (tab == 0 && a_state.updateTab) {
			QueueMenuSound(kFocusSound);
			ShowCreateTab(a_state);
		} else if (tab == 1 && !a_state.updateTab) {
			QueueMenuSound(kFocusSound);
			ShowUpdateTab(a_state);
		} else if (input.clicked >= 0) {
			ChooseOutfit(a_state, input.clicked == a_state.chosenOutfit ? -1 : input.clicked);
		} else if (iconClicked) {
			QueueMenuSound(kOkSound);
			a_state.iconPicker = { .pick = CreateIcon(a_state, SavePieces(a_state)) };
			ImGui::OpenPopup(kIconPopup);
		} else if (action == SaveAction::kSave) {
			QueueMenuSound(kOkSound);
			if (a_state.updateTab) {
				if (!OpenMissingItems(a_state, a_state.chosenOutfit)) {
					ImGui::OpenPopup(kConfirmPopup);
				}
			} else {
				RequestSave(a_state, std::nullopt);
			}
		} else if (action == SaveAction::kSaveAndApply) {
			QueueMenuSound(kOkSound);
			BeginCreateAndApply(a_state);
		} else if (action == SaveAction::kBack) {
			QueueMenuSound(kCancelSound);
			if (a_state.updateTab && a_state.chosenOutfit >= 0) {
				QueuePreview(a_state, TickedPieces(a_state));
			}
			GoToPage(a_state, Page::kCapture);
		}
	}

	// --- Appearance page ------------------------------------------------------

	// The Window skin dropdown, wide enough for its longest palette name, one row per palette;
	// a choice closes it.
	void DrawWindowSkin(const Settings::PaletteChoices& a_palettes, const char* a_source)
	{
		const Theme::FieldStyle style{};
		float                   width = 0.0f;
		for (const auto& label : a_palettes.labels) {
			width = (std::max)(width, Theme::DropdownWidth(label.c_str(), style));
		}
		Theme::LabelText(Strings::Get(Text::kWindowSkin));
		ImGui::SetNextItemWidth((std::min)(width, ImGui::GetContentRegionAvail().x));
		const bool open = Theme::BeginCombo("##windowSkin", ImGuiComboFlags_None, style);
		if (open) {
			for (std::size_t i = 0; i < a_palettes.labels.size(); ++i) {
				bool chosen = i == a_palettes.chosen;
				if (Theme::DropdownRow(a_palettes.labels[i].c_str(), &chosen, false)) {
					QueueMenuSound(kFocusSound);
					Settings::ChoosePalette(i, a_source);
					ImGui::CloseCurrentPopup();
				}
			}
		}
		Theme::EndCombo(open, a_palettes.labels[a_palettes.chosen].c_str(), style);
	}

	// `Restore Edge.ini to its original state?`, then Restore / Cancel. Returns true on Restore.
	bool DrawRestorePalettePopup(const char* a_id, const std::string& a_file)
	{
		if (!BeginModal(a_id)) {
			return false;
		}
		ImGui::TextUnformatted(Strings::Format(Text::kRestorePaletteQuestion, a_file).c_str());
		BeginButtonRow({ Strings::Get(Text::kRestore), Strings::Get(Text::kCancel) });
		const bool restore = Theme::Button(Strings::Get(Text::kRestore));
		ImGui::SameLine();
		const bool cancel = Theme::Button(Strings::Get(Text::kCancel)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (restore || cancel) {
			QueueMenuSound(restore ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return restore;
	}

	// The settings page's Appearance section (Settings): Window skin, with Restore original
	// palette at the line's right end while the chosen shipped palette is edited, and Play menu
	// sounds; then Exit, which Escape also is. Nothing here is an edit to save: a choice is
	// written at once, and the next frame's Theme::Apply builds the window in it.
	void DrawAppearancePage(State& a_state)
	{
		constexpr auto kSource = "window";  // as the log names this page
		constexpr auto kRestorePalettePopup = "Restore original palette?###restorePalette";

		const auto palettes = Settings::ListPalettes();
		bool       restore = false;
		ImGui::BeginDisabled(a_state.status != Status::kEditing);
		if (!palettes.labels.empty()) {
			DrawWindowSkin(palettes, kSource);
			if (palettes.edited) {
				restore = Theme::LineLink(Strings::Get(Text::kRestoreOriginalPalette));
				if (ImGui::IsItemHovered()) {
					Theme::Tooltip(Strings::Get(Text::kRestoreOriginalPaletteTooltip));
				}
			}
		}
		Theme::SectionGap();  // a field of its own, with no label
		bool sounds = Settings::MenuSounds();
		if (Theme::Checkbox(Strings::Get(Text::kPlayMenuSounds), &sounds)) {
			Settings::SetMenuSounds(sounds, kSource);
			QueueMenuSound(kFocusSound);
		}
		if (ImGui::IsItemHovered()) {
			Theme::Tooltip(Strings::Get(Text::kPlayMenuSoundsTooltip));
		}
		BeginButtonRow({ Strings::Get(Text::kExit) });
		const bool escape = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
		const bool exit = Theme::Button(Strings::Get(Text::kExit)) || escape;
		EndButtonRow();
		ImGui::EndDisabled();

		if (restore) {
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRestorePalettePopup);
		}
		if (DrawRestorePalettePopup(kRestorePalettePopup, palettes.file)) {
			Settings::RestoreChosenPalette(kSource);
		}
		if (exit && a_state.status == Status::kEditing) {
			RequestLeave(a_state, { .exit = true });
		}
	}
}

namespace CaptureWindow
{
	using namespace Internal;

	// --- Game thread ----------------------------------------------------------

	namespace
	{
		// The texts that name the window's target (Request::actorName), set as a request starts and
		// again when a group target is renamed (OutfitList::targetName).
		// Contract: State::mutex held.
		void SetTargetTexts(State& state)
		{
			const auto& name = state.request.actorName;
			state.situationsLabel = Strings::Format(Text::kSituationsLabel, name);
			if (state.request.groupTarget) {
				state.applyTooltip = Strings::Get(Text::kApplyTooltipGroup);  // nothing moves to a group (BeginGroupApply)
				state.applyFromPlayerTooltip = state.applyTooltip;
			} else {
				state.applyTooltip = Strings::Format(Text::kApplyTooltip, name);
				state.applyFromPlayerTooltip = Strings::Format(state.request.movesFromPlayer ? Text::kApplyTooltipMove : Text::kApplyTooltipCopy, name);
				state.applyNothingTooltip = Strings::Format(Text::kApplyTooltipNothing, name);
			}
			state.situationsTitle = Strings::Format(Text::kSituationalOutfits, name);
			state.dressTitle = Strings::Format(Text::kDressFor, name);
			state.manageApplyLabel = Strings::Format(Text::kApplyToActor, name);
		}

		// What Open and Switch set alike: the window shows `a_request`, its pages' ticks, edits,
		// lists and Live Preview built anew. Open and Switch set the page, the place, the input
		// and the game's freeze.
		// Contract: State::mutex held.
		void StartRequest(State& state, Request&& a_request)
		{
			state.request = std::move(a_request);
			state.pieceTicked = std::make_unique<bool[]>(state.request.pieces.size());
			state.wornPieces.clear();
			for (std::size_t i = 0; i < state.request.pieces.size(); ++i) {
				state.pieceTicked[i] = state.request.pieces[i].selected;
				if (state.request.pieces[i].selected) {
					state.wornPieces.push_back(i);
				}
			}
			state.appliedTicks = state.wornPieces;  // the ticks just set
			state.handedTicks = state.wornPieces;
			state.previewAfterRedress = false;
			state.applying = false;
			state.memberLayer = 0;
			// The Update tab's name is filled when an outfit is chosen (ChooseOutfit).
			RestartCreateTab(state);
			state.updateName.fill('\0');
			state.updateTab = false;
			state.chosenOutfit = -1;
			state.createApplyRow.reset();
			state.error.clear();
			state.focusNameField = false;
			state.status = Status::kEditing;
			SetTargetTexts(state);
			SetGroupHeadings(state);
			// The item lists open in the sort the player last chose on one of them; a list without
			// the Slot column sorts by Name ascending instead of Slot.
			const auto itemSort = Settings::ItemSort();
			const auto withoutSlot = itemSort.column == kSlotColumn ? Settings::SortOrder{ kNameColumn, false } : itemSort;
			state.showSlots = Settings::ShowSlotColumn();
			const auto pieceSort = state.showSlots ? itemSort : withoutSlot;
			state.sortColumn = pieceSort.column;
			state.sortDescending = pieceSort.descending;
			state.outfitPieceOrder = { .column = withoutSlot.column, .descending = withoutSlot.descending };
			SortPieces(state);
			state.previewedOutfit = -1;
			state.previewedChest = -1;
			state.loadTarget = LoadTarget::kInventory;
			state.loadSource = LoadSource::kOutfits;
			state.loadedOutfit = -1;
			state.inventorySources.clear();
			state.inventoryShown.clear();
			state.chest = {};
			const auto outfitSort = Settings::OutfitSort();
			for (auto* browser : { &state.loadBrowser, &state.updateBrowser, &state.manageBrowser, &state.situationBrowser }) {
				OutfitBrowser::Reset(*browser, state.request, static_cast<OutfitBrowser::SortKey>(outfitSort.column), outfitSort.descending);
			}
			state.manage = {};
			state.discardFor = -1;
			state.leave.reset();
			state.leaveAfterSave = false;
			state.openLeave = false;
			state.applyThenLeave = false;
			state.pageAfterSwitch.reset();
			state.autosaveAt = 0.0;
			state.quietSave = false;
			state.popupAfterSave = nullptr;
			state.situationForm = {};
			FillSituationForm(state, state.request.situations);
			state.groupForm = {};
			FillGroupForm(state, {});
			state.manageApplyTip.clear();
			state.editTicked = std::make_unique<bool[]>(state.request.pieces.size());
			state.editShown.clear();
			state.saveTicked = std::make_unique<bool[]>(state.request.pieces.size());
			state.saveShown.clear();
			++state.session;
			state.previewOn = state.request.previewOn;
			state.previewBusy = false;
			state.inViewLabel = Strings::Format(Text::kPreviewOn, state.request.inViewName);
			state.inViewTip = Strings::Format(Text::kPreviewOnTip, state.request.inViewName);
			state.inViewNote.clear();
			state.viewDragButton = -1;
			state.viewDragX = 0.0f;
			state.viewDragY = 0.0f;
			state.targets.clear();
			state.targetsAnswered = false;
			state.targetsOpen = false;
		}
	}

	void Open(Request a_request)
	{
		auto& state = GetState();
		{
			const std::scoped_lock lock(state.mutex);
			StartRequest(state, std::move(a_request));
			state.pending.clear();
			state.charByteCount = 0;
			state.resetImGui = true;
			state.page = Page::kCapture;
			state.createApplyNow = true;  // a Switch keeps it
			state.recentreFrames = kRecentreFrames;
			state.placeCentre.reset();  // the start place
			state.padNav = false;
			state.padClicks = false;
			state.navMoveWide = false;
			state.cursorMoves = 0;
			state.cursorMovesLost = 0;
			if (auto* cursor = RE::MenuCursor::GetSingleton()) {
				state.cursorOpenX = cursor->GetRuntimeData().cursorPosX;
				state.cursorOpenY = cursor->GetRuntimeData().cursorPosY;
			}
			// A live preview needs the game running: the engine applies an NPC's
			// queued equips in the actor update, which a frozen game skips.
			state.frozeGame = !state.previewOn;
		}
		g_open = true;
		if (state.frozeGame) {
			SetGameFrozen(true);
		}
		Overlay::ShowMenu();
		QueueMenuSound(kOpenSound);
	}

	// The menu, the input and the cursor stay as they are; the window keeps its centre, and its
	// page unless the switch was asked for with another (State::pageAfterSwitch).
	void Switch(Request a_request)
	{
		auto& state = GetState();
		bool  freeze = false;
		bool  froze = false;
		{
			const std::scoped_lock lock(state.mutex);
			if (state.status == Status::kClosed) {
				return;  // onSwitchTarget checks IsOpen first
			}
			const auto page = std::exchange(state.pageAfterSwitch, std::nullopt);  // before StartRequest, which forgets it
			StartRequest(state, std::move(a_request));
			if (page) {
				state.page = *page;
			}
			// A window that only saves has no Situations page.
			if (state.request.saveOnly) {
				state.page = Page::kCapture;
			}
			HoldCentre(state);
			// As Open: a live preview needs the game running.
			freeze = !state.previewOn;
			froze = std::exchange(state.frozeGame, freeze);
		}
		if (freeze != froze) {
			SetGameFrozen(freeze);
		}
	}

	void SetTargets(std::uint32_t a_ask, std::vector<TargetChoice> a_targets)
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		if (state.status == Status::kClosed || state.targetsAsk != a_ask) {
			return;  // an answer to an ask made before the dropdown opened again
		}
		state.targets = std::move(a_targets);
		state.targetsAnswered = true;
	}

	void Close()
	{
		auto&                 state = GetState();
		std::function<void()> onClose;
		bool                  frozeGame = false;
		std::uint32_t         cursorMoves = 0;
		std::uint32_t         cursorMovesLost = 0;
		float                 cursorOpenX = 0.0f;
		float                 cursorOpenY = 0.0f;
		{
			const std::scoped_lock lock(state.mutex);
			if (state.status == Status::kClosed) {
				return;
			}
			cursorMoves = state.cursorMoves;
			cursorMovesLost = state.cursorMovesLost;
			cursorOpenX = state.cursorOpenX;
			cursorOpenY = state.cursorOpenY;
			onClose = std::move(state.request.onClose);
			frozeGame = std::exchange(state.frozeGame, false);
			state.status = Status::kClosed;
			state.request = {};
			state.createName = {};
			state.createIcon.reset();
			state.createLayer = false;
			state.createKeepBeneath = false;
			state.updateName = {};
			state.manage = {};
			state.situationForm = {};
			state.groupForm = {};
			state.pending.clear();
			state.charByteCount = 0;
		}
		g_open = false;  // before HideMenu: the menu's hide handler tells our hide from the game's by this
		LogCursorState(cursorMoves, cursorMovesLost, cursorOpenX, cursorOpenY);
		if (frozeGame) {
			SetGameFrozen(false);
		}
		Overlay::HideMenu();
		if (onClose) {
			onClose();  // outside the lock: it dresses the actor again
		}
	}

	void SetError(const std::string& a_message)
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		if (state.status == Status::kSaving) {
			state.status = Status::kEditing;
			state.quietSave = false;
			state.applying = false;
			state.pageAfterSwitch.reset();  // a refused switch stays on its page
			state.error = a_message;
			state.focusNameField = true;
		}
	}

	void SetConditionsHeld(std::uint32_t a_ask, std::vector<bool> a_held)
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		auto&                  form = state.situationForm;
		if (state.status == Status::kClosed || form.checkAsk != a_ask) {
			return;  // an answer to an ask made before the rows changed again
		}
		form.conditionsHeld = std::move(a_held);
		form.checkAnswered = true;
	}

	void SetSituationsNow(std::uint32_t a_ask, const Situations::Applicable& a_now)
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		auto&                  form = state.situationForm;
		if (state.status == Status::kClosed || form.situationsAsk != a_ask) {
			return;  // an answer to an ask of a window closed since, or an older one
		}
		form.situationsNow = a_now;
		form.situationsAnswered = true;
		form.situationsKnown = true;
	}

	bool IsOpen()
	{
		return g_open;
	}

	// SetOutfits' work, and SetOutfitsWhileIdle's with `a_onlyWhileEditing`: then a window waiting
	// for a change of its own (kSaving) is left for that change's SetOutfits to end.
	static void ShowOutfitList(OutfitList a_list, bool a_onlyWhileEditing)
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		if (state.status == Status::kClosed || (a_onlyWhileEditing && state.status != Status::kEditing)) {
			return;
		}
		const auto idOf = [&state](int a_index) { return a_index >= 0 ? OutfitAt(state, a_index).id : std::uint32_t{ 0 }; };
		const auto previewed = idOf(state.previewedOutfit);
		// A Create's new outfit is held as loaded, as Load holds one, so Apply gives it by id.
		const auto loaded = a_list.created != 0 ? a_list.created : idOf(state.loadedOutfit);
		const auto chosen = idOf(state.chosenOutfit);
		// A Duplicate's copy is selected in place of its source, as alike as it.
		const auto managed = a_list.duplicatedOutfit != 0 ? a_list.duplicatedOutfit : idOf(state.manage.outfit);
		const auto chestIdOf = [&state](int a_index) { return a_index >= 0 ? ChestAt(state, a_index).id : std::uint32_t{ 0 }; };
		const auto previewedChest = chestIdOf(state.previewedChest);
		const auto editedChest = chestIdOf(state.chest.chest);

		auto& request = state.request;
		request.assigned = std::move(a_list.assigned);
		const auto situationsBefore = std::exchange(request.situations, std::move(a_list.situations));
		request.restoreChanges = std::move(a_list.restoreChanges);
		request.existingOutfits = std::move(a_list.existingOutfits);
		request.chests = std::move(a_list.chests);
		const auto groupsBefore = std::exchange(request.groups, std::move(a_list.groups));
		request.groupRestoreChanges = std::move(a_list.groupRestoreChanges);
		request.categories = std::move(a_list.categories);
		if (!request.saveOnly) {  // a Save only window keeps its line: they dress as they please
			request.actorSummary = std::move(a_list.actorSummary);
		}
		if (!a_list.targetName.empty() && a_list.targetName != request.actorName) {
			request.actorName = std::move(a_list.targetName);
			SetTargetTexts(state);
		}
		request.dressed = a_list.dressed;
		request.piecesNotWorn = a_list.piecesNotWorn;
		request.extraWorn = a_list.extraWorn;
		if (!a_list.suggestedName.empty()) {
			request.suggestedName = std::move(a_list.suggestedName);
			RestartCreateTab(state);
		}

		state.previewedOutfit = IndexOfOutfit(state, previewed);
		state.previewedChest = IndexOfChest(state, previewedChest);
		state.loadedOutfit = IndexOfOutfit(state, loaded);
		// The chest editor's edits start again from the chest as written, its taken-out items
		// staying listed, as each save ends here; a chest gone (Remove) sends the editor back to
		// the Chests page.
		auto takenOut = std::move(state.chest.takenOut);
		FillChestForm(state, IndexOfChest(state, editedChest));
		if (state.chest.chest >= 0) {
			state.chest.takenOut = std::move(takenOut);
		}
		if (state.page == Page::kChestEdit && state.chest.chest < 0) {
			GoToPage(state, Page::kChests);
		}
		const bool redressed = a_list.actorPieces.has_value();
		if (redressed) {
			FollowActorPieces(state, *a_list.actorPieces);
		}
		state.chosenOutfit = IndexOfOutfit(state, chosen);
		if (request.existingOutfits.empty()) {
			state.updateTab = false;  // the Save page's Update tab has no outfit left to list
		}
		for (auto* browser : { &state.loadBrowser, &state.updateBrowser, &state.manageBrowser, &state.situationBrowser }) {
			OutfitBrowser::Rebuild(*browser, request);
		}
		FillSituationForm(state, situationsBefore);
		if (!a_list.createdGroup.empty()) {
			state.groupForm.selected = std::move(a_list.createdGroup);  // FillGroupForm fills its edits: it was not in groupsBefore
		}
		FillGroupForm(state, groupsBefore);
		if (a_list.createdSituation) {
			SelectSituation(state, *a_list.createdSituation);
		}
		FollowWornOutfit(state);
		SetGroupHeadings(state);
		FollowInventorySources(state);
		// DrawPieceRows' contract: a piece the Dress page does not list is never ticked.
		const auto inventory = InventoryPieces(state);
		bool       dropped = false;
		for (std::size_t i = 0; i < request.pieces.size(); ++i) {
			if (inventory.ticked[i] && !IsListed(state, inventory, i)) {
				inventory.ticked[i] = false;
				dropped = true;
			}
		}
		// After a redress, or an Apply that took (one that dresses nobody now included: a far
		// actor's, a group's), the ticks as they stand are applied (HasUnappliedTicks).
		const bool applied = std::exchange(state.applying, false) && a_list.error.empty();
		if (redressed || applied) {
			state.appliedTicks = TickedPieces(state);
		}
		FillManageForm(state, IndexOfOutfit(state, managed));
		state.error = std::move(a_list.error);  // after FillManageForm, which clears it
		// No other write runs on the Save page (the Dress page's Save to Wardrobe... is greyed
		// while one runs), so this ends its save: the window goes back to the Dress page, as
		// Back does.
		const bool saved = state.page == Page::kSave && state.status == Status::kSaving;
		const bool showedOutfit = saved && state.updateTab && state.chosenOutfit >= 0;  // the Update tab's outfit is on the preview
		if (saved) {
			auto error = std::move(state.error);
			GoToPage(state, Page::kCapture);
			state.error = std::move(error);  // the list's, shown on the Dress page
		}
		// The preview follows the ticks when the page shows them and a tick just went, or the
		// Update tab's outfit leaves it.
		const bool managedGone = managed != 0 && state.manage.outfit < 0;
		if (!redressed && (managedGone || showedOutfit || (dropped && !PagePreview(state, state.page)))) {
			QueuePreview(state, TickedPieces(state));
		} else if (!redressed && a_list.duplicatedOutfit != 0 && state.manage.outfit >= 0) {
			QueuePreview(state, ManagedPreview(state));  // the copy with every item ticked: no row leaves one off
		}
		// The page a tab opened over the Dress page's ticks going on (Leave) shows its own preview
		// now, from what this refreshed.
		if (redressed && std::exchange(state.previewAfterRedress, false)) {
			if (auto pieces = PagePreview(state, state.page)) {
				QueuePreview(state, std::move(*pieces));
			}
		}
		state.discardFor = -1;
		state.status = Status::kEditing;
		state.quietSave = false;
	}

	void SetOutfits(OutfitList a_list)
	{
		ShowOutfitList(std::move(a_list), false);
	}

	void SetOutfitsWhileIdle(OutfitList a_list)
	{
		ShowOutfitList(std::move(a_list), true);
	}

	void RefusePreview(const std::string& a_reason)
	{
		auto& state = GetState();
		{
			const std::scoped_lock lock(state.mutex);
			if (state.status == Status::kClosed) {
				return;
			}
			state.previewOn = false;
			state.previewBusy = false;
			PreviewNoteOf(state) = a_reason;
			state.frozeGame = true;
		}
		SetGameFrozen(true);
	}

	// --- Input (game thread) --------------------------------------------------

	// Contract: the game sees none of these events (Hooks.cpp), so the Cursor
	// Menu is handed the mouse moves and the right stick here, as Photo Mode does
	// the mouse moves; during a drag over the game the mouse moves turn the camera
	// instead and the cursor stays put.
	void QueueInput(RE::InputEvent* const* a_events)
	{
		auto&                    state = GetState();
		const std::scoped_lock   lock(state.mutex);
		RE::GPtr<RE::CursorMenu> cursorMenu;
		const auto               handToCursor = [&cursorMenu]() -> RE::MenuEventHandler* {
			if (!cursorMenu) {
				if (auto* ui = RE::UI::GetSingleton()) {
					cursorMenu = ui->GetMenu<RE::CursorMenu>();
				}
			}
			return cursorMenu ? cursorMenu->AsMenuEventHandler() : nullptr;  // via the accessor: the SE/AE/VR build has no static base
		};
		for (auto* event = *a_events; event; event = event->next) {
			if (const auto* button = event->AsButtonEvent()) {
				if (button->GetDevice() == RE::INPUT_DEVICE::kGamepad) {
					RecordPadButton(state, *button);
				} else {
					RecordButton(state.pending, *button);
				}
			} else if (auto* stick = event->AsThumbstickEvent()) {
				if (!stick->IsRight()) {
					continue;
				}
				// The stick's return to the centre (zero) is handed over too: without it the
				// Cursor Menu keeps moving the cursor at the last tilt.
				if (stick->xValue != 0.0f || stick->yValue != 0.0f) {
					state.padNav = false;
				}
				if (auto* handler = handToCursor()) {
					handler->ProcessThumbstick(stick);
				}
			} else if (const auto* chr = event->AsCharEvent()) {
				RecordChar(state, chr->keyCode);
			} else if (auto* move = event->AsMouseMoveEvent()) {
				state.padNav = false;
				if (state.viewDragButton >= 0) {
					state.viewDragX += static_cast<float>(move->mouseInputX);
					state.viewDragY += static_cast<float>(move->mouseInputY);
					continue;
				}
				++state.cursorMoves;
				if (auto* handler = handToCursor()) {
					handler->ProcessMouseMove(move);
				} else {
					++state.cursorMovesLost;
				}
			}
		}
	}

	// --- Render thread --------------------------------------------------------

	// The game's cursor is queued after the OS cursor that ImGui_ImplWin32_NewFrame
	// queued, so it wins, and before the buttons, so clicks land where the game
	// draws its cursor.
	void FeedInput()
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		if (state.status == Status::kClosed) {
			return;
		}

		auto& io = ImGui::GetIO();
		// The arrow keys (and the D-pad, RecordPadButton) move the focus, Space or Enter presses
		// the focused item. Navigation must not claim the keyboard: W/A/S/D still move the camera.
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		io.ConfigNavCaptureKeyboard = false;
		io.ConfigNavCursorVisibleAuto = true;  // KeepFocusFrameHidden turns it off for one frame
		state.popupsBefore = ImGui::GetCurrentContext()->OpenPopupStack.Size;
		state.navShown = ImGui::GetCurrentContext()->NavCursorVisible;

		if (auto* cursor = RE::MenuCursor::GetSingleton()) {
			const auto& position = cursor->GetRuntimeData();
			io.AddMousePosEvent(position.cursorPosX, position.cursorPosY);
		}
		FlushInput(state, io);
	}

	void Draw()
	{
		auto&                  state = GetState();
		const std::scoped_lock lock(state.mutex);
		if (state.status == Status::kClosed) {
			return;
		}

		auto& io = ImGui::GetIO();
		if (state.resetImGui) {
			ResetImGuiState(io);
			state.resetImGui = false;
		}
		HoldNavEscape(state);
		KeepFocusFrameHidden(state);
		WidenNavMove(state);
		HandOverTicks(state);  // the last frame's tick changes, before any button of this frame queues its task
		FinishLeave(state);    // before the page's width, which a switch changes

		// The width follows the screen height, as the font does, so an ultrawide screen does not stretch the window.
		constexpr float kWindowWidthRatio = 0.72f;  // of the screen height, for the two-column Load, the Wardrobe page, the Situations and the Groups pages
		constexpr float kWideWidthRatio = 1.05f;    // of the screen height, for the Save page's Update tab and its three columns
		constexpr float kNarrowWidthRatio = 0.53f;  // of the screen height, for the one-column pages
		const bool      twoColumns = state.page == Page::kLoad || state.page == Page::kManage || state.page == Page::kSituations || state.page == Page::kGroups || state.page == Page::kChestEdit;
		float           ratio = twoColumns ? kWindowWidthRatio : kNarrowWidthRatio;
		if (state.page == Page::kSave && state.updateTab) {
			ratio = kWideWidthRatio;
		}
		float width = io.DisplaySize.y * ratio;
		if (state.page == Page::kGroups) {
			width += io.DisplaySize.y * kGroupsExtraWidthRatio;
		}
		// The Situations page's outfit details: a third column as wide as the other two.
		const bool details = state.page == Page::kSituations && state.situationForm.detailsOpen && IndexOfOutfit(state, state.situationForm.viewedOutfit) >= 0;
		if (details) {
			const float gap = kColumnGap * Theme::Scale();
			width += (width - ImGui::GetStyle().WindowPadding.x * 2.0f - gap) * 0.5f + gap;
		}
		if (state.page == Page::kCapture) {
			width = (std::max)(width, CaptureButtonsWidth() + ImGui::GetStyle().WindowPadding.x * 2.0f);  // a large font's buttons still fit
		} else if (state.page == Page::kSave) {
			width = (std::max)(width, Theme::HeadingTabsWidth(SaveTabs()) + ImGui::GetStyle().WindowPadding.x * 2.0f);  // the heading's tabs fit on one line
		}
		const bool tabs = HasTabs(state.page);
		if (tabs) {
			width += Theme::TabColumnWidth();  // the page keeps its own width beside the column
		}
		// That column opens and closes on the right: the window keeps its left edge, and its
		// centre at the last height (PlaceWindow keeps it on the screen), so the row clicked stays
		// under the mouse. The page reads `detailsShown` for its columns, as wide as this width.
		if (details != state.situationForm.detailsShown) {
			state.situationForm.detailsShown = details;
			state.placeCentre = ImVec2(state.windowPos.x + width * 0.5f, state.windowPos.y + state.windowSize.y * 0.5f);
			state.recentreFrames = kRecentreFrames;
		}
		const bool pinned = PlaceWindow(state, io, width);
		// Width is fixed every frame; the height follows the content (a zero
		// axis is left to AlwaysAutoResize), so the window never needs to scroll.
		ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
		constexpr auto flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
		                       ImGuiWindowFlags_NoTitleBar;
		g_pageSpacingY = ImGui::GetStyle().ItemSpacing.y;
		if (!ImGui::Begin("Livery", nullptr, flags)) {
			ImGui::End();
			return;
		}
		state.windowPos = ImGui::GetWindowPos();
		// Unpinned, a new height (a Load lengthening the Dress page's list, a note) pins the
		// window from the next frame on its centre at the old height, kept on the screen.
		const ImVec2 size = ImGui::GetWindowSize();
		if (!pinned && size.y != state.windowSize.y) {
			HoldCentre(state);
		}
		state.windowSize = size;
		Theme::DecorateWindow();

		// The tab column, then the page in a group beside it, so the page's own widths and
		// centring start after the column; the rule runs the window's height between them.
		const ImVec2 contentTop = ImGui::GetCursorScreenPos();
		if (tabs) {
			const bool focusOnTab = DrawTabColumn(state);
			ImGui::SetCursorScreenPos(ImVec2(contentTop.x + Theme::TabColumnWidth(), contentTop.y));
			ImGui::BeginGroup();
			PushNavPart(!focusOnTab);
		}
		DrawTitle(state);
		switch (state.page) {
		case Page::kCapture:
			DrawCapturePage(state);
			break;
		case Page::kSave:
			DrawSavePage(state);
			break;
		case Page::kLoad:
			DrawLoadPage(state);
			break;
		case Page::kManage:
			DrawManagePage(state);
			break;
		case Page::kEdit:
			DrawEditPage(state);
			break;
		case Page::kSituations:
			DrawSituationPage(state);
			break;
		case Page::kGroups:
			DrawGroupsPage(state);
			break;
		case Page::kChests:
			DrawChestsPage(state);
			break;
		case Page::kChestEdit:
			DrawChestEditPage(state);
			break;
		case Page::kAppearance:
			DrawAppearancePage(state);
			break;
		}
		if (tabs) {
			ImGui::PopItemFlag();  // the page's PushNavPart
			ImGui::EndGroup();
			const float padding = ImGui::GetStyle().WindowPadding.y;
			Theme::TabRule(contentTop.x, contentTop.y - padding, ImGui::GetItemRectMax().y + padding);
		}
		RetryNavMoveWide(state);
		ImGui::End();
		Theme::ShowIconTooltip();  // after every tooltip of the frame, popups' included
		FadeBehindModal();
		ForwardViewInput(state);
	}
}
