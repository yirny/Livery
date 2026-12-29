// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants - the files' locations, the refusal for a file that could not be read
//   State     - the table as read, whether each file may be written
//   Forms     - the FormIDs of the groups' factions, races and items left off in this game's load
//               order, and the items the window leaves off as the file keeps them
//   File      - the checked write of the two files that every change goes through, the rows' read
//   API       - Load / WasLoaded / Table / HostileFactions; Create / Duplicate / Apply / Remove /
//               RestorePresets / CheckRows / SetRows / ClearRows / ForgetOutfit / ForgetPieces
//
// The files' format and rules are in GroupTable.h.
#include "PCH.h"

#include "GroupStore.h"

#include "GroupTable.h"
#include "Library.h"
#include "PieceFile.h"
#include "SituationTable.h"
#include "Strings.h"
#include "Utils.h"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace
{
	// --- Constants ------------------------------------------------------------

	constexpr auto        kGroupsFile = L"Data/SKSE/Plugins/Livery/groups.json";
	constexpr const char* kGroupsName = "groups.json";
	constexpr auto        kRowsFile = L"Data/SKSE/Plugins/Livery/group-rows.json";
	constexpr const char* kRowsName = "group-rows.json";

	// Why nothing is written while file `a_name` could not be used (g_writable, g_rowsWritable).
	std::string Unreadable(const char* a_name)
	{
		return Strings::Format(Strings::Text::kFileUnreadable, a_name);
	}

	// --- State ----------------------------------------------------------------

	// Contract: game thread only. g_writable stays false until Load, and for good when
	// groups.json exists but could not be used; g_rowsWritable the same for group-rows.json, and
	// false while g_writable is.
	GroupTable::Table g_table = GroupTable::Presets();
	bool              g_writable = false;
	bool              g_rowsWritable = false;

	// Contract: game thread only; set once by Load.
	std::vector<RE::FormID> g_hostile;

	std::filesystem::path GroupsPath()
	{
		return std::filesystem::current_path() / kGroupsFile;
	}

	std::filesystem::path RowsPath()
	{
		return std::filesystem::current_path() / kRowsFile;
	}

	// Why a change that may touch the rows (Duplicate, Remove, the rows' writes) is refused now:
	// either file could not be used, so group-rows.json holds rows the table does not.
	std::optional<std::string> CheckBothWritable()
	{
		if (!g_writable) {
			return Unreadable(kGroupsName);
		}
		if (!g_rowsWritable) {
			return Unreadable(kRowsName);
		}
		return std::nullopt;
	}

	// --- Forms ----------------------------------------------------------------

	// Gives every faction and race of the groups' conditions its FormID in this game's load order
	// (GroupRules::Form::formID), and every row the FormIDs of the items it leaves off
	// (OutfitRows::Row::excluded) whose plugins are loaded. Returns how many factions and races
	// have none: their plugin is not loaded.
	// Contract: game thread, after kDataLoaded.
	std::size_t ResolveForms(GroupTable::Table& a_table)
	{
		std::size_t unloaded = 0;
		for (auto& entry : a_table.entries) {
			for (auto& row : entry.conditions) {
				for (auto& form : row.forms) {
					form.formID = PieceFile::FormIDOf(form.ref);
					unloaded += form.formID == 0 ? 1 : 0;
				}
			}
		}
		for (auto& stored : a_table.rows) {
			stored.row.excluded.clear();
			for (const auto& refs : stored.excludedRefs) {
				std::vector<std::uint32_t> armor;
				for (const auto& piece : refs.pieces) {
					if (const auto id = PieceFile::FormIDOf(piece); id != 0) {
						armor.push_back(id);
					}
				}
				OutfitRows::SetExcluded(stored.row, refs.outfit, std::move(armor));  // on the list: Parse and SetRows see to it
			}
		}
		return unloaded;
	}

	// The items `a_row` leaves off (OutfitRows::Row::excluded) as group-rows.json keeps them
	// (GroupTable::ExcludedRefs), in ascending outfit order: each armor by the item `a_before`
	// (the row as the file has it, or nullptr) holds for it, else by its form; then, for each
	// outfit still on the row, `a_before`'s items whose plugin is not loaded, which the window
	// could not show. An armor neither names (no such form) is dropped.
	// Contract: game thread, after kDataLoaded.
	std::vector<GroupTable::ExcludedRefs> RefsOf(const OutfitRows::Row& a_row, const GroupTable::StoredRow* a_before)
	{
		std::vector<GroupTable::ExcludedRefs> refs;
		for (const auto outfit : a_row.outfits) {
			const GroupTable::ExcludedRefs* held = nullptr;
			if (a_before) {
				const auto found = std::ranges::find(a_before->excludedRefs, outfit, &GroupTable::ExcludedRefs::outfit);
				held = found != a_before->excludedRefs.end() ? &*found : nullptr;
			}
			GroupTable::ExcludedRefs given{ .outfit = outfit };
			for (const auto armor : OutfitRows::ExcludedOf(a_row, outfit)) {
				if (held) {
					const auto same = std::ranges::find_if(held->pieces, [armor](const PieceFile::PieceRef& a_piece) { return PieceFile::FormIDOf(a_piece) == armor; });
					if (same != held->pieces.end()) {
						given.pieces.push_back(*same);
						continue;
					}
				}
				std::vector<PieceFile::PieceRef> made;
				if (auto* form = RE::TESForm::LookupByID<RE::TESObjectARMO>(armor); form && !PieceFile::ToPieces({ form }, made) && !made.empty()) {
					given.pieces.push_back(std::move(made.front()));
				}
			}
			if (held) {
				std::ranges::copy_if(held->pieces, std::back_inserter(given.pieces), [](const PieceFile::PieceRef& a_piece) { return PieceFile::FormIDOf(a_piece) == 0; });
			}
			if (!given.pieces.empty()) {
				refs.push_back(std::move(given));
			}
		}
		std::ranges::sort(refs, {}, &GroupTable::ExcludedRefs::outfit);
		return refs;
	}

	// Contract: as ResolveForms.
	std::vector<RE::FormID> ResolveHostile()
	{
		std::vector<RE::FormID> hostile;
		for (const auto& faction : GroupFactions::kHostile) {
			if (const auto id = PieceFile::FormIDOf(GroupFactions::FormOf(faction).ref); id != 0) {
				hostile.push_back(id);
			}
		}
		return hostile;
	}

	// --- File -----------------------------------------------------------------

	// Why the files' texts `a_groups` and `a_rows` would not read back as the next Load reads
	// them, or nullopt.
	std::optional<std::string> CheckReadBack(const std::string& a_groups, const std::string& a_rows)
	{
		GroupTable::Table readBack;
		if (const auto problem = GroupTable::Parse(a_groups, readBack)) {
			logger::error("groups.json was not written: it would not read back. {}", *problem);
			return Strings::Format(Strings::Text::kFileNotWritten, kGroupsName);
		}
		if (const auto problem = GroupTable::ParseRows(a_rows, readBack)) {
			logger::error("group-rows.json was not written: it would not read back. {}", *problem);
			return Strings::Format(Strings::Text::kFileNotWritten, kRowsName);
		}
		return std::nullopt;
	}

	// Writes each file whose text `a_table` changes through a temporary file
	// (PieceFile::WriteText), groups.json first, and makes what took the store's, its forms
	// resolved. Returns why it refused or failed, or nullopt.
	// Contract: every refusal comes before the first write, the texts read back as the next Load
	// reads them included, so no write leaves a file the next session would refuse (CLAUDE.md
	// §2.1). When groups.json took and group-rows.json failed, the groups' change stays and the
	// rows stay as the file has them: a group removed leaves its rows (GroupTable::Table keeps
	// them), a copy has none. The other order could lose a group's rows while the group stays.
	std::optional<std::string> Commit(GroupTable::Table a_table)
	{
		if (!g_writable) {
			return Unreadable(kGroupsName);
		}
		if (auto problem = GroupTable::CheckNames(a_table)) {
			return problem;
		}
		const auto groupsText = GroupTable::Serialize(a_table);
		const auto rowsText = GroupTable::SerializeRows(a_table);
		const bool groupsChanged = groupsText != GroupTable::Serialize(g_table);
		const bool rowsChanged = rowsText != GroupTable::SerializeRows(g_table);
		if (rowsChanged && !g_rowsWritable) {
			return Unreadable(kRowsName);
		}
		if (auto problem = CheckReadBack(groupsText, rowsText)) {
			return problem;
		}
		if (groupsChanged) {
			if (auto problem = PieceFile::WriteText(GroupsPath(), groupsText, kGroupsName)) {
				return problem;
			}
		}
		if (rowsChanged) {
			if (auto problem = PieceFile::WriteText(RowsPath(), rowsText, kRowsName)) {
				if (groupsChanged) {
					a_table.rows = g_table.rows;
					GroupTable::SortRows(a_table);
					ResolveForms(a_table);
					g_table = std::move(a_table);
					logger::error("groups.json was written but group-rows.json was not; the groups' rows stay as that file has them");
				}
				return problem;
			}
		}
		ResolveForms(a_table);
		g_table = std::move(a_table);
		return std::nullopt;
	}

	// Reads group-rows.json into `a_table`'s rows and sets g_rowsWritable. A missing or empty file
	// is no rows and is not written here; one that cannot be used leaves none and is never written
	// this session.
	// Contract: Load only, after groups.json was read into `a_table`.
	void LoadRows(GroupTable::Table& a_table)
	{
		std::string text;
		switch (PieceFile::ReadText(RowsPath(), text)) {
		case PieceFile::FileState::kUnreadable:
			logger::error("Cannot open group-rows.json; no group has an outfit and the file is not written");
			return;
		case PieceFile::FileState::kMissing:
		case PieceFile::FileState::kEmpty:
			g_rowsWritable = true;
			logger::info("No group-rows.json yet; no group has an outfit");
			return;
		case PieceFile::FileState::kText:
			break;
		}
		if (const auto problem = GroupTable::ParseRows(text, a_table)) {
			logger::error("group-rows.json cannot be used: {} No group has an outfit and the file is not written.", *problem);
			return;
		}
		g_rowsWritable = true;
		const auto unlisted = std::ranges::count_if(a_table.rows,
			[&a_table](const GroupTable::StoredRow& a_row) { return std::ranges::find(a_table.entries, a_row.group, &GroupTable::Entry::key) == a_table.entries.end(); });
		logger::info("Loaded group-rows.json: {} row(s), {} of them of groups not on the list (kept, never worn)", a_table.rows.size(), unlisted);
		// Items left off that their outfit no longer holds (dropped from it by a version that kept
		// them here, or by a hand edit) go, so one added back starts ticked; an outfit the library
		// does not have keeps its own, as a co-save row does.
		// Contract: the library is loaded (kDataLoaded reads it first). In memory only: the file is
		// not written here, and gets the rows so at their next write.
		const auto gone = GroupTable::KeepHeldPieces(a_table, [](std::uint32_t a_outfit, const PieceFile::PieceRef& a_piece) {
			const auto* outfit = Library::Find(a_outfit);
			return !outfit || std::ranges::any_of(outfit->pieces, [&a_piece](const PieceFile::PieceRef& a_held) {
				return a_held.localID == a_piece.localID && ExampleMod::CaseInsensitiveEqual(a_held.plugin, a_piece.plugin);
			});
		});
		if (gone > 0) {
			logger::info("group-rows.json: {} item(s) left off that their outfits no longer hold are dropped", gone);
		}
	}
}

namespace GroupStore
{
	void Load()
	{
		g_table = GroupTable::Presets();
		g_writable = false;
		g_rowsWritable = false;
		g_hostile = ResolveHostile();

		// Contract: group-rows.json is read only once groups.json could be used, so its rows never
		// stand beside the presets in place of the user's groups.
		std::string text;
		const auto  state = PieceFile::ReadText(GroupsPath(), text);
		if (state == PieceFile::FileState::kUnreadable) {
			logger::error("Cannot open groups.json; every group stays as installed, with no outfit, and neither file is written");
			return;
		}
		GroupTable::Table table = GroupTable::Presets();
		if (state == PieceFile::FileState::kText) {
			if (const auto problem = GroupTable::Parse(text, table)) {
				ResolveForms(g_table);
				logger::error("groups.json cannot be used: {} Every group stays as installed, with no outfit, and neither file is written.", *problem);
				return;
			}
			logger::info("Loaded groups.json: {} group(s) of your own, {} preset(s) removed", std::ranges::count_if(table.entries, GroupTable::IsUser),
				std::ranges::count_if(table.entries, &GroupTable::Entry::removed));
		} else {
			logger::info("No groups.json yet; every group is as installed");
		}
		g_writable = true;
		LoadRows(table);
		if (const auto unloaded = ResolveForms(table); unloaded > 0) {
			logger::warn("groups.json: {} faction(s) or race(s) from plugins not loaded hold nowhere", unloaded);
		}
		g_table = std::move(table);
	}

	bool WasLoaded()
	{
		return g_writable;
	}

	const GroupTable::Table& Table()
	{
		return g_table;
	}

	const std::vector<RE::FormID>& HostileFactions()
	{
		return g_hostile;
	}

	std::optional<std::string> Create(const std::string& a_name, std::string_view a_color, std::string& a_created)
	{
		auto name = std::string(ExampleMod::TrimWhitespace(a_name));
		if (GroupTable::IsReservedName({}, name)) {
			return Strings::Format(Strings::Text::kGroupPresetNameReserved, name);
		}
		auto table = g_table;
		auto key = GroupTable::AddUser(table, SituationTable::DrawFirstKey(), std::move(name), std::string{ a_color });
		if (auto problem = Commit(std::move(table))) {
			return problem;
		}
		a_created = std::move(key);
		return std::nullopt;
	}

	std::optional<std::string> Duplicate(const std::string& a_source, const std::string& a_name, std::string& a_created)
	{
		if (auto refusal = CheckBothWritable()) {
			return refusal;  // the source's rows may be in the file the table could not read
		}
		auto name = std::string(ExampleMod::TrimWhitespace(a_name));
		if (GroupTable::IsReservedName({}, name)) {
			return Strings::Format(Strings::Text::kGroupPresetNameReserved, name);
		}
		auto table = g_table;
		auto key = GroupTable::Duplicate(table, SituationTable::DrawFirstKey(), a_source, std::move(name));
		if (key.empty()) {
			return Strings::Get(Strings::Text::kGroupNoLongerExists);
		}
		if (auto problem = Commit(std::move(table))) {
			return problem;
		}
		a_created = std::move(key);
		return std::nullopt;
	}

	std::optional<std::string> Apply(const std::vector<Edit>& a_edits, std::span<const std::string> a_order)
	{
		auto table = g_table;
		for (const auto& edit : a_edits) {
			auto* entry = GroupTable::Find(table, edit.key);
			if (!entry || entry->removed) {
				return Strings::Get(Strings::Text::kGroupNoLongerExists);
			}
			const auto shown = std::string(ExampleMod::TrimWhitespace(edit.name));
			auto       stored = GroupTable::StoredName(edit.key, shown);
			// Only a name being given is refused for a preset's: one the file holds stays.
			if (!ExampleMod::CaseInsensitiveEqual(stored, entry->name) && GroupTable::IsReservedName(edit.key, stored)) {
				return Strings::Format(Strings::Text::kGroupPresetNameReserved, shown);
			}
			entry->name = std::move(stored);
			entry->color = GroupTable::KeptColor(edit.color);
			if (edit.conditions) {
				entry->conditions = *edit.conditions;
			}
		}
		if (!a_order.empty() && !GroupTable::Reorder(table, a_order)) {
			return Strings::Get(Strings::Text::kGroupOrderMismatch);
		}
		return Commit(std::move(table));
	}

	std::optional<std::string> Remove(const std::string& a_key)
	{
		if (auto refusal = CheckBothWritable()) {
			return refusal;  // the group's rows may be in the file the table could not read
		}
		auto table = g_table;
		if (!GroupTable::Remove(table, a_key)) {
			return Strings::Get(Strings::Text::kGroupNoLongerExists);
		}
		return Commit(std::move(table));
	}

	std::optional<std::string> RestorePresets()
	{
		return Commit(GroupTable::RestorePresets(g_table));
	}

	std::optional<std::string> CheckRows(const std::string& a_key)
	{
		if (auto refusal = CheckBothWritable()) {
			return refusal;
		}
		if (auto problem = GroupTable::CheckNames(g_table)) {
			return problem;  // as Commit refuses: SetRows changes no name
		}
		const auto* entry = GroupTable::Find(g_table, a_key);
		if (!entry || entry->removed) {
			return Strings::Get(Strings::Text::kGroupNoLongerExists);
		}
		return std::nullopt;
	}

	std::optional<std::string> SetRows(const std::string& a_key, std::span<const GroupTable::StoredRow> a_rows)
	{
		if (auto refusal = CheckRows(a_key)) {
			return refusal;
		}
		std::vector<GroupTable::StoredRow> rows(a_rows.begin(), a_rows.end());
		for (auto& given : rows) {
			const auto before = std::ranges::find_if(g_table.rows, [&](const GroupTable::StoredRow& a_row) { return a_row.group == a_key && a_row.situation == given.situation; });
			given.excludedRefs = RefsOf(given.row, before != g_table.rows.end() ? &*before : nullptr);
		}
		auto table = g_table;
		GroupTable::SetRows(table, a_key, rows);  // cannot refuse: CheckRows found the group
		return Commit(std::move(table));
	}

	std::optional<std::string> ClearRows(const std::string& a_key)
	{
		if (auto refusal = CheckRows(a_key)) {
			return refusal;
		}
		auto table = g_table;
		GroupTable::ClearRows(table, a_key);  // cannot refuse: CheckRows found the group
		return Commit(std::move(table));
	}

	std::optional<std::string> ForgetOutfit(std::span<const std::uint32_t> a_outfits)
	{
		auto        table = g_table;
		std::size_t held = 0;
		for (const auto outfit : a_outfits) {
			held += GroupTable::ForgetOutfit(table, outfit) ? 1 : 0;
		}
		if (held == 0) {
			return std::nullopt;
		}
		auto problem = Commit(std::move(table));
		if (!problem) {
			logger::info("Took {} removed outfit(s) off the groups' rows in group-rows.json", held);
		}
		return problem;
	}

	std::optional<std::string> ForgetPieces(std::uint32_t a_outfit, std::span<const PieceFile::PieceRef> a_pieces)
	{
		auto table = g_table;
		if (a_pieces.empty() || !GroupTable::ForgetPieces(table, a_outfit, a_pieces)) {
			return std::nullopt;
		}
		auto problem = Commit(std::move(table));
		if (!problem) {
			logger::info("Outfit {} no longer holds {} item(s): the groups' rows no longer leave them off", a_outfit, a_pieces.size());
		}
		return problem;
	}
}
