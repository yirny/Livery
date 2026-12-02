// SPDX-License-Identifier: GPL-3.0-or-later
//
// FILE MAP
//   Constants - file location and version
//   State     - the outfits as read, the next id, whether the file may be written
//   File      - parse (all or nothing), serialise; the piece and file helpers are PieceFile's
//   API       - Load / Outfits / Find / FindByName / LoadedPieces / HasLoadedPiece / IsLayer / IsKnown / Create / Update /
//               Duplicate / Remove
//
// outfits.json, version 1, or 2 while any outfit is a layer:
//   { "version": 2, "nextId": 3, "outfits": [ { "id": 1, "name": "Guard",
//     "icon": "skyui/icons_item_psychosteve/armor_body", "color": "bone-white", "layer": true,
//     "keepBeneath": true, "pieces": [ { "plugin": "Skyrim.esm", "formId": "0x013921",
//     "name": "Imperial Light Armor" } ] } ] }
// "layer" is written only for a layer, "keepBeneath" only for a layer with it on and read only
// beside "layer". A library with no layer is written as version 1, which a
// Livery without layers reads and writes as before; one with a layer as version 2, which such
// a Livery refuses to read or write, so it never drops the flag.
// An outfit with no "icon" or "color", or one that is not a string, gets the default
// (OutfitIcons), and so does a "color" that is not a key of OutfitIcons::kColors, so a file
// edited by hand still reads; "layer" or "keepBeneath" that is not true is off. Other fields are ignored
// and gone at the next write.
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

	// All or nothing: one bad outfit makes the whole file unusable, so a rewrite never
	// drops what this version could not read. Returns why, or nullopt.
	std::optional<std::string> Parse(const nlohmann::json& a_json, std::vector<Library::Outfit>& a_outfits, std::uint32_t& a_nextId)
	{
		if (!a_json.is_object()) {
			return "it is not a JSON object";
		}
		const auto* version = Field(a_json, "version");
		const auto  number = version && version->is_number_integer() ? version->get<std::int64_t>() : 0;
		if (number != kLibraryVersion && number != kLayerLibraryVersion) {
			return std::format("its version is not {} or {}", kLibraryVersion, kLayerLibraryVersion);
		}
		const auto* outfits = Field(a_json, "outfits");
		if (!ReadId(Field(a_json, "nextId"), a_nextId) || !outfits || !outfits->is_array()) {
			return "it has no nextId or no outfit list";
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
			a_outfits.push_back(std::move(outfit));
		}
		if (a_nextId == OutfitRows::kNothing) {
			return "its nextId is the id kept for Nothing";  // the next outfit would take it
		}
		return std::nullopt;
	}

	nlohmann::ordered_json ToJson(const std::vector<Library::Outfit>& a_outfits, std::uint32_t a_nextId)
	{
		auto list = nlohmann::ordered_json::array();
		for (const auto& outfit : a_outfits) {
			auto pieces = nlohmann::ordered_json::array();
			for (const auto& piece : outfit.pieces) {
				pieces.push_back(PieceFile::ToJson(piece));
			}
			nlohmann::ordered_json entry{ { "id", outfit.id }, { "name", outfit.name }, { "icon", outfit.icon.key }, { "color", outfit.icon.color } };
			if (outfit.layer) {
				entry["layer"] = true;
			}
			if (outfit.layer && outfit.keepBeneath) {
				entry["keepBeneath"] = true;
			}
			entry["pieces"] = std::move(pieces);
			list.push_back(std::move(entry));
		}
		const bool layers = std::ranges::any_of(a_outfits, &Library::Outfit::layer);
		return { { "version", layers ? kLayerLibraryVersion : kLibraryVersion }, { "nextId", a_nextId }, { "outfits", std::move(list) } };
	}

	std::optional<std::string> WriteLibrary(const std::vector<Library::Outfit>& a_outfits, std::uint32_t a_nextId)
	{
		return PieceFile::WriteJson(LibraryPath(), ToJson(a_outfits, a_nextId), kLibraryName);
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
}

namespace Library
{
	void Load()
	{
		g_outfits.clear();
		g_nextId = PieceFile::kFirstId;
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
		const auto          problem = json.is_discarded() ? std::make_optional<std::string>("it is not valid JSON") : Parse(json, outfits, nextId);
		if (problem) {
			logger::error("outfits.json cannot be used ({}); the outfit library stays empty and is not written", *problem);
			return;
		}
		g_outfits = std::move(outfits);
		g_nextId = nextId;
		g_writable = true;
		logger::info("Loaded {} outfit(s) from outfits.json", g_outfits.size());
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

	// Contract: as Create. The pieces are copied as stored, not through LoadedPieces, so a piece
	// of a plugin not loaded is kept in the copy as Update keeps it in the source.
	std::optional<std::string> Duplicate(std::uint32_t a_id, std::string_view a_name)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		const auto* source = Find(a_id);
		if (!source) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (a_name.empty()) {
			return Strings::Get(Strings::Text::kNeedName);
		}
		if (FindByName(a_name)) {
			return Strings::Format(Strings::Text::kOutfitNameTaken, a_name);
		}
		Outfit copy = *source;
		copy.id = g_nextId;
		copy.name = std::string{ a_name };
		auto outfits = g_outfits;
		outfits.push_back(std::move(copy));
		if (auto problem = WriteLibrary(outfits, g_nextId + 1)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		++g_nextId;
		return std::nullopt;
	}

	// Contract: as Create; nextId stays, so the id is never reused.
	std::optional<std::string> Remove(std::uint32_t a_id)
	{
		if (!g_writable) {
			return UnreadableMessage();
		}
		auto outfits = g_outfits;
		if (std::erase_if(outfits, [a_id](const Outfit& a_outfit) { return a_outfit.id == a_id; }) == 0) {
			return Strings::Get(Strings::Text::kOutfitNoLongerExists);
		}
		if (auto problem = WriteLibrary(outfits, g_nextId)) {
			return problem;
		}
		g_outfits = std::move(outfits);
		return std::nullopt;
	}
}
