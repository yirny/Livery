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
//                  Appearance) and its rule beside those pages; leaving the Dress page
//                  through its popup where one asks first (a group's ticks to discard, items
//                  given to an NPC); mouse and key input over the game goes to onViewInput
//   Capture page - the Dress page: its title, the target dropdown (the Situations page's too),
//                  which turns the window to another actor or a group once the page is left
//                  (onListTargets, onSwitchTarget); the actor's pieces under a heading per
//                  group (their Livery outfit, other worn, carried, the player's), then each
//                  outfit, chest and Stored Items loaded under its own until the target changes
//                  (Equip All on a loaded outfit's ticks it), then Recently Saved and Variations (the
//                  items related to the ticks, VariationRules), in Name / Type / Slot (Settings)
//                  columns sorted by a click on a
//                  column label (the piece list the Edit page shows too, PieceList), each tick
//                  handed to onPieceToggled; under the list the count line, ending in Add from
//                  Wardrobe..., with Add from Chest... on the line below (the Load page; each
//                  greyed while it has nothing to offer); the
//                  Live Preview tick, handed to onPreviewOn / onPreviewOff in an SKSE task that
//                  also freezes or unfreezes the game, with Restore Outfit at its line's right
//                  end while Livery dresses the actor; Update / Save to Wardrobe...; the
//                  ticks dress an actor (onDressTicks, going on at the close, a switch or a
//                  save that dresses them; a tab leaves them),
//                  Reset on the worn outfit's heading ticks it as saved, Update updates it
//                  (Missing items first for an outfit holding items that are not loaded,
//                  onUpdateWorn), Restore hands over to onRestore; on a group the ticks of the
//                  outfits its preview shows leave their items off on its rows as the window
//                  closes or switches (onGroupTicks), Update updates the outfit its preview shows, Clear Group
//                  Outfits (in Restore Outfit's place) hands over to onClearGroup, and leaving
//                  its other ticks changed asks to discard them; on an NPC who is not the
//                  player's follower, leaving with ticks that give them the player's items asks
//                  first (Give, Discard Changes, Back); a tick that takes an item from an NPC
//                  who wears it on loan asks first (Take, Back)
//   Save page    - Create New Outfit / Update Existing Outfit tabs, each with its own name:
//                  Create shows the ticked pieces read only and an icon they suggest until
//                  one is chosen (CreateIcon, Choose icon); with Apply Now ticked (on at Open)
//                  Create also gives the new outfit the row the Wardrobe page's Apply would (its
//                  popup first when that asks);
//                  Update shows the wardrobe's outfits, the chosen one's pieces and the ticked
//                  ones in three columns (ChooseOutfit), its confirm popup before the write
//                  (Missing items before that for an outfit holding items that are not loaded),
//                  with Apply Now (off at Open; ticked and greyed for an outfit they wear) the
//                  Apply popup in its place when that asks;
//                  both tabs hand over to onSave, and a save that took goes back to the Dress
//                  page, the window open (SetOutfits), the ticks back to what they wear after
//                  one that dresses nobody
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
#include "VariationRules.h"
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
#include <tuple>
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
	// of it its editor's, so a Sex condition's values fit on its line, and Duplicate and Remove
	// with their icons beside Dress and Set Situations in Vanilla's larger font.
	constexpr float kGroupsExtraWidthRatio = 0.15f;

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
	// the page must not take that same Escape as Back, Cancel or a close. A list is no child window
	// to leave (Theme::BeginList flattens it), and a text field being edited keeps its Escape
	// from ImGui's navigation (its own shortcut). On a page or in a popup, that Escape only ends
	// the edit: the field owns it for the frame, so Back, Cancel or a close waits for the next one,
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
		HoldCentre(a_state);
	}

	// While pinned, centres the window on placeCentre, or on its start place:
	// vertically centred, beside the character in the middle of the view, with
	// its right edge kPreviewGapRatio left of the screen's middle, Live Preview
	// on or off; in the screen's middle while the view shows nobody the window is about
	// (State::placedMiddle). The gap follows the screen height, as the NPC in front does (the view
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
		const float  aside = a_state.placedMiddle ? 0.0f : screen.y * kPreviewGapRatio + a_width * 0.5f;
		const ImVec2 start(screen.x * 0.5f - aside, screen.y * 0.5f);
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

	// The Dress page's list: its ticks, a row per real item (docs/wardrobe-storage.md §8.3), and
	// what its Load listed under headings of their own (State::inventorySources, §8.4).
	PieceList InventoryPieces(const State& a_state)
	{
		return { .ticked = a_state.pieceTicked.get() };
	}

	int DefaultItemOf(const CaptureWindow::Piece& a_piece)
	{
		const auto& items = a_piece.items;
		if (const auto worn = std::ranges::find_if(items, &CaptureWindow::PieceItem::worn); worn != items.end()) {
			return static_cast<int>(worn - items.begin());
		}
		return !items.empty() && items.front().primary ? 0 : -1;
	}

	const CaptureWindow::PieceItem* ChosenItem(const State& a_state, std::size_t a_piece)
	{
		const auto& items = a_state.request.pieces[a_piece].items;
		const int   item = a_piece < a_state.pieceItem.size() ? a_state.pieceItem[a_piece] : -1;
		return item >= 0 && static_cast<std::size_t>(item) < items.size() ? &items[static_cast<std::size_t>(item)] : nullptr;
	}

	const std::string& ItemName(const CaptureWindow::Piece& a_piece, const CaptureWindow::PieceItem* a_item)
	{
		return a_item && !a_item->item.name.empty() ? a_item->item.name : a_piece.name;
	}

	bool CopyOfHeld(const CaptureWindow::PieceItem& a_item)
	{
		return !a_item.unavailable.empty() && !a_item.copyOnly.empty();
	}

	const CaptureWindow::PieceStorage& ChosenStorage(const State& a_state, std::size_t a_piece)
	{
		const auto* item = ChosenItem(a_state, a_piece);
		return item && !CopyOfHeld(*item) ? item->storage : a_state.request.pieces[a_piece].storage;
	}

	// Whether piece `a_piece` ticked moves from the player to the NPC: its item row ticked is the
	// player's, or its own row is listed under Player's Inventory.
	bool TicksFromPlayer(const State& a_state, std::size_t a_piece)
	{
		const auto* item = ChosenItem(a_state, a_piece);
		return item ? item->place == CaptureWindow::ItemPlace::kPlayer : a_state.request.pieces[a_piece].group == CaptureWindow::PieceGroup::kPlayer;
	}

	// The real items ticked for `a_pieces` (indices into request.pieces), in their order: what
	// DressTicks::items and SaveRequest::items hand over. None for a row ticked for a copy of an
	// item someone else has (CopyOfHeld): its piece goes on and is saved as on its own row.
	std::vector<CaptureWindow::TickedItem> TickedItemsOf(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		std::vector<CaptureWindow::TickedItem> items;
		for (const auto piece : a_pieces) {
			if (const auto* item = ChosenItem(a_state, piece); item && !CopyOfHeld(*item)) {
				items.push_back({ .piece = piece, .item = item->item, .place = item->place, .lentTo = item->lentTo, .worn = item->worn });
			}
		}
		return items;
	}

	// A loaded source's heading: the outfit's or the chest's name in quotes, or Stored Items.
	std::string SourceHeading(const ShownSource& a_source)
	{
		return a_source.kind == ShownSource::Kind::kStorage ? std::string{ Strings::Get(Text::kStoredItems) } : Strings::Format(Text::kQuotedName, a_source.name);
	}

	void AddListSource(State& a_state, const PieceList& a_list, ShownSource a_source)
	{
		auto& sources = ListSources(a_state, a_list);
		a_source.heading = SourceHeading(a_source);
		const auto same = std::ranges::find_if(sources, [&a_source](const ShownSource& a_listed) { return a_listed.kind == a_source.kind && a_listed.id == a_source.id; });
		if (same != sources.end()) {
			*same = std::move(a_source);
			a_state.scrollToSource = static_cast<std::size_t>(same - sources.begin());
			return;
		}
		sources.push_back(std::move(a_source));
		a_state.scrollToSource = sources.size() - 1;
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

	// The Dress page's ticks, which dress the actor and which Save to Wardrobe... saves.
	std::vector<std::size_t> TickedPieces(const State& a_state)
	{
		return Ticked(a_state, InventoryPieces(a_state));
	}

	std::size_t CountTickedPieces(const State& a_state)
	{
		return TickedPieces(a_state).size();
	}

	// The Dress page's ticks changed since they were shown (State::appliedTicks) that give a group
	// target nothing (docs/realtime-dress.md): all but those of the outfit and the layer its
	// preview shows (PieceGroup::kLiveryOutfit, kLiveryLayer), which go on its rows as left off as
	// the window closes or turns to another target (Request::onGroupTicks) while an item under
	// that heading stays ticked (OutfitRows::ExcludedByTicks writes nothing for none).
	struct TickChanges
	{
		std::vector<std::size_t> removed;  // unticked since, ascending
		std::vector<std::size_t> added;    // ticked since, ascending
	};

	TickChanges UnappliedTicks(const State& a_state)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto  ticked = TickedPieces(a_state);  // ascending, as appliedTicks
		const auto& pieces = a_state.request.pieces;
		const auto  keeps = [&](Group a_group) { return std::ranges::any_of(ticked, [&](std::size_t a_piece) { return pieces[a_piece].group == a_group; }); };
		const bool  outfitKept = keeps(Group::kLiveryOutfit);
		const bool  layerKept = keeps(Group::kLiveryLayer);
		const auto  given = [&](std::size_t a_piece) {
			const auto group = pieces[a_piece].group;
			return (group == Group::kLiveryOutfit && outfitKept) || (group == Group::kLiveryLayer && layerKept);
		};
		TickChanges changes;
		std::ranges::set_difference(a_state.appliedTicks, ticked, std::back_inserter(changes.removed));
		std::ranges::set_difference(ticked, a_state.appliedTicks, std::back_inserter(changes.added));
		std::erase_if(changes.removed, given);
		std::erase_if(changes.added, given);
		return changes;
	}

	// Whether a group target's Dress page ticks changed in a way that gives the group nothing
	// (UnappliedTicks): a close or a switch of the target asks to discard them first then, from any
	// page. Never for an actor, whose ticks go on as the window leaves them
	// (Request::onDressTicks).
	bool HasUnappliedTicks(const State& a_state)
	{
		if (!a_state.request.groupTarget) {
			return false;
		}
		const auto changes = UnappliedTicks(a_state);
		return !changes.removed.empty() || !changes.added.empty();
	}

	// A group target's Dress page ticks with what its preview shows (CaptureWindow::GroupTicks).
	CaptureWindow::GroupTicks GroupTicksOf(const State& a_state)
	{
		const auto& request = a_state.request;
		return { .pieces = TickedPieces(a_state), .outfit = request.wornOutfit, .row = request.wornFor, .layer = request.wornLayer, .layerRow = request.wornLayerFor };
	}

	// Hands a group target's Dress page ticks to Request::onGroupTicks as the window closes or
	// turns to another target, from any page: the handler writes only a change.
	void HandOverGroupTicks(const State& a_state)
	{
		const auto& request = a_state.request;
		if (!request.onGroupTicks) {
			return;
		}
		SKSE::GetTaskInterface()->AddTask([onTicks = request.onGroupTicks, ticks = GroupTicksOf(a_state)] { onTicks(ticks); });
	}

	// The Dress page's ticks as DressTicks hands them over, `a_pieces` ticked.
	CaptureWindow::DressTicks DressTicksOf(const State& a_state, std::vector<std::size_t> a_pieces)
	{
		auto fromPlayer = a_pieces;
		std::erase_if(fromPlayer, [&a_state](std::size_t a_piece) { return !TicksFromPlayer(a_state, a_piece); });
		auto items = TickedItemsOf(a_state, a_pieces);
		return { .pieces = std::move(a_pieces), .fromPlayer = std::move(fromPlayer), .items = std::move(items) };
	}

	// Whether ticks `a_ticked` are what the actor wears, each on the item they wear or its own row:
	// nothing goes on for them (HandOverTicks).
	bool TicksAsWorn(const State& a_state, const std::vector<std::size_t>& a_ticked)
	{
		return a_ticked == a_state.wornPieces && std::ranges::all_of(a_ticked, [&a_state](std::size_t a_piece) {
			const auto* item = ChosenItem(a_state, a_piece);
			return !item || item->worn;
		});
	}

	std::vector<std::size_t> GiftPieces(const State& a_state, const std::vector<std::size_t>& a_pieces)
	{
		const auto& request = a_state.request;
		if (!request.onDressTicks || request.groupTarget || request.actorIsPlayer || !request.movesFromPlayer || request.follower) {
			return {};
		}
		auto pieces = a_pieces;
		std::erase_if(pieces, [&a_state](std::size_t a_piece) { return !TicksFromPlayer(a_state, a_piece); });
		return pieces;
	}

	// The pieces the ticks not gone on yet would give to an NPC who is not the player's follower
	// as the window closes or turns to another target (GiftPieces); none while the ticks are what
	// the actor wears.
	std::vector<std::size_t> LeaveGifts(const State& a_state)
	{
		const auto ticked = TickedPieces(a_state);
		return TicksAsWorn(a_state, ticked) ? std::vector<std::size_t>{} : GiftPieces(a_state, ticked);
	}

	// The Dress page's ticks back to those shown last (State::appliedTicks), each piece on its
	// own item (DefaultItemOf).
	void TicksBackToApplied(State& a_state)
	{
		const auto& request = a_state.request;
		std::fill_n(a_state.pieceTicked.get(), request.pieces.size(), false);
		for (const auto piece : a_state.appliedTicks) {
			a_state.pieceTicked[piece] = true;
		}
		for (std::size_t i = 0; i < request.pieces.size(); ++i) {
			a_state.pieceItem[i] = DefaultItemOf(request.pieces[i]);
		}
	}

	// Hands the Dress page's ticks to Request::onDressTicks once they changed since the last
	// hand-over (State::handedTicks, handedItems): nullopt when they are what the actor wears, each
	// on the item they wear or its own row.
	void HandOverTicks(State& a_state)
	{
		const auto& onTicks = a_state.request.onDressTicks;
		if (!onTicks) {
			return;
		}
		auto             ticked = TickedPieces(a_state);
		std::vector<int> items;
		items.reserve(ticked.size());
		for (const auto piece : ticked) {
			items.push_back(a_state.pieceItem[piece]);
		}
		if (ticked == a_state.handedTicks && items == a_state.handedItems) {
			return;
		}
		a_state.handedTicks = ticked;
		a_state.handedItems = items;
		std::optional<CaptureWindow::DressTicks> ticks;
		if (!TicksAsWorn(a_state, ticked)) {
			ticks = DressTicksOf(a_state, std::move(ticked));
		}
		SKSE::GetTaskInterface()->AddTask([onTicks, ticks = std::move(ticks)] { onTicks(ticks); });
	}

	const CaptureWindow::DesignatedItem* DesignatedFor(const State& a_state, std::uint32_t a_id, std::size_t a_piece);

	// Recently Saved lists only what is in the Wardrobe's storage now (PieceItem::stored), never an
	// item on loan from it, the window's actor's included (docs/wardrobe-storage.md §8.5), so it
	// has no row where the Dress page lists no real items (ListsRealItems), which cannot tell.

	// The row of `a_piece` Recently Saved lists for `a_item`, an item a leave of the collection
	// editor put into the storage (StorageRules::RecentSave::items): the stored item itself; nullopt
	// while it is not in the storage.
	std::optional<int> RecentItemRow(const State& a_state, const CaptureWindow::Piece& a_piece, const StorageRules::Identity& a_item)
	{
		if (!ListsRealItems(a_state)) {
			return std::nullopt;
		}
		const auto& items = a_piece.items;
		const auto  found = std::ranges::find_if(items, [&](const CaptureWindow::PieceItem& a_row) { return a_row.stored && StorageRules::SameItem(a_row.item, a_item); });
		return found != items.end() ? std::optional{ static_cast<int>(found - items.begin()) } : std::nullopt;
	}

	// The row of piece `a_piece` Recently Saved lists for library outfit `a_outfit`, which holds
	// it: the stored item the outfit designates for it; with none designated the stored item of
	// its armor with no player enchantment, the most tempered, the first met of equals. nullopt
	// while none is in the storage.
	std::optional<int> RecentOutfitRow(const State& a_state, std::uint32_t a_outfit, std::size_t a_piece)
	{
		if (!ListsRealItems(a_state)) {
			return std::nullopt;
		}
		const auto&        items = a_state.request.pieces[a_piece].items;
		const auto*        designated = DesignatedFor(a_state, a_outfit, a_piece);
		std::optional<int> best;
		for (std::size_t i = 0; i < items.size(); ++i) {
			const auto& item = items[i].item;
			if (!items[i].stored || (designated ? !StorageRules::Designates(designated->item, item) : item.enchantment != 0)) {
				continue;
			}
			if (!best || StorageRules::Outranks({ .health = item.health }, { .health = items[static_cast<std::size_t>(*best)].item.health })) {
				best = static_cast<int>(i);
			}
		}
		return best;
	}

	// Whether library outfit `a_outfit` holds piece `a_piece`; never one gone from the library.
	bool OutfitHolds(const State& a_state, std::uint32_t a_outfit, std::size_t a_piece)
	{
		const int outfit = IndexOfOutfit(a_state, a_outfit);
		return outfit >= 0 && std::ranges::binary_search(OutfitAt(a_state, outfit).pieces, a_piece);
	}

	// Whether Recently Saved's `a_save` lists a row of piece `a_piece`: an outfit's pieces and a
	// collection's items, those in the Wardrobe's storage (RecentOutfitRow, RecentItemRow); never an
	// outfit gone from the library.
	bool RecentHolds(const State& a_state, const StorageRules::RecentSave& a_save, std::size_t a_piece)
	{
		if (a_save.outfit != 0) {
			return OutfitHolds(a_state, a_save.outfit, a_piece) && RecentOutfitRow(a_state, a_save.outfit, a_piece);
		}
		const auto& piece = a_state.request.pieces[a_piece];
		return std::ranges::any_of(a_save.items, [&](const StorageRules::Identity& a_item) { return a_item.item == piece.armor && RecentItemRow(a_state, piece, a_item); });
	}

	// Pieces someone carries, and the list's other ones: those of an outfit or a chest it loaded
	// (ListSources), and on the Dress page Recently Saved's and Variations'.
	bool IsListed(const State& a_state, const PieceList& a_list, std::size_t a_piece)
	{
		if (a_state.request.pieces[a_piece].group != CaptureWindow::PieceGroup::kNotCarried) {
			return true;
		}
		return std::ranges::any_of(ListSources(a_state, a_list), [a_piece](const ShownSource& a_source) { return std::ranges::binary_search(a_source.pieces, a_piece); }) ||
		       (!a_list.edit && std::ranges::any_of(a_state.request.recentSaves, [&](const StorageRules::RecentSave& a_save) { return RecentHolds(a_state, a_save, a_piece); })) ||
		       (!a_list.edit && std::ranges::any_of(a_state.variations.rows, [a_piece](const PieceRow& a_row) { return a_row.piece == a_piece; }));
	}

	// The heading a row is listed under among the actor's: the piece's, for its own row and its
	// primary item; an item's place's for the other items. kStorage and kNotCarried are listed
	// only by a Load (SourceLists).
	CaptureWindow::PieceGroup GroupOf(const State& a_state, const PieceRow& a_row)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto& piece = a_state.request.pieces[a_row.piece];
		if (a_row.item < 0 || (a_row.item == 0 && piece.items.front().primary)) {
			return piece.group;
		}
		switch (piece.items[static_cast<std::size_t>(a_row.item)].place) {
		case CaptureWindow::ItemPlace::kPlayer:
			return Group::kPlayer;
		case CaptureWindow::ItemPlace::kStorage:
			return Group::kStorage;
		default:
			return Group::kCarried;
		}
	}

	// The item library outfit `a_id` designates for piece `a_piece` (ExistingOutfit::designated);
	// nullptr for none or an outfit gone.
	const CaptureWindow::DesignatedItem* DesignatedFor(const State& a_state, std::uint32_t a_id, std::size_t a_piece)
	{
		const int outfit = IndexOfOutfit(a_state, a_id);
		if (outfit < 0) {
			return nullptr;
		}
		const auto& designated = OutfitAt(a_state, outfit).designated;
		const auto  named = std::ranges::find(designated, a_state.request.pieces[a_piece].armor, [](const CaptureWindow::DesignatedItem& a_item) { return a_item.item.item; });
		return named != designated.end() ? &*named : nullptr;
	}

	const std::string& DesignatedName(const State& a_state, std::uint32_t a_outfit, std::size_t a_piece)
	{
		const auto* designated = a_outfit != 0 && ListsRealItems(a_state) ? DesignatedFor(a_state, a_outfit, a_piece) : nullptr;
		return designated ? designated->piece.name : a_state.request.pieces[a_piece].name;
	}

	// Whether a tick on item row `a_item` goes with no word: not greyed, and not on loan to an NPC
	// (whom a tick would take it from, kTakeLentPopup).
	bool TickableAtOnce(const CaptureWindow::PieceItem& a_item)
	{
		return a_item.unavailable.empty() && a_item.lentTo == 0;
	}

	// The row of piece `a_piece` that an item `a_designated` names, one ticked at once or one greyed
	// or on loan to an NPC (`a_tickable`, TickableAtOnce); -1 for none.
	int DesignatedItemRow(const CaptureWindow::Piece& a_piece, const CaptureWindow::DesignatedItem& a_designated, bool a_tickable)
	{
		const auto found = std::ranges::find_if(a_piece.items, [&](const CaptureWindow::PieceItem& a_item) {
			return TickableAtOnce(a_item) == a_tickable && StorageRules::Designates(a_designated.item, a_item.item);
		});
		return found != a_piece.items.end() ? static_cast<int>(found - a_piece.items.begin()) : -1;
	}

	// The row of piece `a_piece` of an item `a_designated` names on loan to an NPC it may be taken
	// from (PieceItem::lentTo); -1 for none.
	int DesignatedLentRow(const CaptureWindow::Piece& a_piece, const CaptureWindow::DesignatedItem& a_designated)
	{
		const auto found = std::ranges::find_if(a_piece.items, [&](const CaptureWindow::PieceItem& a_item) {
			return a_item.lentTo != 0 && a_item.unavailable.empty() && StorageRules::Designates(a_designated.item, a_item.item);
		});
		return found != a_piece.items.end() ? static_cast<int>(found - a_piece.items.begin()) : -1;
	}

	// The row piece `a_piece` is ticked on while that is an item `a_designated` names on loan to an
	// NPC (taken after the user agreed, kTakeLentPopup); -1 for none.
	int TakenLentRow(const State& a_state, std::size_t a_piece, const CaptureWindow::DesignatedItem& a_designated)
	{
		const auto* item = a_state.pieceTicked && a_state.pieceTicked[a_piece] ? ChosenItem(a_state, a_piece) : nullptr;
		return item && item->lentTo != 0 && StorageRules::Designates(a_designated.item, item->item) ? a_state.pieceItem[a_piece] : -1;
	}

	// Whether a dressing that names no item for a piece of the outfit it puts on borrows stored
	// item `a_item` for the window's actor (Storage::Lend, docs/wardrobe-storage.md §8.1): one a
	// tick takes at once, with no player enchantment, for an NPC a tempered one their dressing does
	// not keep for the player's outfits (PieceItem::kept, §8.8).
	bool BorrowedUnnamed(const CaptureWindow::Request& a_request, const CaptureWindow::PieceItem& a_item)
	{
		return a_request.borrowsStored && a_item.place == CaptureWindow::ItemPlace::kStorage && TickableAtOnce(a_item) && a_item.item.enchantment == 0 &&
		       (a_request.actorIsPlayer || (!StorageRules::SameHealth(a_item.item.health, 1.0f) && a_item.kept.empty()));
	}

	// The row of the stored item of `a_piece` such a dressing borrows (BorrowedUnnamed): the most
	// tempered, the first met of equals; -1 for none.
	int BorrowedRow(const CaptureWindow::Request& a_request, const CaptureWindow::Piece& a_piece)
	{
		const auto& items = a_piece.items;
		int         best = -1;
		for (std::size_t i = 0; i < items.size(); ++i) {
			if (BorrowedUnnamed(a_request, items[i]) &&
				(best < 0 || StorageRules::Outranks({ .health = items[i].item.health }, { .health = items[static_cast<std::size_t>(best)].item.health }))) {
				best = static_cast<int>(i);
			}
		}
		return best;
	}

	// The row of `a_piece` a tick puts a copy of its armor on for (PieceItem::copyOnly): a stored
	// item's before one somebody else has (CopyOfHeld), the first met; -1 for none.
	int CopyRow(const CaptureWindow::Piece& a_piece)
	{
		const auto& items = a_piece.items;
		auto        found = std::ranges::find_if(items, [](const CaptureWindow::PieceItem& a_item) { return !a_item.copyOnly.empty() && !CopyOfHeld(a_item); });
		if (found == items.end()) {
			found = std::ranges::find_if(items, CopyOfHeld);
		}
		return found != items.end() ? static_cast<int>(found - items.begin()) : -1;
	}

	// Whether item row `a_item` goes on the target with no word first: not greyed, not on loan to an
	// NPC, not a stored one that dresses in a copy; with `a_wearNow` as the Wardrobe page's Wear Now
	// dresses them, which never hands over the player's items nor lends one kept for the player's
	// outfits (docs/wardrobe-storage.md §8.8).
	bool WearableAtOnce(const CaptureWindow::PieceItem& a_item, bool a_wearNow)
	{
		return TickableAtOnce(a_item) && a_item.copyOnly.empty() && !(a_wearNow && (a_item.place == CaptureWindow::ItemPlace::kPlayer || !a_item.kept.empty()));
	}

	// The order items of equal tempering are taken in: the one the target wears, then theirs, then a
	// stored one (lent), then the player's (handed over).
	int PlaceRank(const CaptureWindow::PieceItem& a_item)
	{
		if (a_item.worn) {
			return 0;
		}
		switch (a_item.place) {
		case CaptureWindow::ItemPlace::kTarget:
			return 1;
		case CaptureWindow::ItemPlace::kStorage:
			return 2;
		default:
			return 3;
		}
	}

	// The rows of `a_piece`'s items the target may wear (WearableAtOnce), in PlaceRank's order.
	std::vector<int> WearableRows(const CaptureWindow::Piece& a_piece, bool a_wearNow)
	{
		std::vector<int> rows;
		for (std::size_t i = 0; i < a_piece.items.size(); ++i) {
			if (WearableAtOnce(a_piece.items[i], a_wearNow)) {
				rows.push_back(static_cast<int>(i));
			}
		}
		std::ranges::stable_sort(rows, {}, [&a_piece](int a_row) { return PlaceRank(a_piece.items[static_cast<std::size_t>(a_row)]); });
		return rows;
	}

	// The row of `a_rows` a dressing puts on for designated item `a_designated` (nullopt for none;
	// StorageRules::PickedFor); -1 for none.
	int PickedRow(const CaptureWindow::Piece& a_piece, const std::vector<int>& a_rows, const std::optional<StorageRules::Identity>& a_designated)
	{
		std::vector<StorageRules::Identity> values;
		for (const int row : a_rows) {
			values.push_back(a_piece.items[static_cast<std::size_t>(row)].item);
		}
		const auto picked = StorageRules::PickedFor(values, a_designated);
		return picked ? a_rows[*picked] : -1;
	}

	int WornItemOf(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		const auto* designated = DesignatedFor(a_state, a_outfit, a_piece);
		return PickedRow(piece, WearableRows(piece, true), designated ? std::optional{ designated->item } : std::nullopt);
	}

	int CollectionItemOf(const State& a_state, std::size_t a_piece)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		const auto  rows = WearableRows(piece, false);
		if (const int plain = PickedRow(piece, rows, std::nullopt); plain >= 0) {
			return plain;
		}
		const auto best = std::ranges::max_element(rows, {}, [&piece](int a_row) { return piece.items[static_cast<std::size_t>(a_row)].item.health; });  // the first of equals
		return best != rows.end() ? *best : DefaultItemOf(piece);
	}

	// The item row a loaded outfit or chest lists for piece `a_piece`: for an outfit the item it
	// designates (ExistingOutfit::designated) while that can be ticked at once, else that item on
	// loan to an NPC it may be taken from, the one the piece is ticked on first (TakenLentRow,
	// DesignatedLentRow), else the one the piece's row stands for (DefaultItemOf), a dressing's
	// pick, which StandInFor marks, else where the Dress page lists real items the stored one a
	// dressing of the outfit borrows (BorrowedRow), else for a piece the outfit designates no item
	// for the row a tick puts a copy on for (CopyRow); for a collection the item it shows
	// (CollectionItemOf, docs/wardrobe-storage.md §8.7), while the piece is not ticked on another
	// item of it, which a tick chose for that wearing.
	int SourceItemOf(const State& a_state, const ShownSource& a_source, std::size_t a_piece)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		if (a_source.kind == ShownSource::Kind::kChest && ListsRealItems(a_state)) {
			const int ticked = a_state.pieceTicked && a_state.pieceTicked[a_piece] ? a_state.pieceItem[a_piece] : -2;
			return ticked != -2 ? ticked : CollectionItemOf(a_state, a_piece);
		}
		const auto* designated = a_source.kind == ShownSource::Kind::kOutfit ? DesignatedFor(a_state, a_source.id, a_piece) : nullptr;
		int         row = designated ? DesignatedItemRow(piece, *designated, true) : -1;
		if (row < 0 && designated) {
			row = TakenLentRow(a_state, a_piece, *designated);
		}
		if (row < 0 && designated) {
			row = DesignatedLentRow(piece, *designated);
		}
		if (row < 0) {
			row = DefaultItemOf(piece);
		}
		// Contract: the ticks' dressing borrows from the storage only for a piece of the outfit or
		// the layer they wear, or for the item a tick names (Storage::Lend), so a piece no item of
		// theirs fills is listed on the stored item itself: its own row would borrow nothing here.
		if (row >= 0 || !ListsRealItems(a_state)) {
			return row;
		}
		row = BorrowedRow(a_state.request, piece);
		// A piece that goes on as a copy is listed on the item the copy is of, as Stored Items lists
		// it; one whose item the outfit designates keeps its own row, which StandInFor marks.
		return row >= 0 || designated ? row : CopyRow(piece);
	}

	// Whether the Dress page lists the target's real items (docs/wardrobe-storage.md §8.3): not
	// for a group, an NPC whose 3D is not loaded or Save only, which keep one row per armor.
	bool ListsRealItems(const State& a_state)
	{
		const auto& request = a_state.request;
		return !request.groupTarget && !request.unloaded && !request.saveOnly;
	}

	// PieceRow::standIn of piece `a_piece`'s row under library outfit `a_id`: `a_id` while the
	// item it designates for the piece has no row the outfit lists (SourceItemOf: greyed, with the
	// player and left out, or not found; docs/wardrobe-storage.md §8.4), else 0. None where the
	// Dress page lists no real items, which could not tell.
	std::uint32_t StandInFor(const State& a_state, std::uint32_t a_id, std::size_t a_piece)
	{
		const auto* designated = ListsRealItems(a_state) ? DesignatedFor(a_state, a_id, a_piece) : nullptr;
		if (!designated) {
			return 0;
		}
		const auto& piece = a_state.request.pieces[a_piece];
		const bool  listed = DesignatedItemRow(piece, *designated, true) >= 0 || TakenLentRow(a_state, a_piece, *designated) >= 0 || DesignatedLentRow(piece, *designated) >= 0;
		return listed ? 0 : a_id;
	}

	// The row of piece `a_piece` of an item `a_designated` names that the Edit page ticks: any but a
	// greyed one, on loan to an NPC too, as the page only chooses which item the outfit names
	// (docs/wardrobe-edit.md §3.2); -1 for none.
	int EditDesignatedRow(const CaptureWindow::Piece& a_piece, const CaptureWindow::DesignatedItem& a_designated)
	{
		const int row = DesignatedItemRow(a_piece, a_designated, true);
		return row >= 0 ? row : DesignatedLentRow(a_piece, a_designated);
	}

	int EditItemOf(const State& a_state, std::uint32_t a_outfit, std::size_t a_piece)
	{
		const auto& piece = a_state.request.pieces[a_piece];
		const auto* designated = a_outfit != 0 ? DesignatedFor(a_state, a_outfit, a_piece) : nullptr;
		const int   row = designated ? EditDesignatedRow(piece, *designated) : -1;
		return row >= 0 ? row : DefaultItemOf(piece);
	}

	// The item row `a_list` lists piece `a_piece` on under loaded source `a_source`'s heading: the
	// Dress page's SourceItemOf, the Edit page's EditItemOf.
	int ListedItemOf(const State& a_state, const PieceList& a_list, const ShownSource& a_source, std::size_t a_piece)
	{
		if (!a_list.edit) {
			return SourceItemOf(a_state, a_source, a_piece);
		}
		return EditItemOf(a_state, a_source.kind == ShownSource::Kind::kOutfit ? a_source.id : 0, a_piece);
	}

	// PieceRow::standIn of piece `a_piece`'s row under library outfit `a_id` in `a_list`: the Dress
	// page's StandInFor; on the Edit page `a_id` while no row of the item it designates can be
	// ticked (EditDesignatedRow), else 0.
	std::uint32_t ListedStandIn(const State& a_state, const PieceList& a_list, std::uint32_t a_id, std::size_t a_piece)
	{
		if (!a_list.edit) {
			return StandInFor(a_state, a_id, a_piece);
		}
		const auto* designated = ListsRealItems(a_state) ? DesignatedFor(a_state, a_id, a_piece) : nullptr;
		return designated && EditDesignatedRow(a_state.request.pieces[a_piece], *designated) < 0 ? a_id : 0;
	}

	// Whether loaded source `a_source` of `a_list` lists row `a_row`: Stored Items every item row in
	// the Wardrobe's storage or on loan from it; an outfit or a chest one row per piece
	// (ListedItemOf), so an item under the actor's headings is listed under its heading too, ticked
	// alike.
	bool SourceLists(const State& a_state, const PieceList& a_list, const ShownSource& a_source, const PieceRow& a_row)
	{
		const auto& items = a_state.request.pieces[a_row.piece].items;
		if (a_source.kind == ShownSource::Kind::kStorage) {
			return a_row.item >= 0 && items[static_cast<std::size_t>(a_row.item)].place == CaptureWindow::ItemPlace::kStorage;
		}
		return std::ranges::binary_search(a_source.pieces, a_row.piece) && a_row.item == ListedItemOf(a_state, a_list, a_source, a_row.piece);
	}

	// Whether Recently Saved's collection items `a_items` (StorageRules::RecentSave::items) list
	// row `a_row`: the row of one of them (RecentItemRow).
	bool RecentItemsList(const State& a_state, const std::vector<StorageRules::Identity>& a_items, const PieceRow& a_row)
	{
		const auto& piece = a_state.request.pieces[a_row.piece];
		return std::ranges::any_of(a_items, [&](const StorageRules::Identity& a_item) { return a_item.item == piece.armor && RecentItemRow(a_state, piece, a_item) == a_row.item; });
	}

	// Whether Recently Saved's `a_save` (Request::recentSaves) lists row `a_row`: an outfit's
	// pieces each on the stored item's row (RecentOutfitRow), never one gone from the library; a
	// collection's items each on its own row (RecentItemsList).
	bool RecentLists(const State& a_state, const StorageRules::RecentSave& a_save, const PieceRow& a_row)
	{
		if (a_save.outfit == 0) {
			return RecentItemsList(a_state, a_save.items, a_row);
		}
		return OutfitHolds(a_state, a_save.outfit, a_row.piece) && RecentOutfitRow(a_state, a_save.outfit, a_row.piece) == a_row.item;
	}

	// Recently Saved's rows (docs/wardrobe-storage.md §8.5): its saves' newest first, each one's in
	// the list's order (State::rowOrder); a row a newer one lists is not listed again. None is
	// marked as standing in for a designated item (PieceRow::standIn): the heading names no outfit
	// a warning could speak of.
	std::vector<PieceRow> RecentRows(const State& a_state)
	{
		std::vector<PieceRow> rows;
		if (!ListsRealItems(a_state)) {
			return rows;  // no row is a stored item's
		}
		for (const auto& save : a_state.request.recentSaves) {
			for (const auto& listed : a_state.rowOrder) {
				if (!RecentLists(a_state, save, listed)) {
					continue;
				}
				if (std::ranges::none_of(rows, [&listed](const PieceRow& a_other) { return a_other.piece == listed.piece && a_other.item == listed.item; })) {
					rows.push_back(listed);
				}
			}
		}
		return rows;
	}

	// Whether the Dress page lists row `a_row` under a heading other than Variations: the actor's
	// groups, what a Load listed, Recently Saved.
	bool ListedUnderOthers(const State& a_state, const PieceRow& a_row)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto group = GroupOf(a_state, a_row);
		const auto list = InventoryPieces(a_state);
		return (group != Group::kStorage && group != Group::kNotCarried) ||
		       std::ranges::any_of(a_state.inventorySources, [&](const ShownSource& a_source) { return SourceLists(a_state, list, a_source, a_row); }) ||
		       std::ranges::any_of(a_state.request.recentSaves, [&](const StorageRules::RecentSave& a_save) { return RecentLists(a_state, a_save, a_row); });
	}

	// Whether the Dress page lists row `a_row`, under one heading or more (ListSections): Variations
	// as it was found last (RefreshVariations).
	bool IsDressListed(const State& a_state, const PieceRow& a_row)
	{
		return ListedUnderOthers(a_state, a_row) ||
		       std::ranges::any_of(a_state.variations.rows, [&a_row](const PieceRow& a_listed) { return a_listed.piece == a_row.piece && a_listed.item == a_row.item; });
	}

	// DrawPieceRows' contract: a piece the Dress page does not list is never ticked, on the row of
	// the item ticked for it; this unticks the others. Returns whether a tick went.
	bool DropUnlistedTicks(const State& a_state)
	{
		const auto inventory = InventoryPieces(a_state);
		bool       dropped = false;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (inventory.ticked[i] && !IsDressListed(a_state, PieceRow{ i, a_state.pieceItem[i] })) {
				inventory.ticked[i] = false;
				dropped = true;
			}
		}
		return dropped;
	}

	std::vector<PieceRow> StoredRows(const State& a_state)
	{
		std::vector<PieceRow> rows;
		const ShownSource     stored{ .kind = ShownSource::Kind::kStorage };
		for (const auto& row : a_state.rowOrder) {
			if (SourceLists(a_state, InventoryPieces(a_state), stored, row)) {
				rows.push_back(row);
			}
		}
		return rows;
	}

	// Whether StoredRows would list any, without making the list (the Dress page's count line asks
	// each frame).
	bool HasStoredRows(const State& a_state)
	{
		const auto        list = InventoryPieces(a_state);
		const ShownSource stored{ .kind = ShownSource::Kind::kStorage };
		return std::ranges::any_of(a_state.rowOrder, [&](const PieceRow& a_row) { return SourceLists(a_state, list, stored, a_row); });
	}

	// A heading of a piece list and the rows under it, in the list's order (ListSections): one
	// of the actor's groups, what a Load listed (on the Edit page the edited outfit too),
	// Recently Saved or Variations.
	struct ListSection
	{
		CaptureWindow::PieceGroup group = CaptureWindow::PieceGroup::kNotCarried;
		int                       source = -1;         // index into the list's ListSources; -1 for a group
		bool                      recent = false;      // Recently Saved (RecentRows)
		bool                      variations = false;  // Variations (VariationList::rows)
		std::vector<PieceRow>     rows;
	};

	// The section of `a_list`'s source `a_source` (index into ListSources), its rows in the list's
	// order (State::rowOrder), an outfit's marked where they stand in for its designated item
	// (ListedStandIn), after `a_sections`; none for a heading with no row.
	void AddSourceSection(const State& a_state, const PieceList& a_list, std::size_t a_source, std::vector<ListSection>& a_sections)
	{
		const auto& source = ListSources(a_state, a_list)[a_source];
		ListSection section{ .source = static_cast<int>(a_source) };
		for (const auto& row : a_state.rowOrder) {
			if (SourceLists(a_state, a_list, source, row)) {
				section.rows.push_back(row);
				if (source.kind == ShownSource::Kind::kOutfit) {
					section.rows.back().standIn = ListedStandIn(a_state, a_list, source.id, row.piece);
				}
			}
		}
		if (!section.rows.empty()) {
			a_sections.push_back(std::move(section));
		}
	}

	// The headings of `a_list`: the actor's groups in their order (GroupOf), then each source its
	// Load listed in load order (AddSourceSection), then on the Dress page Recently Saved and
	// Variations (as RefreshVariations found it last), an item listed under more than one; on the
	// Edit page its first source, the edited outfit as the page opened, comes before the groups
	// (docs/wardrobe-edit.md §3.2), and while the actor wears that outfit, the worn outfit's heading
	// leaves out the rows the edited outfit's lists. A heading with no row is left out.
	std::vector<ListSection> ListSections(const State& a_state, const PieceList& a_list)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto&              sources = ListSources(a_state, a_list);
		const std::size_t        first = a_list.edit ? (std::min)(sources.size(), std::size_t{ 1 }) : 0;  // sources before the groups
		std::vector<ListSection> sections;
		for (std::size_t i = 0; i < first; ++i) {
			AddSourceSection(a_state, a_list, i, sections);
		}
		const bool editedWorn = first > 0 && sources.front().kind == ShownSource::Kind::kOutfit && sources.front().id == a_state.edit.start.id &&
		                        a_state.request.wornOutfit == a_state.edit.start.id;

		std::array<std::vector<PieceRow>, kPieceGroupCount> groups;
		for (const auto& row : a_state.rowOrder) {
			const auto group = GroupOf(a_state, row);
			if (group == Group::kStorage || group == Group::kNotCarried) {
				continue;
			}
			if (group == Group::kLiveryOutfit && editedWorn && SourceLists(a_state, a_list, sources.front(), row)) {
				continue;
			}
			groups[GroupIndex(group)].push_back(row);
		}
		for (std::size_t i = 0; i < groups.size(); ++i) {
			if (!groups[i].empty()) {
				sections.push_back({ .group = static_cast<Group>(i), .rows = std::move(groups[i]) });
			}
		}
		for (std::size_t i = first; i < sources.size(); ++i) {
			AddSourceSection(a_state, a_list, i, sections);
		}
		if (auto recent = a_list.edit ? std::vector<PieceRow>{} : RecentRows(a_state); !recent.empty()) {
			sections.push_back({ .recent = true, .rows = std::move(recent) });
		}
		if (!a_list.edit && !a_state.variations.rows.empty()) {
			sections.push_back({ .variations = true, .rows = a_state.variations.rows });
		}
		return sections;
	}

	// The rows listed, each once however many headings list it.
	std::size_t CountListedPieces(const State& a_state, const PieceList& a_list)
	{
		std::vector<std::pair<std::size_t, int>> rows;
		for (const auto& section : ListSections(a_state, a_list)) {
			for (const auto& row : section.rows) {
				rows.emplace_back(row.piece, row.item);
			}
		}
		std::ranges::sort(rows);
		return static_cast<std::size_t>(std::ranges::unique(rows).begin() - rows.begin());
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
	// `a_icon` (if any) before its label, or the outfit icon `a_after` (if any) after it; with
	// `a_parts`, those drawn in place of all that, `a_label` the ID (Theme::Button(id, parts)).
	// Returns true when clicked while enabled.
	bool ReasonButton(const char* a_label, const char* a_reason, const char* a_tooltip, Theme::HeadingIcon a_icon, const Theme::RowIcon* a_after,
		std::span<const Theme::SubtitleRun> a_parts)
	{
		ImGui::BeginDisabled(a_reason != nullptr);
		bool clicked = false;
		if (!a_parts.empty()) {
			clicked = Theme::Button(a_label, a_parts);
		} else {
			clicked = a_after ? Theme::Button(a_label, *a_after) : Theme::Button(a_icon, a_label);
		}
		bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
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
			if (!button.parts.empty()) {
				width += Theme::ButtonWidth(button.parts);
			} else {
				width += button.after ? Theme::ButtonWidth(button.label, *button.after) : Theme::ButtonWidth(button.icon, button.label);
			}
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
		constexpr float kModernGap = 17.0f;  // pixels at 1080p, on top of one extra item spacing
		constexpr float kSquareGap = 21.0f;  // Vanilla and Nordic

		return ImGui::GetStyle().ItemSpacing.y + (Theme::AppliedSkin() == Theme::Skin::kModern ? kModernGap : kSquareGap) * Theme::Scale();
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

	// Whether `a_leave` closes the window or turns it to another target while a group target's
	// ticks are not applied, or while the ticks not gone on yet would give the player's items to an
	// NPC who is not their follower (LeaveGifts): the Dress page asks first.
	bool LeavesTicksUnapplied(const State& a_state, const PendingLeave& a_leave)
	{
		return (a_leave.exit || a_leave.switchTo) && (HasUnappliedTicks(a_state) || !LeaveGifts(a_state).empty());
	}

	void RequestLeave(State& a_state, PendingLeave a_leave)
	{
		const bool unapplied = LeavesTicksUnapplied(a_state, a_leave);
		if (a_state.page == Page::kCapture && unapplied) {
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
		const bool folder = a_state.page == Page::kManage && a_state.folderForm.folder != 0;  // the category editor
		const bool ticks = a_state.page == Page::kManage && a_state.manage.outfit >= 0;       // the Wardrobe page's ticks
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
			} else if (folder) {
				FillFolderForm(a_state, a_state.folderForm.folder);
			} else if (ticks) {
				RefillManageTicks(a_state);
			}
		} else if ((situations && SaveSituationEdits(a_state)) || (chest && SaveChestEdits(a_state)) || (groups && SaveGroupEdits(a_state)) ||
				   (folder && SaveFolderEdits(a_state)) || (ticks && SaveManageTicks(a_state))) {
			a_state.leave = a_leave;
			a_state.leaveAfterSave = true;  // FinishLeave goes once the write took
			return;
		}
		Leave(a_state, a_leave);
	}

	// The pieces a page keeps on the preview in place of the Dress page's ticks:
	// the Wardrobe page's selected outfit (ManagedPreview), the Edit page's ticks (EditPageShown),
	// the Situations page's selected outfit (ViewedOutfitPieces); nullopt while it shows the ticks.
	// A page that gets a preview of its own adds it here.
	std::optional<std::vector<std::size_t>> PagePreview(const State& a_state, Page a_page)
	{
		if (a_page == Page::kManage && a_state.manage.outfit >= 0) {
			return ManagedPreview(a_state);
		}
		if (a_page == Page::kEdit && a_state.edit.open) {
			return EditPageShown(a_state);
		}
		if (a_page == Page::kSituations && IndexOfOutfit(a_state, a_state.situationForm.viewedOutfit) >= 0) {
			return ViewedOutfitPieces(a_state);
		}
		return std::nullopt;
	}

	// Every heading of the Situations page is open when its tab opens, and the outfit selected
	// there is deselected as it goes. The preview shows the opened page's own pieces (PagePreview), or
	// the ticks again when only the page left had its own.
	void Leave(State& a_state, const PendingLeave& a_leave)
	{
		if (a_state.page != Page::kCapture && LeavesTicksUnapplied(a_state, a_leave)) {
			// Another page's own edits are saved or dropped by now: the Dress page asks about its
			// ticks. Its alert's Discard Changes comes back here from the Dress page and goes.
			const PendingLeave pending = a_leave;  // a_leave may be State::leave's own
			Leave(a_state, { .page = Page::kCapture });
			a_state.leave = pending;
			a_state.openLeave = true;
			return;
		}
		// The collection editor left as the user asked: its visit's items are stored
		// (docs/wardrobe-storage.md §8.7). A close or a switch waits for the store's reply: one that
		// moved an item drops the Dress page's ticks not gone on yet and has them handed over again
		// (FollowActorPieces), which FinishLeave does before it leaves again.
		if (a_state.page == Page::kChestEdit) {
			RequestChestStore(a_state);
			if ((a_leave.exit || a_leave.switchTo) && a_state.status == Status::kSaving) {
				const PendingLeave pending = a_leave;  // a_leave may be State::leave's own
				a_state.leave = pending;
				a_state.leaveAfterSave = true;
				return;
			}
		}
		// A group target's ticks go on its rows before the close or the switch is queued
		// (Request::onGroupTicks), an actor's in the close's or the switch's own handler
		// (Request::onDressTicks); a tab leaves both as they are (docs/realtime-dress.md).
		if (a_leave.exit || a_leave.switchTo) {
			HandOverGroupTicks(a_state);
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
		const bool ownPreview = PagePreview(a_state, a_state.page).has_value();
		// The Wardrobe page's ticks were saved as it was left (RequestLeave); Wear Now's choice of
		// them goes.
		if (a_state.page == Page::kManage && a_state.manage.outfit >= 0) {
			RefillManageTicks(a_state);
		}
		a_state.situationForm.viewedOutfit = 0;
		a_state.situationForm.viewedRow = -1;
		const int target = a_leave.page == Page::kManage ? IndexOfOutfit(a_state, a_leave.manageOutfit) : -1;
		if (target >= 0) {
			// Contract: the Wardrobe page has no unsaved edits now: its ticks are saved as they
			// change or as the page is left (docs/wardrobe-edit.md). Its list opens the outfit's
			// category, and the category editor gives way to the outfit, its edits saved as the
			// page was left.
			FillFolderForm(a_state, 0);
			a_state.manage.paired = {};  // the outfit opened alone
			RefillManageForm(a_state, target, false, true);
		}
		// By id: the chest editor's save before the leave may have moved the chests (SetOutfits).
		if (const int chest = IndexOfChest(a_state, a_leave.loadChest); chest >= 0 && !ChestAt(a_state, chest).pieces.empty()) {
			LoadChest(a_state, chest);
		}
		if (auto pieces = PagePreview(a_state, a_leave.page)) {
			QueuePreview(a_state, std::move(*pieces));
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
		// The outfit's icon in its own colour; Nothing, with no icon, is a name too.
		// Contract: the run's key is a view into `a_summary`, which outlives the line.
		Theme::SubtitleRun outfit{ .text = a_summary.outfit.c_str(),
			.badge = a_summary.iconBadge,
			.rgb = a_summary.iconBadge ? kLayerNameRgb : 0,
			.iconTooltip = a_summary.iconBadge ? Strings::Get(Text::kLayerIconTip) : nullptr,
			.isName = true };
		outfit.layers[0] = { a_summary.iconKey, OutfitIcons::ColorOf(a_summary.iconColor).rgb };
		return RunsOf(a_summary.text, { outfit, SituationRun(a_summary.situation.c_str(), a_summary.situationIsDefault, a_summary.situationColor), TextRun(a_summary.gaps.c_str()) });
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

	// The Load page's title when it adds to the Dress page: "Add from" the Wardrobe or a
	// collection, each with its tab's icon, over the actor's summary line.
	void DrawAddFromHeading(const State& a_state)
	{
		const bool               chests = a_state.loadSource == LoadSource::kChests;
		const Theme::SubtitleRun source{ .text = Strings::Get(chests ? Text::kCollection : Text::kPageWardrobe),
			.icon = chests ? Theme::HeadingIcon::kChest : Theme::HeadingIcon::kWardrobe };
		const auto               title = RunsOf(Text::kAddFromTitle, { source });
		WithSummary(a_state.request.actorSummary, [&title](auto a_subtitle) { Theme::HeadingRunText(title.Parts(), a_subtitle); });
	}

	// The number of the last ask handed to Request::onListTargets, never reset, so an answer
	// to an ask made before a switch or a close is never taken for a later one.
	std::uint32_t g_targetAsks = 0;

	// The title DrawTargetTitle makes a dropdown: the Dress page's over the actor's summary line,
	// the Situations page's alone; a group's name after the Groups tab's icon. A group's member
	// has the group named under the Dress page's line and as the Situations page's subtitle; a
	// group has the actor its preview dresses named over the Dress page's line and as the
	// Situations page's subtitle (ActorSummary::previewingOn). With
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
		const auto               name = request.groupTarget ? GroupRun(request.actorName, request.groupColor) : TextRun(request.actorName.c_str());
		const auto               title = RunsOf(situations ? Text::kSituationalOutfits : Text::kDressFor, { name });
		const Theme::SubtitleRun group = GroupRun(summary.memberOf, summary.memberColor);
		const auto               memberLine = RunsOf(Text::kSummaryMemberOf, { group });
		const bool               member = !summary.memberOf.empty() && !summary.outfit.empty();
		if (!summary.previewingOn.empty()) {
			const auto previewLine = RunsOf(Text::kSummaryPreviewingOn, { Theme::SubtitleRun{ .text = summary.previewingOn.c_str(), .isName = true } });
			if (situations) {
				return Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), previewLine.Parts(), a_rowsWidth);
			}
			TextRuns line{ .parts = { TextRun(summary.lead.c_str()) }, .count = 1 };
			if (!summary.outfit.empty()) {
				line = SummaryRuns(summary);
			}
			return Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), previewLine.Parts(), line.Parts(), a_rowsWidth);
		}
		if (situations) {
			return member ? Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), memberLine.Parts(), a_rowsWidth) :
			                Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), nullptr, a_rowsWidth);
		}
		if (member) {
			// The ticks keep them a member (Request::onDressTicks), so the group's line stays.
			const auto line = SummaryRuns(summary);
			return Theme::BeginHeadingDropdown(a_dropdownId, icon, title.Parts(), line.Parts(), memberLine.Parts(), a_rowsWidth);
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
		const CaptureWindow::TargetChoice                  own{ .name = request.actorName, .color = request.groupTarget ? request.groupColor : std::string{}, .current = true };
		const std::span<const CaptureWindow::TargetChoice> rows = a_state.targetsAnswered ? std::span(a_state.targets) : std::span(&own, 1);
		// A group's row has its own figures; the window's target is a group with groupTarget.
		const auto lookOf = [&request](const CaptureWindow::TargetChoice& a_row) {
			const bool             group = !a_row.group.empty() || (a_row.current && request.groupTarget);
			Theme::DropdownRowLook look;
			if (group) {
				look.icon = GroupRowIcon(a_row.color.empty() ? request.groupColor : a_row.color);
			}
			return look;
		};
		float rowsWidth = 0.0f;
		for (const auto& row : rows) {
			rowsWidth = (std::max)(rowsWidth, Theme::DropdownRowWidth(row.name.c_str(), false, lookOf(row)));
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
				// An actor whose 3D is not loaded is greyed: DropdownRow draws its label in ImGuiCol_Text.
				if (rows[i].unloaded) {
					ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
				}
				bool chosen = rows[i].current;
				if (Theme::DropdownRow(rows[i].name.c_str(), &chosen, false, lookOf(rows[i])) && !rows[i].current) {
					picked = rows[i];
					ImGui::CloseCurrentPopup();
				}
				if (rows[i].unloaded) {
					ImGui::PopStyleColor();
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
	// page's, each the target dropdown (DrawTargetTitle); Manage Wardrobe's
	// with no summary line; the Load page's what it adds from (DrawAddFromHeading), or from the
	// Edit page and the chest editor the actor's name, over the summary line; Appearance's
	// over where the other settings are. The Save page's tabs are its heading (DrawSaveTabs); the
	// Edit page and the chest editor have none, their name field being first.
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
		case Page::kGroups:
			Theme::HeadingText(Theme::HeadingIcon::kPeople, Strings::Get(Text::kPageGroups), Strings::Get(Text::kGroupsSubtitle));
			break;
		case Page::kChests:
			{
				const Theme::SubtitleRun dress{ .text = Strings::Get(Text::kPageDress), .icon = Theme::HeadingIcon::kBareForm };
				Theme::HeadingText(Theme::HeadingIcon::kChest, Strings::Get(Text::kPageChests), RunsOf(Text::kChestsSubtitle, { dress }).Parts());
				break;
			}
		case Page::kLoad:
			if (a_state.loadTarget == LoadTarget::kInventory) {
				DrawAddFromHeading(a_state);
			} else {
				DrawSummaryHeading(a_state.request.actorName.c_str(), a_state.request.actorSummary);
			}
			break;
		case Page::kAppearance:
			Theme::HeadingText(Theme::HeadingIcon::kPalette, Strings::Get(Text::kPageAppearance), Strings::Get(Text::kAppearanceSubtitle));
			break;
		case Page::kEdit:
		case Page::kChestEdit:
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

	// Whether a real item goes on for piece `a_piece` in library outfit `a_outfit`: one they wear
	// for it now, else one a dressing picks (WornItemOf): with no player enchantment, or with the
	// one the outfit designates (StorageRules::RankFor).
	bool OutfitFinds(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit)
	{
		const auto& request = a_state.request;
		const auto& items = request.pieces[a_piece].items;
		const bool  wears = a_outfit == request.wornOutfit || a_outfit == request.wornLayer;
		if (std::ranges::any_of(items, [wears](const CaptureWindow::PieceItem& a_item) { return (wears && a_item.worn) || (a_item.item.enchantment == 0 && WearableAtOnce(a_item, true)); })) {
			return true;
		}
		const auto* designated = items.empty() ? nullptr : DesignatedFor(a_state, a_outfit, a_piece);
		return designated && std::ranges::any_of(items, [designated](const CaptureWindow::PieceItem& a_item) {
			return WearableAtOnce(a_item, true) && StorageRules::Designates(designated->item, a_item.item);
		});
	}

	// For library outfit `a_outfit` the player gets a piece only with an item the outfit finds
	// (OutfitFinds): carrying one of its armor is not enough. For none (0), they carry one, or may
	// borrow a stored one (StorageItem::lendable) while they borrow at all (Request::borrowsStored):
	// a dressing lends it (docs/wardrobe-storage.md §8.1).
	bool FadesNotCarried(const State& a_state, std::size_t a_piece, std::uint32_t a_outfit)
	{
		const auto& request = a_state.request;
		if (!request.carriedOnly) {
			return false;
		}
		if (a_outfit != 0 && ListsRealItems(a_state)) {
			return !OutfitFinds(a_state, a_piece, a_outfit);
		}
		if (request.pieces[a_piece].group != CaptureWindow::PieceGroup::kNotCarried) {
			return false;
		}
		if (!request.borrowsStored) {
			return true;
		}
		const auto armor = request.pieces[a_piece].armor;
		return std::ranges::none_of(request.storage.stored, [armor](const CaptureWindow::StorageItem& a_item) { return a_item.lendable && a_item.piece.armor == armor; });
	}

	// A blue lightning bolt on an enchanted piece, as SkyUI marks one (a purple one `a_byPlayer`,
	// for a player enchantment), then a pale orange hammer on a tempered one; none on others. The
	// texts point into `a_enchantment` and `a_temper`.
	PieceMarks EnchantMarks(const std::string& a_enchantment, const std::string& a_temper, bool a_byPlayer)
	{
		constexpr std::uint32_t kEnchantedColor = 0xA2BEFF;        // SkyUI's enchantment mark's
		constexpr std::uint32_t kPlayerEnchantedColor = 0xC8A2FF;  // Livery's own, as light as that one: SkyUI marks no player enchantment
		constexpr std::uint32_t kTemperedColor = 0xF2B880;         // Livery's own: SkyUI marks no tempering

		PieceMarks marks;
		const auto add = [&marks](Theme::HeadingIcon a_icon, std::uint32_t a_rgb, const std::string& a_text) {
			if (!a_text.empty()) {
				marks.marks[marks.count] = { a_icon, a_rgb };
				marks.texts[marks.count] = &a_text;
				++marks.count;
			}
		};
		add(Theme::HeadingIcon::kLightning, a_byPlayer ? kPlayerEnchantedColor : kEnchantedColor, a_enchantment);
		add(Theme::HeadingIcon::kHammer, kTemperedColor, a_temper);
		return marks;
	}

	PieceMarks PieceMarksOf(const CaptureWindow::Piece& a_piece)
	{
		return EnchantMarks(a_piece.enchantment, a_piece.temper, a_piece.playerEnchanted);
	}

	// An item row's marks (docs/wardrobe-storage.md §8.3): a piece's, then in the text colour a
	// star on a favorite, as SkyUI marks one (no hover text), a filled wardrobe on an item on loan
	// from the Wardrobe, an outlined one on a copy Livery added, a person on one on loan to an NPC
	// it may be taken from or to someone a tick leaves it with (PieceItem::holder); none with
	// `a_holderMark` off (the Dress page's ticked row of one a tick takes, which reads as the
	// window's actor's already). The two wardrobes only with `a_wardrobeMarks` (Recently Saved has
	// none, §8.5).
	PieceMarks ItemMarksOf(const CaptureWindow::PieceItem& a_item, bool a_wardrobeMarks, bool a_holderMark)
	{
		auto       marks = EnchantMarks(a_item.enchantment, a_item.temper, a_item.item.enchantment != 0);
		const auto add = [&marks](Theme::HeadingIcon a_icon, const std::string* a_text) {
			marks.marks[marks.count] = { a_icon, TextRgb() };
			marks.texts[marks.count] = a_text;
			++marks.count;
		};
		if (a_item.favorite) {
			add(Theme::HeadingIcon::kStar, nullptr);
		}
		if (a_wardrobeMarks && !a_item.onLoan.empty()) {
			add(Theme::HeadingIcon::kWardrobeFilled, &a_item.onLoan);
		}
		if (a_wardrobeMarks && !a_item.copy.empty()) {
			add(Theme::HeadingIcon::kWardrobe, &a_item.copy);
		}
		if (a_holderMark && !a_item.holder.empty()) {
			add(Theme::HeadingIcon::kPerson, &a_item.holder);
		}
		return marks;
	}

	// The marks of a stand-in row (PieceRow::standIn, docs/wardrobe-storage.md §8.4) or of one
	// whose item is not saved in the outfit (UnsavedItemOf): `a_marks`, those of what the row
	// shows, then a warning in the text colour (nothing the user has to act on), or with
	// `a_caution` in the caution colour (UnsavedItem::kOutfitPlain: Update is theirs to press),
	// whose hover text `a_warning` the row fills only while it is hovered (StandInWarning,
	// UnsavedWarning).
	PieceMarks WarningMarksOf(PieceMarks a_marks, const std::string& a_warning, bool a_caution = false)
	{
		const auto rgb = a_caution ? RgbOf(ImGui::ColorConvertU32ToFloat4(Theme::CautionColor())) : TextRgb();
		a_marks.marks[a_marks.count] = { Theme::HeadingIcon::kWarning, rgb };
		a_marks.texts[a_marks.count] = &a_warning;
		++a_marks.count;
		return a_marks;
	}

	// `a_marks`, then the filled wardrobe of an item on loan from the Wardrobe (ItemMarksOf), its
	// hover text `a_text`: the Dress page's ticked row whose tick has a stored item lent, which
	// reads as on loan already (the item moves as the ticks go on).
	PieceMarks LoanMarksOf(PieceMarks a_marks, const std::string& a_text)
	{
		a_marks.marks[a_marks.count] = { Theme::HeadingIcon::kWardrobeFilled, TextRgb() };
		a_marks.texts[a_marks.count] = &a_text;
		++a_marks.count;
		return a_marks;
	}

	// Whether a tick on piece `a_piece`'s own row, which names no item, has a stored one lent to
	// the window's actor (BorrowedRow): on the Dress page only for a piece of the outfit or the
	// layer they wear, the only ones its dressing borrows for unnamed (Storage::Lend); on the Edit
	// page (`a_edit`), which tells of a dressing of the outfit it edits, for any.
	bool OwnRowBorrows(const State& a_state, std::size_t a_piece, bool a_edit)
	{
		using Group = CaptureWindow::PieceGroup;
		const auto& piece = a_state.request.pieces[a_piece];
		return (a_edit || piece.group == Group::kLiveryOutfit || piece.group == Group::kLiveryLayer) && BorrowedRow(a_state.request, piece) >= 0;
	}

	// What goes on for stand-in row `a_row` ticked, where the row does not show it: on the Edit
	// page (`a_edit`), whose row names the designated item, the row's own item; on both pages for
	// a row with no item a stored one a dressing lends them (OwnRowBorrows), else a copy
	// (kAnotherItemInstead, kCopyInstead); nullopt for the Dress page's row of a real item, which
	// shows that item, and when nothing goes on (FadesNotCarried).
	std::optional<Text> WornInstead(const State& a_state, const PieceRow& a_row, bool a_edit)
	{
		if (a_row.item >= 0) {
			return a_edit ? std::optional{ Text::kAnotherItemInstead } : std::nullopt;
		}
		if (FadesNotCarried(a_state, a_row.piece)) {
			return std::nullopt;
		}
		return OwnRowBorrows(a_state, a_row.piece, a_edit) ? Text::kAnotherItemInstead : Text::kCopyInstead;
	}

	// The hover text of stand-in row `a_row`'s warning (docs/wardrobe-storage.md §8.4): on the
	// Dress page, whose row shows what its tick puts on, first the item `a_designated` the outfit
	// was saved with (kSavedWith, by the name the player gave it; one they did not name has the
	// armor's, which the row shows already: kSavedWithEnchanted); then why that item has no row
	// there, its greyed row's reason (one on loan to an NPC it may be taken from has its own row,
	// StandInFor), else `In your inventory.` for one the player carries that the list leaves out,
	// else on the Edit page (`a_edit`) that it could not be found, which the first line alone
	// says on the Dress page; then what goes on in its place that the row does not show
	// (WornInstead).
	std::string StandInWarning(const State& a_state, const PieceRow& a_row, const CaptureWindow::DesignatedItem& a_designated, bool a_edit)
	{
		const auto& piece = a_state.request.pieces[a_row.piece];
		const int   other = DesignatedItemRow(piece, a_designated, false);
		const auto* item = other >= 0 ? &piece.items[static_cast<std::size_t>(other)] : nullptr;
		std::string reason = item                    ? item->unavailable :
		                     a_designated.withPlayer ? Strings::Get(Text::kInYourInventory) :
		                     a_edit                  ? Strings::Get(Text::kSavedItemNotFound) :
		                                               "";
		const bool  named = !a_designated.item.name.empty();
		std::string text = a_edit ? std::move(reason) :
		                   named  ? Strings::Format(Text::kSavedWith, a_designated.piece.name) :
		                            std::string{ Strings::Get(Text::kSavedWithEnchanted) };
		if (!a_edit && !reason.empty()) {
			text += '\n';
			text += reason;
		}
		if (const auto instead = WornInstead(a_state, a_row, a_edit)) {
			text += '\n';
			text += Strings::Get(*instead);
		}
		return text;
	}

	// The outfit they wear that a row's ticked item is not saved in (UnsavedItemOf).
	enum class UnsavedItem
	{
		kNone,
		kOutfit,       // which designates another item for the piece: their next dressing wears that one again
		kOutfitPlain,  // which designates none for it: the item is lost to the outfit unless Update saves it
		kLayer,
	};

	// Whether row `a_row`, listed under one of the actor's headings and ticked, is on a
	// player-enchanted item the layer or the outfit they wear does not designate for the piece
	// (StorageRules::ItemChange::kPlayerChosen), which their next dressing takes off
	// (docs/wardrobe-storage.md §8.3).
	UnsavedItem UnsavedItemOf(const State& a_state, const PieceRow& a_row)
	{
		const int  layer = IndexOfOutfit(a_state, a_state.request.wornLayer);
		const bool ofLayer = layer >= 0 && std::ranges::binary_search(OutfitAt(a_state, layer).pieces, a_row.piece);
		const int  outfit = ofLayer ? layer : WornOutfitIndex(a_state);
		if (outfit < 0 || ItemChangeOf(a_state, OutfitAt(a_state, outfit), a_row.piece) != StorageRules::ItemChange::kPlayerChosen) {
			return UnsavedItem::kNone;
		}
		if (ofLayer) {
			return UnsavedItem::kLayer;
		}
		const auto& designated = OutfitAt(a_state, outfit).designated;
		const bool  designates = std::ranges::find(designated, a_state.request.pieces[a_row.piece].armor, [](const CaptureWindow::DesignatedItem& a_item) { return a_item.item.item; }) != designated.end();
		return designates ? UnsavedItem::kOutfit : UnsavedItem::kOutfitPlain;
	}

	// The hover text of such a row's warning: how to keep the item only for the outfit, as the
	// Dress page's Update leaves the layer out (WithoutLayer).
	std::string UnsavedWarning(UnsavedItem a_unsaved)
	{
		std::string text = Strings::Get(Text::kNotSavedInOutfit);
		if (a_unsaved != UnsavedItem::kLayer) {
			text += '\n';
			text += Strings::Get(Text::kUpdateToKeep);
		}
		return text;
	}

	// The word a tick on row `a_row` asks first (kTakeLentPopup, docs/wardrobe-storage.md §8.3):
	// for item `a_item` on loan to an NPC who wears it; nullopt for a tick that goes at once.
	std::optional<LentAsk> LentAskFor(const PieceRow& a_row, const CaptureWindow::PieceItem* a_item)
	{
		if (a_item && a_item->lentTo != 0 && a_item->lentWorn) {
			return LentAsk{ .piece = a_row.piece, .item = a_item->item, .lentTo = a_item->lentTo };
		}
		return std::nullopt;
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

	// The headings over the groups the actor's own pieces fall in; what a Load listed has its own
	// (ShownSource::heading).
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

	// The name a row of the Dress page shows: its item's, else its piece's.
	const std::string& PieceRowName(const State& a_state, const PieceRow& a_row)
	{
		const auto& piece = a_state.request.pieces[a_row.piece];
		return a_row.item < 0 ? piece.name : piece.items[static_cast<std::size_t>(a_row.item)].name;
	}

	// Orders the pieces for the list: by group, as the headings go, then by the sorted
	// column (Type in SkyUI's order, Slot by the lowest slot), the name breaking ties, all of it reversed
	// while descending; the Dress page's rows (State::rowOrder), its item rows among them, alike but
	// for the group, as each heading takes its rows in this order (ListSections).
	// Run at Open, on a click on a column label and as the Dress page follows a dressing, never per
	// frame.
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
		auto& rows = a_state.rowOrder;
		rows.clear();
		for (std::size_t i = 0; i < pieces.size(); ++i) {
			const auto& items = pieces[i].items;
			if (items.empty() || !items.front().primary) {
				rows.push_back({ .piece = i, .item = -1 });
			}
			for (std::size_t item = 0; item < items.size(); ++item) {
				rows.push_back({ .piece = i, .item = static_cast<int>(item) });
			}
		}
		std::ranges::sort(rows, [&](const PieceRow& a_left, const PieceRow& a_right) {
			int compared = CompareColumn(pieces[a_left.piece], pieces[a_right.piece], a_state.sortColumn);
			if (compared == 0) {
				compared = _stricmp(PieceRowName(a_state, a_left).c_str(), PieceRowName(a_state, a_right).c_str());
			}
			if (compared == 0) {
				return std::pair{ a_left.piece, a_left.item } < std::pair{ a_right.piece, a_right.item };
			}
			return a_state.sortDescending ? compared > 0 : compared < 0;
		});
		a_state.variations.dirty = true;  // its rows go in this order
	}

	// A Dress page tick that differs from what the actor wears (State::wornPieces, each on the item
	// DefaultItemOf gives): piece `piece` ticked on the item with the values `item` in `place`
	// (nullopt for its own row), on loan to `lentTo` (PieceItem::lentTo, 0 for none), or unticked.
	struct TickChange
	{
		std::size_t                           piece = 0;
		bool                                  ticked = false;
		std::optional<StorageRules::Identity> item;
		CaptureWindow::ItemPlace              place = CaptureWindow::ItemPlace::kTarget;
		std::uint32_t                         lentTo = 0;
		bool                                  copyOnly = false;  // on a stored row that dresses in a copy (PieceItem::copyOnly)
	};

	std::vector<TickChange> TickChangesOf(const State& a_state)
	{
		const auto&             pieces = a_state.request.pieces;
		std::vector<TickChange> changes;
		for (std::size_t i = 0; i < pieces.size(); ++i) {
			const bool ticked = a_state.pieceTicked[i];
			const bool worn = std::ranges::binary_search(a_state.wornPieces, i);
			if (ticked == worn && (!ticked || a_state.pieceItem[i] == DefaultItemOf(pieces[i]))) {
				continue;
			}
			TickChange change{ .piece = i, .ticked = ticked };
			if (const auto* item = ticked ? ChosenItem(a_state, i) : nullptr) {
				change.item = item->item;
				change.place = item->place;
				change.lentTo = item->lentTo;
				change.copyOnly = !item->copyOnly.empty();
			}
			changes.push_back(std::move(change));
		}
		return changes;
	}

	// The row of `a_piece`, as its items are now, that a tick `a_change` stands for: an item with
	// its values that can be ticked, in its place first, else in another (a Store, a Take or a
	// Retrieve moved it), on loan to the same NPC or to none (a tick takes an item from an NPC only
	// as the user agreed); a tick for a copy (PieceItem::copyOnly) only on such a row, and no other
	// on one, as one puts a copy on and the other hands a real item over; for its own row the one
	// DefaultItemOf gives; nullopt when none is left.
	std::optional<int> ItemRowFor(const CaptureWindow::Piece& a_piece, const TickChange& a_change)
	{
		if (!a_change.item) {
			return DefaultItemOf(a_piece);
		}
		const auto& items = a_piece.items;
		// On loan as it was first; then to none, its loan ended since. Never to another NPC.
		for (const auto lentTo : { a_change.lentTo, std::uint32_t{ 0 } }) {
			for (const bool samePlace : { true, false }) {
				const auto found = std::ranges::find_if(items, [&](const CaptureWindow::PieceItem& a_item) {
					return (a_item.unavailable.empty() || CopyOfHeld(a_item)) && a_item.lentTo == lentTo && a_item.copyOnly.empty() != a_change.copyOnly &&
					       (!samePlace || a_item.place == a_change.place) && StorageRules::SameItem(a_item.item, *a_change.item);
				});
				if (found != items.end()) {
					return static_cast<int>(found - items.begin());
				}
			}
		}
		return std::nullopt;
	}

	// A row of `a_before`, piece `a_piece`'s items as they were (`a_ownBefore` its own row then),
	// among its items as they are now: the own row stays the own row (DefaultItemOf), another is
	// found again by its values (ItemRowFor), else gives way to the own row; none (-1) stays none.
	// The Edit page's rows (State::editItem, editItemStart) follow its items so after a redress.
	int ItemRowAgain(const std::vector<CaptureWindow::PieceItem>& a_before, int a_row, int a_ownBefore, const CaptureWindow::Piece& a_piece)
	{
		if (a_row < 0) {
			return a_row;
		}
		if (a_row == a_ownBefore || static_cast<std::size_t>(a_row) >= a_before.size()) {
			return DefaultItemOf(a_piece);
		}
		const auto&      item = a_before[static_cast<std::size_t>(a_row)];
		const TickChange change{ .ticked = true, .item = item.item, .place = item.place, .lentTo = item.lentTo, .copyOnly = !item.copyOnly.empty() };
		return ItemRowFor(a_piece, change).value_or(DefaultItemOf(a_piece));
	}

	// `a_changes` (TickChangesOf) over the ticks of what the actor wears now: each piece ticked
	// stays on its item found again (ItemRowFor), or is unticked when none is left, and takes off
	// the ticked pieces sharing a body slot with it, as a tick does; each unticked stays so.
	void KeepTickChanges(State& a_state, const std::vector<TickChange>& a_changes)
	{
		const auto&              pieces = a_state.request.pieces;
		std::vector<std::size_t> kept;
		for (const auto& change : a_changes) {
			const auto row = change.ticked ? ItemRowFor(pieces[change.piece], change) : std::nullopt;
			a_state.pieceTicked[change.piece] = row.has_value();
			if (row) {
				a_state.pieceItem[change.piece] = *row;
				kept.push_back(change.piece);
			}
		}
		for (const auto piece : kept) {
			for (std::size_t j = 0; j < pieces.size(); ++j) {
				if (a_state.pieceTicked[j] && (pieces[j].slots & pieces[piece].slots) != 0 && std::ranges::find(kept, j) == kept.end()) {
					a_state.pieceTicked[j] = false;
				}
			}
		}
	}

	// SetOutfits after the captured actor was redressed with the window open:
	// the Dress page lists their pieces as they are now and ticks the ones they wear, as if the
	// window had just opened, but what it loaded stays listed (State::inventorySources); the Update
	// tab no longer starts from the outfit last loaded. After a storage request that moved an item
	// (`a_keepTicks`), which gives no new instruction on what they wear, the ticks the user changed
	// stay over those (KeepTickChanges) and the loaded outfit stays; the ticks are handed over again
	// from what they wear (HandOverTicks), since their items' rows changed.
	// Contract: `a_pieces.groups` has one group per request.pieces.
	void FollowActorPieces(State& a_state, const CaptureWindow::ActorPieces& a_pieces, bool a_keepTicks)
	{
		const auto changes = a_keepTicks ? TickChangesOf(a_state) : std::vector<TickChange>{};
		auto&      request = a_state.request;
		const bool marks = a_pieces.enchantments.size() == request.pieces.size() && a_pieces.playerEnchanted.size() == request.pieces.size() &&
		                   a_pieces.tempers.size() == request.pieces.size();
		const bool storage = a_pieces.storage.size() == request.pieces.size();
		const bool items = a_pieces.items.size() == request.pieces.size();
		for (std::size_t i = 0; i < request.pieces.size(); ++i) {
			request.pieces[i].group = a_pieces.groups[i];
			request.pieces[i].keptOff = false;
			a_state.pieceTicked[i] = false;
			if (marks) {
				request.pieces[i].enchantment = a_pieces.enchantments[i];
				request.pieces[i].playerEnchanted = a_pieces.playerEnchanted[i] != 0;
				request.pieces[i].temper = a_pieces.tempers[i];
			}
			request.pieces[i].storage = storage ? a_pieces.storage[i] : CaptureWindow::PieceStorage{};
			const int  ownBefore = DefaultItemOf(request.pieces[i]);
			const auto before = std::exchange(request.pieces[i].items, items ? a_pieces.items[i] : std::vector<CaptureWindow::PieceItem>{});
			a_state.pieceItem[i] = DefaultItemOf(request.pieces[i]);
			for (auto* rows : { &a_state.editItem, &a_state.editItemStart }) {
				if (i < rows->size()) {
					(*rows)[i] = ItemRowAgain(before, (*rows)[i], ownBefore, request.pieces[i]);
				}
			}
		}
		for (const auto index : a_pieces.ticked) {
			a_state.pieceTicked[index] = true;
		}
		for (const auto index : a_pieces.keptOff) {
			request.pieces[index].keptOff = true;
		}
		a_state.wornPieces = a_pieces.ticked;
		request.outfitName = a_pieces.outfitName;
		request.wornOutfit = a_pieces.wornOutfit;
		request.wornFor = a_pieces.wornFor;
		request.wornLayer = a_pieces.wornLayer;
		request.layerName = a_pieces.layerName;
		request.wornLayerFor = a_pieces.wornLayerFor;
		if (a_keepTicks) {
			a_state.appliedTicks = a_state.wornPieces;
			a_state.handedTicks = a_state.wornPieces;
			a_state.handedItems.clear();
			for (const auto piece : a_state.wornPieces) {
				a_state.handedItems.push_back(a_state.pieceItem[piece]);
			}
			KeepTickChanges(a_state, changes);
		} else {
			a_state.loadedOutfit = -1;
		}
		a_state.variations.stale = true;  // its rows name items by their index (Piece::items)
		SortPieces(a_state);
	}

	// After SetOutfits: what the Dress page or the Edit page has loaded (`a_sources`) follows the
	// library and the chests, each outfit and chest with its name and pieces as they are now; one
	// that is gone leaves, its heading with it. Stored Items stays.
	void FollowSources(State& a_state, std::vector<ShownSource>& a_sources)
	{
		for (auto& source : a_sources) {
			const bool chest = source.kind == ShownSource::Kind::kChest;
			const int  index = chest ? IndexOfChest(a_state, source.id) : IndexOfOutfit(a_state, source.id);
			if (source.kind == ShownSource::Kind::kStorage || index < 0) {
				continue;
			}
			source.name = chest ? ChestAt(a_state, index).name : OutfitAt(a_state, index).name;
			source.pieces = chest ? ChestAt(a_state, index).pieces : OutfitAt(a_state, index).pieces;
			source.heading = SourceHeading(source);
		}
		const auto gone = std::erase_if(a_sources, [&a_state](const ShownSource& a_source) {
			switch (a_source.kind) {
			case ShownSource::Kind::kChest:
				return IndexOfChest(a_state, a_source.id) < 0;
			case ShownSource::Kind::kOutfit:
				return IndexOfOutfit(a_state, a_source.id) < 0;
			default:
				return false;
			}
		});
		if (gone != 0) {
			a_state.scrollToSource.reset();  // its index may name another now
		}
	}

	// After SetOutfits: the Edit page's headings follow as FollowSources has them, but the edited
	// outfit's keeps its pieces as the page opened (docs/wardrobe-edit.md §3.2).
	void FollowEditSources(State& a_state)
	{
		FollowSources(a_state, a_state.editSources);
		auto& sources = a_state.editSources;
		if (!sources.empty() && sources.front().kind == ShownSource::Kind::kOutfit && sources.front().id == a_state.edit.start.id) {
			sources.front().pieces = a_state.edit.start.pieces;
		}
	}

	// After a storage request kept the ticks (FollowActorPieces): a tick that followed its item into
	// the Wardrobe's storage (a Store) stays listed, Stored Items listed for it last if it was not;
	// the list does not scroll to it.
	void ListStoredTicks(State& a_state)
	{
		auto& sources = a_state.inventorySources;
		if (std::ranges::any_of(sources, [](const ShownSource& a_source) { return a_source.kind == ShownSource::Kind::kStorage; })) {
			return;
		}
		const auto& pieces = a_state.request.pieces;
		for (std::size_t i = 0; i < pieces.size(); ++i) {
			const auto* item = a_state.pieceTicked[i] ? ChosenItem(a_state, i) : nullptr;
			if (item && item->place == CaptureWindow::ItemPlace::kStorage) {
				ShownSource stored{ .kind = ShownSource::Kind::kStorage };
				stored.heading = SourceHeading(stored);
				sources.push_back(std::move(stored));
				return;
			}
		}
	}

	// After SetOutfits: the pieces Livery put on from Request::wornOutfit keep their heading
	// under the outfit's name now. When it has left the library they move under the
	// Not in Wardrobe heading, and Update no longer offers it.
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
		request.wornFor = Situations::Situation::kDefault;
		request.outfitName.clear();
		for (auto& piece : request.pieces) {
			if (piece.group == CaptureWindow::PieceGroup::kLiveryOutfit) {
				piece.group = CaptureWindow::PieceGroup::kNotInLibrary;
			}
		}
		SortPieces(a_state);
	}

	// --- Variations -------------------------------------------------------------

	// Whether the Dress page lists Variations (docs/wardrobe-storage.md §8.6): not for Save only,
	// nor with ShowVariations off.
	bool ListsVariations(const State& a_state)
	{
		return a_state.showVariations && !a_state.request.saveOnly;
	}

	// The Dress page's ticks as rows, by piece.
	std::vector<PieceRow> DressTickRows(const State& a_state)
	{
		std::vector<PieceRow> rows;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (a_state.pieceTicked[i]) {
				rows.push_back({ .piece = i, .item = a_state.pieceItem[i] });
			}
		}
		return rows;
	}

	// Whether the Dress page's ticks are `a_rows` (DressTickRows), read with no copy, as each frame
	// asks.
	bool TicksAre(const State& a_state, const std::vector<PieceRow>& a_rows)
	{
		std::size_t next = 0;
		for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
			if (!a_state.pieceTicked[i]) {
				continue;
			}
			if (next == a_rows.size() || a_rows[next].piece != i || a_rows[next].item != a_state.pieceItem[i]) {
				return false;
			}
			++next;
		}
		return next == a_rows.size();
	}

	// Where piece `a_piece`'s item `a_item` stands among its items with the same values, the first
	// the one Variations lists for them all: the one ticked, then the actor's, the player's, the
	// storage's, one on loan to an NPC it may be taken from, one greyed or one for a copy
	// (PieceItem::copyOnly), which Variations lists only as greyed ones were.
	int VariationItemRank(const State& a_state, std::size_t a_piece, int a_item)
	{
		const auto& item = a_state.request.pieces[a_piece].items[static_cast<std::size_t>(a_item)];
		if (a_state.pieceTicked[a_piece] && a_state.pieceItem[a_piece] == a_item) {
			return 0;
		}
		if (!item.unavailable.empty() || !item.copyOnly.empty()) {
			return 5;
		}
		switch (item.place) {
		case CaptureWindow::ItemPlace::kTarget:
			return 1;
		case CaptureWindow::ItemPlace::kPlayer:
			return 2;
		default:
			return item.lentTo == 0 ? 3 : 4;
		}
	}

	// Whether Variations may list row `a_row`: an item row first among its piece's items with its
	// values (VariationItemRank, the earlier of two alike); a piece's own row only while nobody has
	// an item of its armor, and not while it fades as not carried (FadesNotCarried), as nothing
	// would go on.
	bool ListsInVariations(const State& a_state, const PieceRow& a_row)
	{
		const auto& items = a_state.request.pieces[a_row.piece].items;
		if (a_row.item < 0) {
			return items.empty() && !FadesNotCarried(a_state, a_row.piece);
		}
		const auto index = static_cast<std::size_t>(a_row.item);
		const int  rank = VariationItemRank(a_state, a_row.piece, a_row.item);
		for (std::size_t i = 0; i < items.size(); ++i) {
			if (i == index || !StorageRules::SameItem(items[i].item, items[index].item)) {
				continue;
			}
			const int other = VariationItemRank(a_state, a_row.piece, static_cast<int>(i));
			if (other < rank || (other == rank && i < index)) {
				return false;
			}
		}
		return true;
	}

	// One per request.pieces: whether a library outfit or a collection holds it, which Variations
	// may then list beside another armor; with [Debug] VariationTest its plugins' armor too
	// (Request::variationTest).
	std::vector<bool> InOutfitsOrCollections(const State& a_state)
	{
		const auto&       request = a_state.request;
		std::vector<bool> held(request.pieces.size(), false);
		for (const auto& outfit : request.existingOutfits) {
			for (const auto piece : outfit.pieces) {
				held[piece] = true;
			}
		}
		for (const auto& chest : request.chests) {
			for (const auto piece : chest.pieces) {
				held[piece] = true;
			}
		}
		for (const auto piece : request.variationTest) {
			held[piece] = true;
		}
		return held;
	}

	// One per request.pieces: how it relates to piece `a_piece` (VariationRules::Relate); kNone
	// for `a_piece` itself, for armor that looks like it and for one no outfit or collection holds
	// (`a_held`).
	std::vector<VariationRules::Relation> RelationsTo(const State& a_state, std::size_t a_piece, const std::vector<bool>& a_held)
	{
		const auto&       request = a_state.request;
		std::vector<bool> sameChest(request.pieces.size(), false);
		for (const auto& chest : request.chests) {
			if (std::ranges::binary_search(chest.pieces, a_piece)) {
				for (const auto piece : chest.pieces) {
					sameChest[piece] = true;
				}
			}
		}
		const auto armorOf = [&](std::size_t a_index) {
			const auto& piece = request.pieces[a_index];
			return VariationRules::Armor{ .formID = piece.armor, .slots = piece.slots, .armorClass = piece.armorClass, .look = piece.addons, .names = &a_state.variations.names[a_index] };
		};
		const auto                            base = armorOf(a_piece);
		std::vector<VariationRules::Relation> relations(request.pieces.size(), VariationRules::Relation::kNone);
		for (std::size_t i = 0; i < request.pieces.size(); ++i) {
			if (i != a_piece && a_held[i]) {
				relations[i] = VariationRules::Relate(base, armorOf(i), sameChest[i]);
			}
		}
		return relations;
	}

	// A row Variations lists after a base row, and why.
	struct VariationCandidate
	{
		PieceRow                 row;
		VariationRules::Relation relation = VariationRules::Relation::kNone;
		bool                     samePlugin = false;  // its armor comes from the base's plugin (VariationRules::PluginOf)
		bool                     sameSlots = false;   // its armor takes the base's body slots, no more, no fewer
		std::size_t              order = 0;           // its place in the list's order (State::rowOrder)
	};

	// Whether candidate `a_one` stands for its look rather than `a_other`, which looks the same: by
	// its item (VariationItemRank, a piece's own row with the greyed unless ticked), then armor with
	// no enchantment of its own, then the one on the base's body slots, then the list's order.
	bool StandsForLook(const State& a_state, const VariationCandidate& a_one, const VariationCandidate& a_other)
	{
		const auto key = [&a_state](const VariationCandidate& a_candidate) {
			const auto& row = a_candidate.row;
			const auto& piece = a_state.request.pieces[row.piece];
			const bool  ticked = a_state.pieceTicked[row.piece] && a_state.pieceItem[row.piece] == row.item;
			const int   rank = row.item >= 0 ? VariationItemRank(a_state, row.piece, row.item) : (ticked ? 0 : 5);
			const bool  enchanted = !piece.enchantment.empty() && !piece.playerEnchanted;  // one not the player's is the armor's own (MakePiece)
			return std::tuple{ rank, enchanted, !a_candidate.sameSlots, a_candidate.order };
		};
		return key(a_one) < key(a_other);
	}

	// The rows related to base row `a_base` (docs/wardrobe-storage.md §8.6) in the order Variations
	// lists them: by relation (VariationRules::Relation), then the armor of the base's plugin, then
	// the armor on its body slots, then the list's order (State::rowOrder). One row per look
	// (Piece::addons), at the place of the closest, the row StandsForLook picks; none for the base's.
	std::vector<VariationCandidate> VariationCandidates(const State& a_state, const PieceRow& a_base, const std::vector<bool>& a_held)
	{
		using VariationRules::Relation;
		const auto&                     pieces = a_state.request.pieces;
		const auto&                     piece = pieces[a_base.piece];
		const auto                      plugin = VariationRules::PluginOf(piece.armor);
		const auto                      relations = RelationsTo(a_state, a_base.piece, a_held);
		std::vector<VariationCandidate> candidates;
		for (std::size_t i = 0; i < a_state.rowOrder.size(); ++i) {
			const auto& row = a_state.rowOrder[i];
			if (relations[row.piece] != Relation::kNone && ListsInVariations(a_state, row)) {
				const auto& other = pieces[row.piece];
				candidates.push_back({ .row = row,
					.relation = relations[row.piece],
					.samePlugin = VariationRules::PluginOf(other.armor) == plugin,
					.sameSlots = other.slots == piece.slots,
					.order = i });
			}
		}
		std::ranges::stable_sort(candidates, [](const VariationCandidate& a_left, const VariationCandidate& a_right) {
			return std::tuple{ a_left.relation, !a_left.samePlugin, !a_left.sameSlots } < std::tuple{ a_right.relation, !a_right.samePlugin, !a_right.sameSlots };
		});
		std::vector<VariationCandidate> looks;
		for (const auto& candidate : candidates) {
			const auto& addons = pieces[candidate.row.piece].addons;
			const auto  alike = std::ranges::find_if(looks, [&](const VariationCandidate& a_listed) {
				const auto& listed = pieces[a_listed.row.piece].addons;
				return addons.empty() || listed.empty() ? a_listed.row.piece == candidate.row.piece : listed == addons;
			});
			if (alike == looks.end()) {
				looks.push_back(candidate);
			} else if (StandsForLook(a_state, candidate, *alike)) {
				alike->row = candidate.row;
				alike->sameSlots = candidate.sameSlots;
				alike->order = candidate.order;
			}
		}
		return looks;
	}

	// Why Variations lists each row it relates to base row `a_base`, the first `a_most` of them,
	// while [Debug] VariationTest is on, to tune the rules on real plugins (docs/wardrobe-storage.md
	// §8.6).
	void LogVariations(const State& a_state, const PieceRow& a_base, const std::vector<VariationCandidate>& a_candidates, std::size_t a_most)
	{
		using VariationRules::Relation;
		if (Settings::VariationTestPlugins().empty()) {
			return;
		}
		const auto ruleOf = [](Relation a_relation) {
			switch (a_relation) {
			case Relation::kCollection:
				return "same collection";
			case Relation::kSameName:
				return "same name";
			case Relation::kSameBaseName:
				return "same base name";
			case Relation::kWordsInOrder:
				return "words in order";
			case Relation::kSharedWords:
				return "shared words";
			default:
				return "none";
			}
		};
		const auto& pieces = a_state.request.pieces;
		logger::info("Variations: from {} ({:08X}), look \"{}\", {} related", PieceRowName(a_state, a_base), pieces[a_base.piece].armor, pieces[a_base.piece].lookName,
			a_candidates.size());
		for (std::size_t i = 0; i < a_candidates.size(); ++i) {
			const auto& candidate = a_candidates[i];
			logger::info("  {} ({:08X}): {}{}{}{}", PieceRowName(a_state, candidate.row), pieces[candidate.row.piece].armor, ruleOf(candidate.relation),
				candidate.samePlugin ? "" : ", other plugin", candidate.sameSlots ? ", same slots" : "", i < a_most ? "" : ", past the limit");
		}
	}

	// Variations' rows (docs/wardrobe-storage.md §8.6): each base row with its related rows after it
	// (VariationCandidates), the closest 20, a base row with none only while it stands `alone`; each
	// row once. With `a_log`, why each is listed goes to the log (LogVariations).
	std::vector<PieceRow> VariationRows(const State& a_state, bool a_log)
	{
		constexpr std::size_t kMostRelated = 20;  // rows listed after each base

		std::vector<PieceRow> rows;
		const auto            held = InOutfitsOrCollections(a_state);
		const auto            add = [&rows](const PieceRow& a_row) {
			if (std::ranges::none_of(rows, [&a_row](const PieceRow& a_listed) { return a_listed.piece == a_row.piece && a_listed.item == a_row.item; })) {
				rows.push_back(a_row);
			}
		};
		for (const auto& base : a_state.variations.bases) {
			const auto candidates = VariationCandidates(a_state, base.row, held);
			if (a_log) {
				LogVariations(a_state, base.row, candidates, kMostRelated);
			}
			if (candidates.empty() && !base.alone) {
				continue;
			}
			add(base.row);
			for (std::size_t i = 0; i < candidates.size() && i < kMostRelated; ++i) {
				add(candidates[i].row);
			}
		}
		return rows;
	}

	// Variations made again from the Dress page's ticks: each row ticked a base, in the list's
	// order, `alone` while no other heading lists it (ListedUnderOthers).
	void RebuildVariations(State& a_state)
	{
		auto& variations = a_state.variations;
		variations.bases.clear();
		for (const auto& row : a_state.rowOrder) {
			if (a_state.pieceTicked[row.piece] && a_state.pieceItem[row.piece] == row.item) {
				variations.bases.push_back({ .row = row, .alone = !ListedUnderOthers(a_state, row) });
			}
		}
		variations.ticks = DressTickRows(a_state);
		variations.stale = false;
	}

	// Variations kept in step with the Dress page (docs/wardrobe-storage.md §8.6), at each of its
	// frames and as SetOutfits ends: made again when the ticks changed other than by a click on its
	// own rows (VariationList::picked), the request began or the items were read again; its rows
	// found again only then, or when the ticks, the outfits, the collections or the list's order
	// changed, never at a frame that changed none of them.
	void RefreshVariations(State& a_state)
	{
		auto& variations = a_state.variations;
		if (!ListsVariations(a_state)) {
			variations.rows.clear();
			return;
		}
		const auto& pieces = a_state.request.pieces;
		if (variations.names.size() != pieces.size()) {
			variations.names.clear();
			for (const auto& piece : pieces) {
				variations.names.push_back(VariationRules::ReadNames(piece.lookName, piece.frequentWords));
			}
		}
		const bool picked = std::exchange(variations.picked, false);
		const bool ticksChanged = !TicksAre(a_state, variations.ticks);
		const bool remake = variations.stale || (ticksChanged && !picked);
		if (remake) {
			RebuildVariations(a_state);
		} else if (ticksChanged) {
			variations.ticks = DressTickRows(a_state);  // the item ticked stands for its values (VariationItemRank)
		}
		if (remake || ticksChanged || variations.dirty) {
			variations.rows = VariationRows(a_state, remake);
			variations.dirty = false;
		}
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

	// A group's icon: a backpack over carried pieces, a dressed form over worn
	// ones, the layer badge's diamonds over a worn layer's, a bare form over a loaded outfit's,
	// the Wardrobe tab's wardrobe over the stored items.
	Theme::HeadingIcon GroupIcon(CaptureWindow::PieceGroup a_group)
	{
		using Group = CaptureWindow::PieceGroup;
		switch (a_group) {
		case Group::kCarried:
		case Group::kPlayer:
			return Theme::HeadingIcon::kBackpack;
		case Group::kStorage:
			return Theme::HeadingIcon::kWardrobe;
		case Group::kNotCarried:
			return Theme::HeadingIcon::kBareForm;
		case Group::kLiveryLayer:
			return Theme::HeadingIcon::kLayers;
		default:
			return Theme::HeadingIcon::kDressedForm;
		}
	}

	// The Dress page's ticks Reset gives (docs/realtime-dress.md): the listed pieces of the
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
		// Those ticks on another item of a piece (State::pieceItem) are not those ticks: Reset puts
		// each back on the row DefaultItemOf gives.
		const bool ownItems = std::ranges::all_of(worn, [&](std::size_t a_piece) { return a_state.pieceItem[a_piece] == DefaultItemOf(request.pieces[a_piece]); });
		return worn == Ticked(a_state, a_list) && ownItems ? std::nullopt : std::optional{ std::move(worn) };
	}

	// Whether Equip All on a loaded outfit's heading leaves row `a_row` out (docs/wardrobe-storage.md
	// §8.4): one no real item fills, or one whose item is on loan to an NPC, whom only a tick on
	// that row takes it from (kTakeLentPopup), unless the piece is ticked on it already.
	bool WearSkips(const State& a_state, const PieceRow& a_row)
	{
		if (a_row.item < 0) {
			return FadesNotCarried(a_state, a_row.piece);
		}
		const auto& item = a_state.request.pieces[a_row.piece].items[static_cast<std::size_t>(a_row.item)];
		const bool  ticked = a_state.pieceTicked && a_state.pieceTicked[a_row.piece] && a_state.pieceItem[a_row.piece] == a_row.item;
		return item.lentTo != 0 && !ticked;
	}

	// The Dress page's ticks Wear on loaded outfit `a_source`'s heading gives: its pieces, each on
	// the item its row there stands for (SourceItemOf); nullopt where Wear is not offered: on
	// another source, with the outfit gone or Save only, or with those ticks already.
	std::optional<std::vector<PieceRow>> WearRows(const State& a_state, const ShownSource& a_source)
	{
		if (a_source.kind != ShownSource::Kind::kOutfit || a_state.request.saveOnly || IndexOfOutfit(a_state, a_source.id) < 0) {
			return std::nullopt;
		}
		// A row Wear cannot fill by itself is left out (WearSkips): the heading's tooltip says so
		// (WearLeavesOut).
		std::vector<PieceRow>    rows;
		std::vector<std::size_t> pieces;
		for (const auto piece : a_source.pieces) {
			const auto row = PieceRow{ .piece = piece, .item = SourceItemOf(a_state, a_source, piece) };
			if (WearSkips(a_state, row)) {
				continue;
			}
			rows.push_back(row);
			pieces.push_back(piece);
		}
		const bool already = TickedPieces(a_state) == pieces &&
		                     std::ranges::all_of(rows, [&a_state](const PieceRow& a_row) { return a_state.pieceItem[a_row.piece] == a_row.item; });
		return already || rows.empty() ? std::nullopt : std::optional{ std::move(rows) };
	}

	// Reset and Wear: the list's ticks become `a_rows`' pieces, each change to onPieceToggled (the
	// live preview) in its own SKSE task, the unticks first, so no piece goes on over another in its
	// slot; each ticked one on its row's item (State::pieceItem).
	void ResetTicksTo(State& a_state, const PieceList& a_list, const std::vector<PieceRow>& a_rows)
	{
		const auto&              onToggled = a_state.request.onPieceToggled;
		std::vector<std::size_t> ticks;
		for (const auto& row : a_rows) {
			a_state.pieceItem[row.piece] = row.item;
			ticks.push_back(row.piece);
		}
		std::ranges::sort(ticks);
		for (const bool on : { false, true }) {
			for (std::size_t i = 0; i < a_state.request.pieces.size(); ++i) {
				if (a_list.ticked[i] == on || std::ranges::binary_search(ticks, i) != on) {
					continue;
				}
				a_list.ticked[i] = on;
				if (onToggled) {
					SKSE::GetTaskInterface()->AddTask([onToggled, i, on] { onToggled(i, on); });
				}
			}
		}
	}

	// A piece list heading's fold (Theme::FoldListHeading): whether it is open, and whether its
	// fold was clicked.
	struct HeadingFold
	{
		bool open = true;
		bool clicked = false;
	};

	// What a piece list's heading showed under the mouse or the keyboard focus, and its link's click.
	struct HeadingHover
	{
		bool help = false;
		bool link = false;
		bool linkClicked = false;
	};

	// A piece list's heading: with `a_fold` one that folds (Theme::FoldListHeading), else
	// ListHeading, ListHeadingHelp with `a_help` (its "(?)" reached by the keyboard through
	// FocusStandIn `a_standIn`) or ListHeadingLink with `a_link`.
	HeadingHover DrawPieceHeading(const char* a_text, Theme::HeadingIcon a_icon, HeadingFold* a_fold, bool a_help = false, const char* a_link = nullptr,
		const char* a_standIn = nullptr)
	{
		HeadingHover hover;
		if (a_fold) {
			const auto click = Theme::FoldListHeading(a_text, { .icon = a_icon,
																  .open = a_fold->open,
																  .help = a_help,
																  .helpHovered = &hover.help,
																  .link = a_link,
																  .linkHovered = &hover.link });
			a_fold->clicked = click == Theme::ListFoldClick::kFold;
			hover.linkClicked = click == Theme::ListFoldClick::kLink;
		} else if (a_link) {
			hover.linkClicked = Theme::ListHeadingLink(a_text, a_icon, a_link, &hover.link);
		} else if (a_help) {
			const bool hovered = Theme::ListHeadingHelp(a_text, a_icon);
			hover.help = FocusStandIn(a_standIn) || hovered;
		} else {
			Theme::ListHeading(a_text, a_icon);
		}
		return hover;
	}

	// A heading's Equip All link (WearRows on a loaded outfit's, Reset on the worn outfit's), with a
	// tooltip only while it leaves a row out (`a_leavesOut`, WearSkips). Returns true when it is
	// clicked.
	bool DrawWearHeading(const std::string& a_heading, Theme::HeadingIcon a_icon, HeadingFold* a_fold, bool a_leavesOut)
	{
		const auto hover = DrawPieceHeading(a_heading.c_str(), a_icon, a_fold, false, Strings::Get(Text::kReset));
		if (hover.link && a_leavesOut) {
			Theme::Tooltip(Strings::Get(Text::kOnlyAvailableEquipped));
		}
		return hover.linkClicked;
	}

	// Whether Equip All on loaded outfit `a_source`'s heading leaves a row out (WearRows, WearSkips).
	bool WearLeavesOut(const State& a_state, const ShownSource& a_source)
	{
		return std::ranges::any_of(a_source.pieces, [&](std::size_t a_piece) {
			return WearSkips(a_state, { .piece = a_piece, .item = SourceItemOf(a_state, a_source, a_piece) });
		});
	}

	// A loaded source's heading (ListSections): an outfit's with the bare form, ending in Wear
	// while `a_wear` (WearRows) offers it; a chest's with the chest; Stored Items with the
	// Wardrobe tab's wardrobe and its "(?)", which tells when the stored items ticked go on and come
	// back, or on the Edit page (`a_edit`), where a tick adds to the outfit and moves nothing, when
	// they leave the Wardrobe. Returns true when Wear is clicked.
	bool DrawSourceHeading(const State& a_state, const ShownSource& a_source, bool a_wear, bool a_edit, HeadingFold* a_fold)
	{
		switch (a_source.kind) {
		case ShownSource::Kind::kStorage:
			if (DrawPieceHeading(a_source.heading.c_str(), Theme::HeadingIcon::kWardrobe, a_fold, true, nullptr, "##storedHelp").help) {
				// For an NPC who borrows, the rule of the items kept for the player's outfits (§8.8).
				const bool  follower = !a_state.request.actorIsPlayer && a_state.request.borrowsStored;
				const char* help = Strings::Get(a_edit ? Text::kStoredItemsEditHelp : Text::kStoredItemsHelp);
				DrawHelpTooltip(follower ? std::format("{}\n{}", help, Strings::Get(Text::kKeptForPlayerRule)) : std::string{ help });
			}
			return false;
		case ShownSource::Kind::kChest:
			DrawPieceHeading(a_source.heading.c_str(), Theme::HeadingIcon::kChest, a_fold);
			return false;
		case ShownSource::Kind::kOutfit:
			break;
		}
		if (!a_wear) {
			DrawPieceHeading(a_source.heading.c_str(), Theme::HeadingIcon::kBareForm, a_fold);
			return false;
		}
		return DrawWearHeading(a_source.heading, Theme::HeadingIcon::kBareForm, a_fold, WearLeavesOut(a_state, a_source));
	}

	// Recently Saved's heading (docs/wardrobe-storage.md §8.5), with the Wardrobe tab's wardrobe
	// and ending in Clear. Returns true when Clear is clicked.
	bool DrawRecentHeading(const State& a_state, HeadingFold* a_fold)
	{
		const char* heading = Strings::Get(Text::kRecentlySaved);
		const auto  hover = DrawPieceHeading(heading, Theme::HeadingIcon::kWardrobe, a_fold, false, a_state.request.onClearRecent ? Strings::Get(Text::kClear) : nullptr);
		if (hover.link) {
			Theme::Tooltip(Strings::Get(Text::kClearRecentTip));
		}
		return hover.linkClicked;
	}

	// Recently Saved's Clear: the history goes, in the window and in the game
	// (Request::onClearRecent), and with it a tick on a row no other heading lists
	// (DropUnlistedTicks); the preview follows. No outfit or item changes.
	void ClearRecent(State& a_state)
	{
		a_state.request.recentSaves.clear();
		SKSE::GetTaskInterface()->AddTask([onClear = a_state.request.onClearRecent] { onClear(); });
		if (DropUnlistedTicks(a_state)) {
			QueuePreview(a_state, TickedPieces(a_state));
		}
	}

	// A group's heading inside the list: in the subheading colour and the label font, left of the
	// names, its icon first (GroupIcon). The player's group explains, on hover of its "(?)" or with
	// the heading in the keyboard focus, what becomes of its pieces ticked and what it leaves out.
	// The worn outfit's ends in Reset while `a_reset` (ResetTicks) offers it, which names the
	// outfit on hover. Returns true when Reset is clicked.
	bool DrawGroupHeading(const State& a_state, CaptureWindow::PieceGroup a_group, bool a_reset, HeadingFold* a_fold)
	{
		const auto& heading = a_state.headings[GroupIndex(a_group)];
		const auto  icon = GroupIcon(a_group);
		if (a_group == CaptureWindow::PieceGroup::kLiveryOutfit && a_reset) {
			return DrawWearHeading(heading, icon, a_fold, false);  // Reset: what they wear
		}
		if (a_group != CaptureWindow::PieceGroup::kPlayer) {
			DrawPieceHeading(heading.c_str(), icon, a_fold);
			return false;
		}
		if (!DrawPieceHeading(heading.c_str(), icon, a_fold, true, nullptr, "##playerHelp").help) {
			return false;
		}
		const auto& name = a_state.request.actorName;
		const auto  apply = Strings::Format(a_state.request.movesFromPlayer ? Text::kPlayerHelpMove : Text::kPlayerHelpCopy, name);
		const auto* notListed = Strings::Get(a_state.request.protectsFavorites ? Text::kPlayerHelpNotListedFavorites : Text::kPlayerHelpNotListed);
		auto        help = apply + "\n" + notListed;
		if (a_state.request.copiesLeftOut) {
			help += "\n";
			help += Strings::Get(Text::kPlayerHelpNoCopies);
		}
		DrawHelpTooltip(help);
		return false;
	}

	// Variations' heading (docs/wardrobe-storage.md §8.6), with four dots and a "(?)" saying what it
	// lists.
	void DrawVariationsHeading(HeadingFold* a_fold)
	{
		if (DrawPieceHeading(Strings::Get(Text::kVariations), Theme::HeadingIcon::kFourDots, a_fold, true).help) {
			DrawHelpTooltip(Strings::Get(Text::kVariationsHelp));
		}
	}

	// Whether `a_list`'s heading `a_section` is closed (State::foldedGroups, which both lists share,
	// ShownSource::folded, State::recentOpen, State::variationsFolded).
	bool IsFolded(const State& a_state, const PieceList& a_list, const ListSection& a_section)
	{
		if (a_section.recent) {
			return !a_state.recentOpen;
		}
		if (a_section.variations) {
			return a_state.variationsFolded;
		}
		if (a_section.source >= 0) {
			return ListSources(a_state, a_list)[static_cast<std::size_t>(a_section.source)].folded;
		}
		return a_state.foldedGroups[GroupIndex(a_section.group)];
	}

	// `a_list`'s heading `a_section` opened or closed by the user; Recently Saved then stays as they
	// left it until the window closes (State::recentChosen).
	void ToggleFold(State& a_state, const PieceList& a_list, const ListSection& a_section)
	{
		if (a_section.recent) {
			a_state.recentOpen = !a_state.recentOpen;
			a_state.recentChosen = true;
		} else if (a_section.variations) {
			a_state.variationsFolded = !a_state.variationsFolded;
		} else if (a_section.source >= 0) {
			auto& folded = ListSources(a_state, a_list)[static_cast<std::size_t>(a_section.source)].folded;
			folded = !folded;
		} else {
			auto& folded = a_state.foldedGroups[GroupIndex(a_section.group)];
			folded = !folded;
		}
	}

	// Height of the piece list with every listed piece and heading in view, the rows under a closed
	// heading left out, capped as ListHeight caps it
	// with what the Dress and Edit pages have under it: the count line, the Add from Chest... line
	// and the Live Preview line, a frame's height each at most.
	// Contract: called with the list's row spacing pushed.
	float PieceListHeight(const State& a_state, const PieceList& a_list, const std::vector<ListSection>& a_sections)
	{
		// And on a far target the Preview on #{Name} line (DrawInViewToggle), and the page's own.
		const float linesUnder = 3.0f + (a_state.request.inViewName.empty() ? 0.0f : 1.0f) + a_list.extraLinesUnder;

		std::size_t rows = 0;
		for (const auto& section : a_sections) {
			if (!IsFolded(a_state, a_list, section)) {
				rows += section.rows.size();
			}
		}
		const float spacing = ImGui::GetStyle().ItemSpacing.y;
		const float rowsHeight = static_cast<float>(rows) * (ImGui::GetFrameHeight() + spacing) +
		                         static_cast<float>(a_sections.size()) * (Theme::ListHeadingHeight() + spacing);
		return FittedListHeight(rowsHeight, ImGui::GetFrameHeightWithSpacing(), linesUnder * (ImGui::GetFrameHeight() + g_pageSpacingY));
	}

	// One row of DrawPieceRows: a piece's own, or one of its real items (`a_row.item`,
	// docs/wardrobe-storage.md §8.3), which shows the item's name and marks and is greyed with its
	// reason when it cannot be ticked (PieceItem::unavailable); one standing in for an outfit's
	// designated item (PieceRow::standIn, §8.4) shows a warning after its marks, and on the Edit
	// page that item's name and marks in place of its own; one ticked under the actor's headings on
	// an item not saved in the outfit they wear shows a warning too (UnsavedItemOf). A row is ticked
	// while its piece is, on that item (ItemChoices); ticking another item of the same piece only
	// changes which one goes on, or on the Edit page which one the outfit names, so the preview,
	// which shows the armor, is left as it is. On the Dress page a tick that would take an item from
	// an NPC who wears it on loan asks first and changes nothing here (LentAskFor, kTakeLentPopup),
	// the word told whether the row is Variations'; its ticked row of an item a tick takes from an
	// NPC shows no person mark, and its unticked row of the loan the window's actor wears tells on
	// hover that it returns to the Wardrobe; its ticked row whose tick has a stored item lent shows
	// a loan's filled wardrobe at once; Recently Saved's shows no wardrobe mark
	// (`a_section`, the heading the row is under). Returns whether the tick toggled; `a_toggledOn`
	// gets a change of the piece's tick for onPieceToggled.
	bool DrawPieceRow(State& a_state, const PieceList& a_list, const ListSection& a_section, const PieceRow& a_row, std::span<const float> a_columnX,
		std::optional<bool>& a_toggledOn)
	{
		// Contract: the Dress page's row shows what its tick puts on, never the item an outfit
		// designates in its place (`namesSaved`: only the Edit page's row names that, its tick being
		// the outfit's choice).
		auto&                            choices = ItemChoices(a_state, a_list);
		const auto                       i = a_row.piece;
		const auto&                      piece = a_state.request.pieces[i];
		const auto*                      item = a_row.item >= 0 ? &piece.items[static_cast<std::size_t>(a_row.item)] : nullptr;
		const auto*                      standIn = a_row.standIn != 0 ? DesignatedFor(a_state, a_row.standIn, i) : nullptr;
		const bool                       locked = a_state.request.saveOnly;
		const bool                       unavailable = item && !item->unavailable.empty() && (a_list.edit || !CopyOfHeld(*item));  // the Dress page ticks that one for a copy
		const bool                       namesSaved = standIn && a_list.edit;
		const auto&                      name = namesSaved ? standIn->piece.name : item ? item->name :
		                                                                                  piece.name;
		const std::array<const char*, 3> cells{ name.c_str(), piece.type.c_str(), piece.slotText.c_str() };
		// Save only: the row takes no click and shows no hover, yet does not grey (DisabledAlpha 1).
		// Times the current alpha: a page greyed by BeginDisabled stays greyer still. An item row is
		// someone's item, never faded. On the Dress page a row no real item fills is greyed too
		// (docs/wardrobe-storage.md §8.4), but while ticked, so its tick can go.
		const bool faded = !item && FadesNotCarried(a_state, i);
		const bool unfilled = faded && !a_list.edit && !(a_list.ticked[i] && ItemChoices(a_state, a_list)[i] == a_row.item);
		ImGui::PushStyleVar(ImGuiStyleVar_DisabledAlpha, locked ? 1.0f : ImGui::GetStyle().DisabledAlpha);
		ImGui::BeginDisabled(locked || unavailable || unfilled);
		if (faded) {
			ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
		}
		const std::string warning;  // the warning mark's text, made only while it is hovered
		// The piece's own row beside its items stands for a copy (SortPieces), which has no marks of theirs.
		const bool        copy = !item && !piece.items.empty();
		const bool        copyRow = copy && !standIn;
		bool              ticked = a_list.ticked[i] && choices[i] == a_row.item;
		const bool        actors = !a_list.edit && a_section.source < 0 && !a_section.recent && !a_section.variations;
		const auto        unsaved = actors && ticked ? UnsavedItemOf(a_state, a_row) : UnsavedItem::kNone;
		// Taken with the tick, as the user sees it (the item moves as the ticks go on).
		const bool        taken = item && !a_list.edit && ticked && item->lentTo != 0;
		// Unticked on the loan they wear: the dressing of the ticks returns it (Storage::Settle).
		const bool        returns = item && !a_list.edit && !ticked && item->worn && !item->onLoan.empty();
		const auto        shownMarks = namesSaved ? PieceMarksOf(standIn->piece) : item ? ItemMarksOf(*item, !a_section.recent, !taken) :
		                                                                       copy ? PieceMarks{} :
		                                                                              PieceMarksOf(piece);
		// A tick that has a stored item lent: the stored item's own row, one taken from an NPC's
		// included, or the piece's own row a dressing borrows for (OwnRowBorrows).
		const bool        lends = !a_list.edit && !a_section.recent && ticked &&
		                          (item ? item->place == CaptureWindow::ItemPlace::kStorage && item->unavailable.empty() && item->copyOnly.empty() : OwnRowBorrows(a_state, i, false));
		const std::string fromWardrobe = lends ? Strings::Get(Text::kFromWardrobe) : "";
		const auto        lentMarks = lends ? LoanMarksOf(shownMarks, fromWardrobe) : shownMarks;
		const auto        marks = standIn || unsaved != UnsavedItem::kNone ? WarningMarksOf(lentMarks, warning, unsaved == UnsavedItem::kOutfitPlain) : lentMarks;
		const auto        cellsShown = std::span(cells).first(a_columnX.size());
		const bool        toggled = Theme::TickRow(cellsShown, a_columnX, &ticked, { piece.icon, piece.iconColor }, marks.Shown());
		if (faded) {
			ImGui::PopStyleVar();
		}
		if (const auto* hint = HoveredMarkText(marks)) {
			const auto made = hint != &warning ? std::string{} : standIn ? StandInWarning(a_state, a_row, *standIn, a_list.edit) : UnsavedWarning(unsaved);
			Theme::Tooltip(hint == &warning ? made.c_str() : hint->c_str());
		} else if (unavailable && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
			Theme::Tooltip(AfterClippedText(item->unavailable).c_str());
		} else if (faded && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
			Theme::Tooltip(AfterClippedText(kNotCarriedHint).c_str());
		} else if (copyRow && ImGui::IsItemHovered()) {
			// An own row a dressing borrows a stored item for (OwnRowBorrows) wears that, not a copy.
			const bool borrows = OwnRowBorrows(a_state, i, a_list.edit);
			Theme::Tooltip(AfterClippedText(Strings::Get(borrows ? Text::kStoredItemWorn : Text::kCopyInstead)).c_str());
		} else if (returns && ImGui::IsItemHovered()) {
			Theme::Tooltip(AfterClippedText(Strings::Get(Text::kReturnsToWardrobe)).c_str());
		} else if (item && !item->copyOnly.empty() && ImGui::IsItemHovered()) {
			Theme::Tooltip(AfterClippedText(item->copyOnly).c_str());  // a tick puts a copy on; the item stays stored
		} else if (item && !item->kept.empty() && ImGui::IsItemHovered()) {
			Theme::Tooltip(AfterClippedText(item->kept).c_str());  // kept for the player's outfits; a tick still takes it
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
		if (!toggled) {
			return false;
		}
		// A tick that would take an item from an NPC asks first; the page opens the word in its own
		// ID scope.
		if (const auto ask = ticked && !a_list.edit ? LentAskFor(a_row, item) : std::nullopt) {
			QueueMenuSound(kFocusSound);
			a_state.lentAsk = ask;
			a_state.lentAsk->variation = a_section.variations;
			a_state.openLentAsk = true;
			return false;
		}
		const bool wasTicked = a_list.ticked[i];
		a_list.ticked[i] = ticked;
		if (ticked) {
			choices[i] = a_row.item;
		}
		if (ticked) {
			UntickSharingSlots(a_state, a_list, i);
		}
		if (ticked != wasTicked) {
			a_toggledOn = ticked;
		}
		return true;
	}

	// The column labels, then the listed rows under their headings (ListSections), a tick row each;
	// unticked pieces are left out of the outfit. A piece's real items are rows of their own, under
	// their places' headings (State::rowOrder; docs/wardrobe-storage.md §8.3), and what a Load
	// listed follows under headings of its own, on the Dress page then Recently Saved and
	// Variations, the same row under two headings ticked alike (§8.4, §8.5, §8.6); on the Edit page
	// the edited outfit's heading comes first (docs/wardrobe-edit.md §3.2). Each heading folds, its
	// rows' ticks staying as they are (IsFolded). A click on a label sorts by its column, a second
	// one reverses the order (both pages share the order). Each tick goes to onPieceToggled (the
	// live preview) in its own SKSE task, queued in click order; so does each change of Reset on the
	// worn outfit's heading (ResetTicks) and of Equip All on a loaded outfit's (WearRows), the Dress
	// page's, which count as toggles.
	// Contract: a piece that is not listed is never ticked: on the Dress page a piece nobody carries
	// is ticked only on a row a Load, Recently Saved or Variations listed, which stays listed until
	// the window leaves the target, its outfit or chest is gone (SetOutfits then unticks it) or
	// Clear empties Recently Saved (ClearRecent unticks it), Variations keeping a row ticked on it
	// that no other heading lists as it is made again (RebuildVariations); the Edit page lists every
	// edited piece it opened with under the outfit's heading, which keeps its pieces as the page
	// opened, and what its Load listed until the page is left.
	bool DrawPieceRows(State& a_state, const PieceList& a_list, bool a_eachPiece)
	{
		bool              anyToggled = false;
		const auto&       onToggled = a_state.request.onPieceToggled;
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
		const auto                           sections = ListSections(a_state, a_list);
		const auto                           reset = ResetTicks(a_state, a_list);
		bool                                 resetClicked = false;
		bool                                 clearRecent = false;  // Recently Saved's Clear clicked
		std::optional<std::vector<PieceRow>> wear;                 // the rows of the Wear clicked
		PushListRowSpacing();                                      // popped before EndList, so the gap below the list is the normal one
		if (Theme::BeginList("pieces", PieceListHeight(a_state, a_list, sections))) {
			for (const auto& section : sections) {
				// Its own ID scope, as a row may be listed under two headings.
				const auto source = section.source >= 0 ? std::optional{ static_cast<std::size_t>(section.source) } : std::nullopt;
				ImGui::PushID(section.recent ? -1 : section.variations ? -2 :
												source                 ? static_cast<int>(kPieceGroupCount + *source) :
																		 static_cast<int>(GroupIndex(section.group)));
				const bool  folded = IsFolded(a_state, a_list, section);
				HeadingFold fold{ .open = !folded };
				if (section.recent) {
					clearRecent = DrawRecentHeading(a_state, &fold) || clearRecent;
				} else if (section.variations) {
					DrawVariationsHeading(&fold);
				} else if (source) {
					if (a_state.scrollToSource == source) {
						ImGui::SetScrollHereY(0.0f);
					}
					const auto& shown = ListSources(a_state, a_list)[*source];
					auto        sourceWear = a_list.edit ? std::nullopt : WearRows(a_state, shown);
					if (DrawSourceHeading(a_state, shown, sourceWear.has_value(), a_list.edit, &fold)) {
						wear = std::move(sourceWear);
					}
				} else {
					resetClicked = DrawGroupHeading(a_state, section.group, reset.has_value(), &fold) || resetClicked;
				}
				if (fold.clicked) {
					QueueMenuSound(kFocusSound);
					ToggleFold(a_state, a_list, section);
				}
				if (!fold.open) {
					ImGui::PopID();
					continue;
				}
				for (const auto& row : section.rows) {
					ImGui::PushID(static_cast<int>(row.piece));
					ImGui::PushID(row.item);
					std::optional<bool> toggledOn;
					if (DrawPieceRow(a_state, a_list, section, row, columnX, toggledOn)) {
						QueueMenuSound(kFocusSound);
						anyToggled = true;
						// A tick here keeps Variations as it is, so the user can try its rows in turn.
						a_state.variations.picked = a_state.variations.picked || section.variations;
						if (toggledOn && onToggled && a_eachPiece) {
							SKSE::GetTaskInterface()->AddTask([onToggled, i = row.piece, ticked = *toggledOn] { onToggled(i, ticked); });
						}
					}
					ImGui::PopID();
					ImGui::PopID();
				}
				ImGui::PopID();
			}
		}
		ImGui::PopStyleVar();
		Theme::EndList();
		a_state.scrollToSource.reset();
		if (resetClicked && reset) {
			wear = std::vector<PieceRow>{};
			for (const auto piece : *reset) {
				wear->push_back({ .piece = piece, .item = DefaultItemOf(a_state.request.pieces[piece]) });
			}
		}
		if (wear) {
			QueueMenuSound(kFocusSound);
			ResetTicksTo(a_state, a_list, *wear);
			anyToggled = true;
		}
		if (clearRecent) {
			QueueMenuSound(kFocusSound);
			ClearRecent(a_state);
		}
		return anyToggled;
	}

	// A link of the count line, greyed with `a_reason` (shown on hover or keyboard focus), else
	// with `a_tip` on hover. Returns true when clicked.
	bool DrawCountLink(const State& a_state, const char* a_name, const char* a_reason, const char* a_tip, Theme::HeadingIcon a_icon, Theme::LinkLine a_line,
		const char* a_label)
	{
		BeginItemDisabled(a_state, a_reason != nullptr);
		const bool clicked = Theme::LabelLink(a_label ? a_label : static_cast<const char*>(kAddFrom), a_line, a_icon, a_name);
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

	// Clear Group Outfits at the right end of the Live Preview line, in Restore Outfit's place
	// while a group is the target (Request::onClearGroup): greyed while none of its rows holds an
	// outfit. Returns true when it is clicked.
	// Contract: right after DrawPreviewToggle, on its line.
	bool DrawClearGroupLink(const State& a_state)
	{
		if (!a_state.request.groupTarget || !a_state.request.onClearGroup) {
			return false;
		}
		const bool none = std::ranges::none_of(a_state.request.assigned, [](const CaptureWindow::RowAssignment& a_row) { return !a_row.row.outfits.empty(); });
		ImGui::BeginDisabled(none);
		const bool clear = Theme::LineLink(Strings::Get(Text::kClearGroupOutfits));
		ImGui::EndDisabled();
		return clear;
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
	void DrawPreviewToggle(State& a_state, const PieceList& a_list, std::vector<std::size_t> (*a_shown)(const State&), bool a_underTick)
	{
		// Pixels at 1080p. Vanilla's and Nordic's box is smaller than the button's height it is
		// centred in, so two ticks in a row already have room between their boxes.
		constexpr float kSquarePull = 4.0f;

		const auto& note = a_state.request.previewNote;
		const bool  available = note.empty() && a_state.request.onPreviewOn && a_state.request.onPreviewOff;
		bool        on = a_state.previewOn && a_state.request.inViewName.empty();  // a far target's preview is DrawInViewToggle's
		ImGui::BeginDisabled(!available || a_state.previewBusy);
		Theme::SectionGap();  // a field of its own, with no label
		if (a_underTick && Theme::AppliedSkin() != Theme::Skin::kModern) {
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - kSquarePull * Theme::Scale());
		}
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

	// `a_pieces` less the pieces of the layer they wear: what Update takes as their outfit.
	std::vector<std::size_t> WithoutLayer(const State& a_state, std::vector<std::size_t> a_pieces)
	{
		const auto& layer = WornLayerPieces(a_state);
		std::erase_if(a_pieces, [&layer](std::size_t a_piece) { return std::ranges::binary_search(layer, a_piece); });
		return a_pieces;
	}

	// The ticks less the pieces of the layer they wear, ascending, with the items of the outfit
	// they wear that Livery keeps off them (Piece::keptOff) and no ticked item has the slot of
	// (OutfitRows::WithKeptOff): the Dress page's Update keeps those in the outfit.
	std::vector<std::size_t> BaseTicks(const State& a_state)
	{
		auto        ticked = TickedPieces(a_state);
		const auto& pieces = a_state.request.pieces;
		const int   worn = WornOutfitIndex(a_state);
		if (worn >= 0) {
			std::vector<std::size_t> keptOff;
			for (const auto piece : OutfitAt(a_state, worn).pieces) {
				if (pieces[piece].keptOff && !a_state.pieceTicked[piece]) {
					keptOff.push_back(piece);
				}
			}
			if (!keptOff.empty()) {
				ticked = OutfitRows::WithKeptOff(std::move(ticked), keptOff, [&pieces](std::size_t a_piece) { return pieces[a_piece].slots; });
				std::ranges::sort(ticked);
			}
		}
		return WithoutLayer(a_state, std::move(ticked));
	}

	constexpr Strings::Ref kSaveToWardrobe{ Text::kSaveToWardrobe };

	// The widest button row of the Capture page, Update with an outfit's icon after it
	// (DrawCaptureButtons), which sets the page's least width, whatever the font or screen.
	float CaptureButtonsWidth()
	{
		static const Theme::RowIcon kAnyIcon{ .key = OutfitIcons::kDefaultKey };  // every outfit icon takes the same room
		return ButtonRowWidth({ { Strings::Get(Text::kUpdate), &kAnyIcon }, { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe } });
	}

	enum class CaptureAction
	{
		kNone,
		kLoadPage,
		kSavePage,
		kUpdate,
		kRestore,
		kClearGroup,
		kExit
	};

	// Whether the ticks less the layer's are the items of the outfit they wear (`a_worn`, its
	// index): an Update then changes only which real items the outfit names.
	bool UpdatesItemsOnly(const State& a_state, int a_worn)
	{
		return a_worn >= 0 && BaseTicks(a_state) == OutfitAt(a_state, a_worn).pieces;
	}

	// Why the Dress page's Update is greyed, or nullptr: no library outfit worn, no item ticked but
	// the layer's, an item no outfit may hold (NpcOnlyProblem, its text in `a_problem`), or the
	// ticks less the layer's are the outfit's items already, none on an item the user chose anew
	// for it (StorageRules::ItemChange::kPlayerChosen). An unenchanted item in a designated one's
	// place alone offers no Update, as it may be only that item's substitute.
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
		const auto& outfit = OutfitAt(a_state, worn);
		const bool  changed = ticked != outfit.pieces ||
		                      std::ranges::any_of(ticked, [&](std::size_t a_piece) { return ItemChangeOf(a_state, outfit, a_piece) == StorageRules::ItemChange::kPlayerChosen; });
		return ReasonIf(!changed, Strings::Get(Text::kNoChanges));
	}

	// The icon after the Dress page's Update: that of the library outfit they wear, none while
	// they wear no library outfit.
	std::optional<Theme::RowIcon> UpdateIcon(const State& a_state)
	{
		const int worn = WornOutfitIndex(a_state);
		return worn < 0 ? std::nullopt : std::optional(RowIconOf(OutfitAt(a_state, worn)));
	}

	// The Dress page's Update, for a target the ticks dress (Request::onDressTicks) or a group,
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

	// Update (DrawUpdateButton) and Save to Wardrobe... centred below a gap; Save to Wardrobe...
	// acts on the ticked pieces, so it needs at least one. Update shows where the ticks dress the
	// actor (Request::onDressTicks) and on a group, whose preview shows the outfit it updates
	// (docs/realtime-dress.md): not in a Save only window. Escape closes the window, as every
	// page's does. `a_load`: Add from Wardrobe... or Add from Chest... was clicked under the list.
	// `a_restore`: DrawRestoreLink was clicked. `a_clearGroup`: DrawClearGroupLink was clicked.
	CaptureAction DrawCaptureButtons(const State& a_state, bool a_load, bool a_restore, bool a_clearGroup)
	{
		const bool  updates = !a_state.request.saveOnly && (a_state.request.onDressTicks || a_state.request.groupTarget) && a_state.request.onUpdateWorn;
		const auto  updateIcon = updates ? UpdateIcon(a_state) : std::nullopt;
		const auto* afterUpdate = updateIcon ? &*updateIcon : nullptr;
		if (updates) {
			BeginButtonRow({ { Strings::Get(Text::kUpdate), afterUpdate }, { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe } });
		} else {
			BeginButtonRow({ { kSaveToWardrobe, Theme::HeadingIcon::kWardrobe } });
		}
		const char* noPiece = ReasonIf(CountTickedPieces(a_state) == 0, kNeedPiece);
		bool        update = false;
		if (updates) {
			update = DrawUpdateButton(a_state, afterUpdate);
			ImGui::SameLine();
		}
		const bool save = ReasonButton(kSaveToWardrobe, noPiece, Strings::Get(Text::kSaveToWardrobeTooltip), Theme::HeadingIcon::kWardrobe);
		// While a popup is open, Escape is its own Cancel.
		const bool exitPressed = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);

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
		if (update) {
			return CaptureAction::kUpdate;
		}
		if (a_restore) {
			return CaptureAction::kRestore;
		}
		if (a_clearGroup) {
			return CaptureAction::kClearGroup;
		}
		return exitPressed ? CaptureAction::kExit : CaptureAction::kNone;
	}

	// Hands the Update to onUpdateWorn after its popup (DrawUpdateWornPopup; none for an update of
	// items alone, which the Designated items popup asks about, StartUpdateWorn): the worn library
	// outfit takes the ticks less the layer's, past the Missing items popup when it has pieces
	// that are not loaded (State::removeMissing),
	// then the actor is dressed in the ticks (a group's preview follows the outfit as written);
	// until SetOutfits or SetError the page is greyed.
	void RequestUpdateWorn(State& a_state)
	{
		const int worn = WornOutfitIndex(a_state);
		if (AsksDesignations(a_state, worn, BaseTicks(a_state), { .updateWorn = true, .itemsOnly = UpdatesItemsOnly(a_state, worn) })) {
			return;  // handed over once the popup is answered (DrawDesignationPopup)
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		const bool removeMissing = std::exchange(a_state.removeMissing, false);
		auto       redesignate = std::exchange(a_state.redesignate, std::nullopt).value_or(std::vector<std::uint32_t>{});
		auto       ticks = DressTicksOf(a_state, TickedPieces(a_state));
		SKSE::GetTaskInterface()->AddTask([onUpdate = a_state.request.onUpdateWorn, outfit = a_state.request.wornOutfit, outfitPieces = BaseTicks(a_state), ticks = std::move(ticks),
											  removeMissing, redesignate = std::move(redesignate)] { onUpdate(outfit, outfitPieces, ticks, removeMissing, redesignate); });
	}

	// Update was pressed: opens its popup, or for an update of items alone, whose Removed and
	// Added would be empty, goes on to the Missing items popup and the Designated items popup.
	// Contract: such an update is offered only with an item that popup asks about (UpdateReason),
	// so nothing is written before the user's Update on it.
	void StartUpdateWorn(State& a_state)
	{
		const int worn = WornOutfitIndex(a_state);
		if (!UpdatesItemsOnly(a_state, worn)) {
			ImGui::OpenPopup(kUpdateWornPopup);
		} else if (!OpenMissingItems(a_state, worn)) {
			RequestUpdateWorn(a_state);
		}
	}

	void RequestRestore(State& a_state)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		auto onRestore = a_state.request.onRestore;
		SKSE::GetTaskInterface()->AddTask([onRestore, previewOn = a_state.previewOn] { onRestore(previewOn); });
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

	void RequestClearGroup(State& a_state, std::string a_key)
	{
		a_state.status = Status::kSaving;
		a_state.error.clear();
		SKSE::GetTaskInterface()->AddTask([onClear = a_state.request.onClearGroup, key = std::move(a_key)] { onClear(key); });
	}

	bool DrawClearGroupPopup(const std::string& a_name, std::string_view a_color)
	{
		if (!BeginModal(kClearGroupPopup)) {
			return false;
		}
		RunLine(Text::kClearOutfitsOf, { GroupRun(a_name, a_color) });
		ImGui::TextUnformatted(Strings::Get(Text::kClearEveryOutfit));
		ImGui::TextUnformatted(Strings::Get(Text::kClearMembersGoBack));
		const char* clearLabel = Strings::Get(Text::kClear);
		const char* cancelLabel = Strings::Get(Text::kCancel);
		BeginButtonRow({ clearLabel, cancelLabel });
		const bool clear = Theme::Button(clearLabel);
		ImGui::SameLine();
		const bool cancel = Theme::Button(cancelLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (clear || cancel) {
			QueueMenuSound(clear ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return clear;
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

	// The alert's change list: `a_pieces` under the heading `a_heading`, each after its icon as
	// the Dress page shows it, named as `a_outfit` designates its item (DesignatedName), else with
	// 0 as the item ticked for it; nothing for none.
	void DrawChangedPieces(const State& a_state, Text a_heading, const std::vector<std::size_t>& a_pieces, std::uint32_t a_outfit = 0)
	{
		if (a_pieces.empty()) {
			return;
		}
		Theme::LabelText(Strings::Get(a_heading), false);
		for (const auto index : a_pieces) {
			const auto& piece = a_state.request.pieces[index];
			const auto& name = a_outfit != 0 ? DesignatedName(a_state, a_outfit, index) : ItemName(piece, ChosenItem(a_state, index));
			Theme::IconText(name.c_str(), { piece.icon, piece.iconColor });
		}
	}

	// What the alert would discard (UnappliedTicks): the pieces unticked since the ticks were
	// shown under Removed, those ticked since under Added.
	void DrawTickChanges(const State& a_state)
	{
		const auto changes = UnappliedTicks(a_state);
		DrawChangedPieces(a_state, Text::kChangesRemoved, changes.removed);
		DrawChangedPieces(a_state, Text::kChangesAdded, changes.added);
	}

	// A line of text `a_text` with outfit `a_outfit` in it, its icon in the outfit's own colour
	// (as the Update button draws it) and its name in the palette's emphasis, as a line's names
	// are (OutfitRun).
	void DrawOutfitLine(Strings::Text a_text, const CaptureWindow::ExistingOutfit& a_outfit)
	{
		const auto emphasis = Settings::Palette().emphasis;                                                                        // 0xRRGGBBAA
		const auto shade = [emphasis](int a_shift) { return static_cast<float>((emphasis >> a_shift) & 0xFF) / 255.0f * 0.85f; };  // at 0.85, as RunText draws a name
		bool       first = true;
		for (const auto& piece : Strings::Pieces(a_text)) {
			if (!first) {
				ImGui::SameLine(0.0f, 0.0f);
			}
			first = false;
			if (piece.value < 0) {
				ImGui::TextUnformatted(piece.words);
				continue;
			}
			ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(shade(24), shade(16), shade(8), 1.0f));
			Theme::IconText(a_outfit.name.c_str(), RowIconOf(a_outfit));
			ImGui::PopStyleColor();
		}
	}

	// The Dress page's Update popup (kUpdateWornPopup): `Update X?`, X the outfit they wear, over
	// the items the update takes out of it (`Removed`: its loaded items not ticked) and those it
	// adds (`Added`: the ticks less the layer's that it does not hold), then Update / Cancel
	// (Escape). Returns true on Update; the caller goes on to the Missing items popup and the write.
	bool DrawUpdateWornPopup(const State& a_state)
	{
		if (!BeginModal(kUpdateWornPopup)) {
			return false;
		}
		const int worn = WornOutfitIndex(a_state);
		if (worn < 0) {
			ImGui::CloseCurrentPopup();  // the outfit left the library under the popup
			ImGui::EndPopup();
			return false;
		}
		const auto&              outfit = OutfitAt(a_state, worn);
		const auto               ticks = BaseTicks(a_state);  // ascending, as ExistingOutfit::pieces
		std::vector<std::size_t> removed;
		std::vector<std::size_t> added;
		std::ranges::set_difference(outfit.pieces, ticks, std::back_inserter(removed));
		std::ranges::set_difference(ticks, outfit.pieces, std::back_inserter(added));
		DrawOutfitLine(Text::kUpdateWornQuestion, outfit);
		DrawChangedPieces(a_state, Text::kChangesRemoved, removed, outfit.id);
		DrawChangedPieces(a_state, Text::kChangesAdded, added);
		DrawStoreNote(a_state, StoringPieces(a_state, worn, ticks), true);
		DrawGiveNote(a_state, ticks, true);
		const char* updateLabel = Strings::Get(Text::kUpdate);
		const char* cancelLabel = Strings::Get(Text::kCancel);
		BeginButtonRow({ updateLabel, cancelLabel });
		const bool update = Theme::Button(updateLabel);
		ImGui::SameLine();
		const bool cancel = Theme::Button(cancelLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (update || cancel) {
			QueueMenuSound(update ? kOkSound : kCancelSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return update;
	}

	// The Dress page's alert on a group target, as RequestLeave opens it: `Discard your
	// changes?` as its title, on a group how to give them to it, its changes (DrawTickChanges),
	// then Discard Changes and Back. Back and Escape forget the leave; the page goes on Discard
	// Changes.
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
		const char* leaveLabel = Strings::Get(Text::kDiscardChanges);
		const char* backLabel = Strings::Get(Text::kBack);
		Theme::PopupTitle(Strings::Get(Text::kDiscardYourChanges));
		if (a_state.request.groupTarget) {
			// The ticks dress nobody on a group (docs/realtime-dress.md): the pages that give it
			// an outfit, each after its tab's icon.
			RunLine(Text::kDiscardGroupTarget, { GroupRun(a_state.request.actorName, a_state.request.groupColor) });
			RunLine(Text::kDiscardGroupHowTo, { Theme::SubtitleRun{ .text = Strings::Get(Text::kPageWardrobe), .icon = Theme::HeadingIcon::kWardrobe },
												  Theme::SubtitleRun{ .text = Strings::Get(Text::kPageSituations), .icon = Theme::HeadingIcon::kStar } });
		}
		DrawTickChanges(a_state);
		BeginButtonRow({ leaveLabel, backLabel });
		const bool leave = Theme::Button(leaveLabel);
		ImGui::SameLine();
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = LeaveChoice::kNone;
		if (leave) {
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

	enum class GiveChoice
	{
		kNone,
		kGive,
		kDiscard,
		kBack
	};

	// The Dress page's alert on an NPC who is not the player's follower, as RequestLeave opens it
	// (LeaveGifts): `Give items to X?`, that the items listed move from the player's inventory to
	// them and may not come back; then Give, Discard Changes and Back. Back and Escape forget the
	// leave; the page goes on the other two. A save that dresses them gives the items too: nothing
	// of theirs is kept in the Wardrobe (docs/wardrobe-storage.md §4.1).
	GiveChoice DrawGivePopup(State& a_state)
	{
		if (!BeginModal(kGivePopup)) {
			return GiveChoice::kNone;
		}
		if (!a_state.leave) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return GiveChoice::kNone;
		}
		const Theme::SubtitleRun npc{ .text = a_state.request.actorName.c_str(), .isName = true };
		RunLine(Text::kGiveItemsQuestion, { npc });
		RunLine(Text::kGiveItemsBody, { npc });
		const auto gifts = LeaveGifts(a_state);
		for (const auto index : gifts) {
			const auto& piece = a_state.request.pieces[index];
			const auto* item = ChosenItem(a_state, index);
			Theme::IconText(item ? item->name.c_str() : piece.name.c_str(), { piece.icon, piece.iconColor });
		}
		RunLine(Text::kGiveItemsNotFollower, { npc });
		const char* giveLabel = Strings::Get(Text::kGive);
		const char* discardLabel = Strings::Get(Text::kDiscardChanges);
		const char* backLabel = Strings::Get(Text::kBack);
		BeginButtonRow({ giveLabel, discardLabel, backLabel });
		const bool give = Theme::Button(giveLabel);
		ImGui::SameLine();
		const bool discard = Theme::Button(discardLabel);
		ImGui::SameLine();
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		auto choice = GiveChoice::kNone;
		if (give) {
			choice = GiveChoice::kGive;
		} else if (discard) {
			choice = GiveChoice::kDiscard;
		} else if (back) {
			choice = GiveChoice::kBack;
			a_state.leave.reset();
		}
		if (choice != GiveChoice::kNone) {
			QueueMenuSound(choice == GiveChoice::kBack ? kCancelSound : kOkSound);
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
		return choice;
	}

	// Ticks piece `a_piece` of list `a_list` on item row `a_item`, as a click on that row does
	// (DrawPieceRow, DrawPieceRows): the ticked pieces sharing a body slot with it unticked, then a
	// change of its tick to onPieceToggled (the live preview).
	void TickItemRow(State& a_state, const PieceList& a_list, std::size_t a_piece, int a_item)
	{
		const bool wasTicked = a_list.ticked[a_piece];
		a_list.ticked[a_piece] = true;
		a_state.pieceItem[a_piece] = a_item;
		UntickSharingSlots(a_state, a_list, a_piece);
		if (const auto& onToggled = a_state.request.onPieceToggled; !wasTicked && onToggled) {
			SKSE::GetTaskInterface()->AddTask([onToggled, a_piece] { onToggled(a_piece, true); });
		}
	}

	// The row of `a_piece` that `a_ask` names, as its items are now (LentAsk); -1 when it is gone or
	// may no longer be taken.
	int LentAskRow(const CaptureWindow::Piece& a_piece, const LentAsk& a_ask)
	{
		const auto found = std::ranges::find_if(a_piece.items, [&a_ask](const CaptureWindow::PieceItem& a_item) {
			return a_item.lentTo == a_ask.lentTo && a_item.unavailable.empty() && StorageRules::SameItem(a_item.item, a_ask.item);
		});
		return found != a_piece.items.end() ? static_cast<int>(found - a_piece.items.begin()) : -1;
	}

	// The word before a tick takes an item from an NPC it is on loan to (State::lentAsk,
	// docs/wardrobe-storage.md §8.3): the one line `Take <item> from X?`, the item after its icon,
	// then Take and Back (Escape). Take ticks the item; Back changes nothing.
	void DrawTakeLentPopup(State& a_state)
	{
		if (!BeginModal(kTakeLentPopup)) {
			return;
		}
		const auto  ask = a_state.lentAsk;
		const auto& pieces = a_state.request.pieces;
		const auto* piece = ask && ask->piece < pieces.size() ? &pieces[ask->piece] : nullptr;
		const int   row = piece ? LentAskRow(*piece, *ask) : -1;
		if (row < 0) {
			a_state.lentAsk.reset();
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return;
		}
		const auto& item = piece->items[static_cast<std::size_t>(row)];
		RunLine(Text::kTakeItemFrom, { ItemRun(*piece, item.name), Theme::SubtitleRun{ .text = item.lentToName.c_str(), .isName = true } });
		const char* takeLabel = Strings::Get(Text::kTakeFromNpc);
		const char* backLabel = Strings::Get(Text::kBack);
		BeginButtonRow({ takeLabel, backLabel });
		const bool take = Theme::Button(takeLabel);
		ImGui::SameLine();
		const bool back = Theme::Button(backLabel) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
		EndButtonRow();
		if (take || back) {
			QueueMenuSound(take ? kOkSound : kCancelSound);
			if (take) {
				TickItemRow(a_state, InventoryPieces(a_state), ask->piece, row);
				a_state.variations.picked = a_state.variations.picked || ask->variation;
			}
			a_state.lentAsk.reset();
			ImGui::CloseCurrentPopup();
		}
		ImGui::EndPopup();
	}

	void DrawCapturePage(State& a_state)
	{
		if (std::exchange(a_state.openLeave, false)) {
			// A group's ticks dress nobody: its alert; an NPC's would give the player's items.
			ImGui::OpenPopup(a_state.request.groupTarget ? kApplyChangesPopup : kGivePopup);
		}
		if (std::exchange(a_state.openLentAsk, false)) {
			ImGui::OpenPopup(kTakeLentPopup);
		}
		RefreshVariations(a_state);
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
		const bool clearGroup = DrawClearGroupLink(a_state);  // a group has no Restore
		DrawInViewToggle(a_state, list);
		const auto action = DrawCaptureButtons(a_state, links.wardrobe || links.chest, restore, clearGroup);
		EndButtonRow();
		ImGui::EndDisabled();

		if (DrawUpdateWornPopup(a_state) && !OpenMissingItems(a_state, WornOutfitIndex(a_state))) {
			RequestUpdateWorn(a_state);
		}
		if (DrawMissingItemsPopup(a_state, WornOutfitIndex(a_state)) == MissingChoice::kGoOn) {
			RequestUpdateWorn(a_state);  // opened by the Update popup or StartUpdateWorn
		}
		if (DrawDesignationPopup(a_state)) {
			RequestUpdateWorn(a_state);  // opened by RequestUpdateWorn, which no longer asks
		}
		if (DrawRestorePopup(a_state)) {
			RequestRestore(a_state);
		}
		if (DrawClearGroupPopup(a_state.request.actorName, a_state.request.groupColor)) {
			RequestClearGroup(a_state, a_state.request.targetGroup);
		}
		if (DrawApplyChangesPopup(a_state) == LeaveChoice::kDiscard) {
			Leave(a_state, *std::exchange(a_state.leave, std::nullopt));
		}
		switch (DrawGivePopup(a_state)) {
		case GiveChoice::kDiscard:
			// None of the ticks goes on: they are handed over as shown last before the close or
			// the switch is queued, so the game drops them first.
			TicksBackToApplied(a_state);
			HandOverTicks(a_state);
			[[fallthrough]];
		case GiveChoice::kGive:
			Leave(a_state, *std::exchange(a_state.leave, std::nullopt));
			break;
		case GiveChoice::kNone:
		case GiveChoice::kBack:
			break;
		}
		DrawTakeLentPopup(a_state);

		switch (action) {
		case CaptureAction::kLoadPage:
			QueueMenuSound(kOkSound);
			a_state.previewedOutfit = -1;
			a_state.previewedChest = -1;
			a_state.loadStored = false;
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
		case CaptureAction::kUpdate:
			QueueMenuSound(kOkSound);
			StartUpdateWorn(a_state);
			break;
		case CaptureAction::kRestore:
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kRestorePopup);
			break;
		case CaptureAction::kClearGroup:
			QueueMenuSound(kOkSound);
			ImGui::OpenPopup(kClearGroupPopup);
			break;
		case CaptureAction::kExit:
			RequestLeave(a_state, { .exit = true });
			break;
		case CaptureAction::kNone:
			break;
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
	// save (an Update of the outfit they wear with PiecesToWrite's), which leaves the Dress
	// page's ticks as they are.
	std::vector<std::size_t> SavePieces(const State& a_state)
	{
		auto pieces = a_state.saveShown;
		std::erase_if(pieces, [&a_state](std::size_t a_piece) { return !a_state.saveTicked[a_piece]; });
		return pieces;
	}

	// The blank line between the Save page's ticks and the Apply Now tick under them, one line of
	// text tall; none in a Save only window, which has no such tick (DrawApplyNowTick).
	float ApplyNowGap(const State& a_state)
	{
		return a_state.request.saveOnly ? 0.0f : ImGui::GetTextLineHeight();
	}

	// Under its count line, the pieces the Save page lists, in the Dress page's order, a tick row
	// each with the Dress page's icon; one no real item fills is faded as there, and a ticked
	// Piece::npcOnly one, which greys Create and Update (NpcOnlyProblem), is in the error colour.
	// A tick changes only what Create and Update save (SavePieces): never the preview or the
	// Dress page's ticks. The list leaves room for the blank line under it (ApplyNowGap).
	void DrawSaveTicks(State& a_state)
	{
		const auto& shown = a_state.saveShown;
		Theme::CountText(Strings::Format(Text::kItemsSelected, SavePieces(a_state).size(), shown.size()).c_str());
		PushListRowSpacing();  // as the outfit list beside it
		const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y;
		if (Theme::BeginList("savePieces", ListHeight(shown.size(), rowHeight, ApplyNowGap(a_state)))) {
			const float columnX[] = { Theme::RowIconRoom() };
			for (const auto index : a_state.pieceOrder) {
				if (!std::ranges::binary_search(shown, index)) {
					continue;
				}
				const auto& piece = a_state.request.pieces[index];
				const auto* chosen = ChosenItem(a_state, index);  // the real item the Dress page ticked (docs/wardrobe-storage.md §8.3)
				const auto* item = chosen && !CopyOfHeld(*chosen) ? chosen : nullptr;  // a copy's row saves the armor alone
				const bool  faded = !item && FadesNotCarried(a_state, index);
				if (faded) {
					ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * kNotCarriedAlpha);
				}
				ImGui::PushID(static_cast<int>(index));
				const bool refused = piece.npcOnly && a_state.saveTicked[index];
				if (refused) {
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::ErrorColor());
				}
				const char* cells[] = { item ? item->name.c_str() : piece.name.c_str() };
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

	// A name field (an outfit's, a chest's, the New situation popup's): hovered while
	// not being typed in, it says `a_hint`. Returns true when the user pressed Enter with a name
	// typed that `a_problem` does not refuse. The empty field shows kNeedName. `a_problem`, why
	// the name typed cannot be taken (a name another has, checked by the caller as it is typed),
	// turns it red with the message under it; a failed save turns it red with the message on
	// hover instead, until the name is edited. With `a_icon` or `a_customIcon`, its icon field comes first on the
	// line: with `a_iconClicked` (the Wardrobe page, the Create tab, a collection's colour) it says `a_iconTip` on
	// hover and `*a_iconClicked` says whether it was clicked; without (the Update tab, which
	// keeps the outfit's icon) it only shows the icon. The field has no label.
	bool DrawNameField(State& a_state, std::array<char, kNameCapacity>& a_name, const OutfitIcons::Icon* a_icon, bool* a_iconClicked, const char* a_hint, bool a_layer,
		std::string_view a_problem, const char* a_iconTip, bool a_plainIcon, const Theme::RowIcon* a_customIcon, bool* a_edited, bool* a_active)
	{
		const bool hasIcon = a_customIcon != nullptr || a_icon != nullptr;
		Theme::SectionGap();  // a field with no label
		if (hasIcon) {
			Theme::RowIcon icon;
			if (a_customIcon) {
				icon = *a_customIcon;
			} else if (a_plainIcon) {
				icon = FolderRowIcon(a_icon->key);
			} else {
				icon = RowIconOf(*a_icon, a_layer);
			}
			if (a_iconClicked) {
				icon.tooltip = nullptr;  // a field that opens Choose icon keeps its own tooltip
			}
			const bool clicked = Theme::IconField("##outfitIcon", icon, a_iconClicked != nullptr);
			if (a_iconClicked) {
				if (a_iconTip && ImGui::IsItemHovered()) {
					Theme::Tooltip(a_iconTip);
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
		if (a_edited) {
			*a_edited = ImGui::IsItemEdited();
		}
		if (a_active) {
			*a_active = ImGui::IsItemActive();
		}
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
	// on, and the window may dress the target, as all but a Save only window may
	// (docs/target-switching.md §7).
	bool CreateApplies(const State& a_state)
	{
		return !a_state.updateTab && !a_state.request.saveOnly && a_state.createApplyNow;
	}

	// Whether the Update tab's outfit is one the window shows them wearing now, as the base or the
	// layer (on a group, the preview's): its update dresses them in it as updated, Apply Now or not.
	bool UpdatesWornOutfit(const State& a_state)
	{
		if (!a_state.updateTab || a_state.chosenOutfit < 0) {
			return false;
		}
		const auto id = OutfitAt(a_state, a_state.chosenOutfit).id;
		return id == a_state.request.wornOutfit || id == a_state.request.wornLayer;
	}

	// Whether Update also gives the outfit a row, as Create and Apply gives a new one: the Update
	// tab's Apply Now tick is on for an outfit they do not wear, in a window that may dress the
	// target (CreateApplies).
	bool UpdateApplies(const State& a_state)
	{
		return a_state.updateTab && a_state.chosenOutfit >= 0 && !a_state.request.saveOnly && a_state.updateApplyNow && !UpdatesWornOutfit(a_state);
	}

	// The pieces the save writes, ascending: the ticked ones (SavePieces), and for an update of
	// what they wear (UpdatesWornOutfit) its items Livery keeps off them (Piece::keptOff), as the
	// Dress page's Update (BaseTicks), unless a ticked one has the slot (OutfitRows::WithKeptOff).
	// Contract: one the page lists (State::saveShown) is the user's to untick, and is never added;
	// whether a save has anything to write is read from SavePieces (DrawSaveButtons), so none
	// writes an item the page does not list alone.
	std::vector<std::size_t> PiecesToWrite(const State& a_state)
	{
		auto written = SavePieces(a_state);
		if (!UpdatesWornOutfit(a_state)) {
			return written;
		}
		const auto&              pieces = a_state.request.pieces;
		std::vector<std::size_t> keptOff;
		for (const auto piece : OutfitAt(a_state, a_state.chosenOutfit).pieces) {
			if (pieces[piece].keptOff && !std::ranges::binary_search(a_state.saveShown, piece)) {
				keptOff.push_back(piece);
			}
		}
		if (!keptOff.empty()) {
			written = OutfitRows::WithKeptOff(std::move(written), keptOff, [&pieces](std::size_t a_piece) { return pieces[a_piece].slots; });
			std::ranges::sort(written);
		}
		return written;
	}

	// The Apply Now tick under the tab's items, a blank line over it (ApplyNowGap), with its "(?)",
	// none in a Save only window (CreateApplies, UpdateApplies). On the Update tab it is greyed
	// while no outfit is chosen, and ticked and greyed for one they wear (UpdatesWornOutfit),
	// which its "(?)" explains.
	void DrawApplyNowTick(State& a_state)
	{
		if (a_state.request.saveOnly) {
			return;
		}
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + ApplyNowGap(a_state));
		const bool update = a_state.updateTab;
		const bool worn = UpdatesWornOutfit(a_state);
		bool&      tick = update ? a_state.updateApplyNow : a_state.createApplyNow;
		bool       on = worn || tick;
		ImGui::BeginDisabled(worn || (update && a_state.chosenOutfit < 0));
		// On a group it gives a row and dresses nobody, so it keeps Apply.
		if (Theme::Checkbox(Strings::Get(a_state.request.groupTarget ? Text::kApplyNow : Text::kWearNow), &on)) {
			QueueMenuSound(kFocusSound);
			tick = on;
		}
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::TextDisabled("(?)");
		const bool helpHovered = ImGui::IsItemHovered();
		if (FocusStandIn("##applyNowHelp") || helpHovered) {
			const bool group = a_state.request.groupTarget;
			DrawHelpTooltip(Strings::Get(!update ? (group ? Text::kApplyNowGroupHelp : Text::kApplyNowHelp) :
										 worn    ? Text::kApplyNowWornHelp :
										 group   ? Text::kApplyNowUpdateGroupHelp :
												   Text::kApplyNowUpdateHelp));
		}
	}

	// The Create tab's fields: the icon (CreateIcon) and name, as the Wardrobe page's, the Layer
	// ticks, then the Save page's ticks under their count line (DrawSaveTicks) and the Apply Now
	// tick.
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
		DrawPieceNames(a_state, a_outfit.pieces, a_outfit.id);
		ImGui::PopID();
	}

	// The Update tab's fields: the chosen outfit's icon, shown only, and the name (both greyed,
	// the icon the default one, while no outfit is chosen), then three columns: the wardrobe's
	// outfits with their search and Sort, the chosen outfit's pieces as the library has them,
	// and the Save page's ticks, whose ticked pieces replace them (DrawSaveTicks), over the Apply
	// Now tick.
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
			Theme::LabelText(Strings::Get(Text::kOutfitList));
			const auto controls = DrawBrowserControls(a_state, a_state.updateBrowser, true);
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
			DrawApplyNowTick(a_state);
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
			if (!a_state.quietSave) {
				ImGui::TextDisabled("%s", Strings::Get(Text::kSaving));
			}
			return SaveAction::kNone;
		}
		if (pressed && !reason) {
			return CreateApplies(a_state) ? SaveAction::kSaveAndApply : SaveAction::kSave;
		}
		return back ? SaveAction::kBack : SaveAction::kNone;
	}

	// The popup of Create with Apply Now on, opened when it asks first (ApplyAsksFirst): the Wardrobe page's
	// What the Update tab's save changes: the outfit's pieces replaced by those it writes
	// (PiecesToWrite), and its name by the tab's when that differs. Contract: the Update tab has
	// an outfit chosen.
	void DrawUpdateChangeLines(const State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.chosenOutfit);
		const auto  current = std::to_string(outfit.pieces.size());
		const auto  selected = std::to_string(PiecesToWrite(a_state).size());
		RunLine(Text::kReplaceItems, { OutfitRun(outfit), TextRun(current.c_str()), TextRun(selected.c_str()) });
		if (const auto name = Trimmed(a_state.updateName.data()); name != outfit.name) {
			RunLine(Text::kNewName, { OutfitRun(name, outfit.icon, outfit.layer) });
		}
	}

	// What the Save page's Apply popup is about (DrawSaveApplyPopup): the outfit Create makes
	// first (`Create A, then ...?`, A after the icon Create gives it), or the Update tab's outfit
	// with its changes saved first (`Save changes and ...?`, under it the lines of the Update
	// tab's confirm popup, which the popup stands in for).
	// Contract: on the Update tab an outfit is chosen.
	ApplySubject SaveApplySubject(const State& a_state)
	{
		const bool group = a_state.request.groupTarget;
		if (a_state.updateTab) {
			const auto& outfit = OutfitAt(a_state, a_state.chosenOutfit);
			return { .name = Trimmed(a_state.updateName.data()),
				.icon = outfit.icon,
				.id = outfit.id,
				.applyLabel = Strings::Get(group ? Text::kSaveAndApply : Text::kSaveAndWear),
				.saveFirst = ApplySubject::SaveFirst::kEdits,
				.drawSaveLines = &DrawUpdateChangeLines,
				.layer = outfit.layer };
		}
		return { .name = Trimmed(a_state.createName.data()),
			.icon = CreateIcon(a_state, SavePieces(a_state)),
			.applyLabel = Strings::Get(group ? Text::kCreateAndApply : Text::kCreateAndWear),
			.saveFirst = ApplySubject::SaveFirst::kCreate,
			.layer = a_state.createLayer };
	}

	// The popup of a save that applies (Create with Wear Now on, or Update with it on), opened when
	// it asks first (ApplyAsksFirst): the lines of the Wardrobe page's Apply popup for
	// SaveApplySubject, the tab's Wear Now tick (on a group Apply Now), then its apply label in
	// both of that popup's forms and Cancel. Unticked, the lines say the row stays as it is
	// (DrawKeptRowLines) and the button is Create (Save), which saves as Create with the tick off
	// or a confirmed Update does. The tick is the tab's own, so it stays as left after Cancel. Returns
	// nullopt while it is open or on Cancel, which saves nothing; else the row the save gives the
	// outfit, nullopt with the tick off.
	// Contract: the replaced outfit or items are named here before the apply label (CLAUDE.md §2.1);
	// the tick off gives no row.
	std::optional<std::optional<std::size_t>> DrawSaveApplyPopup(State& a_state)
	{
		if (!BeginModal(kCreateApplyPopup)) {
			return std::nullopt;
		}
		if (a_state.updateTab && a_state.chosenOutfit < 0) {
			ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
			return std::nullopt;
		}
		const auto subject = SaveApplySubject(a_state);
		bool&      wear = a_state.updateTab ? a_state.updateApplyNow : a_state.createApplyNow;
		if (wear) {
			DrawApplyLines(a_state, subject);
		} else {
			DrawKeptRowLines(a_state, subject);
		}
		Theme::SectionGap();
		// On a group it gives a row and dresses nobody, so it keeps Apply.
		if (Theme::Checkbox(Strings::Get(a_state.request.groupTarget ? Text::kApplyNow : Text::kWearNow), &wear)) {
			QueueMenuSound(kFocusSound);
		}
		const char*                               label = wear ? subject.applyLabel.c_str() : Strings::Get(a_state.updateTab ? Text::kSave : Text::kCreate);
		std::optional<std::optional<std::size_t>> answer;
		if (DrawApplyPopupButtons(label)) {
			const auto row = OfferedRow(a_state, subject.id, subject.layer).value_or(DirectApplyRow(a_state, subject.layer));
			answer.emplace(wear ? std::optional<std::size_t>(row) : std::nullopt);
		}
		ImGui::EndPopup();
		return answer;
	}

	// Update tab: returns true when the user confirmed replacing the outfit's pieces with
	// the ticked ones, and its name with the tab's. No row changes but with Apply Now
	// (UpdateApplies), the row then given as the Wardrobe page's Apply gives one that asks nothing.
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
		DrawUpdateChangeLines(a_state);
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

	// Hands the save to onSave; `a_applyRow` (Apply Now) is the row the outfit goes to and is
	// worn for, the saved pieces under Player's Inventory moving first. A save that applies it, or
	// updates the outfit they wear (UpdatesWornOutfit), dresses them in the Dress page's ticks
	// first (a group's rows take them: SaveRequest::groupTicks); any other gives the ticks back to
	// what they wear once it took (State::ticksBackAfterSave, docs/realtime-dress.md). An update
	// of an outfit with pieces that are not loaded was asked about first (State::removeMissing).
	// Contract: the onSave handler writes the library before it assigns anything, and a
	// refused or failed write assigns nothing (CLAUDE.md §2.1).
	void RequestSave(State& a_state, std::optional<std::size_t> a_applyRow)
	{
		const int updated = a_state.updateTab ? a_state.chosenOutfit : -1;  // the Update tab's outfit; a Create has no designations
		if (AsksDesignations(a_state, updated, PiecesToWrite(a_state), { .applyRow = a_applyRow })) {
			return;  // handed over once the popup is answered (DrawDesignationPopup)
		}
		a_state.status = Status::kSaving;
		a_state.error.clear();
		const bool dresses = a_applyRow.has_value() || UpdatesWornOutfit(a_state);
		a_state.ticksBackAfterSave = !dresses && !a_state.request.saveOnly;
		CaptureWindow::SaveRequest save{ .outfit = TargetOutfit(a_state),
			.name = Trimmed(ActiveName(a_state).data()),
			.pieces = PiecesToWrite(a_state),
			.applyRow = a_applyRow };
		// An update stores its changes alone (StoringPieces); one whose popup chose an item again
		// changes the designations whatever it stores.
		save.keepsItems = KeepsItems(a_state, StoringPieces(a_state, updated, save.pieces)) || (a_state.redesignate && !a_state.redesignate->empty());
		save.removeMissing = std::exchange(a_state.removeMissing, false) && save.outfit != 0;
		save.redesignate = std::exchange(a_state.redesignate, std::nullopt).value_or(std::vector<std::uint32_t>{});
		save.items = TickedItemsOf(a_state, save.pieces);
		if (!a_state.updateTab) {
			save.icon = CreateIcon(a_state, save.pieces);
			save.layer = a_state.createLayer;
			save.keepBeneath = a_state.createLayer && a_state.createKeepBeneath;
		}
		if (a_applyRow) {
			save.fromPlayer = save.pieces;
			std::erase_if(save.fromPlayer, [&a_state](std::size_t a_piece) { return !TicksFromPlayer(a_state, a_piece); });
		}
		if (a_state.request.groupTarget && dresses) {
			save.groupTicks = GroupTicksOf(a_state);
		}
		auto onSave = a_state.request.onSave;
		SKSE::GetTaskInterface()->AddTask([onSave, save = std::move(save)] { onSave(save); });
	}

	// Create with Apply Now on gives the new outfit the row the Wardrobe page's Apply would: it
	// asks first when that offers a situation or replaces the Default (ApplyAsksFirst), else
	// saves at once for the Default.
	// Contract: called in the window's own ID scope, as DrawSaveApplyPopup is.
	void BeginCreateAndApply(State& a_state)
	{
		if (ApplyAsksFirst(a_state, 0, a_state.createLayer)) {
			ImGui::OpenPopup(kCreateApplyPopup);
			return;
		}
		RequestSave(a_state, DirectApplyRow(a_state, a_state.createLayer));
	}

	// Update's question, after Missing items: with Apply Now (UpdateApplies) the Apply popup when
	// it asks first (DrawSaveApplyPopup, with the confirm popup's lines), else the confirm popup.
	// Contract: called in the window's own ID scope, as the popups are drawn; the Update tab has an
	// outfit chosen.
	void OpenUpdateQuestion(const State& a_state)
	{
		const auto& outfit = OutfitAt(a_state, a_state.chosenOutfit);
		ImGui::OpenPopup(UpdateApplies(a_state) && ApplyAsksFirst(a_state, outfit.id, outfit.layer) ? kCreateApplyPopup : kConfirmPopup);
	}

	// The row the Update tab's confirmed save gives the outfit: with Apply Now the one the Wardrobe
	// page's Apply gives when it asks nothing (DirectApplyRow), else none.
	std::optional<std::size_t> ConfirmedApplyRow(const State& a_state)
	{
		if (!UpdateApplies(a_state)) {
			return std::nullopt;
		}
		return DirectApplyRow(a_state, OutfitAt(a_state, a_state.chosenOutfit).layer);
	}

	// Contract: its own ticks (StartSaveTicks) are all Create and Update save, but for the items
	// an Update of what they wear keeps (PiecesToWrite), and both are greyed while none is
	// ticked, which onSave relies on (CLAUDE.md §2.1: no empty outfit); the Dress page's ticks
	// and the preview never change for a tick. Each tab keeps its name while the window is open,
	// the Update tab its outfit, the Create tab an icon chosen in Choose icon, until a Create
	// starts that tab again (SetOutfits). Create saves at once (with Apply Now on, after its
	// popup when it asks first, BeginCreateAndApply); Update asks in its confirm popup first
	// (with Apply Now on, in the Apply popup when that asks first, OpenUpdateQuestion), and
	// before that about the outfit's pieces that are not loaded (Missing items). A save that
	// took goes back to the Dress page (SetOutfits).
	void DrawSavePage(State& a_state)
	{
		BeginPageDisabled(a_state);  // not greyed for a drop in the Update tab's list (quietSave)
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
		const bool dresses = CreateApplies(a_state) || UpdateApplies(a_state) || UpdatesWornOutfit(a_state);
		const auto pieces = PiecesToWrite(a_state);
		DrawStoreNote(a_state, StoringPieces(a_state, a_state.updateTab ? a_state.chosenOutfit : -1, pieces), dresses);
		DrawGiveNote(a_state, pieces, dresses);
		const auto action = DrawSaveButtons(a_state, input.enter, input.escapeTaken);
		EndButtonRow();
		EndPageDisabled();

		if (const auto row = DrawSaveApplyPopup(a_state)) {
			RequestSave(a_state, *row);
		}
		if (DrawMissingItemsPopup(a_state, a_state.updateTab ? a_state.chosenOutfit : -1) == MissingChoice::kGoOn) {
			OpenUpdateQuestion(a_state);
		}
		if (DrawConfirmPopup(a_state)) {
			RequestSave(a_state, ConfirmedApplyRow(a_state));
		}
		if (const auto held = DrawDesignationPopup(a_state)) {
			RequestSave(a_state, held->applyRow);  // opened by RequestSave, which no longer asks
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
					OpenUpdateQuestion(a_state);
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
	// sounds; Escape closes the window. Nothing here is an edit to save: a choice is written at
	// once, and the next frame's Theme::Apply builds the window in it.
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
				restore = Theme::LineLink(Theme::LinkIcon::kTurnBack, Strings::Get(Text::kRestoreOriginalPalette));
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
		const bool exit = ImGui::IsKeyPressed(ImGuiKey_Escape, false) && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId);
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
			state.situationsTitle = Strings::Format(Text::kSituationalOutfits, name);
			state.dressTitle = Strings::Format(Text::kDressFor, name);
			// Wear Now dresses the target now; on a group it gives a row and dresses nobody.
			state.manageApplyLabel = state.request.groupTarget ? Strings::Format(Text::kApplyToActor, name) : std::string(Strings::Get(Text::kWearNow));
		}

		// What Open and Switch set alike: the window shows `a_request`, its pages' ticks, edits,
		// lists and Live Preview built anew. Open and Switch set the page, the place, the input
		// and the game's freeze.
		// Contract: State::mutex held.
		void StartRequest(State& state, Request&& a_request)
		{
			state.request = std::move(a_request);
			state.pieceTicked = std::make_unique<bool[]>(state.request.pieces.size());
			state.pieceItem.resize(state.request.pieces.size());
			state.wornPieces.clear();
			state.handedItems.clear();
			for (std::size_t i = 0; i < state.request.pieces.size(); ++i) {
				state.pieceTicked[i] = state.request.pieces[i].selected;
				state.pieceItem[i] = DefaultItemOf(state.request.pieces[i]);
				if (state.request.pieces[i].selected) {
					state.wornPieces.push_back(i);
					state.handedItems.push_back(state.pieceItem[i]);
				}
			}
			state.appliedTicks = state.wornPieces;  // the ticks just set
			state.handedTicks = state.wornPieces;
			state.ticksBackAfterSave = false;
			// The Update tab's name is filled when an outfit is chosen (ChooseOutfit).
			RestartCreateTab(state);
			state.updateName.fill('\0');
			state.updateTab = false;
			state.chosenOutfit = -1;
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
			state.showVariations = Settings::ShowVariations();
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
			state.loadStored = false;
			state.inventorySources.clear();
			state.scrollToSource.reset();
			state.variations = {};  // made from these ticks at the first refresh (RefreshVariations)
			state.chest = {};
			state.storage = {};
			state.storage.takeTicks.assign(state.request.storage.stored.size(), false);
			state.heldSave.reset();
			state.designationRows.clear();
			state.redesignate.reset();
			const auto outfitSort = Settings::OutfitSort();
			// Each list's closed headings as the window last left them; Reset drops those of
			// categories gone.
			state.loadBrowser.collapsed = Settings::CollapsedCategories(Settings::OutfitList::kLoad);
			state.updateBrowser.collapsed = Settings::CollapsedCategories(Settings::OutfitList::kUpdate);
			state.manageBrowser.collapsed = Settings::CollapsedCategories(Settings::OutfitList::kWardrobe);
			state.situationBrowser.collapsed = Settings::CollapsedCategories(Settings::OutfitList::kSituations);
			for (auto* browser : { &state.loadBrowser, &state.updateBrowser, &state.manageBrowser, &state.situationBrowser }) {
				OutfitBrowser::Reset(*browser, state.request, static_cast<OutfitBrowser::SortKey>(outfitSort.column), outfitSort.descending);
			}
			RememberCollapsed(state);
			state.manage = {};
			state.folderForm = {};
			state.leave.reset();
			state.leaveAfterSave = false;
			state.openLeave = false;
			state.lentAsk.reset();
			state.openLentAsk = false;
			state.pageAfterSwitch.reset();
			state.autosaveAt = 0.0;
			state.quietSave = false;
			state.popupAfterSave = nullptr;
			state.situationForm = {};
			FillSituationForm(state, state.request.situations);
			state.groupForm = {};
			FillGroupForm(state, {});
			state.manageApplyTip.clear();
			state.edit = {};
			state.editTicked = std::make_unique<bool[]>(state.request.pieces.size());
			state.editItem.assign(state.request.pieces.size(), -1);
			state.editItemStart.assign(state.request.pieces.size(), -1);
			state.editSources.clear();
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
			state.updateApplyNow = false;
			state.recentOpen = false;  // a Switch keeps them
			state.recentChosen = false;
			state.recentreFrames = kRecentreFrames;
			state.placeCentre.reset();  // the start place
			state.movedByUser = false;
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
			state.edit = {};  // the session ends in onClose (a close the window did not ask for)
			state.storage = {};
			state.heldSave.reset();
			state.designationRows.clear();
			state.redesignate.reset();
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
		// A Create's new outfit is held as loaded, as Load holds one, so its items nobody carries stay listed.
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
		const auto recentBefore = std::exchange(request.recentSaves, std::move(a_list.recentSaves));
		// A save puts its outfit or items first and leaves as many or more, which no removal or Clear does: it
		// opens Recently Saved unless the user opened or closed it since Open (docs/wardrobe-storage.md §8.5).
		// One of the save first there already changes nothing in the list, so the list says so (savedRecent).
		const auto& recent = request.recentSaves;
		const bool  newFirst = recent.size() >= recentBefore.size() && (recentBefore.empty() || recent.front() != recentBefore.front());
		if (!state.recentChosen && !recent.empty() && (a_list.savedRecent || newFirst)) {
			state.recentOpen = true;
		}
		const auto foldersBefore = std::exchange(request.folders, std::move(a_list.folders));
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
		if (request.groupTarget && !a_list.targetColor.empty()) {
			request.groupColor = std::move(a_list.targetColor);
		}
		request.dressed = a_list.dressed;
		request.piecesNotWorn = a_list.piecesNotWorn;
		request.extraWorn = a_list.extraWorn;
		request.undressedForNow = a_list.undressedForNow;
		request.member = std::move(a_list.member);
		// The storage lists as they are now, nothing ticked, before the Dress page follows the
		// actor's pieces: a stored item counts as carried (FadesNotCarried).
		const bool storage = a_list.storage.has_value();
		state.storage.refresh = true;  // the lists, or the outfits and collections their columns name
		if (storage || a_list.stored) {
			state.storage.takeAsked.clear();  // rows of the list as it was: the popup closes (DrawTakeWornPopup)
		}
		if (storage) {
			request.storage = std::move(*a_list.storage);
			state.storage.takeTicks.assign(request.storage.stored.size(), false);
			state.storage.storeTicks.assign(request.storage.storable.size(), false);
		} else if (a_list.stored) {
			request.storage.stored = std::move(*a_list.stored);
			state.storage.takeTicks.assign(request.storage.stored.size(), false);
		}
		if (a_list.storeLog) {
			request.storeLog = std::move(*a_list.storeLog);
			state.storage.retrieveTicks.assign(request.storeLog.items.size(), false);
			state.storage.lightLog = state.storage.lightLog || a_list.newStoreLog;
			state.storage.openIntro = state.storage.openIntro || a_list.explainStorage;
		}
		if (!a_list.suggestedName.empty()) {
			request.suggestedName = std::move(a_list.suggestedName);
			RestartCreateTab(state);
		}

		state.previewedOutfit = IndexOfOutfit(state, previewed);
		state.previewedChest = IndexOfChest(state, previewedChest);
		state.loadedOutfit = IndexOfOutfit(state, loaded);
		// The chest editor's edits start again from the chest as written, its taken-out items
		// staying listed, as each save ends here; a chest gone (Remove) sends the editor back to
		// the Chests page. A category write changes no chest, so its edits stay, a save of them
		// still waiting (a drop in the Load page's list, opened by Add from Wardrobe...); so do
		// those the editor's save still waits for (autosaveAt), as no chest write ends here then
		// (a store).
		if (a_list.folderChange || (state.page == Page::kChestEdit && state.autosaveAt > 0.0)) {
			state.chest.chest = IndexOfChest(state, editedChest);
		} else {
			auto takenOut = std::move(state.chest.takenOut);
			FillChestForm(state, IndexOfChest(state, editedChest));
			if (state.chest.chest >= 0) {
				state.chest.takenOut = std::move(takenOut);
			}
		}
		if (state.page == Page::kChestEdit && state.chest.chest < 0) {
			GoToPage(state, Page::kChests);
		}
		// No other write runs on the Save page (the Dress page's Save to Wardrobe... is greyed
		// while one runs) but a drop in the Update tab's list, which stays, so this ends its save.
		const bool saved = state.page == Page::kSave && state.status == Status::kSaving && !a_list.folderChange && !storage;  // Retrieve runs there too
		const bool redressed = a_list.actorPieces.has_value();
		if (redressed) {
			FollowActorPieces(state, *a_list.actorPieces, a_list.keepTicks);
		}
		// A save that dressed nobody gives the Dress page's ticks back to what they wear, as shown
		// last (docs/realtime-dress.md); one that redressed them did so above.
		const bool ticksBack = saved && std::exchange(state.ticksBackAfterSave, false) && !redressed;
		if (ticksBack) {
			TicksBackToApplied(state);
		}
		state.chosenOutfit = IndexOfOutfit(state, chosen);
		if (request.existingOutfits.empty()) {
			state.updateTab = false;  // the Save page's Update tab has no outfit left to list
		}
		for (auto* browser : { &state.loadBrowser, &state.updateBrowser, &state.manageBrowser, &state.situationBrowser }) {
			OutfitBrowser::Rebuild(*browser, request);
		}
		RefreshFolderForm(state, foldersBefore);
		// A category write changes no situation and no row, so the Situations page's edits stay, a
		// save of them still waiting (a drop in its outfit list).
		if (!a_list.folderChange) {
			FillSituationForm(state, situationsBefore);
		}
		if (!a_list.createdGroup.empty()) {
			state.groupForm.selected = std::move(a_list.createdGroup);  // FillGroupForm fills its edits: it was not in groupsBefore
		}
		FillGroupForm(state, groupsBefore);
		if (a_list.createdSituation) {
			SelectSituation(state, *a_list.createdSituation);
		}
		FollowWornOutfit(state);
		SetGroupHeadings(state);
		FollowSources(state, state.inventorySources);
		FollowEditSources(state);
		if (a_list.keepTicks) {
			ListStoredTicks(state);
		}
		// Variations follows the outfits, the collections and the items read again before it tells
		// which ticks stay listed.
		state.variations.dirty = true;
		RefreshVariations(state);
		const bool dropped = DropUnlistedTicks(state);
		// After a redress the ticks as they stand are those shown (HasUnappliedTicks); after a
		// storage request FollowActorPieces set them to what the actor wears.
		if (redressed && !a_list.keepTicks) {
			state.appliedTicks = TickedPieces(state);
		}
		// A storage request (docs/wardrobe-storage.md) changed no outfit and no category: the
		// Wardrobe page's edits stay as the user left them.
		// A category write changes no outfit, so the selected one's edits stay; its category, or a
		// Duplicate's copy's, is opened on the Wardrobe page's list, but after a drop, which leaves
		// the headings as they are. Rebuild dropped the closed headings of categories gone, which
		// Settings writes at the close.
		if (!storage) {
			const bool keepEdits = a_list.folderChange && a_list.duplicatedOutfit == 0;
			RefillManageForm(state, IndexOfOutfit(state, managed), keepEdits, (a_list.folderChange && !a_list.dropped) || a_list.duplicatedOutfit != 0,
				a_list.duplicatedOutfit == 0);
			RememberCollapsed(state);
		}
		state.error = std::move(a_list.error);  // after FillManageForm, which clears it
		// The Edit page keeps its edits across its own writes (docs/wardrobe-edit.md §3.3); Revert
		// Changes starts them again from the outfit as written; Done, or the outfit gone, sends the
		// window back to the Wardrobe page, the list's error shown there.
		if (state.edit.open && (a_list.editDone || state.manage.outfit < 0)) {
			state.edit.open = false;
			if (state.page == Page::kEdit || (state.page == Page::kLoad && state.loadTarget == LoadTarget::kEdit)) {
				auto error = std::move(state.error);
				GoToPage(state, Page::kManage);
				state.error = std::move(error);
			}
			QueuePreview(state, PagePreview(state, Page::kManage).value_or(TickedPieces(state)));
		} else if (state.edit.open && a_list.editReverted) {
			FillEditForm(state);
			QueuePreview(state, EditPageShown(state));
		}
		// A save ends here: the window goes back to the Dress page, as Back does.
		const bool showedOutfit = saved && state.updateTab && state.chosenOutfit >= 0;  // the Update tab's outfit is on the preview
		if (saved) {
			auto error = std::move(state.error);
			GoToPage(state, Page::kCapture);
			state.error = std::move(error);  // the list's, shown on the Dress page
		}
		// The preview follows the ticks when the page shows them and a tick just went, they went
		// back to what the actor wears, or the Update tab's outfit leaves it.
		const bool managedGone = managed != 0 && state.manage.outfit < 0;
		if (!redressed && (managedGone || showedOutfit || ticksBack || (dropped && !PagePreview(state, state.page)))) {
			QueuePreview(state, TickedPieces(state));
		} else if (!redressed && a_list.duplicatedOutfit != 0 && state.manage.outfit >= 0) {
			QueuePreview(state, ManagedPreview(state));  // the copy with every item ticked: no row leaves one off
		}
		// A group's preview began again on what its member wears (Request::groupTarget), as a
		// redress leaves an actor's: the page's own goes over it likewise.
		if (redressed && request.groupTarget) {
			if (auto pieces = PagePreview(state, state.page)) {
				QueuePreview(state, std::move(*pieces));
			}
		}
		// A storage request ended the preview to read and move the real items and began it again
		// on what the actor wears: the page's own goes over it, the Save page's Update tab's outfit
		// (PreviewOutfitOrTicks) too.
		if (storage) {
			auto own = PagePreview(state, state.page);
			if (!own && state.page == Page::kSave && state.updateTab && state.chosenOutfit >= 0) {
				own = OutfitAt(state, state.chosenOutfit).pieces;
			}
			QueuePreview(state, std::move(own).value_or(TickedPieces(state)));
		}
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
		const float paddingX = Theme::PagePaddingX();  // the window's across, every skin's (pushed as it begins)
		if (state.page == Page::kCapture) {
			width = (std::max)(width, CaptureButtonsWidth() + paddingX * 2.0f);  // a large font's buttons still fit
		} else if (state.page == Page::kSave) {
			width = (std::max)(width, Theme::HeadingTabsWidth(SaveTabs()) + paddingX * 2.0f);  // the heading's tabs fit on one line
		}
		const bool tabs = HasTabs(state.page);
		if (tabs) {
			width += Theme::TabColumnWidth();  // the page keeps its own width beside the column
		}
		// A far NPC with no preview on the actor in view (docs/target-switching.md §6) has nobody
		// beside the window: it goes to the screen's middle, and back beside the character as
		// Preview on #{Name} is ticked or the target changes. A window the user dragged stays.
		if (const bool middle = state.request.unloaded && !state.previewOn; middle != state.placedMiddle) {
			state.placedMiddle = middle;
			if (!state.movedByUser) {
				state.placeCentre.reset();  // the start place
				state.recentreFrames = kRecentreFrames;
			}
		}
		const bool pinned = PlaceWindow(state, io, width);
		// Width is fixed every frame; the height follows the content (a zero
		// axis is left to AlwaysAutoResize), so the window never needs to scroll.
		ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
		constexpr auto flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize |
		                       ImGuiWindowFlags_NoTitleBar;
		g_pageSpacingY = ImGui::GetStyle().ItemSpacing.y;
		// Modern's padding across in every skin; the tab column keeps the skin's room from the
		// window's edge, and the popups the skin's padding.
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(paddingX, ImGui::GetStyle().WindowPadding.y));
		const bool shown = ImGui::Begin("Livery", nullptr, flags);
		ImGui::PopStyleVar();
		if (!shown) {
			ImGui::End();
			return;
		}
		// Unpinned, only a drag moves the window: its top left corner stays as its size changes.
		if (const ImVec2 pos = ImGui::GetWindowPos(); !pinned && (pos.x != state.windowPos.x || pos.y != state.windowPos.y)) {
			state.movedByUser = true;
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
		float        tabsBottom = contentTop.y;  // the last tab's, where the column is longer than the page
		if (tabs) {
			const bool focusOnTab = DrawTabColumn(state);
			tabsBottom = ImGui::GetItemRectMax().y;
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
		DrawStoreLog(state);
		if (tabs) {
			ImGui::PopItemFlag();  // the page's PushNavPart
			ImGui::EndGroup();
			const float padding = ImGui::GetStyle().WindowPadding.y;
			Theme::TabRule(contentTop.x, contentTop.y - padding, (std::max)(ImGui::GetItemRectMax().y, tabsBottom) + padding);
		}
		RetryNavMoveWide(state);
		ImGui::End();
		Theme::ShowIconTooltip();  // after every tooltip of the frame, popups' included
		FadeBehindModal();
		ForwardViewInput(state);
	}
}
