// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants - file location and version
//   State     - the outfits and the folders as read, the next ids, whether the file may be written
//   File      - parse (all or nothing), serialise; the piece and file helpers are PieceFile's
//   API       - Load / Outfits / Find / FindByName / Folders / LoadedPieces / HasLoadedPiece / IsLayer / IsKnown /
//               Create / Update / Restore / Duplicate / Remove
//   Folders   - CreateFolder / UpdateFolder / RemoveFolder / SetOutfitFolder / PlaceOutfit / PlaceFolder
//               (docs/outfit-categories.md)
//
// outfits.json, version 1, 2 while any outfit is a layer, or 3 while there is any folder:
//   { "version": 3, "nextId": 3, "nextCategoryId": 2,
//     "categories": [ { "id": 1, "name": "Guards", "icon": "..." } ],
//     "outfits": [ { "id": 1, "name": "Guard", "category": 1,
//     "icon": "skyui/icons_item_psychosteve/armor_body", "color": "bone-white", "layer": true,
//     "keepBeneath": true, "pieces": [ { "plugin": "Skyrim.esm", "formId": "0x013921",
//     "name": "Imperial Light Armor" } ] } ] }
// "layer" is written only for a layer, "keepBeneath" only for a layer with it on and read only
// beside "layer". A library with no layer is written as version 1, which a
// Livery without layers reads and writes as before; one with a layer as version 2, which such
// a Livery refuses to read or write, so it never drops the flag; one with a folder as version 3
// likewise. "categories" is written in the lists' order, and only while there is any;
// "nextCategoryId" once a folder was ever made, so no folder id is given twice; an outfit's
// "category" only while it is in a folder. The outfits' order is each folder's custom order.
// A folder's icon has no colour. An outfit or folder with no "icon", an outfit with no "color",
// or one that is not a string, gets the default
// (OutfitIcons), and so does a "color" that is not a key of OutfitIcons::kColors, so a file
// edited by hand still reads; "layer" or "keepBeneath" that is not true is off, and a
// "category" that is no folder's id is none. Other fields are ignored and gone at the next write.
#include "PCH.h"

#include "Library.h"

#include "OutfitRows.h"
#include "PieceFile.h"
#include "Strings.h"
#include "Utils.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <format>
#include <iterator>
#include <utility>

namespace
{
	using PieceFile::Field;
	using PieceFile::ReadId;
	using PieceFile::ReadString;

	// --- Constants ------------------------------------------------------------

	constexpr auto kLibraryFile = L"Data/SKSE/Plugins/Livery/outfits.json";
	constexpr auto kLibraryName = "outfits.json";  // in the log and the messages
	constexpr int  kLibraryVersion = 1;            // the "version" field of a library with no layer
	constexpr int  kLayerLibraryVersion = 2;       // the "version" field of one with a layer; both are read
	constexpr int  kFolderLibraryVersion = 3;      // the "version" field of one with a folder; all three are read

	// Why every write is refused once outfits.json could not be read.
	std::string UnreadableMessage()
	{
		return Strings::Format(Strings::Text::kFileUnreadable, kLibraryName);
	}

	// --- State ----------------------------------------------------------------

	// Contract: game thread only. g_writable stays false until Load, and for good when
	// the file exists but could not be used.
	std::vector<Library::Outfit> g_outfits;
	std::uint32_t                g_nextId = PieceFile::kFirstId;
	std::vector<Library::Folder> g_folders;  // in the lists' order
	std::uint32_t                g_nextFolderId = PieceFile::kFirstId;
	bool                         g_writable = false;

	std::filesystem::path LibraryPath()
	{
		return std::filesystem::current_path() / kLibraryFile;
	}

	// --- File -----------------------------------------------------------------

	// The field's string in ASCII lower case, as PieceIcons' and OutfitIcons' keys are; false
	// when it is missing or not a string.
	bool ReadKey(const nlohmann::json* a_field, std::string& a_key)
	{
		if (!ReadString(a_field, a_key)) {
			return false;
		}
		std::ranges::transform(a_key, a_key.begin(), [](unsigned char a_c) { return static_cast<char>(a_c >= 'A' && a_c <= 'Z' ? a_c - 'A' + 'a' : a_c); });
		return true;
	}

	// The outfit's icon key and colour; each that is missing or unreadable stays as `a_icon` has
	// it, and so does a colour kColors does not name.
	void ReadIcon(const nlohmann::json& a_json, OutfitIcons::Icon& a_icon)
	{
		if (std::string key; ReadKey(Field(a_json, "icon"), key)) {
			a_icon.key = std::move(key);
		}
		if (std::string color; ReadKey(Field(a_json, "color"), color) && OutfitIcons::ColorOrder(color) < OutfitIcons::kColors.size()) {
			a_icon.color = std::move(color);
		}
	}

	std::optional<std::string> ParseOutfit(const nlohmann::json& a_json, Library::Outfit& a_outfit)
	{
		if (!a_json.is_object()) {
			return "not an object";
		}
		if (!ReadId(Field(a_json, "id"), a_outfit.id)) {
			return "no id from 1 up";
		}
		if (a_outfit.id == OutfitRows::kNothing) {
			return "the id kept for Nothing";
		}
		if (!ReadString(Field(a_json, "name"), a_outfit.name)) {
			return "no name";
		}
		ReadIcon(a_json, a_outfit.icon);
		if (std::uint32_t folder = 0; ReadId(Field(a_json, "category"), folder)) {
			a_outfit.folder = folder;  // one no folder has is none (Parse)
		}
		const auto isTrue = [&a_json](const char* a_name) {
			const auto* field = Field(a_json, a_name);
			return field && field->is_boolean() && field->get<bool>();
		};
		a_outfit.layer = isTrue("layer");
		a_outfit.keepBeneath = a_outfit.layer && isTrue("keepBeneath");
		const auto* pieces = Field(a_json, "pieces");
		if (!pieces || !pieces->is_array() || pieces->empty()) {
			return "no pieces";
		}
		for (const auto& piece : *pieces) {
			if (auto problem = PieceFile::ParsePiece(piece, a_outfit.pieces.emplace_back())) {
				return problem;
			}
		}
		return std::nullopt;
	}

	std::optional<std::string> ParseFolder(const nlohmann::json& a_json, Library::Folder& a_folder)
	{
		if (!a_json.is_object()) {
			return "not an object";
		}
		if (!ReadId(Field(a_json, "id"), a_folder.id)) {
			return "no id from 1 up";
		}
		if (!ReadString(Field(a_json, "name"), a_folder.name)) {
			return "no name";
		}
		if (std::string key; ReadKey(Field(a_json, "icon"), key)) {
			a_folder.icon = std::move(key);
		}
		return std::nullopt;
	}

	// The folders, which a file before version 3 has none of, and the next folder id past theirs.
	std::optional<std::string> ParseFolders(const nlohmann::json& a_json, std::vector<Library::Folder>& a_folders, std::uint32_t& a_nextFolderId)
	{
		constexpr auto kLastId = (std::numeric_limits<std::uint32_t>::max)();
		if (const auto* next = Field(a_json, "nextCategoryId"); next && !ReadId(next, a_nextFolderId)) {
			return "its nextCategoryId is not an id from 1 up";
		}
		const auto* folders = Field(a_json, "categories");
		if (folders && !folders->is_array()) {
			return "its category list is not a list";
		}
		for (std::size_t i = 0; folders && i < folders->size(); ++i) {
			Library::Folder folder;
			if (const auto problem = ParseFolder((*folders)[i], folder)) {
				return std::format("category {} has {}", i + 1, *problem);
			}
			if (std::ranges::find(a_folders, folder.id, &Library::Folder::id) != a_folders.end()) {
				return std::format("category {} has the id of an earlier one", i + 1);
			}
			if (folder.id == kLastId) {
				return std::format("category {} has the last id", i + 1);
			}
			a_nextFolderId = (std::max)(a_nextFolderId, folder.id + 1);  // as nextId, for an edited file
			a_folders.push_back(std::move(folder));
		}
		// The last id leaves none past it: the next folder would write a nextCategoryId of 0, which
		// no later load reads, so a file holding it is refused as the outfits' nextId is for Nothing.
		// Checked after the categories, since a category's id moves it on.
		if (a_nextFolderId == kLastId) {
			return "its next category id is the last id";
		}
		return std::nullopt;
	}

	// All or nothing: one bad outfit or folder makes the whole file unusable, so a rewrite never
	// drops what this version could not read. Returns why, or nullopt.
	std::optional<std::string> Parse(const nlohmann::json& a_json, std::vector<Library::Outfit>& a_outfits, std::uint32_t& a_nextId,
		std::vector<Library::Folder>& a_folders, std::uint32_t& a_nextFolderId)
	{
		if (!a_json.is_object()) {
			return "it is not a JSON object";
		}
		const auto* version = Field(a_json, "version");
		const auto  number = version && version->is_number_integer() ? version->get<std::int64_t>() : 0;
		if (number != kLibraryVersion && number != kLayerLibraryVersion && number != kFolderLibraryVersion) {
			return std::format("its version is not {}, {} or {}", kLibraryVersion, kLayerLibraryVersion, kFolderLibraryVersion);
		}
		const auto* outfits = Field(a_json, "outfits");
		if (!ReadId(Field(a_json, "nextId"), a_nextId) || !outfits || !outfits->is_array()) {
			return "it has no nextId or no outfit list";
		}
		if (auto problem = ParseFolders(a_json, a_folders, a_nextFolderId)) {
			return problem;
		}
		for (std::size_t i = 0; i < outfits->size(); ++i) {
			Library::Outfit outfit;
			if (const auto problem = ParseOutfit((*outfits)[i], outfit)) {
				return std::format("outfit {} has {}", i + 1, *problem);
			}
			if (std::ranges::find(a_outfits, outfit.id, &Library::Outfit::id) != a_outfits.end()) {
				return std::format("outfit {} has the id of an earlier one", i + 1);
			}
			// An id at or past nextId (an edited file) moves nextId on, so no id is given twice.
			a_nextId = (std::max)(a_nextId, outfit.id + 1);
			if (std::ranges::find(a_folders, outfit.folder, &Library::Folder::id) == a_folders.end()) {
				outfit.folder = 0;
			}
			a_outfits.push_back(std::move(outfit));
		}
		if (a_nextId == OutfitRows::kNothing) {
			return "its nextId is the id kept for Nothing";  // the next outfit would take it
		}
		return std::nullopt;
	}

	nlohmann::ordered_json ToJson(const std::vector<Library::Outfit>& a_outfits, std::uint32_t a_nextId, const std::vector<Library::Folder>& a_folders,
		std::uint32_t a_nextFolderId)
	{
		auto list = nlohmann::ordered_json::array();
		for (const auto& outfit : a_outfits) {
			auto pieces = nlohmann::ordered_json::array();
			for (const auto& piece : outfit.pieces) {
				pieces.push_back(PieceFile::ToJson(piece));
			}
			nlohmann::ordered_json entry{ { "id", outfit.id }, { "name", outfit.name } };
			if (outfit.folder != 0) {
				entry["category"] = outfit.folder;
			}
			entry["icon"] = outfit.icon.key;
			entry["color"] = outfit.icon.color;
			if (outfit.layer) {
				entry["layer"] = true;
			}
			if (outfit.layer && outfit.keepBeneath) {
				entry["keepBeneath"] = true;
			}
			entry["pieces"] = std::move(pieces);
			list.push_back(std::move(entry));
		}
		const bool             layers = std::ranges::any_of(a_outfits, &Library::Outfit::layer);
		const int              version = !a_folders.empty() ? kFolderLibraryVersion : (layers ? kLayerLibraryVersion : kLibraryVersion);
		nlohmann::ordered_json json{ { "version", version }, { "nextId", a_nextId } };
		if (a_nextFolderId != PieceFile::kFirstId) {
			json["nextCategoryId"] = a_nextFolderId;  // kept once a folder was made, so its id is never given again
		}
		if (!a_folders.empty()) {
			auto folders = nlohmann::ordered_json::array();
			for (const auto& folder : a_folders) {
				folders.push_back({ { "id", folder.id }, { "name", folder.name }, { "icon", folder.icon } });
			}
			json["categories"] = std::move(folders);
		}
		json["outfits"] = std::move(list);
		return json;
	}

	// Writes `a_outfits` with the library's folders, or with `a_folders` and the library's next
	// outfit id (the folder writes).
	std::optional<std::string> WriteLibrary(const std::vector<Library::Outfit>& a_outfits, std::uint32_t a_nextId)
	{
		return PieceFile::WriteJson(LibraryPath(), ToJson(a_outfits, a_nextId, g_folders, g_nextFolderId), kLibraryName);
	}

	std::optional<std::string> WriteLibrary(const std::vector<Library::Outfit>& a_outfits, const std::vector<Library::Folder>& a_folders,
		std::uint32_t a_nextFolderId)
	{
		return PieceFile::WriteJson(LibraryPath(), ToJson(a_outfits, g_nextId, a_folders, a_nextFolderId), kLibraryName);
	}

	// The pieces an outfit may take: ToPieces' refusals, then at least one.
	std::optional<std::string> OutfitPieces(const std::vector<RE::TESObjectARMO*>& a_armor, std::vector<Library::PieceRef>& a_pieces)
	{
		if (auto problem = PieceFile::ToPieces(a_armor, a_pieces)) {
			return problem;
		}
		if (a_pieces.empty()) {
			return Strings::Get(Strings::Text::kNeedPiece);
		}
		return std::nullopt;
	}

	// Why `a_name` cannot be folder `a_self`'s (0 for a new one), or nullopt: it is empty, another
	// folder's (ASCII case ignored), or a name the lists show in a folder's place as shown (the
	// None of an outfit in no category, the Uncategorized heading).
	std::optional<std::string> FolderNameProblem(std::string_view a_name, std::uint32_t a_self)
	{
		if (a_name.empty()) {
			return Strings::Get(Strings::Text::kNeedName);
		}
		for (const auto& folder : g_folders) {
			if (folder.id != a_self && ExampleMod::CaseInsensitiveEqual(folder.name, a_name)) {
				return Strings::Format(Strings::Text::kCategoryNameTaken, a_name);
			}
		}
		for (const auto reserved : { Strings::Text::kCategoryNone, Strings::Text::kUncategorized }) {
			if (ExampleMod::CaseInsensitiveEqual(Strings::Get(reserved), a_name)) {
				return Strings::Format(Strings::Text::kCategoryNameReserved, a_name);
			}
		}
		return std::nullopt;
	}

	// Index into g_outfits of outfit `a_id`; nullopt for none.
	std::optional<std::size_t> OutfitIndex(std::uint32_t a_id)
	{
		const auto found = std::ranges::find(g_outfits, a_id, &Library::Outfit::id);
		return found != g_outfits.end() ? std::optional{ static_cast<std::size_t>(found - g_outfits.begin()) } : std::nullopt;
	}

	bool Holds(std::span<const std::uint32_t> a_ids, std::uint32_t a_id)
	{
		return std::ranges::find(a_ids, a_id) != a_ids.end();
	}

	// Whether every outfit of `a_ids` is in the library.
	bool AllInLibrary(std::span<const std::uint32_t> a_ids)
	{
		return std::ranges::all_of(a_ids, [](std::uint32_t a_id) { return OutfitIndex(a_id).has_value(); });
	}
}

namespace Library
{
	void Load()
	{
		g_outfits.clear();
		g_nextId = PieceFile::kFirstId;
		g_folders.clear();
		g_nextFolderId = PieceFile::kFirstId;
		g_writable = false;

		std::string text;
		switch (PieceFile::ReadText(LibraryPath(), text)) {
		case PieceFile::FileState::kUnreadable:
			logger::error("Cannot open outfits.json; the outfit library stays empty and is not written");
			return;
		case PieceFile::FileState::kMissing:
			g_writable = true;
			logger::info("No outfits.json yet; the outfit library is empty");
			return;
		case PieceFile::FileState::kEmpty:
			// An empty file (nothing but whitespace) is read as no file: an empty library that
			// may be written, as situations.json is (SituationTable::Parse).
			g_writable = true;
			logger::info("outfits.json is empty; the outfit library is empty");
			return;
		case PieceFile::FileState::kText:
			break;
		}
		const auto          json = nlohmann::json::parse(text, nullptr, false);
		std::vector<Outfit> outfits;
		std::uint32_t       nextId = PieceFile::kFirstId;
		std::vector<Folder> folders;
		std::uint32_t       nextFolderId = PieceFile::kFirstId;
		const auto          problem = json.is_discarded() ? std::make_optional<std::string>("it is not valid JSON") : Parse(json, outfits, nextId, folders, nextFolderId);
		if (problem) {
			logger::error("outfits.json cannot be used ({}); the outfit library stays empty and is not written", *problem);
			return;
		}
		g_outfits = std::move(outfits);
		g_nextId = nextId;
		g_folders = std::move(folders);
		g_nextFolderId = nextFolderId;
		g_writable = true;
		logger::info("Loaded {} outfit(s) from outfits.json", g_outfits.size());
		if (!g_folders.empty()) {
			logger::info("Loaded {} categories from outfits.json", g_folders.size());
		}
	}

	const std::vector<Outfit>& Outfits()
	{
		return g_outfits;
	}

	const Outfit* Find(std::uint32_t a_id)
	{
		const auto found = std::ranges::find(g_outfits, a_id, &Outfit::id);
		return found != g_outfits.end() ? &*found : nullptr;
	}

	const Outfit* FindByName(std::string_view a_name)
	{
		const auto found = std::ranges::find_if(g_outfits, [a_name](const Outfit& outfit) { return ExampleMod::CaseInsensitiveEqual(outfit.name, a_name); });
		return found != g_outfits.end() ? &*found : nullptr;
	}

	const std::vector<Folder>& Folders()
	{
		return g_folders;
	}

	std::vector<RE::TESObjectARMO*> LoadedPieces(const Outfit& a_outfit, std::size_t* a_unloaded)
	{
		return PieceFile::LoadedArmor(a_outfit.pieces, a_unloaded);
	}

	bool HasLoadedPiece(const Outfit& a_outfit)
	{
		return std::ranges::any_of(a_outfit.pieces, [](const PieceRef& a_piece) { return PieceFile::ArmorOf(a_piece) != nullptr; });
	}

	bool IsLayer(std::uint32_t a_id)
	{
		const auto* outfit = Find(a_id);
		return outfit && outfit->layer;
	}

	bool IsKnown(std::uint32_t a_id)
	{
		return a_id == OutfitRows::kNothing || Find(a_id) != nullptr;
	}

	// Contract: every refusal is checked before anything changes, so no outfit is ever
	// left without pieces.
	std::optional<std::string> Create(std::string_view a_name, const std::vector<RE::TESObjectARMO*>& a_armor, const OutfitIcons::Icon& a_icon, bool a_layer,
		bool a_keepBeneath)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		if (a_name.empty()) {
			return Strings::Get(Strings::Text::kNeedName);
		}
		if (FindByName(a_name)) {
			return Strings::Format(Strings::Text::kOutfitNameTaken, a_name);
		}
		Outfit outfit{ .id = g_nextId, .name = std::string{ a_name }, .icon = a_icon, .layer = a_layer, .keepBeneath = a_layer && a_keepBeneath };
		if (auto problem = OutfitPieces(a_armor, outfit.pieces)) {
			return problem;
		}
		auto outfits = g_outfits;
		outfits.push_back(std::move(outfit));
		if (auto problem = WriteLibrary(outfits, g_nextId + 1)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		++g_nextId;
		return std::nullopt;
	}

	// Contract: as Create; the new pieces and the name are checked before anything changes.
	std::optional<std::string> Update(std::uint32_t a_id, std::string_view a_name, const std::vector<RE::TESObjectARMO*>& a_armor, const OutfitIcons::Icon& a_icon,
		bool a_layer, bool a_keepBeneath, bool a_removeMissing)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		const auto found = std::ranges::find(g_outfits, a_id, &Outfit::id);
		if (found == g_outfits.end()) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (a_name.empty()) {
			return Strings::Get(Strings::Text::kNeedName);
		}
		// Its own name, in another case, is free to take.
		if (const auto* named = FindByName(a_name); named && named->id != a_id) {
			return Strings::Format(Strings::Text::kOutfitNameTaken, a_name);
		}
		std::vector<PieceRef> pieces;
		if (auto problem = OutfitPieces(a_armor, pieces)) {
			return problem;
		}
		Outfit updated = *found;
		updated.name = std::string{ a_name };
		updated.icon = a_icon;
		updated.layer = a_layer;
		updated.keepBeneath = a_layer && a_keepBeneath;
		if (a_removeMissing) {
			updated.pieces = std::move(pieces);  // never empty (OutfitPieces)
		} else {
			// This load order cannot tell what a piece of a missing plugin was, so it stays.
			std::erase_if(updated.pieces, [](const PieceRef& piece) { return PieceFile::ArmorOf(piece) != nullptr; });
			updated.pieces.insert(updated.pieces.begin(), pieces.begin(), pieces.end());
		}

		auto outfits = g_outfits;
		outfits[static_cast<std::size_t>(found - g_outfits.begin())] = std::move(updated);
		if (auto problem = WriteLibrary(outfits, g_nextId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		return std::nullopt;
	}

	// Contract: as Create; the name and the pieces are checked before anything changes.
	std::optional<std::string> Restore(const Outfit& a_outfit, std::span<const std::uint32_t> a_order)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		const auto index = OutfitIndex(a_outfit.id);
		if (!index) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (a_outfit.name.empty()) {
			return Strings::Get(Strings::Text::kNeedName);
		}
		if (const auto* named = FindByName(a_outfit.name); named && named->id != a_outfit.id) {
			return Strings::Format(Strings::Text::kOutfitNameTaken, a_outfit.name);
		}
		if (a_outfit.pieces.empty()) {
			return Strings::Get(Strings::Text::kNeedPiece);
		}
		auto restored = a_outfit;
		if (std::ranges::find(g_folders, restored.folder, &Folder::id) == g_folders.end()) {
			restored.folder = 0;
		}
		auto outfits = g_outfits;
		outfits.erase(outfits.begin() + static_cast<std::ptrdiff_t>(*index));
		// Its place among the others then, while they stand so now; else where it is.
		std::vector<std::uint32_t> othersThen(a_order.begin(), a_order.end());
		std::erase(othersThen, a_outfit.id);
		const auto then = std::ranges::find(a_order, a_outfit.id);
		auto       place = *index;
		if (then != a_order.end() && std::ranges::equal(othersThen, outfits, {}, {}, &Outfit::id)) {
			place = static_cast<std::size_t>(then - a_order.begin());
		}
		outfits.insert(outfits.begin() + static_cast<std::ptrdiff_t>((std::min)(place, outfits.size())), std::move(restored));
		const auto same = [](const Outfit& a_left, const Outfit& a_right) {
			return a_left.id == a_right.id && a_left.name == a_right.name && a_left.pieces == a_right.pieces && a_left.icon == a_right.icon &&
			       a_left.folder == a_right.folder && a_left.layer == a_right.layer && a_left.keepBeneath == a_right.keepBeneath;
		};
		if (std::ranges::equal(outfits, g_outfits, same)) {
			return std::nullopt;
		}
		if (auto problem = WriteLibrary(outfits, g_nextId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		return std::nullopt;
	}

	// Contract: as Create. The pieces are copied as stored, not through LoadedPieces, so a piece
	// of a plugin not loaded is kept in the copy as Update keeps it in the source.
	std::optional<std::string> Duplicate(std::uint32_t a_id, std::string_view a_name)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		const auto source = OutfitIndex(a_id);
		if (!source) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (a_name.empty()) {
			return Strings::Get(Strings::Text::kNeedName);
		}
		if (FindByName(a_name)) {
			return Strings::Format(Strings::Text::kOutfitNameTaken, a_name);
		}
		Outfit copy = g_outfits[*source];
		copy.id = g_nextId;
		copy.name = std::string{ a_name };
		auto outfits = g_outfits;
		outfits.insert(outfits.begin() + static_cast<std::ptrdiff_t>(*source + 1), std::move(copy));  // right after its source: its folder's order
		if (auto problem = WriteLibrary(outfits, g_nextId + 1)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		++g_nextId;
		return std::nullopt;
	}

	// Contract: as Create; nextId stays, so no id is reused. Every outfit is found before anything
	// changes, so the one write takes them all out or none.
	std::optional<std::string> Remove(std::span<const std::uint32_t> a_ids)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		if (a_ids.empty() || !AllInLibrary(a_ids)) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		auto outfits = g_outfits;
		std::erase_if(outfits, [a_ids](const Outfit& a_outfit) { return Holds(a_ids, a_outfit.id); });
		if (auto problem = WriteLibrary(outfits, g_nextId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		return std::nullopt;
	}

	// --- Folders ----------------------------------------------------------------

	// Contract: as Create; every refusal is checked before anything changes.
	std::optional<std::string> CreateFolder(std::string_view a_name, std::string_view a_icon)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		if (auto problem = FolderNameProblem(a_name, 0)) {
			return problem;
		}
		auto folders = g_folders;
		folders.insert(folders.begin(), Folder{ .id = g_nextFolderId, .name = std::string{ a_name }, .icon = std::string{ a_icon } });  // a new one goes first
		if (auto problem = WriteLibrary(g_outfits, folders, g_nextFolderId + 1)) {
			return problem;
		}
		g_folders = std::move(folders);
		++g_nextFolderId;
		return std::nullopt;
	}

	// Contract: as Create.
	std::optional<std::string> UpdateFolder(std::uint32_t a_id, std::string_view a_name, std::string_view a_icon)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		const auto found = std::ranges::find(g_folders, a_id, &Folder::id);
		if (found == g_folders.end()) {
			return Strings::Get(Strings::Text::kCategoryNoLongerExists);
		}
		if (auto problem = FolderNameProblem(a_name, a_id)) {
			return problem;
		}
		auto  folders = g_folders;
		auto& folder = folders[static_cast<std::size_t>(found - g_folders.begin())];
		folder.name = std::string{ a_name };
		folder.icon = std::string{ a_icon };
		if (auto problem = WriteLibrary(g_outfits, folders, g_nextFolderId)) {
			return problem;
		}
		g_folders = std::move(folders);
		return std::nullopt;
	}

	// Contract: as Create; nextCategoryId stays, so the id is never reused.
	std::optional<std::string> RemoveFolder(std::uint32_t a_id)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		auto folders = g_folders;
		if (std::erase_if(folders, [a_id](const Folder& a_folder) { return a_folder.id == a_id; }) == 0) {
			return Strings::Get(Strings::Text::kCategoryNoLongerExists);
		}
		// Its outfits go to the end, after those in none already, in their order.
		auto outfits = g_outfits;
		std::ranges::stable_partition(outfits, [a_id](const Outfit& a_outfit) { return a_outfit.folder != a_id; });
		for (auto& outfit : outfits) {
			if (outfit.folder == a_id) {
				outfit.folder = 0;
			}
		}
		if (auto problem = WriteLibrary(outfits, folders, g_nextFolderId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		g_folders = std::move(folders);
		return std::nullopt;
	}

	// Contract: as Create.
	std::optional<std::string> SetOutfitFolder(std::span<const std::uint32_t> a_outfits, std::uint32_t a_folder)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		if (!AllInLibrary(a_outfits)) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (a_folder != 0 && std::ranges::find(g_folders, a_folder, &Folder::id) == g_folders.end()) {
			return Strings::Get(Strings::Text::kCategoryNoLongerExists);
		}
		const auto stays = [&](const Outfit& a_outfit) { return a_outfit.folder == a_folder || !Holds(a_outfits, a_outfit.id); };
		if (std::ranges::all_of(g_outfits, stays)) {
			return std::nullopt;
		}
		// Those that move go last in the folder's order, the end of the list, as they stand.
		auto outfits = g_outfits;
		for (auto& outfit : std::ranges::stable_partition(outfits, stays)) {
			outfit.folder = a_folder;
		}
		if (auto problem = WriteLibrary(outfits, g_nextId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		return std::nullopt;
	}

	// Contract: as Create.
	std::optional<std::string> PlaceOutfit(std::span<const std::uint32_t> a_outfits, std::uint32_t a_anchor, bool a_after)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		if (!AllInLibrary(a_outfits) || !OutfitIndex(a_anchor)) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (Holds(a_outfits, a_anchor)) {
			return std::nullopt;
		}
		// Taken out as they stand, then put back together next to the anchor.
		auto                outfits = g_outfits;
		const auto          taken = std::ranges::stable_partition(outfits, [&](const Outfit& a_outfit) { return !Holds(a_outfits, a_outfit.id); });
		std::vector<Outfit> moved(std::make_move_iterator(taken.begin()), std::make_move_iterator(taken.end()));
		outfits.erase(taken.begin(), taken.end());
		const auto anchor = std::ranges::find(outfits, a_anchor, &Outfit::id);
		const auto folder = std::ranges::find(g_folders, anchor->folder, &Folder::id) != g_folders.end() ? anchor->folder : 0;
		for (auto& outfit : moved) {
			outfit.folder = folder;
		}
		outfits.insert(a_after ? std::next(anchor) : anchor, std::make_move_iterator(moved.begin()), std::make_move_iterator(moved.end()));
		const auto same = [](const Outfit& a_left, const Outfit& a_right) { return a_left.id == a_right.id && a_left.folder == a_right.folder; };
		if (std::ranges::equal(outfits, g_outfits, same)) {
			return std::nullopt;
		}
		if (auto problem = WriteLibrary(outfits, g_nextId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		return std::nullopt;
	}

	// Contract: as Create.
	std::optional<std::string> PlaceFolder(std::uint32_t a_id, std::uint32_t a_anchor, bool a_after)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		const auto found = std::ranges::find(g_folders, a_id, &Folder::id);
		if (found == g_folders.end() || (a_anchor != 0 && std::ranges::find(g_folders, a_anchor, &Folder::id) == g_folders.end())) {
			return Strings::Get(Strings::Text::kCategoryNoLongerExists);
		}
		if (a_id == a_anchor) {
			return std::nullopt;
		}
		auto folders = g_folders;
		auto folder = std::move(folders[static_cast<std::size_t>(found - g_folders.begin())]);
		folders.erase(folders.begin() + (found - g_folders.begin()));
		auto at = a_anchor == 0 ? folders.end() : std::ranges::find(folders, a_anchor, &Folder::id);
		if (a_anchor != 0 && a_after) {
			++at;
		}
		folders.insert(at, std::move(folder));
		if (std::ranges::equal(folders, g_folders, {}, &Folder::id, &Folder::id)) {
			return std::nullopt;
		}
		if (auto problem = WriteLibrary(g_outfits, folders, g_nextFolderId)) {
			return problem;
		}
		g_folders = std::move(folders);
		return std::nullopt;
	}
}
