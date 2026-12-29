// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "OutfitIcons.h"
#include "PieceFile.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Livery's outfit library (docs/design.md §4): named sets of armor shared by every save,
// kept in Data/SKSE/Plugins/Livery/outfits.json (see Library.cpp). A piece is stored as
// the file name of the plugin that defines it and its FormID within that plugin
// (PieceFile::PieceRef), so the library survives load order changes; a piece whose plugin is
// not loaded stays in it until the user removes it (Update).
//
// Contract: every function runs on the game thread (SKSE task); the capture window never
// calls here. Load runs once at kDataLoaded, before any other function.
namespace Library
{
	using PieceRef = PieceFile::PieceRef;

	// A category of the Wardrobe (docs/outfit-categories.md): the window says category, the code
	// folder. It orders the outfit lists and nothing else.
	struct Folder
	{
		std::uint32_t id = 0;  // unique and never reused
		std::string   name;    // unique among the folders, ASCII case ignored; never `None` or `Uncategorized` as shown
		// Its icon: PieceIcons' key, ASCII lower case, with no colour of its own (the lists draw it
		// in the name's); OutfitIcons::kDefaultKey for a file that names none.
		std::string icon{ OutfitIcons::kDefaultKey };
	};

	struct Outfit
	{
		std::uint32_t         id = 0;      // unique and never reused
		std::string           name;        // unique, ASCII case ignored
		std::vector<PieceRef> pieces;      // never empty
		OutfitIcons::Icon     icon;        // the default one for a file that names none
		std::uint32_t         folder = 0;  // its Folder's id; 0 for none (Uncategorized), and so is an id no folder has
		// Worn over the outfit beneath instead of in its place (docs/design.md §7); off for a
		// file that names none.
		bool layer = false;
		// A layer only: the outfit beneath keeps its items where they share a body slot with
		// this one's, which are left off (OutfitRows::LayerOver). Off for a file that names none.
		bool keepBeneath = false;
	};

	// Reads the file. A missing or empty file (nothing but whitespace) is an empty library. A
	// file that cannot be read, or that a newer version wrote, leaves the library empty and
	// refuses every change, so the file is never overwritten. The file is not written here.
	void Load();

	// Contract: pointers and references into the library go stale at the next Create, Update,
	// Duplicate, Remove or folder change, a place's included. Outfits() is in the file's order, which is each folder's
	// custom order (docs/outfit-categories.md §1); Folders() in the order the lists show them.
	const std::vector<Outfit>& Outfits();
	const Outfit*              Find(std::uint32_t a_id);
	const Outfit*              FindByName(std::string_view a_name);  // ASCII case ignored
	const std::vector<Folder>& Folders();

	// The outfit's armor that is loaded, each form once. `a_unloaded`, when given, gets the
	// number of pieces whose plugin or form is not loaded.
	std::vector<RE::TESObjectARMO*> LoadedPieces(const Outfit& a_outfit, std::size_t* a_unloaded = nullptr);

	// Whether any of the outfit's pieces is loaded (LoadedPieces would not be empty), without
	// building the list.
	bool HasLoadedPiece(const Outfit& a_outfit);

	// Whether outfit `a_id` is a layer (Outfit::layer); one not in the library is not.
	bool IsLayer(std::uint32_t a_id);

	// Whether a row's outfit `a_id` is one dressing and the window see: in the library, or Nothing
	// (OutfitRows::kNothing), which no file holds.
	bool IsKnown(std::uint32_t a_id);

	// Adds an outfit with icon `a_icon`, a layer with `a_layer` that keeps the items beneath with
	// `a_keepBeneath` (ignored for no layer), and writes the file. Returns why it refused, having
	// changed nothing: an empty or taken name, no armor, armor created in game, or a file it
	// cannot write.
	std::optional<std::string> Create(std::string_view a_name, const std::vector<RE::TESObjectARMO*>& a_armor, const OutfitIcons::Icon& a_icon, bool a_layer,
		bool a_keepBeneath);

	// Replaces the outfit's loaded pieces with `a_armor`, its name, its icon and its layer flags
	// (`a_keepBeneath` ignored for no layer), then writes the file. The pieces whose plugin or form
	// is not loaded stay, or with `a_removeMissing` (the Missing items popup's Remove) go too.
	// Refuses as Create does, having changed nothing; a name is taken when another outfit has it.
	std::optional<std::string> Update(std::uint32_t a_id, std::string_view a_name, const std::vector<RE::TESObjectARMO*>& a_armor, const OutfitIcons::Icon& a_icon,
		bool a_layer, bool a_keepBeneath, bool a_removeMissing);

	// Puts outfit `a_outfit.id` back as `a_outfit` holds it, a copy taken from Outfits() earlier
	// (the Edit page's Revert Changes, docs/wardrobe-edit.md §3.3): its name, every piece (those
	// whose plugin is not loaded included), its icon, layer flags and folder (none for a folder gone
	// since), at its place in `a_order` (the outfits' ids in the file's order, its folder's custom
	// order, as that copy was taken) while the other outfits stand among themselves as there; when
	// they do not (one moved, made or removed since), it keeps its place, so no other moves. Then
	// writes the file. Refuses as Update does, having changed nothing; nothing, with no write, when
	// it is so.
	std::optional<std::string> Restore(const Outfit& a_outfit, std::span<const std::uint32_t> a_order);

	// Adds a copy of outfit `a_id` as stored, named `a_name`: every piece (those whose plugin or
	// form is not loaded included), its icon, its layer flags and its folder, under a new id, right
	// after it in its folder's order; then writes the file. Returns why it refused, having changed nothing: the outfit is gone, an empty
	// or taken name, or a file it cannot write.
	std::optional<std::string> Duplicate(std::uint32_t a_id, std::string_view a_name);

	// Takes the outfits `a_ids` out (one, or the Wardrobe page's multiple selection) in one write
	// of the file; their ids are never given again. Returns why it refused, having changed
	// nothing: one of them is gone already, or a file it cannot write.
	std::optional<std::string> Remove(std::span<const std::uint32_t> a_ids);

	// The folder writes (docs/outfit-categories.md §8). None changes an outfit's name, pieces, icon
	// or layer flags, and each is one write of the file; each returns why it refused, having
	// changed nothing: a name that is empty, another folder's (ASCII case ignored) or `None` or
	// `Uncategorized` as shown, a folder or an outfit that is gone, or a file it cannot write.

	// Adds a folder named `a_name` with icon `a_icon` (Folder::icon), empty and first in the order.
	std::optional<std::string> CreateFolder(std::string_view a_name, std::string_view a_icon);

	// Renames folder `a_id` and gives it icon `a_icon`; its place and its outfits stay.
	std::optional<std::string> UpdateFolder(std::uint32_t a_id, std::string_view a_name, std::string_view a_icon);

	// Takes folder `a_id` out; its outfits go to none, after those there already, in their order.
	// Its id is never given again.
	std::optional<std::string> RemoveFolder(std::uint32_t a_id);

	// Moves the outfits `a_outfits` into folder `a_folder` (0 for none): those there already keep
	// their place, the others go last in its order, in the order they stood in. Nothing, with no
	// write, when every one is there already.
	std::optional<std::string> SetOutfitFolder(std::span<const std::uint32_t> a_outfits, std::uint32_t a_folder);

	// Moves the outfits `a_outfits` into outfit `a_anchor`'s folder (none for an id no folder has),
	// together right before it in that folder's order, or right after it with `a_after`, in the
	// order they stood in; nothing, with no write, when `a_anchor` is one of them, or when no
	// outfit's folder or place changes.
	std::optional<std::string> PlaceOutfit(std::span<const std::uint32_t> a_outfits, std::uint32_t a_anchor, bool a_after);

	// Moves folder `a_id` right before folder `a_anchor`, or right after it with `a_after`; last
	// for `a_anchor` 0. Nothing, with no write, when its place does not change.
	std::optional<std::string> PlaceFolder(std::uint32_t a_id, std::uint32_t a_anchor, bool a_after);
}
